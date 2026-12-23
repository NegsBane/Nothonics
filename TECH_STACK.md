# Nothonics: Technology Stack Decision Record

**Status:** Locked, 2026-12-20 (the same day, Web was added as a target and engine code was made independent of the C runtime and C++ standard library). Changed 2026-12-22: Linux, Android and ARM64 are no longer targets.
**Scope:** The Nothonics engine (physics, renderer, model builder, terrain maker and the other libraries games need) and the sample application that uses and exercises it.

## Guiding principles

1. **Performance is the top priority.** Choose whatever gives the most control over memory, threads and the GPU.
2. **We write it ourselves.** Third-party code is a rare exception, used only when it can't be avoided (the OS, GPU APIs, the shader compiler). No third-party library is linked into the engine, apart from the compiler's own runtime on Windows.
3. **Every tool must be freely available.** No paid tools or SDKs anywhere in the workflow.
4. **Cross-platform from day one.** Every platform is a peer, not a port.

## Target platforms

| Platform | Architectures |
|---|---|
| Windows | x64 |
| Web | WebAssembly (wasm32 and wasm64), in current browsers with WebGPU |

**Out of scope:** Linux, Android, macOS, iOS, all consoles, and native ARM64 builds. (The Web build still runs in browsers on those systems, phones included; they are only out of scope as native targets.)

The engine can also be **embedded** in an existing web application: the host page owns the canvas and calls the engine through an exported C API with TypeScript bindings.

## Engine

| Area | Decision | Rationale |
|---|---|---|
| Language | **C++23**, pure C++ | Full control over memory layout, SIMD and allocation, with no runtime running in the background. |
| Compiler and runtime | **LLVM Clang + lld** on every platform. Engine code uses **no C runtime or C++ standard library** (see Runtime rules). On native platforms, libc++ and the C runtime are linked only for process startup and OS glue. | One compiler gives the same behavior, warnings and intrinsics everywhere. |
| Windows toolchain | **llvm-mingw (UCRT)** primary. clang-cl with the MSVC Build Tools 2022 (Visual Studio generator, ClangCL toolset) as an optional second check. | Not copyleft (Apache 2.0 with LLVM exception; mingw-w64 is public domain/ZPL/MIT). It uses the same driver and flags as the Web build, installs by unzipping, and emits CodeView/PDB so Windows debuggers and profilers work. Its C++ ABI can't link MSVC-built C++ libraries, which doesn't matter because we write our own. |
| Web toolchain | **Official LLVM release** (Clang targeting `wasm32-unknown-unknown` and `wasm64-unknown-unknown`, `wasm-ld`). Fully freestanding: our own runtime (in Core) and JavaScript loader. **No Emscripten, no wasi-libc.** | llvm-mingw doesn't include the WebAssembly target. The engine uses no C or C++ library code, so the runtime it needs is small: memory functions, the entry point, a console import and page allocation. Apache 2.0 with LLVM exception. |
| Graphics API | **Vulkan** (Windows) and **WebGPU** (Web), behind our own RHI | The RHI is shaped around the engine's needs, not around either API. Both backends are explicit, modern APIs, so the layer stays lean. |
| GPU capability tiers | Desktop: Vulkan 1.3 plus bindless, mesh shaders and ray tracing. Mobile: Vulkan 1.3 without those. Web: WebGPU core plus optional features. | Higher tiers turn on extra features. The Mobile tier covers GPUs without bindless and lets tests exercise the paths the Web uses on a desktop GPU. |
| Texture compression | BC7 on desktop; on the Web, chosen at runtime from what the browser's GPU supports (BC, ASTC or ETC2) | Our own encoders, in the offline asset cooker. |
| Shaders | **Slang**, compiled offline to SPIR-V (Vulkan) and WGSL (WebGPU) | Modules, generics and interfaces suit a large shader codebase. One source serves both backends. It ships with the Vulkan SDK, runs only at build time and never ships. |
| SIMD / math | Our own library: SSE4.2/AVX2 on x64, SIMD128 on WebAssembly | Math is the hottest code in the engine, so it gets hand-tuned. |
| Networking | Our own protocol over UDP, and for browsers over WebTransport, WebRTC data channels and WebSockets, whose server side (QUIC, HTTP/3, TLS 1.3, DTLS, SCTP, STUN) is ours too. Encrypted with X25519, ChaCha20-Poly1305 and BLAKE2s, written by us and tested with the published vectors. | Browsers have no UDP; WebTransport and WebRTC come close to it, WebSockets work everywhere, and the same protocol runs on all of them. AES, SHA and ECDSA, which these standards ask for, come from the system (BCrypt). These ciphers are fast without special instructions, also in WebAssembly, and need no tables that leak through timing. HTTPS is left to the system (WinHTTP, `fetch`), with its certificates. |
| Build system | **CMake presets + Ninja** | Free and cross-platform; integrates with VS Code. |
| Web packaging | CMake produces `.wasm`, our ES-module JavaScript loader, TypeScript definitions and an HTML page. Tests also get a self-contained page that runs headless in Edge or Chrome. | No npm or bundler is required to build the engine. A host app can use its own bundler. |
| Profile-guided optimization | Clang instrumentation PGO for Shipping builds. An instrumented build runs the Sandbox unattended (`--autorun`), and the merged profile in `Profiles/` feeds the optimized build. | Optimization tuned to a real workload, with the same free toolchain. |

### Platform layer

| Platform | Window and app | Audio | Input | Network |
|---|---|---|---|---|
| Windows | Win32 | WASAPI | Raw Input, XInput | Winsock, WinHTTP |
| Web | HTML canvas, `requestAnimationFrame` | Web Audio (AudioWorklet) | DOM keyboard, pointer and touch events, Pointer Lock, Gamepad API | WebTransport, WebRTC, WebSocket, `fetch` |

On the Web, files come from `fetch` and saved data goes to OPFS or IndexedDB. Threads are Web Workers sharing WebAssembly memory. Shared memory requires cross-origin isolation (the COOP and COEP headers), which the host server or a service worker must provide. Without it, the engine runs single-threaded. Because all code in a module must be compiled for shared memory or none of it, there are two Web builds: the default single-threaded one, which runs on any page, and a threaded one (`NT_WEB_THREADS`, presets `web-wasm32-threads-*`). Its loader reports `requiresCrossOriginIsolation`, so a page can choose between them. Web threads run on a pool of workers started before `main()`, because a browser cannot start a worker while its main thread is blocked.

### Runtime rules

- No exceptions and no RTTI in engine code. Errors come back as result types.
- Our own containers and allocators: linear, pool, per-frame and tagged heaps.
- **No C runtime or C++ standard library in engine code.**
  - Core provides fundamental types, type traits, `move`/`forward`, placement new, `Span`, `Atomic`, string helpers, printf-style formatting, console output, virtual memory and a TLSF heap.
  - Math provides its own `exp`, `ln`, `log2` and `pow`, so results are identical on every platform.
  - This is what makes freestanding WebAssembly builds possible. Native platform layers still call the OS APIs (Win32).
- A fiber-based job system at the core, so subsystems run in parallel by default. It also has a **non-fiber mode** for the Web, where WebAssembly has no stack switching, and a **single-threaded fallback** for pages without cross-origin isolation. Jobs must not depend on which mode they run in.
- **The engine never owns a blocking main loop.** The platform layer calls a per-frame function, which is required for `requestAnimationFrame` and for embedding the engine in another app. All platforms use the same model.
- Data-oriented design: an archetype ECS with structure-of-arrays storage.
- Everything is written in-house: physics, renderer, terrain, geometry and model tools, animation, audio mixer, asset pipeline (including PNG decoding and BC7/ASTC encoding), font rasterizer, immediate-mode UI, profiler and test framework.

## Sample application (Sandbox)

- One C++ codebase that links the engine's static libraries. The output is an `.exe` on Windows and a `.wasm` module with its loader and page on the Web.
- An input abstraction covering touch, mouse and keyboard, and gamepads. DPI and resolution scaling for every screen.
- Gameplay code is a **hot-reloadable DLL on Windows**, and is linked statically on the Web and in every shipping build.
- **The editor (model builder, terrain maker) is a separate Windows app**, built on the engine's own UI and renderer. It cooks assets for each target.

## Development environment

**IDE:** VS Code, with these extensions:

| Extension | Purpose |
|---|---|
| `llvm-vs-code-extensions.vscode-clangd` | Code completion and navigation |
| `ms-vscode.cmake-tools` | Configure, build and presets |
| `ms-vscode.cpptools` | Windows debugger (`cppvsdbg`) only; its IntelliSense is turned off in favor of clangd |
| `shader-slang.slang-language-extension` | Slang shader editing |

**External tools (used, never linked):**

| Purpose | Tools |
|---|---|
| GPU debugging | RenderDoc, Nsight Graphics, Radeon GPU Profiler |
| CPU profiling | VTune, AMD uProf |
| Web debugging and profiling | Chrome or Edge DevTools with the C/C++ DevTools Support (DWARF) extension; the browser performance panel |
| Web dev server | Our own small local server (in `Tools/`) that sends the cross-origin isolation headers |

## Installed toolchain (Windows x64 development machine)

Installed with `winget` on 2026-12-20 and verified with a smoke test: a C++23, AVX2, no-exceptions/no-RTTI static build with PDB symbols; Vulkan loaded at runtime with GPUs enumerated; Slang compiled to SPIR-V and passed `spirv-val`.

| Tool | Version | winget ID |
|---|---|---|
| llvm-mingw (UCRT): Clang, clangd, lld, libc++ | 23.1.8 (build 20261215) | `MartinStorsjo.LLVM-MinGW.UCRT` |
| CMake | 4.4.4 | `Kitware.CMake` |
| Ninja | 1.13.2 | `Ninja-build.Ninja` |
| Vulkan SDK (headers, validation layers, Slang 2026.23.1, spirv-tools) | 1.4.370.0 | `KhronosGroup.VulkanSDK` |
| RenderDoc | 1.47.0 | `BaldurKarlsson.RenderDoc` |
| Official LLVM (Clang, `wasm-ld`, `llvm-ar`, `clang-cl`): Web builds | 23.1.7 | `LLVM.LLVM` |
| Visual Studio Build Tools 2022 (MSVC libraries, Windows SDK, bundled clang-cl 19.1.5): check build | 17.14.47 | `Microsoft.VisualStudio.2022.BuildTools` |

Web tests run headless in Microsoft Edge (already part of Windows).

**Development GPUs:** NVIDIA GeForce RTX 3080 Laptop (Vulkan 1.4, desktop tier) and AMD Radeon integrated (Vulkan 1.2 on its current driver, below the desktop tier).

## Licensing notes

- Nothonics is under the MIT License. Code that follows the work of others, data of others, and the runtime of llvm-mingw have licenses that fit with it: [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt). New code after someone else's work gets an entry there and a comment in the file; copyleft licenses (GPL, LGPL) and sources without a license are not used.
- Every tool listed is free.
- The MSVC Build Tools (optional second check only) are free for individuals under Visual Studio Community terms.

## Rejected alternatives

| Option | Reason |
|---|---|
| Rust | The borrow checker works against engine patterns (ECS, graphs, custom allocators), builds are slower, and GPU tooling is thinner. Refusing its crates would mean fighting its ecosystem. |
| Zig, Odin, Jai | Not mature enough to bet a large engine on. |
| C# or other garbage-collected languages | Collection pauses and indirect memory access conflict with putting performance first. |
| D3D12 | Only runs on Windows and Xbox; Vulkan and WebGPU cover every target. |
| WebGL 2 | No compute shaders and an older, implicit API model; WebGPU replaces it. |
| wasi-sdk (wasi-libc + libc++) for the Web | Links third-party runtime code into Web builds; the engine's own runtime is small. |
| Emscripten | A large third-party runtime and toolchain layer; we need only a small part of it, so we write our own loader and browser glue. |
| Metal / MoltenVK | Apple platforms are out of scope. |
| Dear ImGui, Qt | Third-party; we build our own immediate-mode UI. |
