#pragma once

// SPIR-V reflection: what a shader binds, how much push-constant data it reads, its workgroup
// size and vertex inputs. Pure CPU code (works on every platform).

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/RHI/Resources.h>

namespace nt::rhi {

struct ReflectedBinding {
    u32 set = 0;
    u32 binding = 0;
    u32 count = 1; // 0: runtime-sized array (bindless)
    BindingType type = BindingType::UniformBuffer;
    TextureType viewType = TextureType::Texture2D;
    bool multisampled = false;
    u32 inputAttachmentIndex = 0;
    String name;
};

struct ReflectedInput {
    u32 location = 0;
    u32 components = 0; // 1..4
    bool integer = false;
    String name;
};

struct ShaderReflection {
    ShaderStage stage = ShaderStage::None;
    String entryPoint;
    Array<ReflectedBinding> bindings;
    Array<ReflectedInput> inputs; // vertex shader inputs (builtins excluded)
    u32 outputCount = 0;          // fragment shader color outputs
    u32 pushConstantSize = 0;
    u32 workgroupSize[3] = {0, 0, 0};
};

// Reflects the entry point `entryPoint` (or the first one if null). Returns false on
// malformed SPIR-V.
bool reflectSpirv(Span<const u32> words, const char* entryPoint, ShaderReflection& out);

// Merges the bindings of `set` from several shaders into bind group layout entries (stages
// combined), sorted by binding. Useful to build layouts that match shaders exactly.
void bindGroupLayoutFromReflection(Span<const ShaderReflection* const> shaders, u32 set, Array<BindGroupLayoutEntry>& out);

} // namespace nt::rhi
