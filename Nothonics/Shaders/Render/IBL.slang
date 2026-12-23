// Image-based lighting: the split-sum BRDF table, GGX-prefiltered environment mips and the
// irradiance of an environment as order-2 spherical harmonics (cosine lobe convolved in).
#include "Render/Common.slang"

[[vk::binding(0, 0)]] TextureCube<float4> gSource;
[[vk::binding(1, 0)]] SamplerState gSampler;
[[vk::binding(2, 0)]] [format("rgba16f")] WTexture2DArray<float4> gDest;
[[vk::binding(3, 0)]] RWStructuredBuffer<float4> gShOut;
[[vk::binding(4, 0)]] [format("rgba16f")] WTexture2D<float4> gLutDest;

struct IblPush {
    uint size;       // destination face size
    float roughness; // of this mip
    uint sourceSize; // mip 0 of the source
    uint samples;
};
[[vk::push_constant]] ConstantBuffer<IblPush> gIbl;

float3 importanceSampleGgx(float2 xi, float3 N, float roughness) {
    const float a = roughness * roughness;
    const float phi = 2.0 * kPi * xi.x;
    const float cosTheta = sqrt((1.0 - xi.y) / (1.0 + (a * a - 1.0) * xi.y));
    const float sinTheta = sqrt(1.0 - cosTheta * cosTheta);
    const float3 H = float3(sinTheta * cos(phi), sinTheta * sin(phi), cosTheta);
    const float3 up = abs(N.z) < 0.999 ? float3(0, 0, 1) : float3(1, 0, 0);
    const float3 tangentX = normalize(cross(up, N));
    const float3 tangentY = cross(N, tangentX);
    return tangentX * H.x + tangentY * H.y + N * H.z;
}

float3 cubeDirection(uint face, float2 uv) {
    const float2 p = uv * 2.0 - 1.0;
    switch (face) {
    case 0: return normalize(float3(1.0, -p.y, -p.x));
    case 1: return normalize(float3(-1.0, -p.y, p.x));
    case 2: return normalize(float3(p.x, 1.0, p.y));
    case 3: return normalize(float3(p.x, -1.0, -p.y));
    case 4: return normalize(float3(p.x, -p.y, 1.0));
    default: return normalize(float3(-p.x, -p.y, -1.0));
    }
}

// One mip of the prefiltered environment (z = face). Samples come from lower-resolution source
// mips where the GGX lobe is wide ("filtered importance sampling"), which removes fireflies.
[shader("compute")]
[numthreads(8, 8, 1)]
void prefilterEnvironment(uint3 id : SV_DispatchThreadID) {
    if (any(id.xy >= gIbl.size)) return;
    const float3 N = cubeDirection(id.z, (float2(id.xy) + 0.5) / float(gIbl.size));
    if (gIbl.roughness <= 0.0) {
        gDest.Store(id, gSource.SampleLevel(gSampler, N, 0));
        return;
    }
    const float3 V = N;
    float3 sum = float3(0.0);
    float weight = 0.0;
    const float a = gIbl.roughness * gIbl.roughness;
    const float texelSolidAngle = 4.0 * kPi / (6.0 * float(gIbl.sourceSize * gIbl.sourceSize));
    for (uint i = 0; i < gIbl.samples; ++i) {
        const float3 H = importanceSampleGgx(hammersley(i, gIbl.samples), N, gIbl.roughness);
        const float3 L = normalize(2.0 * dot(V, H) * H - V);
        const float NoL = dot(N, L);
        if (NoL <= 0.0) continue;
        const float NoH = saturate(dot(N, H));
        const float d = NoH * NoH * (a * a - 1.0) + 1.0;
        const float pdf = (a * a / (kPi * d * d)) * 0.25; // D * NoH / (4 VoH) with V = N
        const float sampleSolidAngle = 1.0 / (float(gIbl.samples) * pdf + 1e-6);
        const float lod = max(0.5 * log2(sampleSolidAngle / texelSolidAngle) + 1.0, 0.0);
        // One texel that is not a number would spoil all that is near it. Pictures of skies can have them, and software
        // renderers read some at the edges of small faces.
        const float3 light = gSource.SampleLevel(gSampler, L, lod).rgb;
        const uint3 bits = asuint(light) & 0x7fffffff;
        if (max(bits.x, max(bits.y, bits.z)) >= 0x7f800000) continue;
        sum += light * NoL;
        weight += NoL;
    }
    gDest.Store(id, float4(sum / max(weight, 1e-4), 1.0));
}

// Irradiance SH: one workgroup integrates the cube (a grid of samples per face), weighted by
// solid angle, and convolves with the clamped cosine.
// 128 threads: float3 arrays have a 16-byte stride in WGSL, and workgroup memory is limited to 32 KiB there.
groupshared float3 gShared[128][9];
groupshared float gSharedWeight[128];

[shader("compute")]
[numthreads(128, 1, 1)]
void projectIrradiance(uint3 id : SV_GroupThreadID) {
    const uint thread = id.x;
    float3 sh[9];
    for (uint k = 0; k < 9; ++k) sh[k] = float3(0.0);
    float weightSum = 0.0;
    // 6 faces x 32 x 32 samples, 48 per thread.
    for (uint s = thread; s < 6 * 32 * 32; s += 128) {
        const uint face = s / 1024;
        const uint texel = s % 1024;
        const float2 uv = (float2(texel % 32, texel / 32) + 0.5) / 32.0;
        const float2 p = uv * 2.0 - 1.0;
        const float weight = 4.0 / pow(1.0 + dot(p, p), 1.5); // solid angle of the texel (up to a constant)
        const float3 n = cubeDirection(face, uv);
        const float3 c = gSource.SampleLevel(gSampler, n, 2).rgb * weight;
        sh[0] += c * 0.282095;
        sh[1] += c * 0.488603 * n.y;
        sh[2] += c * 0.488603 * n.z;
        sh[3] += c * 0.488603 * n.x;
        sh[4] += c * 1.092548 * n.x * n.y;
        sh[5] += c * 1.092548 * n.y * n.z;
        sh[6] += c * 0.315392 * (3.0 * n.z * n.z - 1.0);
        sh[7] += c * 1.092548 * n.x * n.z;
        sh[8] += c * 0.546274 * (n.x * n.x - n.y * n.y);
        weightSum += weight;
    }
    for (uint k = 0; k < 9; ++k) gShared[thread][k] = sh[k];
    gSharedWeight[thread] = weightSum;
    GroupMemoryBarrierWithGroupSync();
    for (uint stride = 64; stride > 0; stride >>= 1) {
        if (thread < stride) {
            for (uint k = 0; k < 9; ++k) gShared[thread][k] += gShared[thread + stride][k];
            gSharedWeight[thread] += gSharedWeight[thread + stride];
        }
        GroupMemoryBarrierWithGroupSync();
    }
    if (thread < 9) {
        // Projection: sum * 4pi / total weight. Convolving with the clamped cosine scales band 0
        // by pi, band 1 by 2pi/3 and band 2 by pi/4; dividing by pi stores outgoing radiance for
        // albedo 1 (the shader multiplies by the diffuse color only).
        const float band = thread == 0 ? kPi : thread < 4 ? 2.0 * kPi / 3.0 : kPi * 0.25;
        const float3 projection = gShared[0][thread] * (4.0 * kPi / max(gSharedWeight[0], 1e-6));
        gShOut[thread] = float4(projection * band / kPi, 0.0);
    }
}

// The split-sum BRDF table: (NoV, roughness) -> scale and bias of F0.
[shader("compute")]
[numthreads(8, 8, 1)]
void integrateBrdf(uint3 id : SV_DispatchThreadID) {
    const uint size = gIbl.size;
    if (any(id.xy >= size)) return;
    const float NoV = (float(id.x) + 0.5) / float(size);
    const float roughness = (float(id.y) + 0.5) / float(size);
    const float3 V = float3(sqrt(1.0 - NoV * NoV), 0.0, NoV);
    const float3 N = float3(0, 0, 1);
    float A = 0.0, B = 0.0;
    const uint samples = 512;
    const float a = roughness * roughness;
    for (uint i = 0; i < samples; ++i) {
        const float3 H = importanceSampleGgx(hammersley(i, samples), N, roughness);
        const float3 L = normalize(2.0 * dot(V, H) * H - V);
        const float NoL = saturate(L.z);
        const float NoH = saturate(H.z);
        const float VoH = saturate(dot(V, H));
        if (NoL > 0.0) {
            const float k = a * 0.5;
            const float g = (NoV / (NoV * (1.0 - k) + k)) * (NoL / (NoL * (1.0 - k) + k));
            const float gVis = g * VoH / max(NoH * NoV, 1e-5);
            const float fc = pow(1.0 - VoH, 5.0);
            A += (1.0 - fc) * gVis;
            B += fc * gVis;
        }
    }
    gLutDest.Store(id.xy, float4(A / samples, B / samples, 0.0, 1.0));
}
