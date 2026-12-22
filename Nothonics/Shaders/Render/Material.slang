// The shader of a material, for effects that parameters and textures cannot give: moving vertices, blending or scrolling
// textures, patterns, dissolving. A material shader is a file that defines which functions it has, includes this one, and
// then writes them:
//
//   #define NT_MATERIAL_VERTEX 1
//   #define NT_MATERIAL_SURFACE 1
//   #include "Render/Material.slang"
//
//   // World space. Called for this frame and the last one (motion vectors), so it may only depend on its arguments.
//   void materialVertex(inout float3 position, inout float3 normal, inout float4 tangent, float2 uv, float time, GpuMaterial material) {
//       position.y += sin(time + position.x) * material.custom0.x;
//   }
//   // After the material's parameters and textures; lighting, fog and shadows follow. See Surface in Render/Lighting.slang.
//   void materialPixel(inout Surface s, MaterialInput input) {
//       s.albedo *= sampleColor(input.material.customTexture0, input.uv, input.gradients).rgb;
//   }
//
// nt_add_material_shader compiles it for every pass, Renderer::addMaterialShader registers it, MaterialDesc::shader uses it.
#pragma once
#include "Render/Meshlet.slang"
