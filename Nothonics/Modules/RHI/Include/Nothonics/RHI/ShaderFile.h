#pragma once

// Shaders as assets, instead of in the program (nt_add_shaders): compiled for Vulkan and WebGPU, with what they bind.
//
//   Lava.shader:
//   {
//     "source": "@Shaders/Lava.slang",
//     "material": true,                     // all stages of a material shader (Render/MaterialShader.h), or:
//     "entries": [{"name": "blurMain", "stage": "compute"}],
//     "defines": {"QUALITY": 2}
//   }
//
// The cooker compiles it. In development builds on Windows the program can also do it, with the compiler of the Vulkan SDK.

#include <Nothonics/Core/AssetText.h>
#include <Nothonics/RHI/Pipeline.h>
#include <Nothonics/RHI/Reflection.h>

namespace nt::rhi {

struct ShaderEntry {
    String name;        // the entry point; "Bindless.x" for the variant of x with NT_BINDLESS=1
    String entryPoint;
    ShaderStage stage = ShaderStage::None;
    Array<u32> spirv;   // empty if left out, or if the backend does not have the stage
    String wgsl;
    ShaderReflection reflection;
    String recipe;      // of shaders compiled by this program, for ShaderReload.h

    // For the backend of this program. Points into the entry, which must stay as long as modules are made from it.
    ShaderCode code() const;
};

struct ShaderLibrary {
    Array<ShaderEntry> entries;

    const ShaderEntry* find(StringView name) const;
    // An empty one if it is not there.
    ShaderCode code(StringView name) const;
    u64 sizeInBytes() const;
};

enum class ShaderTargets : u8 { SpirV = 1, Wgsl = 2, Both = 3 };

// A compiled file.
bool loadShaders(Span<const u8> file, ShaderLibrary& out, String* error = nullptr);
void encodeShaders(const ShaderLibrary& shaders, Array<u8>& out, ShaderTargets targets = ShaderTargets::Both);

struct ShaderCompilerSettings {
    StringView folder;   // of the assets: where "@" paths begin
    StringView compiler; // slangc; empty: the one that the engine was built with, or the one in the PATH
    StringView include;  // the engine's shaders; empty: where they were when it was built
    ShaderTargets targets = ShaderTargets::Both;
};
// Compiles what the text of a .shader file says. `sources`: all files that went into it, as full paths.
bool compileShaders(Span<const u8> text, const ShaderCompilerSettings& settings, ShaderLibrary& out, String* error = nullptr, Array<String>* sources = nullptr);

// Where the engine's shaders were when it was built; empty in programs that cannot compile.
StringView engineShaderFolder();

} // namespace nt::rhi
