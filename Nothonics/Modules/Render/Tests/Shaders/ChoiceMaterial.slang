// A material shader for the tests: the left half of a mesh is one material of the scene, the right half another. The vertices' colors
// say which half, and what is left of them darkens the picture.
#define NT_MATERIAL_CHOICE 1
#include "Render/Material.slang"

uint materialChoice(VertexOut input, GpuMaterial material, inout float3 color) {
    const bool right = color.r > 0.5;
    color = float3(1.0);
    return uint(right ? material.custom0.y : material.custom0.x);
}
