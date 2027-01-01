# Nothonics

A high-performance, cross-platform game engine written almost entirely in-house, plus **Sandbox**, a sample application that uses and exercises the engine.

**Targets:** Windows (x64) and the Web. **Stack:** C++23, Clang, Vulkan + WebGPU, Slang, CMake + Ninja. See [TECH_STACK.md](TECH_STACK.md).

## Building and running (Windows x64)

Requires the toolchain in [TECH_STACK.md](TECH_STACK.md): llvm-mingw, CMake, Ninja and the Vulkan SDK, all on PATH.

```
cmake --preset windows-x64-debug
cmake --build --preset windows-x64-debug
ctest --preset windows-x64-debug
"%LOCALAPPDATA%\Nothonics\build\windows-x64-debug\Sandbox\Sandbox.exe"
```

**A new game:** `cmake -DNAME=MyGame -DTO=C:/Code/MyGame -DTITLE="My Game" -P Nothonics/Templates/NewGame.cmake` makes a project with a small game to start from. Its own README says how to build it and how to pack it for players.

**The editor:** `NtEditor <asset folder> [scene]` shows, changes and plays scenes; `NtEditor Sandbox/Assets Levels/Island.scene` opens the Sandbox's island. `nt_add_game(... EDITOR)` makes one that knows the components of a game. [Docs/Editor.md](Docs/Editor.md) is the guide.

Build trees go to `%LOCALAPPDATA%\Nothonics\build\<preset>` (outside OneDrive). In VS Code, CMake Tools picks up the presets, and `F5` runs the Sandbox: **Sandbox (Windows, Development)** to play, **Sandbox (Windows, Debug)** to look for errors. Debug builds optimize the engine itself, but not the game; `-DNT_DEBUG_ENGINE=ON` turns that off, to step through the engine.

| Presets | Target | Notes |
|---|---|---|
| `windows-x64-debug`, `-development`, `-profile`, `-shipping` | Windows x64 (llvm-mingw) | Development = optimized with asserts. Shipping = ThinLTO, no tests. |
| `windows-x64-shipping-pgo-generate`, `windows-x64-shipping-pgo` | Windows x64, profile-guided | See *Profile-guided optimization* below |
| `windows-x64-msvc-check` | Windows x64 (clang-cl + MSVC) | Check build using the Visual Studio 2022 generator. Build and test with `--preset`; configuration is Debug. |
| `windows-x64-sanitize` | Windows x64, Debug | Address and undefined behavior sanitizers. Run its tests with `ctest --preset windows-x64-sanitize`. |
| `windows-x64-tidy` | Windows x64, static analysis | Runs clang-tidy on every file; warnings are errors. For all files: `cmake --build --preset windows-x64-tidy --clean-first -- -k 0` |
| `web-wasm32-debug`, `web-wasm32-shipping`, `web-wasm64-debug` | Web (official LLVM) | Tests run in headless Edge or Chrome |
| `web-wasm32-threads-debug`, `-shipping` | Web with threads (Web Workers on shared memory) | Pages must be cross-origin isolated: see *Web threads* below |

**Benchmarks:** modules with a `Benchmarks/` folder build `<Module>Benchmarks`. CTest runs each with `--quick` as a smoke test; for real numbers, run it from an optimized build, for example `"%LOCALAPPDATA%\Nothonics\build\windows-x64-profile\Nothonics\Modules\Math\MathBenchmarks.exe"` (options: `--filter=Suite.Name*`, `--list`). On the Web, open `<Module>Benchmarks.html`.

**Performance tracking:** in the `windows-x64-profile` preset, the target `nt_perf_baseline` measures all benchmarks and remembers the times on this computer. After changes, `nt_perf` measures again and fails if something became clearly slower.

**API documentation:** the target `nt_docs` writes pages for all public headers to `<build folder>\Docs`; open `index.html`.

**Web tests:** run `ctest` from PowerShell or cmd. Launched from Git Bash, headless Edge exits without loading the page.

**Test programs:** `<Module>Tests` takes `--filter=Suite.Name*`, `--list` and `--junit=<file>`. Environment variables work for whole `ctest` runs:

| Variable | Effect |
|---|---|
| `NT_JUNIT_FOLDER` | Every test program leaves a JUnit XML report in this folder, also from the Web. |
| `NT_UPDATE_GOLDEN=1` | GPU tests write their golden images (`<Module>/Tests/Golden/*.png`) instead of comparing with them. Run them on Windows, and look at the new pictures before you commit them. |
| `NT_BROWSER_ARGUMENTS` | More arguments for the browser of Web tests, for example `--use-webgpu-adapter=swiftshader` for WebGPU without a GPU. |

When a drawn picture differs from its golden image, `RenderTestOutput` in the folder of the run has it, with the differences marked.

**GPU tests:** CTest runs RHI, Render, UI, Runtime and SandboxSmoke one at a time, even with `-j`, because several at once can hang the graphics driver. The lock covers a single `ctest` run, so don't start the GPU tests of two presets at the same time.

**Cooking assets:** `NtCook <asset folder> <package>` converts a folder of assets and packs it into one file, which `AssetManager::mountPackage` opens. It is built with every Windows preset, in `Nothonics\Tools\Cook`; use an optimized build for speed.
- `--target=windows|web`: on Windows, textures become BC-compressed with mip levels; for the Web, they stay pictures, but smaller. Models for the Web are rounded more, and take a quarter less. `--textures=images|bc|astc|etc2` chooses by hand: `astc` or `etc2` for phones.
- `--quality=fast|normal|high` and `--max-texture=<pixels>` set the texture compression. Pictures for the Web that are larger become JPEG files, or PNG files if they have holes; a material with `"_atlas": true`, which has many pictures in one, may be twice as large. Games have `NT_WEB_TEXTURE_SIZE` for it. `--stream=<pixels>`: larger levels of textures get files of their own, which load when they are needed (256 without it; 0: never).
- `--parts=<megabytes>` splits the package into parts (`0.25` is possible too) that a Web page loads when it needs them. Games made with `nt_add_game` do it by themselves (`NT_WEB_PART_SIZE`, 4 MB).
- `--cache=<folder>` keeps converted files. The next run converts only what changed, and what was made from it.
- `--graph=<file.json>` writes what every asset is, how large, and what it needs. `--unused` lists the assets that no other one refers to.
- `--slangc=<compiler>` and `--shaders=<folder>` are for `.shader` files, if the Vulkan SDK or the engine are not where they were when the tool was built.
- The exit code is 1 if a file is missing or damaged, or if files contain each other; no package is written then.
- `NtCook --icon <picture> <file.ico>` makes a Windows icon, and `NtCook --head <folder> <file>` makes head data for headphones from measured responses.

**Asset files:** a game loads every asset by its path, and it does not notice whether that comes from the folder or from a package. Pictures, sounds, models and fonts are used as they are. The others, except scripts, are short JSON texts, in which `"@Models/Rock.glb"` is the path of another asset. In development builds, changes appear in the running game at once.

| File | What it is | Described in |
|---|---|---|
| `.scene`, `.prefab` | Entities with their components, for levels and for things that are used many times. Prefabs can contain others, and each use can change what it needs | [SceneFile.h](Nothonics/Modules/Runtime/Include/Nothonics/Runtime/SceneFile.h) |
| `.material` | Colors, textures and settings of a surface, and its shader | [Assets.h](Nothonics/Modules/Runtime/Include/Nothonics/Runtime/Assets.h) |
| `.model` | A model made in the editor, with its polygons and materials | [EditableModel.h](Nothonics/Modules/Geometry/Include/Nothonics/Geometry/EditableModel.h) |
| `.shader` | A Slang file to compile, for a material or for passes of the game's own. `"inputs"` name its numbers and pictures for the editor | [ShaderFile.h](Nothonics/Modules/RHI/Include/Nothonics/RHI/ShaderFile.h) |
| `.collider` | A collision shape: simple ones, or made from a model | [ShapeFile.h](Nothonics/Modules/Physics/Include/Nothonics/Physics/ShapeFile.h) |
| `.skeleton`, `.clip` | Skeletons and animations from models, to share between characters | [AnimationFile.h](Nothonics/Modules/Animation/Include/Nothonics/Animation/AnimationFile.h) |
| `.terrain` | Terrain from a picture of its heights, with layers of ground, plants, roads and rivers | [TerrainFile.h](Nothonics/Modules/Terrain/Include/Nothonics/Terrain/TerrainFile.h) |
| `.cutscene` | Scenes that play by themselves: actors, cameras, sounds, subtitles, events | [CutsceneFile.h](Nothonics/Modules/Runtime/Include/Nothonics/Runtime/CutsceneFile.h) |
| `.effect` | Particles from several emitters: fire, explosions, trails | [EffectFile.h](Nothonics/Modules/Render/Include/Nothonics/Render/EffectFile.h) |
| `.navmesh` | Where characters can walk: a model that was drawn for it, or found in a level or a scene | [NavMeshFile.h](Nothonics/Modules/Navigation/Include/Nothonics/Navigation/NavMeshFile.h) |
| `.ui` | An interface, for the screen or for a panel in the world, with its pictures | [View.h](Nothonics/Modules/UI/Include/Nothonics/UI/View.h), [Assets.h](Nothonics/Modules/Runtime/Include/Nothonics/Runtime/Assets.h) |
| `.strings` | The texts of a game in one language | [Localization.h](Nothonics/Modules/Gameplay/Include/Nothonics/Gameplay/Localization.h) |
| `Project.settings` | Title, first scene, window and gravity of the game | [Project.h](Nothonics/Modules/Runtime/Include/Nothonics/Runtime/Project.h) |
| `.script` | What an entity does, in the engine's own language: see the [guide](Docs/Scripting.md) | [Scripts.h](Nothonics/Modules/Runtime/Include/Nothonics/Runtime/Scripts.h) |
| `.font` | A font with only the characters that a game needs | [FontFile.h](Nothonics/Modules/UI/Include/Nothonics/UI/FontFile.h) |

- **Sources:** files whose name or folder begins with `_` are only there to make others from them. They are not packed; the same goes for `.slang` files and the `.bin` and `.mtl` files of models.
- **Components of a game** in scenes: `engine.components().add<Door>("Door", &describe, 2)`. The number is their version; `describe` can read older ones ([Fields.h](Nothonics/Modules/Runtime/Include/Nothonics/Runtime/Fields.h)).
- **Older files:** binary formats carry a version. Files that are too new are refused with a message, and older ones are converted while they load, or cooked again.

**Pictures and textures:** `NtTexture` is for looking into files and for textures of other programs; games do not need it. `NtTexture <file>` tells what is in it, `NtTexture <from> <to.dds|to.png>` converts, and `NtTexture --compare <a> <b>` fails if they look different. Without arguments it lists its options.

**Models:** `NtModel <file>` tells what is in a model (`.glb`, `.gltf`, `.obj`, `.3mf`, `.model`), and `NtModel <from> <to.glb>` converts. With `--simplify=0.5`, it takes away triangles as long as the surface moves no farther than half a millimeter, which makes models of CAD programs fit for games. With `--rig=<file>`, it ties a figure of separate parts to the skeleton of the engine's people, so that it can walk: the file says what moves each part ([Figure.h](Nothonics/Modules/Characters/Include/Nothonics/Characters/Figure.h), and [Ranger.rig](Sandbox/Source/Models/Ranger.rig) as an example).

**Describing types:** editors and files need to know the members of a type. Write `struct NT_REFLECT Door { ... }`, add `REFLECT Source/Door.h` to `nt_add_game`, and include `Door.reflect.h`: `NtReflect` writes it from the header. Comments become tooltips, and can begin with a range and a unit: `// [0, 90 degrees] How far it opens` ([Reflection.h](Nothonics/Modules/Core/Include/Nothonics/Core/Reflection.h)).

**Changing code while the game runs:** on Windows, except in Shipping and sanitizer builds, `nt_add_game(... HOST Main.cpp SOURCES ...)` puts the game's own code into a library. Build the target `<game>Code`, and the running game takes the new code: it starts again, or goes on where it is if it says how ([GameModule.h](Nothonics/Modules/Runtime/Include/Nothonics/Runtime/GameModule.h)).

**Packing for players:** `nt_add_game` ([NothonicsGame.cmake](Nothonics/CMake/NothonicsGame.cmake)) gives a game its icon, version and assets, and the target `<game>_package`; the Sandbox has `Sandbox_package`.
- Windows: `<game>Setup.exe` installs for the current player, without administrator rights. `--silent`, `--folder=<path>`, `--desktop` and `--no-registration` run it from scripts. It is not signed, so Windows warns about it until you sign it with a certificate of your own.
- The Web: a folder to put on a server.

**Web threads:** the threaded build shares memory between Web Workers, which browsers allow only on cross-origin isolated pages. Serve those pages with `Cross-Origin-Opener-Policy: same-origin` and `Cross-Origin-Embedder-Policy: require-corp`. Each loader exports `requiresCrossOriginIsolation`, so a page can check `globalThis.crossOriginIsolated` and load the threaded or the single-threaded build. `NtServe` does that. Test pages run from `file://` with a browser switch that enables `SharedArrayBuffer` instead.

**Embedding:** register the application with `NT_EMBEDDABLE_APPLICATION(MyApp)`, then drive it from a host through the C functions in [Embedding.h](Nothonics/Modules/Platform/Include/Nothonics/Platform/Embedding.h): `ntEmbedStart` (with a parent HWND, or a canvas id on the Web), `ntEmbedFrame`, `ntEmbedResize`, `ntEmbedStop`. On the Web the loader wraps them as `module.embed`.

**Web output:** each WebAssembly executable `X` gets `X.wasm`, an ES-module loader `X.js` (`loadNothonics()`), TypeScript definitions `X.d.ts` and a page `X.html`. To see a game or the Sandbox, build the target `<name>_serve`, such as `cmake --build --preset web-wasm32-debug --target Sandbox_serve`. `NtServe <folder>` shows any other folder, and with `--lan` other devices see it too. Tests also get `X.test.html`, which embeds the module and works from `file://`.

**Profile-guided optimization:**

```
cmake --preset windows-x64-shipping-pgo-generate
cmake --build --preset windows-x64-shipping-pgo-generate --target nt_pgo_train   # runs the Sandbox for 20 s
cmake --preset windows-x64-shipping-pgo
cmake --build --preset windows-x64-shipping-pgo
```

Training writes `Profiles/Windows-x64.profdata`. Regenerate it after significant code changes; stale profiles still build, but optimize less.

**Sandbox options:**
- `--demo=<name>` starts a demo directly; `--list-demos` prints the available demos.
- `--autorun=<seconds>` runs a demo unattended, then exits (the `--demo` one, or the first).
- `--smoke=<frames>` runs every demo and then the selector (or the `--demo` one; `--demo=selector` for only the selector) for that many frames, then exits. The exit code is 1 if a demo doesn't start or GPU validation reports anything. CTest runs it as `SandboxSmoke`, on Windows and in the browser.
- `--pictures=<folder>` saves each demo's last frame during a smoke run; `--hidden` doesn't show the window, and `--size=<width>x<height>` sets its size.
- `+<cvar>=<value>` sets a console variable, for example `+sandbox.dropHeight=25 +sandbox.bounce=false`.
- `+sandbox.join=<address>` with `--demo=networking` joins a server, such as `127.0.0.1` or, also for browsers, `rtc://127.0.0.1:27752`, `ws://127.0.0.1:27751` and the `https://` address that the server prints. `SandboxServer` is one without a window; `--local` keeps it on this computer, and `--help` lists the rest.
- On the Web, options go in the page address: `Sandbox.html?--demo=rendering&+sandbox.quality=2`.
- While it runs, **P** starts and stops a profiler capture and shows the slowest zones (Debug, Development and Profile builds).

**CI:** [.github/workflows/ci.yml](.github/workflows/ci.yml) builds and tests Windows x64, the clang-cl check build, and Web wasm32 (with and without threads) and wasm64 in a headless browser.

**Sandbox:** starts on a demo selector.
- **Selector:** the names of all demos in a list on the left, in groups, and on the right what the chosen one is, with what there is to see and to try. **Up** and **Down** or a click choose one; **Enter**, the **Start** button or a double click start it. Typing the start of a name finds it. The list scrolls with the wheel, its bar or a finger. In a narrow window the information is below the list. **Esc** quits.
- **In a demo:** **Esc** returns to the selector.
- **Anywhere:** the key below **Esc** opens the console (try `help`), **F1** shows frame statistics, and **P**, in a demo, starts and stops a profiler capture (**Ctrl+P** in the Gallery, where letters find names). `ui.scale` changes the size of the interface.
- **Adding a demo:** first ask what of it other games could use: that belongs in a module or a pack, and the demo shows it. Then implement `sandbox::Demo` (see [Sandbox/Source/Game/Demo.h](Sandbox/Source/Game/Demo.h)) and add it to its group in [DemoRegistry.cpp](Sandbox/Source/Game/DemoRegistry.cpp).

**Models in the demos:** people are dressed by the `Wardrobe` of the Models pack and move as they were recorded; animals and monsters are its models too (`WorldDemo::wardrobe()`, by the words of `knightLook` and `sailorLook` where knights and sailors are meant). Scenery comes from the same pack (`WorldDemo::models()`): the camp, the dungeon, the town and the open country of Party, Halls, Town and Land through the Places pack, the ships of Broadside, the forest of Ranger, and the trees of Terrain and of Broadside's island. Nothing waits for files: a demo runs at once, and what it shows appears as it arrives. Bestiary can also show the bodies that the engine grows from the same words (`+sandbox.bestiaryGrown=1`). Demos about plain shapes, the renderer, terrain or effects keep their boxes, and Skyward keeps its simple trees.

**Gravity demo:** balls drop onto platforms on the Moon, Mars, Earth and Jupiter, with gravity computed from each body's mass and radius. The screen shows each measured fall time against √(2h/g). Keys: **Space** drop · **R** reset · **↑/↓** drop height · **B** bounce on/off.

**Rendering demo:** a courtyard with metal and painted spheres, a mirror ball, glass, bricks, lamps, sparks and a pile of crates, drawn through the Runtime module. Keys: **1–4** quality (Low to Ultra) · **T** noon, evening or night · **L** lamps · **F** forward or deferred · **G** drop the crates again · **Space** pause · **N** single step · **WASD** and mouse to move · **H** hide the settings window, which offers the same and more. Console variables: `sandbox.quality` (0–3) and `sandbox.time` (0–2).

**Island demo:** a level made only of the files in [Sandbox/Assets](Sandbox/Assets): a scene with prefabs, a windmill, crates, a swing, lanterns, terrain, and a sea with a shader of its own. In development builds, changing a file changes the island at once. Keys: **Space** throw a crate · **R** start over · **WASD** and mouse to move. A button copies the level, as it is at that moment, as the text of a scene.

**Audio demo:** sounds around a listener, seen from above: an engine that drives in circles, a voice behind a wall, a bell, and music in four layers that gives way to the voice. Drag or **WASD** to walk · **Q**/**E** to turn · **Space** or a right click to knock. The windows switch sources, headphones, echo, an underwater filter, the mixer's buses and the output device, and let you hear yourself through the microphone. "Measured head" uses responses of the KEMAR dummy head: B. Gardner and K. Martin, *HRTF Measurements of a KEMAR Dummy-Head Microphone*, MIT Media Lab, 1994. They are free to use, and the authors ask to be cited.

**Interface demo:** every widget of the user interface, text at several sizes, a table with 100 000 rows, three themes, and a health bar and radar as games show them. Mouse, touch, keyboard (**Tab**, arrows, **Enter**) and gamepad work.

**Platform demo:** shows what the platform layer sees, live: window state, keys, the mouse (including raw motion), touch, gamepads, typed and IME text, audio, and processor, memory and power information. **F1** text input · **F2** copy · **F3** paste · **F4** lock cursor · **F5** hide cursor · **F6** fullscreen · **F7** borderless · **F8** test tone · **F9** gamepad rumble.

**Skyward** (`--demo=Skyward`) is a small 3D game: collect all crystals of the floating islands to open the portal at the end, through three levels. **WASD** run · mouse to look · **Space** jump · **P** pause · **Tab** or **Left Alt** free the mouse. **Lantern** (`--demo=Lantern`) is a small 2D one: run and jump to the door of each of three places. **A**/**D** run · **Space** jump, longer for higher · **P** pause. A long smoke run lets both play themselves, such as `--demo=Skyward --smoke=10500 --hidden +r.vsync=false`; the log says how far they come.

**Duel** (`--demo=Duel`) is a fight with sword and shield; who wins three rounds first has won. **WASD** move · mouse to look, up and down to aim at the head or the legs · **left click** (or **J**) attack, again for up to three blows in a row · **F** thrust · **right click** (or **K**) block, and parry if pressed just before the blow · **Space** dodge, in the direction of movement · **Shift** run · **Q** keep the rival in view · **H** show the hit boxes · **R** start again · **Tab** or **Left Alt** free the mouse. Gamepads work too. Attacks, blocks and dodges cost stamina, the green bar. The window has three rivals, slow motion, and a fight between two computers.

**Dungeon** (`--demo=Dungeon`) is a place to smash: a knight among crates, barrels, vases, torches, tables, chests, columns and walls, which lose parts with each blow and fall to pieces after two or three. The parts fly off, settle, and get kicked aside. The gears beside the gate hold it shut, the winch on the pillar holds the chandelier, and one wall hides a room. **WASD** move · mouse to look · **left click** (or **J**) strike · **right click** (or **K**) heavy blow, which counts twice · **F** thrust · **Shift** run · **Space** dodge · **R** put everything back · **Tab** or **Left Alt** free the mouse. A long smoke run lets the knight work alone, such as `--demo=Dungeon --smoke=3600 +sandbox.dungeonFirst="wall, chest"`; the log says what broke.

**Broadside** (`--demo=Broadside`) is two sailing ships at an island, in a sea whose waves come and go. You are the pirate on one of them. **On foot:** **WASD** walk · mouse to look · **Shift** run · **Space** jump · **E** use what is near: the wheel, the ropes at the main mast, a cannon, or a ship's side to climb aboard from the water. **At the wheel:** **A**/**D** steer · **W**/**S** more or less sail · **Q**/**C** turn the yards · **T** the crew trims the sails. **At a cannon:** mouse to aim · **left click** or **Space** fire. **Near a hole:** hold **G** to patch it, also those below the deck, from its edge. **F** fires a broadside to where you look, **V** changes how far away the camera is, **R** starts again, and **Tab** frees the mouse. The wind drives the ship through its sails, so it matters where it comes from and how the yards stand. Balls knock planks, guns and masts off, which float or sink. Water comes in through holes below the water, and through higher ones when waves reach them, until the ship goes down to the sea floor. The other ship fires back once it is hit. The window sets waves and wind, holes your ship for practice, and changes the look of both ships: sails, side paint, wood, cannons, figurehead and flag. A long smoke run lets both ships fight alone, such as `--demo=Broadside --smoke=8400 --hidden +r.vsync=false`.

**Ranger** (`--demo=Ranger`) is an archer in a clearing of an old forest. **WASD** walk · mouse to look · hold the **left button** to draw the bow, and let go to shoot · **right button** aim · **Shift** run · **Space** jump · **C** crouch · **R** start again · **Tab** or left **Alt** frees the mouse. The middle of a target counts five points, far targets double, and the one that slides three times. Pots, barrels and crates break. The window sets the wind.

**Capes** (`--demo=Capes`) shows capes that trail, fly and stir in the wind. **WASD** walk · **Shift** run · **Space** jump · **Q**/**E** another cut · **Z**/**X** another design. The window sets the colors, the wind and who wears it. Drop a picture onto the window to wear that.

**Party** (`--demo=Party`) is four friends against goblins, wolves and a dragon; you lead one, and the others fight by themselves. **Halls** (`--demo=Halls`) takes them below the earth, **Town** (`--demo=Town`) through a town with houses to enter, and **Land** (`--demo=Land`) across open country without an end. **WASD** walk · mouse to look · **left click** strike · **G** heavy blow · **right click** block, and parry if pressed just before the blow · **left Alt** dodge · **Space** jump · **C** crouch · **Shift** sprint · **F** cast · **E** mount or dismount · **Q** or **1**–**4** lead another one · **B**, at the shore in Land, puts to sea or lands.

**Bestiary** (`--demo=Bestiary`) shows people of many kinds and clothes, beasts and monsters, each described in a few words: with the models of the pack, or grown by the engine (`+sandbox.bestiaryGrown=1`).

**Gallery** (`--demo=Gallery`) shows the models of the asset packs one at a time, to look at from all sides. The list on the left has the packs and their groups, the one beside it the models of the chosen group, and the view shows the chosen one, with its name, version, size in meters and number of triangles below. **Up**/**Down** choose a model · **Left**/**Right** a version · **Tab** and **Shift+Tab** a group · typing the start of a name finds it, in all groups. In the view: drag to turn the camera, also over the top and under the bottom · wheel or **+**/**-** to come closer · right or middle button (or **Shift** and drag) to move what it looks at · double click or **0** to put the view back · **Shift+arrows** turn and **Ctrl+arrows** move with the keys. The switches in the view: **1** a grid on the ground (squares of 1 m; 10 cm under small things, 5 m under very large ones) · **2** a figure of 1.8 m beside the model · **3** or **Space** the turntable, which also stops when the view is taken · **4** the sky or a plain wall · **5**, for buildings and plants, from outside, with rooms and furniture, or the simpler shape for the distance · **6** the art style, realistic, anime or pixel art. What it shows: every kind of the pack Models from its files (people, beasts and creatures in their rest pose, as the files have them), the things of Medieval that break, the ship and the figureheads of Seafaring and the ship that Models has in parts, and the trees, plants and rocks of Nature. Basics, Places, Vehicles and Pixels have no models to look at one by one. Models arrive while everything goes on, and one that cannot be read says so. For pictures: `--demo=Gallery --smoke=150 --pictures=<folder> +sandbox.galleryShow=Trees/Oak +sandbox.galleryVersion=2`, and `galleryYaw`, `galleryPitch` (degrees), `galleryStyle` (Realistic, Anime or PixelArt), `galleryCoat` (the color of a beast), `galleryZoom` (notches), `galleryTurn`, `galleryGrid`, `galleryPerson`, `gallerySky` (0 or 1) and `galleryPart` (0 to 2).

**Vehicle** (`--demo=Vehicle`) is a test ground with a jump, bumps, a bank, cones and a wall of boxes, and two cars: a classic one of simple boxes, and a detailed coupe from a model file. **C**, or **Car** in the window, changes between them, and **Paint** colors them. **W**/**S** go and brake, or back · **A**/**D** steer · **Space** handbrake · **R** back on the wheels · **Backspace** start over · right mouse button to look around.

**Demos of single features:** Physics (stacks, joints, explosions), Character, Ragdoll (with cloth and soft bodies), Sprites (2D physics, tiles, lamps with shadows), Animation, Terrain, Particles, Entities (50,000 at once), Controls (keys that can be changed) and Navigation (guards to hide from). The window of each says what its keys do.

**Crash reports:** the Sandbox installs the crash handler. A crash writes a report with a symbolized stack trace and a minidump to `%LOCALAPPDATA%\Nothonics Sandbox\Cache\Crashes`.

## License

Nothonics is under the [MIT License](LICENSE). A few parts follow the work of others or contain their data, under licenses that fit with it: MIT, BSD, Apache 2.0 and the Unicode License. [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt) names them and has their texts.

**If you ship a game,** ship `THIRD_PARTY_NOTICES.txt` with it. The target `<game>_package` puts it beside the program. Your own code and assets stay under whatever license you choose.

## Repository layout

```
Nothonics/                  repository root: high-level documents
├── README.md
├── LICENSE                 MIT
├── THIRD_PARTY_NOTICES.txt licenses of what others made; goes with every game
├── TECH_STACK.md           technology decision record
├── ENGINE_CHECKLIST.md     checklist of every engine part to build
├── Docs/                   guides: Editor.md, Scripting.md, Networking.md
├── CHANGELOG.md            history of changes
├── CMakeLists.txt, CMakePresets.json
├── Profiles/               PGO training profiles (*.profdata)
├── .github/workflows/      CI
├── Nothonics/              the engine
│   ├── CMake/              build helpers: toolchains, compiler flags, module/shader/web/PGO helpers, web loader templates
│   ├── Modules/            one folder per engine subsystem (see below)
│   ├── Packs/              things, people, sounds and pictures for games of one kind (see below)
│   ├── Shaders/            engine Slang shaders
│   ├── Editor/             the scene editor, NtEditor
│   ├── Resources/          the default icon
│   ├── Templates/          the project that new games start from
│   └── Tools/              NtCook (assets), NtPackage and NtSetup (installers), NtPerf (performance), NtDocs (API pages), NtReflect (type descriptions), NtServe (local Web server), NtTexture (pictures and textures), NtModel (conversion and simplification of models)
└── Sandbox/                sample application
    ├── Source/
    │   ├── Host/           executable: creates the engine, loads the game module
    │   └── Game/           gameplay module: hot-reloadable DLL on desktop, linked statically on the Web and in shipping builds
    ├── Shaders/            Sandbox-specific Slang shaders
    └── Assets/             the files of the Island demo
```

## Asset packs

Packs hold what games of one kind need, ready to use. Almost everything is made by code, so that there are no files to load; only Models has files. A game takes whole packs or single things from them:

```
nt_add_game(MyGame PACKS Basics Medieval SOURCES ...)
```
```cpp
#include <Nothonics/Packs/Medieval/Kit.h>

packs::medieval::MedievalKit kit;               // keep it as long as its things
kit.make(engine);
kit.place(packs::medieval::Kind::Barrel, {2, 0, -3});
```

A pack is a static library of small pieces that don't know each other, and the linker leaves out what a game doesn't use. So naming a whole pack costs nothing in the program.

| Pack | Contents |
|---|---|
| **Basics** | Surfaces (bricks, tiles, stones, wood, bark, leather, quilt, metal, skin, hair, glaze), emblems to paint (sun, eagle, skull, kraken, ...), sounds (blows, steps, breaking, coins, fire, engine, music), effects (flames, sparks, dust, explosions, magic, fireworks), and the measured head for headphones |
| **Models** | About 560 kinds of things, 1,850 models in all, made in Blender by scripts that come along (animals and birds sculpted after pictures): houses, towers, temples and ruins with rooms on every floor, furniture, works and tools, trees, plants, rocks, breakable things, boats, ship parts, people with their clothes and hair, animals and monsters, with about 330 materials. Several versions of each: chance picks one. See its [README](Nothonics/Packs/Models/README.md) |
| **Medieval** | 21 things to smash, from vases and barrels to a chandelier and a brick wall, with their sounds, dust and lights; capes in eight cuts and ten designs; knights, sword and shield, a spiked ball; a ranger with bow, arrows and targets; an armory of 14 kinds of weapons, with shields, books and torches |
| **Places** | Dungeons and towns from a plan of cells, with doors, roofs, water, traps and things that break; open country without an end, with nine kinds of land; rain, and snow that settles; frames on the ground that show where something goes |
| **Nature** | Trees, an old forest with logs, ferns, mushrooms and boulders, floating islands, crystals |
| **Seafaring** | A sailing ship of 447 parts, with sails of cloth, a wheel, eight cannons and flags, that sails, breaks, sinks and can be patched; sails, paint, woods, cannon finishes and figureheads to choose from; captains who sail and fight it; pirates, officers and deckhands; voyages for a party, who climb back aboard when they fall into the water |
| **Vehicles** | A sports car to drive, with its sound, brake lights and smoking tires: of simple boxes, or in the shape of a model file whose parts have the right names |
| **Pixels** | Little pictures for 2D games: a hero, slimes, coins, crates, torches, doors |

**Files of a pack:** `nt_add_pack(... ASSETS <folder>)`. While a game is made, they are read where they are. For players, `nt_add_game` cooks them into `<pack>.ntpak` beside the program (`nt_cook_pack_assets` for programs that are made otherwise); on the Web, a page loads only the parts it needs.

**A new pack** is a folder in [Nothonics/Packs](Nothonics/Packs) with the same layout as a module, `nt_add_pack(<Name> DEPENDS ...)` in its `CMakeLists.txt`, and its name in the list of [Packs/CMakeLists.txt](Nothonics/Packs/CMakeLists.txt). Packs may use other packs and all modules; no module uses a pack.

## Engine modules

Each module builds as its own static library and has the same internal layout:

```
Modules/<Module>/
├── Include/Nothonics/<Module>/   public API:  #include <Nothonics/<Module>/...>
├── Source/                       private implementation, not visible to other modules
├── Tests/                        unit tests, built on the Test module
└── Benchmarks/                   optional micro-benchmarks, built into <Module>Benchmarks
```

| Module | Responsibility |
|---|---|
| **Core** | Foundation with no C runtime or C++ standard library:<br>• types, traits, assertions, logging, formatting<br>• allocators (TLSF heap, linear, stack, pool, frame, tagged, tracking)<br>• containers and sorting, strings, UTF, names, exact number conversion, hashing<br>• time, random numbers, reflection, binary and JSON serialization<br>• console variables, command line, profiler<br>• the WebAssembly runtime |
| **Math** | Math library with its own transcendental functions (bit-identical on every platform):<br>• SIMD layer (SSE/AVX2, WebAssembly SIMD128, scalar) and 4- and 8-wide SoA math<br>• vectors (float and integer), matrices, quaternions, Euler angles, transforms, dual quaternions, reversed-Z projections<br>• primitives, intersection and distance tests, frustum culling<br>• half floats, packing, color (sRGB, HSV)<br>• noise (Perlin, simplex, Worley, fractals), curves, random distributions |
| **Platform** | OS and browser layer (Windows and the Web):<br>• windows or canvases, input (keyboard, mouse, touch, gamepads, IME text), clipboard, cursor<br>• files, directories, memory mapping, file watching, async IO; the Web: in-memory files, fetch, persistent storage<br>• threads, futex, locks, fibers; the Web: Web Workers on shared memory<br>• audio output, CPU and system information, crash reports, timers, dynamic libraries<br>• UDP and TCP sockets, WebSockets, HTTP requests<br>• application stepping and the embedding API |
| **Jobs** | Job system: one worker thread per core with work-stealing queues and priorities; jobs on fibers (desktop) or on threads (the Web), single-threaded when there are no threads<br>• counters, parallel-for, task graphs, main-thread-only jobs, an IO thread, a fiber-safe mutex<br>• frame pipelining (frame n+1 simulates while frame n renders), profiler zones per job |
| **ECS** | Archetype entity-component system: SoA chunk storage, cached queries (with, without, optional, changed, added), command buffers, resources, events<br>• systems scheduled in parallel from their declared reads and writes<br>• hierarchy and transform propagation, prefabs (also from another world), multiple worlds, world serialization that survives type changes |
| **Input** | Device-independent actions and bindings for keyboard, mouse, gamepad, touch and on-screen controls<br>• layered contexts that consume or block input; buttons, axes, 1D and 2D composites, sticks; dead zones, scaling, curves<br>• touch gestures (tap, double tap, long press, swipe, pinch, rotate, pan), virtual joysticks and buttons<br>• runtime rebinding with conflict detection and saved bindings, rumble effects with envelopes, input recording and replay |
| **RHI** | GPU layer with Vulkan 1.3 and WebGPU backends, in Desktop, Mobile and Web tiers:<br>• devices (headless too), graphics/compute/transfer queues with timeline semaphores, a TLSF GPU allocator, staging uploads, deferred destruction<br>• buffers, textures, views, samplers, bind groups and a bindless heap; graphics, compute, mesh-shader and ray-tracing pipelines with specialization constants and a pipeline cache; shaders in the program or in files<br>• multithreaded command lists, state-based barriers, dynamic rendering with local read, indirect draws with GPU counts, queries, markers, device-loss reports<br>• acceleration structures and ray queries |
| **Render** | GPU-driven renderer on a frame graph (barriers, transient aliasing, async compute):<br>• GPU culling (frustum, two-phase Hi-Z), indirect and meshlet draws; clustered forward, deferred, and tile-based deferred paths<br>• PBR materials, area lights, cascaded/local/ray-traced shadows, physical sky, IBL and reflection probes, GI probes (ray-traced, or traced by compute shaders without the hardware), baked light, SSAO/RTAO, SSR/RT reflections, decals, volumetric fog, skyboxes<br>• material shaders written in Slang, post-processing passes of the game, both reloaded while it runs<br>• post-processing: auto exposure, tonemapping (AgX, ACES), bloom, TAA and temporal upscaling, depth of field, motion blur, color grading, HDR output<br>• features: terrain (CDLOD), foliage, water with waves and a view from below, GPU particles and particle effects, skinning (linear blend, dual quaternion) and morph targets, outlines, debug drawing; 2D shapes, sprites, tilemaps, 2D lights with shadows and bitmap text<br>• textures whose large levels stream in when they are needed; uploads in the background<br>• several views and scenes per frame, render to texture, layers<br>• quality presets, GPU profiling zones |
| **Geometry** | Mesh processing and modeling, without GPU dependencies:<br>• render mesh format (vertex streams, submeshes, interleaving), normals and tangents<br>• half-edge editable polygon mesh; primitives (plane, cube, UV and ico spheres, cylinder, cone, torus, capsule)<br>• modeling: extrude, inset, bevel, loop cut, bridge, weld and merge, mirror, booleans (BSP CSG), Catmull-Clark subdivision<br>• sculpting in code with shapes that melt into each other<br>• UV unwrapping (LSCM charts) and packing, QEM simplification and LODs, meshlets, vertex cache and fetch optimization<br>• convex hulls and convex decomposition, SAH BVH with ray casts; glTF (with skins, morph targets and animations) OBJ and 3MF import, glTF export |
| **Terrain** | Heightfield terrain on the CPU (rendered by Render's CDLOD terrain, collided by Physics):<br>• heightfields with chunks, holes and dirty regions; noise-layer generation; hydraulic and thermal erosion<br>• sculpting brushes (raise/lower, smooth, flatten, noise, stamp); material layers, splat maps and auto-material by slope and height<br>• chunk LOD meshes with skirts and screen-space-error selection; tile streaming<br>• voxel terrain (caves, overhangs) meshed with surface nets; foliage and object scattering<br>• all of a land in one file: grass and models that grow by rules or where they are painted, roads and rivers that dig their bed<br>• roads and rivers along splines, lakes by depression filling; heightmap import/export (RAW, PGM, PNG) |
| **Physics** | Deterministic 3D and 2D physics (the same results, bit for bit, on x64 and on the Web):<br>• shapes: sphere, box, capsule, convex hull, triangle mesh, heightfield, compound; dynamic AABB tree, GJK, EPA, SAT and contact manifolds<br>• solver with warm starting, islands and sleeping, continuous collision; fixed, hinge, ball, slider, distance, cone-twist and six-DOF joints<br>• materials, layers and masks, triggers, contact events; ray casts, shape casts and overlaps<br>• character controllers that swim and ride moving platforms, for 3D and for 2D jump and run games; vehicles, ragdolls, soft bodies, and cloth that tears and slides over moving limbs; hands that hold and pull things<br>• wind, water with buoyancy, explosions and other force fields; ships with sails, rudders and holds that fill with water; joints that break, things that shatter and can be mended; a shifting origin for large worlds<br>• shapes as files, with everything computed<br>• separate 2D world with its own shapes, joints, one-way platforms and queries; debug drawing; multithreaded through Jobs |
| **Animation** | Skeletal, sprite and property animation on the CPU (Render skins on the GPU):<br>• skeletons, poses, keyframe clips (step, linear, cubic), compressed clips with an error bound, events, root motion<br>• blending: crossfades, joint masks, additive layers, inertialization, 1D and 2D blend spaces; state machines with interruptible transitions<br>• IK: two-bone, FABRIK, look-at, foot placement<br>• linear blend and dual quaternion skinning, morph targets, retargeting between skeletons, ragdoll binding<br>• sprite sheets and animations; tweens, easing curves, springs, clips that drive reflected properties<br>• actions over other animation (attacks, gestures), faces and lip sync<br>• import of glTF skeletons, clips and morph weights; skeletons and clips as files |
| **Audio** | Sound for games, mixed on the audio device's thread (output goes through Platform):<br>• voices with band-limited resampling, scheduled starts and priorities; those that are not heard cost almost nothing<br>• 3D: distance, Doppler, cones, occlusion, panning for up to 7.1 and a headphone mode, also with measured heads<br>• buses, sends, ducking; filters, reverb, delay, compressor, limiter<br>• WAV, QOA, Ogg Vorbis and MP3, from memory or streamed; live sound and voice capture; music with layers and changes on the beat; sound events with variation |
| **UI** | Immediate-mode user interface for games and tools:<br>• windows, tabs, menus, popups, tables, trees, text fields with IME, color pickers, plots and other widgets<br>• mouse, touch, keyboard and gamepad; themes and scaling<br>• a built-in font, TrueType and OpenType fonts (also only the characters needed), fallback fonts, rich text; ligatures, right-to-left scripts and line breaks by the Unicode rules; glyph atlas with coverage and distance fields<br>• docking; crosshairs, labels and hearts for games; `View`, a retained interface with layout and animation; subtitles<br>• `UiRenderer` draws it with one instanced pipeline; console, statistics and profiler windows |
| **Asset** | Images (8 bit, 16 bit and floating point) with scaling and mips, PNG, JPEG, TGA, BMP and HDR decoders, and a PNG encoder; an asset manager with background loading, shared handles, hot reload and a memory budget; compressed packages; packages in parts for the Web; BC1 to BC7, ETC2 and ASTC texture compression, mips, DDS and KTX2 |
| **Navigation** | Finding ways and walking them:<br>• navigation meshes made from the triangles of a level, tile by tile, or drawn as a model; areas with costs<br>• worlds of many meshes that stream in and out, obstacles that move, links for jumps, ladders and doors<br>• A* with straightened and rounded paths, searches spread over frames, straight walks, borders, random places<br>• crowds whose members make way for each other<br>• 2D grids and flow fields; debug drawing |
| **AI** | How characters decide:<br>• blackboards, state machines with states inside of states, behavior trees from JSON files with the game's own actions<br>• perception by sight and hearing, with memory<br>• choices by usefulness, and planners that find the actions that lead to a goal |
| **Script** | A small language for games, compiled to register code in the running game:<br>• numbers, texts, vectors, lists, maps, functions with what they see around them; functions can wait and go on later<br>• limits for time and memory, messages with file, line and calls; it cannot reach anything that the program does not offer |
| **Cook** | Turns a folder of source assets into a package for one platform: a graph of what needs what, checks for missing files and circles, conversion of every kind of asset, and a cache that follows changes. Desktop only; used by the `NtCook` tool |
| **Network** | Games for several players, see the [guide](Docs/Networking.md):<br>• encrypted connections over UDP, and for browsers over WebTransport, WebRTC and WebSockets, with reliable and fast channels; a simulated bad network<br>• replication of entities with priorities, prediction, interpolation, lag compensation, replays<br>• rollback for games without a server<br>• lobbies, matchmaking, ways through routers, a relay, games in the local network |
| **Gameplay** | What most games need besides their rules:<br>• the game loop with fixed steps, timers, and game states that lie on top of each other<br>• cameras: free, orbit, behind a character, first person, 2D, with shake and blends<br>• saved games that survive a damaged file, options, small texts such as a best time, and texts in many languages with their plurals |
| **Customization** | Characters that players make themselves, as data: see its [README](Nothonics/Modules/Customization/README.md).<br>• a catalog of what can be changed, by species and sex, with ranges, conditions, dependencies and rules, from files that a game extends or turns off<br>• a configuration as JSON that holds only what differs, checked and repaired when it is read<br>• presets, people by chance that go by rules, locks, undo and redo<br>• the same in TypeScript, for creators on web pages |
| **Creator** | An editor panel for the user interface that builds itself from a Customization catalog: tabs, sliders, selectors, colors, layers, presets, chance, undo, save and load |
| **Runtime** | Ties the modules together, so a game describes its world as entities and components:<br>• `Engine` owns the world, input, physics (3D and 2D) and renderer, and runs them in order: input, fixed steps, frame systems, animation, transforms, sound, rendering; pause, time scale, single step<br>• components for meshes, lights, cameras, water, decals, probes, particles, sprites, bodies, colliders, joints, characters, animation, terrain, sounds and listeners; drawn positions are interpolated between physics steps<br>• collision, trigger and animation events as ECS events; models as entities<br>• scenes and prefabs, and components for materials, colliders, terrain and more from files<br>• cutscenes, panels of the user interface in the world, breakable things, color-blind modes<br>• what games are made of: health with bars over the heads, words that rise where something happens, things to smash blow by blow with the sounds and dust of their material, flames that flicker and go out, cars, ships with wakes, cannonballs and arrows, platforms that go back and forth<br>• `WorldBuilder` for simple levels in a few lines, and a camera to fly around with<br>• levels that follow each other or stream in and out, saved states, and texts in the language of the player<br>• scripts on entities, which take over changes while the game runs<br>• settings of the project in a file, and games without any C++<br>• `runGame` for a game in a window, `runHeadless` for servers and tests |
| **Characters** | People, computed and moved without files:<br>• `Person`, who takes their steps by themselves on stairs and slopes, and swims, with the look, build, clothes and armor of a `PersonKit`; clips for blend spaces and state machines<br>• `Fighter` with sword and shield: attacks, blocks, parries, dodges, hit boxes for 14 parts of the body, and the rules of a blow; `FighterMind`, who fights by themselves; `SmashingBlade`, which breaks things and rings on walls<br>• `Cape`, which hangs from the shoulders, folds and flows, in any cut<br>• `LimpBody` for those who fall; `Guards`, who walk rounds, see, hear, chase and search |
| **Test** | In-house unit test framework and micro-benchmark harness |

**Dependency rule:** a module depends only on modules listed above it in this table, and never on Editor, Tools or Sandbox. Core depends on nothing.
