// Screen-space and ray-traced lighting effects, between the depth+normal prepass and lighting:
//   ambient occlusion (horizon-based, or ray traced), reflections (screen-space ray march, or ray
//   traced), ray-traced sun shadows, volumetric fog (froxels), and dynamic diffuse GI probes.
// Results go to transient textures, then are copied to the textures lighting samples.
#include "Render/Lighting.slang"

[[vk::binding(0, 2)]] Texture2D<float> gDepth;
[[vk::binding(1, 2)]] Texture2D<float4> gNormals; // octahedral normal (rg), roughness, metallic
[[vk::binding(2, 2)]] Texture2D<float4> gPreviousColor;
[[vk::binding(3, 2)]] Texture2D<float> gHiZTexture;
[[vk::binding(4, 2)]] [format("rgba16f")] WTexture2D<float4> gEffectOut;
[[vk::binding(5, 2)]] Texture2D<float4> gEffectIn; // blur input, motion vectors (reflections)

struct EffectPush {
    float radius;    // AO radius (m) / SSR max distance
    float intensity; // AO power / SSR fade
    uint samples;
    uint frame;
    float2 direction; // blur direction
    uint mode;
    uint padding;
};
[[vk::push_constant]] ConstantBuffer<EffectPush> gEffect;

float3 normalAt(int2 p) { return decodeOctahedral(gNormals.Load(int3(p, 0)).rg); }
float3 positionAt(int2 p, float depth) {
    return reconstructPosition((float2(p) + 0.5) * gFrame.viewport.zw, depth, gFrame.inverseViewProjection);
}
float3 viewPositionAt(int2 p, float depth) {
    const float4 clip = float4(((float2(p) + 0.5) * gFrame.viewport.zw) * float2(2.0, -2.0) + float2(-1.0, 1.0), depth, 1.0);
    const float4 v = mul(gFrame.inverseProjection, clip);
    return v.xyz / v.w;
}

// --- Ambient occlusion (normal-oriented hemisphere, range-checked) -----------------------------------

[shader("compute")]
[numthreads(8, 8, 1)]
void ambientOcclusion(uint3 id : SV_DispatchThreadID) {
    const int2 p = int2(id.xy);
    if (any(float2(p) >= gFrame.viewport.xy)) return;
    const float depth = gDepth.Load(int3(p, 0));
    if (depth <= 0.0) {
        gEffectOut.Store(p, float4(1.0));
        return;
    }
    const float3 center = viewPositionAt(p, depth);
    const float3 normal = normalize(mul((float3x3)gFrame.view, normalAt(p)));
    const float angle = interleavedGradientNoise(float2(p), gEffect.frame) * 2.0 * kPi;
    const float3 randomVector = float3(cos(angle), sin(angle), 0.0);
    const float3 tangent = normalize(randomVector - normal * dot(randomVector, normal) + 1e-5);
    const float3 bitangent = cross(normal, tangent);
    float occlusion = 0.0;
    const uint samples = max(gEffect.samples, 4u);
    for (uint i = 0; i < samples; ++i) {
        // Hemisphere samples, denser near the center.
        const float2 xi = hammersley(i, samples);
        const float r = sqrt(xi.x);
        const float phi = 2.0 * kPi * xi.y;
        float3 s = float3(r * cos(phi), r * sin(phi), sqrt(max(0.0, 1.0 - xi.x)));
        const float scale = float(i + 1) / float(samples);
        s *= lerp(0.1, 1.0, scale * scale);
        const float3 samplePosition = center + (tangent * s.x + bitangent * s.y + normal * s.z) * gEffect.radius;
        const float4 clip = mul(gFrame.projection, float4(samplePosition, 1.0));
        if (clip.w <= 0.0) continue;
        const float2 uv = float2(clip.x / clip.w * 0.5 + 0.5, 0.5 - clip.y / clip.w * 0.5);
        if (any(uv < 0.0) || any(uv > 1.0)) continue;
        const int2 samplePixel = int2(uv * gFrame.viewport.xy);
        const float sceneDepth = gDepth.Load(int3(samplePixel, 0));
        const float sceneZ = viewPositionAt(samplePixel, sceneDepth).z;
        const float range = saturate(gEffect.radius / max(abs(center.z - sceneZ), 1e-4));
        occlusion += (sceneZ >= samplePosition.z + 0.02 ? 1.0 : 0.0) * range * range;
    }
    const float ao = pow(saturate(1.0 - occlusion / float(samples)), gEffect.intensity);
    gEffectOut.Store(p, float4(ao, ao, ao, 1.0));
}

// Depth-aware blur (separable): direction in gEffect.direction.
[shader("compute")]
[numthreads(8, 8, 1)]
void bilateralBlur(uint3 id : SV_DispatchThreadID) {
    const int2 p = int2(id.xy);
    if (any(float2(p) >= gFrame.viewport.xy)) return;
    const float depth = gDepth.Load(int3(p, 0));
    const float z = linearDepth(depth, gFrame.inverseProjection);
    float4 sum = float4(0.0);
    float weights = 0.0;
    for (int i = -4; i <= 4; ++i) {
        const int2 q = clamp(p + int2(gEffect.direction * float(i)), int2(0), int2(gFrame.viewport.xy) - 1);
        const float qz = linearDepth(gDepth.Load(int3(q, 0)), gFrame.inverseProjection);
        const float w = exp(-float(i * i) / 8.0) * exp(-abs(qz - z) / max(z * 0.05, 1e-3));
        sum += gEffectIn.Load(int3(q, 0)) * w;
        weights += w;
    }
    gEffectOut.Store(p, sum / max(weights, 1e-5));
}

// --- Screen-space reflections ---------------------------------------------------------------------------

[shader("compute")]
[numthreads(8, 8, 1)]
void screenSpaceReflections(uint3 id : SV_DispatchThreadID) {
    const int2 p = int2(id.xy);
    if (any(float2(p) >= gFrame.viewport.xy)) return;
    const float depth = gDepth.Load(int3(p, 0));
    const float4 material = gNormals.Load(int3(p, 0));
    const float roughness = material.b;
    if (depth <= 0.0 || roughness > 0.6) {
        gEffectOut.Store(p, float4(0.0));
        return;
    }
    const float3 position = positionAt(p, depth);
    const float3 N = decodeOctahedral(material.rg);
    const float3 V = normalize(gFrame.cameraPosition.xyz - position);
    const float3 R = reflect(-V, N);
    // March in clip space from the surface along R.
    const float4 startClip = mul(gFrame.viewProjection, float4(position, 1.0));
    const float4 endClip = mul(gFrame.viewProjection, float4(position + R * gEffect.radius, 1.0));
    if (endClip.w <= 0.0) {
        gEffectOut.Store(p, float4(0.0));
        return;
    }
    const float3 start = startClip.xyz / startClip.w;
    const float3 end = endClip.xyz / endClip.w;
    const uint steps = gEffect.samples;
    const float jitter = interleavedGradientNoise(float2(p), gEffect.frame);
    float2 hitUv = float2(-1.0);
    for (uint i = 1; i <= steps; ++i) {
        const float t = (float(i) - jitter) / float(steps);
        const float3 ndc = lerp(start, end, t * t); // more samples near the surface
        const float2 uv = float2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
        if (any(uv < 0.0) || any(uv > 1.0)) break;
        const float sceneDepth = gDepth.Load(int3(int2(uv * gFrame.viewport.xy), 0));
        // Reversed Z: the ray is behind the scene when its depth is smaller.
        const float rayZ = linearDepth(ndc.z, gFrame.inverseProjection);
        const float sceneZ = linearDepth(sceneDepth, gFrame.inverseProjection);
        // Surfaces facing along the ray can't stop it: that is where it starts, seen at a grazing angle.
        if (rayZ > sceneZ && rayZ - sceneZ < max(0.1, rayZ * 0.02) && dot(normalAt(int2(uv * gFrame.viewport.xy)), R) < 0.0) {
            hitUv = uv;
            break;
        }
    }
    if (hitUv.x < 0.0) {
        gEffectOut.Store(p, float4(0.0));
        return;
    }
    // Last frame's color at the hit, reprojected through last frame's camera (this frame's
    // motion vectors are not written yet: reflections feed this frame's lighting).
    const int2 hitPixel = int2(hitUv * gFrame.viewport.xy);
    const float3 hitPosition = positionAt(hitPixel, gDepth.Load(int3(hitPixel, 0)));
    const float4 previousClip = mul(gFrame.previousViewProjection, float4(hitPosition, 1.0));
    const float2 previousUv = previousClip.xy / max(previousClip.w, 1e-6) * float2(0.5, -0.5) + 0.5;
    if (previousClip.w <= 0.0 || any(previousUv < 0.0) || any(previousUv > 1.0)) {
        gEffectOut.Store(p, float4(0.0));
        return;
    }
    const float3 color = gPreviousColor.SampleLevel(gLinearClamp, previousUv, 0).rgb;
    const float2 edge = saturate((1.0 - abs(hitUv * 2.0 - 1.0)) * 8.0);
    const float weight = edge.x * edge.y * saturate((0.6 - roughness) * 4.0);
    gEffectOut.Store(p, float4(color, weight));
}

// --- Volumetric fog (froxels) ---------------------------------------------------------------------------

[[vk::binding(6, 2)]] [format("rgba16f")] WTexture3D<float4> gFroxelOut;
[[vk::binding(7, 2)]] Texture3D<float4> gFroxelIn;

static const uint3 kFroxels = uint3(160, 90, 64);
static const float kFogFar = 100.0;

float froxelDepth(float slice) { return gFrame.cluster.z * pow(kFogFar / gFrame.cluster.z, slice / float(kFroxels.z)); }
float froxelSlice(float viewDepth) { return log(viewDepth / gFrame.cluster.z) / log(kFogFar / gFrame.cluster.z) * float(kFroxels.z); }

// Scattering (rgb) and extinction (a) of each froxel: height fog lit by the sun (with shadows),
// the ambient sky and clustered point/spot lights.
[shader("compute")]
[numthreads(8, 8, 1)]
void injectFog(uint3 id : SV_DispatchThreadID) {
    if (any(id >= kFroxels)) return;
    const float jitter = interleavedGradientNoise(float2(id.xy), gEffect.frame + id.z);
    const float z = froxelDepth(float(id.z) + jitter);
    const float2 uv = (float2(id.xy) + 0.5) / float2(kFroxels.xy);
    const float4 viewRay = mul(gFrame.inverseProjection, float4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.5, 1.0));
    const float3 viewPosition = viewRay.xyz / viewRay.w * (z / -(viewRay.z / viewRay.w));
    const float3 world = mul(transpose((float3x3)gFrame.view), viewPosition - float3(gFrame.view[0][3], gFrame.view[1][3], gFrame.view[2][3]));
    const float density = gFrame.fog.x * exp(-gFrame.fog.y * max(world.y - gFrame.fog.z, 0.0));
    const float3 V = normalize(world - gFrame.cameraPosition.xyz);
    Surface s;
    s.skin = false, s.figure = 0.0, s.tender = 0.0;
    s.position = world;
    s.normal = -V;
    s.view = -V;
    s.albedo = float3(1.0);
    s.metallic = 0.0;
    s.roughness = 1.0;
    s.occlusion = 1.0;
    s.emissive = float3(0.0);
    s.alpha = 1.0;
    s.baked = float4(0.0);
    const float g = gFrame.fogColor.w;
    const float cosTheta = dot(-V, gFrame.sunDirection.xyz) * -1.0;
    const float phase = (1.0 - g * g) / (4.0 * kPi * pow(1.0 + g * g - 2.0 * g * dot(V, gFrame.sunDirection.xyz), 1.5));
    float sun = (gFrame.flags & kFrameShadows) != 0 ? cascadeShadow(s, z, float2(id.xy)) : 1.0;
    float3 light = gFrame.sunColor.rgb * gFrame.sunDirection.w * sun * phase;
    light += gFrame.fogColor.rgb; // the sky from all around, as in heightFog
    const uint cluster = clusterIndex(uv * gFrame.viewport.xy, z);
    const uint4 cell = gClusterGrid[cluster];
    for (uint i = 0; i < cell.y; ++i) {
        const GpuLight l = gLights[gClusterItems[cell.x + i]];
        if (l.type == kLightDirectional) continue;
        const float3 toLight = l.position - world;
        const float d2 = dot(toLight, toLight);
        light += l.color * distanceAttenuation(d2, l.range) / (4.0 * kPi) * localShadow(l, s, float2(id.xy));
    }
    (void)cosTheta;
    gFroxelOut.Store(id, float4(light * density, density));
}

// Front-to-back accumulation: in-scattered light (rgb) and transmittance (a) to each froxel.
[shader("compute")]
[numthreads(8, 8, 1)]
void integrateFog(uint3 id : SV_DispatchThreadID) {
    if (any(id.xy >= kFroxels.xy)) return;
    float3 scattered = float3(0.0);
    float transmittance = 1.0;
    float previousZ = gFrame.cluster.z;
    for (uint slice = 0; slice < kFroxels.z; ++slice) {
        const float z = froxelDepth(float(slice) + 1.0);
        const float stepLength = z - previousZ;
        previousZ = z;
        const float4 froxel = gFroxelIn.Load(int4(id.xy, slice, 0));
        const float extinction = max(froxel.a, 1e-6);
        const float stepTransmittance = exp(-extinction * stepLength);
        scattered += transmittance * (froxel.rgb - froxel.rgb * stepTransmittance) / extinction;
        transmittance *= stepTransmittance;
        gFroxelOut.Store(uint3(id.xy, slice), float4(scattered, transmittance));
    }
}

struct FogOut {
    float4 position : SV_Position;
    float2 uv : UV;
};

[shader("vertex")]
FogOut fogVertex(uint vertexId : SV_VertexID) {
    const float2 p = float2(float((vertexId << 1) & 2), float(vertexId & 2));
    FogOut out;
    out.position = float4(p * 2.0 - 1.0, 0.0, 1.0);
    out.uv = float2(p.x, 1.0 - p.y);
    return out;
}

// Blended over the scene: color * transmittance + in-scattered (blend: one, src alpha).
[shader("fragment")]
float4 applyFogFragment(FogOut input) : SV_Target {
    const float depth = gDepth.Load(int3(int2(input.position.xy), 0));
    const float z = depth <= 0.0 ? kFogFar : min(linearDepth(depth, gFrame.inverseProjection), kFogFar);
    const float slice = clamp(froxelSlice(z) / float(kFroxels.z), 0.0, 1.0);
    float4 fog = gFroxelIn.SampleLevel(gLinearClamp, float3(input.uv, slice), 0);
    if ((gFrame.flags & kFramePixelArt) != 0 && depth <= 0.0) {
        // Before the sky the haze is one color all around: brighter towards the sun, few colors would draw borders right across it
        const float g = gFrame.fogColor.w, phase = (1.0 - g * g) / (4.0 * kPi * pow(1.0 + g * g - 0.4 * g, 1.5));
        fog.rgb = (gFrame.fogColor.rgb + gFrame.sunColor.rgb * gFrame.sunDirection.w * phase) * (1.0 - fog.a);
    }
    return float4(fog.rgb, fog.a);
}

#if NT_SHADER_SPIRV
// Ray tracing needs the desktop tier, which always has bindless textures.
#define NT_BINDLESS 1
#define NT_MATERIAL_SET 3
#include "Render/Materials.slang"

#define NT_HARDWARE_RAYS 1
#include "Render/RayShading.slang"

// --- Ray-traced effects (desktop tier) ----------------------------------------------------------------

float3 sampleCone(float3 axis, float cosMax, float2 xi) {
    const float cosTheta = 1.0 - xi.x * (1.0 - cosMax);
    const float sinTheta = sqrt(1.0 - cosTheta * cosTheta);
    const float phi = 2.0 * kPi * xi.y;
    const float3 up = abs(axis.y) < 0.99 ? float3(0, 1, 0) : float3(1, 0, 0);
    const float3 t = normalize(cross(up, axis));
    const float3 b = cross(axis, t);
    return normalize(t * cos(phi) * sinTheta + b * sin(phi) * sinTheta + axis * cosTheta);
}

float3 cosineSample(float3 n, float2 xi) {
    const float r = sqrt(xi.x);
    const float phi = 2.0 * kPi * xi.y;
    const float3 up = abs(n.y) < 0.99 ? float3(0, 1, 0) : float3(1, 0, 0);
    const float3 t = normalize(cross(up, n));
    const float3 b = cross(n, t);
    return normalize(t * r * cos(phi) + b * r * sin(phi) + n * sqrt(max(0.0, 1.0 - xi.x)));
}

// Sun visibility with a soft penumbra (cone of the sun's angular size).
[shader("compute")]
[numthreads(8, 8, 1)]
void rayTracedShadows(uint3 id : SV_DispatchThreadID) {
    const int2 p = int2(id.xy);
    if (any(float2(p) >= gFrame.viewport.xy)) return;
    const float depth = gDepth.Load(int3(p, 0));
    if (depth <= 0.0) {
        gEffectOut.Store(p, float4(1.0));
        return;
    }
    const float3 N = normalAt(p);
    const float3 position = positionAt(p, depth) + N * 0.02;
    const float2 xi = float2(interleavedGradientNoise(float2(p), gEffect.frame), random01(hash(uint(p.x) * 7919u + uint(p.y)) + gEffect.frame));
    const float angle = max(gFrame.sunColor.w, 0.002) * 2.0;
    const float3 L = sampleCone(gFrame.sunDirection.xyz, cos(angle), xi);
    const bool away = dot(N, L) <= 0.0; // the surface is in its own way
    const float blocker = away ? 0.5 / tan(angle) : blockerDistance(position, L, 1e4);
    // For the denoiser: how wide the penumbra is here.
    gEffectOut.Store(p, float4(blocker < 0.0 ? 1.0 : 0.0, max(blocker, 0.0) * tan(angle), 0.0, 1.0));
}

[shader("compute")]
[numthreads(8, 8, 1)]
void rayTracedAmbientOcclusion(uint3 id : SV_DispatchThreadID) {
    const int2 p = int2(id.xy);
    if (any(float2(p) >= gFrame.viewport.xy)) return;
    const float depth = gDepth.Load(int3(p, 0));
    if (depth <= 0.0) {
        gEffectOut.Store(p, float4(1.0));
        return;
    }
    const float3 N = normalAt(p);
    const float3 position = positionAt(p, depth) + N * 0.01;
    float visible = 0.0;
    for (uint i = 0; i < gEffect.samples; ++i) {
        const uint seed = hash(uint(p.x) * 1973u + uint(p.y) * 9277u + gEffect.frame * 26699u + i * 4241u);
        const float2 xi = float2(random01(seed), random01(seed ^ 0x9E3779B9u));
        visible += occludedRay(position, cosineSample(N, xi), gEffect.radius, kRaysAll) ? 0.0 : 1.0;
    }
    const float ao = pow(visible / float(max(gEffect.samples, 1u)), gEffect.intensity);
    gEffectOut.Store(p, float4(ao, ao, ao, 1.0));
}

[shader("compute")]
[numthreads(8, 8, 1)]
void rayTracedReflections(uint3 id : SV_DispatchThreadID) {
    const int2 p = int2(id.xy);
    if (any(float2(p) >= gFrame.viewport.xy)) return;
    const float depth = gDepth.Load(int3(p, 0));
    const float4 material = gNormals.Load(int3(p, 0));
    if (depth <= 0.0 || material.b > 0.7) {
        gEffectOut.Store(p, float4(0.0));
        return;
    }
    const float3 N = decodeOctahedral(material.rg);
    const float3 position = positionAt(p, depth) + N * 0.02;
    const float3 V = normalize(gFrame.cameraPosition.xyz - position);
    const uint seed = hash(uint(p.x) * 7919u + uint(p.y) * 104729u + gEffect.frame);
    const float2 xi = float2(random01(seed), random01(seed ^ 0x68E31DA4u));
    // Glossy reflections: the reflection direction jittered within the roughness lobe.
    const float3 R = sampleCone(reflect(-V, N), cos(material.b * material.b * 1.2), xi);
    RayHit hit;
    float3 radiance;
    if (nearestHit(position, R, 1000.0, hit)) radiance = shadeHit(hit, R);
    else radiance = gEnvironment.SampleLevel(gLinearClamp, R, 0).rgb * gFrame.ambient.w;
    gEffectOut.Store(p, float4(radiance, saturate((0.7 - material.b) * 4.0)));
}

#endif
