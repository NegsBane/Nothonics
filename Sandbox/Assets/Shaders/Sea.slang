// Water without waves in its shape: only its light moves. custom0: waves per meter, their height, their speed.
#define NT_MATERIAL_SURFACE 1
#include "Render/Material.slang"

void materialPixel(inout Surface s, MaterialInput input) {
    const float4 look = input.material.custom0;
    const float2 directions[5] = {float2(0.8, 0.6), float2(-0.5, 0.87), float2(0.96, -0.28), float2(-0.9, -0.44), float2(0.1, -0.99)};
    float2 slope = 0.0;
    float frequency = look.x * 2.0 * 3.14159265, height = look.y;
    for (int i = 0; i < 5; ++i) {
        const float phase = dot(input.world.xz, directions[i]) * frequency + input.time * look.z * sqrt(frequency);
        slope += directions[i] * cos(phase) * height;
        frequency *= 1.83;
        height *= 0.8;
    }
    // From afar the waves are smaller than a pixel: they become roughness.
    const float footprint = max(length(ddx(input.world)), length(ddy(input.world)));
    const float seen = saturate(1.0 - footprint * look.x * 3.0);
    s.normal = normalize(float3(-slope.x * seen, 1.0, -slope.y * seen));
    s.roughness = lerp(0.35, s.roughness, seen);
}
