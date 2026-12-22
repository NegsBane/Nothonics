// Dynamic diffuse GI: probes in a grid around the camera trace rays, and blend what they see into an octahedral atlas.
#if NT_HARDWARE_RAYS
#define NT_BINDLESS 1
#endif
#define NT_MATERIAL_SET 3
#include "Render/RayShading.slang"

struct ProbePush {
    uint3 counts;
    uint raysPerProbe;
    int3 moved; // how many probes the grid moved since the last frame
    float hysteresis;
    uint frame;
    uint turns; // every probe traces in one of so many frames
};
[[vk::push_constant]] ConstantBuffer<ProbePush> gProbe;
[[vk::binding(9, 2)]] RWStructuredBuffer<float4> gProbeRays; // radiance (rgb), 1 if it hit the back of a surface (a)
[[vk::binding(10, 2)]] [format("rgba16f")] WTexture2D<float4> gProbeAtlas;

// Probes keep their places in the atlas when the grid moves: those that leave on one side make room for the new ones on
// the other. This is where in the grid the probe at a place is.
uint3 cellOf(uint index) {
    const uint3 c = uint3(index % gProbe.counts.x, (index / gProbe.counts.x) % gProbe.counts.y, index / (gProbe.counts.x * gProbe.counts.y));
    return (c + gProbe.counts - probeWrap()) % gProbe.counts;
}
bool isNew(uint3 cell) {
    const int3 before = int3(cell) + gProbe.moved;
    return any(before < int3(0)) || any(before >= int3(gProbe.counts));
}
bool isDue(uint index) { return (index + gProbe.frame) % gProbe.turns == 0 || isNew(cellOf(index)); }

float3 sphericalFibonacci(uint i, uint n) {
    const float phi = 2.0 * kPi * frac(float(i) * 0.6180339887);
    const float cosTheta = 1.0 - (2.0 * float(i) + 1.0) / float(n);
    const float sinTheta = sqrt(saturate(1.0 - cosTheta * cosTheta));
    return float3(cos(phi) * sinTheta, cosTheta, sin(phi) * sinTheta);
}

float3 probeRayDirection(uint ray) {
    // A per-frame rotation decorrelates the fixed ray set.
    const float angle = float((gProbe.frame / gProbe.turns) % 64) * 2.399963;
    const float3 d = sphericalFibonacci(ray, gProbe.raysPerProbe);
    return float3(d.x * cos(angle) - d.z * sin(angle), d.y, d.x * sin(angle) + d.z * cos(angle));
}

[shader("compute")]
[numthreads(64, 1, 1)]
void traceProbes(uint3 group : SV_GroupID, uint3 local : SV_GroupThreadID) {
    // A probe's rays are one group. Groups are spread over two axes: there can be more than fit into one.
    const uint probe = group.y * 1024 + group.x;
    if (probe >= gProbe.counts.x * gProbe.counts.y * gProbe.counts.z || !isDue(probe)) return;
    const float3 origin = gFrame.giOrigin.xyz + float3(cellOf(probe)) * gFrame.gi.xyz;
    const float3 direction = probeRayDirection(local.x);
    float4 result;
    RayHit hit;
    // Infinite bounces: hits are lit by last frame's probes.
    if (nearestHit(origin, direction, 1000.0, hit)) result = float4(shadeHit(hit, direction), dot(hit.normal, direction) > 0.0 ? 1.0 : 0.0);
    else result = float4(gEnvironment.SampleLevel(gLinearClamp, direction, 2).rgb * gFrame.ambient.w, 0.0);
    gProbeRays[probe * gProbe.raysPerProbe + local.x] = result;
}

// One thread per atlas texel: cosine-weighted average of the probe's rays in the texel's direction.
[shader("compute")]
[numthreads(8, 8, 1)]
void updateProbes(uint3 id : SV_DispatchThreadID) {
    const uint probesPerRow = uint(gFrame.giOrigin.w);
    const uint probe = (id.y / 8) * probesPerRow + id.x / 8;
    const uint probeCount = gProbe.counts.x * gProbe.counts.y * gProbe.counts.z;
    if (probe >= probeCount) return;
    const float4 previous = gGiProbes.Load(int3(int2(id.xy), 0));
    if (!isDue(probe)) {
        gProbeAtlas.Store(id.xy, previous);
        return;
    }
    const int2 local = int2(id.xy % 8);
    // Border texels copy their interior neighbor (bilinear filtering across the octahedral seam).
    const int2 interior = clamp(local, int2(1), int2(6));
    const float2 oct = (float2(interior - 1) + 0.5) / 6.0;
    const float3 normal = decodeOctahedral(oct);
    float3 sum = float3(0.0);
    float weights = 0.0, backs = 0.0;
    for (uint r = 0; r < gProbe.raysPerProbe; ++r) {
        const float w = saturate(dot(normal, probeRayDirection(r)));
        const float4 seen = gProbeRays[probe * gProbe.raysPerProbe + r];
        backs += seen.a;
        sum += seen.rgb * w;
        weights += w;
    }
    const float outside = backs < 0.25 * float(gProbe.raysPerProbe) ? 1.0 : 0.0; // of all things
    const float4 now = float4(sum / max(weights, 1e-4), outside);
    const float hysteresis = isNew(cellOf(probe)) || all(previous.rgb == 0.0) ? 0.0 : gProbe.hysteresis;
    gProbeAtlas.Store(id.xy, lerp(now, previous, hysteresis));
}
