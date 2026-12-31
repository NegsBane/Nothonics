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
// Where several materials of the scene meet in one mesh, NT_MATERIAL_CHOICE instead: the function says of which one each pixel is, and
// it is drawn as that one is everywhere else, with its pictures, its art style and its lines.
//
//   #define NT_MATERIAL_CHOICE 1
//   #include "Render/Material.slang"
//   // Before anything else. `color`: that of the vertices, which may tell how much there is of each; it is left as what the surface
//   // is multiplied with. The answer is a number of gMaterials: a MaterialId, as in a parameter (custom0) of the material itself.
//   uint materialChoice(VertexOut input, GpuMaterial material, inout float3 color) {
//       return uint(color.r > 0.5 ? material.custom0.x : material.custom0.y);
//   }
//
// nt_add_material_shader compiles it for every pass, Renderer::addMaterialShader registers it, MaterialDesc::shader uses it.
#pragma once
#include "Render/Meshlet.slang"
