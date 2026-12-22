#pragma once

// Material shaders: materials with a shader of their own, for what parameters and textures cannot do (moving
// vertices, blended and scrolling textures, patterns, dissolving). They take part in every pass like other materials:
// shadows, culling, lighting, motion vectors.
//
// Write one as described in Nothonics/Shaders/Render/Material.slang. In CMake,
//     nt_add_material_shader(<target> SOURCE Shaders/Lava.slang)
// compiles it into Lava.material.h, which defines kLavaMaterial. Then
//     const MaterialShaderId lava = renderer.addMaterialShader(kLavaMaterial, "Lava");
//     material.shader = lava;

#include <Nothonics/RHI/Pipeline.h>

namespace nt::render {

using MaterialShaderId = u32;
inline constexpr MaterialShaderId kStandardShader = 0;
inline constexpr u32 kMaxMaterialShaders = 64; // with the standard one

struct MaterialShaderCode {
    rhi::ShaderCode vertex;
    rhi::ShaderCode shadowVertex;
    rhi::ShaderCode task; // meshlets
    rhi::ShaderCode mesh;
    struct Fragments {
        rhi::ShaderCode depth; // shadows
        rhi::ShaderCode depthNormal;
        rhi::ShaderCode forward;
        rhi::ShaderCode gbuffer;
        rhi::ShaderCode tiledGbuffer;
        rhi::ShaderCode mark; // outlines
    };
    Fragments arrays;   // material textures in texture arrays
    Fragments bindless; // or in the bindless heap
};

} // namespace nt::render
