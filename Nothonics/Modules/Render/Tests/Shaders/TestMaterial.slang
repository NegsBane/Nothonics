// A material shader for the tests: lifts vertices by custom0.x, and paints stripes of custom1's color where the texture
// coordinate's fraction (custom0.y of them) is in the upper half. Below custom0.z of the texture's v, nothing is drawn (alpha test).
#define NT_MATERIAL_VERTEX 1
#define NT_MATERIAL_SURFACE 1
#include "Render/Material.slang"

void materialVertex(inout float3 position, inout float3 normal, inout float4 tangent, float2 uv, float time, GpuMaterial material) {
    position.y += material.custom0.x;
}

void materialPixel(inout Surface s, MaterialInput input) {
    if (frac(input.uv.x * input.material.custom0.y) > 0.5) s.albedo = input.material.custom1.rgb;
    if (input.uv.y < input.material.custom0.z) s.alpha = 0.0;
}
