#pragma once

#include <Nothonics/Core/AssetText.h>
#include <Nothonics/Render/Scene.h>

// .material files: what loads them (see RenderMaterial), and what tools write.

namespace nt::runtime {

struct MaterialFile {
    render::MaterialDesc desc; // without the numbers of textures and shaders
    // "@Textures/Wall.png", or a path relative to the material; empty: none
    String baseColor, emissive, normal, metalRough, tufts, shader;
    struct Custom {
        String texture;
        bool data = false; // numbers rather than colors
    };
    Custom custom[4];
    // Members that materials do not have, as they are in the file. Those that begin with "_" are notes of the author.
    struct Other {
        String key, json;
    };
    Array<Other> others;
};

bool readMaterialFile(Span<const u8> file, MaterialFile& material, String* error = nullptr);
void writeMaterialFile(const MaterialFile& material, String& text); // what differs from the defaults

// What the numbers and textures of a material mean to its shader. A .shader file can name them, for the editor:
//   {"source": "@Shaders/Sea.slang", "material": true, "inputs": {"numbers": ["Waves per meter", "Height"], "textures": ["Foam"]}}
struct ShaderInputs {
    String numbers[16]; // MaterialDesc::custom, one after the other
    String textures[4];
};
bool readShaderInputs(Span<const u8> file, ShaderInputs& inputs); // false: it names none

} // namespace nt::runtime
