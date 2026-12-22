// Denoising of ray-traced effects, which have one or a few rays per pixel: results are averaged over time where the
// surface was seen before (denoiseTemporal), then over neighbors on the same surface (denoiseSpatial, an edge-avoiding
// a-trous filter that reaches twice as far each time and trusts neighbors less where the noise is gone).
//
// Shadows: visibility (r), radius of the penumbra in meters times what is blocked (g), frames averaged (a). Ambient
// occlusion: value (r), its square (g), frames (a). Reflections: color (rgb), frames (a).
#include "Render/Bindings.slang"

[[vk::binding(0, 2)]] Texture2D<float> gDepth;
[[vk::binding(1, 2)]] Texture2D<float4> gNormals; // octahedral normal (rg), roughness, metallic
[[vk::binding(2, 2)]] Texture2D<float4> gHistory;
[[vk::binding(3, 2)]] Texture2D<float4> gPreviousGeometry; // distance, octahedral normal (gb), roughness
[[vk::binding(4, 2)]] [format("rgba16f")] WTexture2D<float4> gOut;
[[vk::binding(5, 2)]] Texture2D<float4> gSignal;

struct EffectPush {
    float maxFrames;
    float unused;
    uint samples;
    uint frame;
    float2 direction; // x: distance between taps
    uint mode;        // 0 shadows and occlusion, 1 reflections; + 2: there is no history; + 4: last pass; + 8: shadows
    uint padding;
};
[[vk::push_constant]] ConstantBuffer<EffectPush> gDenoise;

float3 positionAt(int2 p, float depth) { return reconstructPosition((float2(p) + 0.5) * gFrame.viewport.zw, depth, gFrame.inverseViewProjection); }
bool isReflection() { return (gDenoise.mode & 1) != 0; }
// Where the view ray of a pixel meets a plane.
float3 onPlane(int2 p, float depth, float3 onIt, float3 normal) {
    const float3 a = positionAt(p, depth), along = positionAt(p, depth * 0.5) - a;
    const float slope = dot(normal, along);
    return abs(slope) > 1e-6 ? a + along * clamp(dot(normal, onIt - a) / slope, -0.9, 10.0) : a;
}
bool isShadow() { return (gDenoise.mode & 8) != 0; }
float4 signalAt(int2 p) {
    const float4 s = gSignal.Load(int3(p, 0));
    if (isReflection()) return float4(s.rgb, 0.0);
    return float4(s.r, isShadow() ? s.g : s.r * s.r, 0.0, 0.0);
}

// What the next frame compares with.
[shader("compute")]
[numthreads(8, 8, 1)]
void storeGeometry(uint3 id : SV_DispatchThreadID) {
    const int2 p = int2(id.xy);
    if (any(float2(p) >= gFrame.viewport.xy)) return;
    const float depth = gDepth.Load(int3(p, 0));
    const float3 normal = gNormals.Load(int3(p, 0)).rgb;
    gOut.Store(p, float4(depth > 0.0 ? linearDepth(depth, gFrame.inverseProjection) : 0.0, normal));
}

[shader("compute")]
[numthreads(8, 8, 1)]
void denoiseTemporal(uint3 id : SV_DispatchThreadID) {
    const int2 p = int2(id.xy);
    const int2 size = int2(gFrame.viewport.xy);
    if (any(p >= size)) return;
    const float4 current = signalAt(p);
    const float depth = gDepth.Load(int3(p, 0));
    if (depth <= 0.0 || (gDenoise.mode & 2) != 0) {
        gOut.Store(p, float4(current.rgb, 1.0));
        return;
    }
    // Where this point of the surface was. (Objects that move are found again where something like them was before.)
    const float4 geometry = gNormals.Load(int3(p, 0));
    const float3 normal = decodeOctahedral(geometry.rg);
    const float3 position = positionAt(p, depth);
    const float4 clip = mul(gFrame.previousViewProjection, float4(position, 1.0));
    const float2 uv = float2(clip.x / clip.w * 0.5 + 0.5, 0.5 - clip.y / clip.w * 0.5);
    const float2 at = uv * gFrame.viewport.xy - 0.5;
    const int2 base = int2(floor(at));
    const float2 f = at - float2(base);
    const bool perspective = gFrame.lod.y != 0.0;
    float4 history = float4(0.0);
    float weights = 0.0;
    for (int i = 0; i < 4; ++i) {
        const int2 q = base + int2(i & 1, i >> 1);
        if (clip.w <= 0.0 || any(q < 0) || any(q >= size)) continue;
        const float4 before = gPreviousGeometry.Load(int3(q, 0));
        if (before.r <= 0.0 || (perspective && abs(before.r - clip.w) > clip.w * 0.03 + 0.02)) continue;
        if (dot(decodeOctahedral(before.gb), normal) < 0.85 || abs(before.a - geometry.b) > 0.15) continue;
        const float w = ((i & 1) != 0 ? f.x : 1.0 - f.x) * ((i >> 1) != 0 ? f.y : 1.0 - f.y);
        history += gHistory.Load(int3(q, 0)) * w;
        weights += w;
    }
    if (weights < 0.05) {
        gOut.Store(p, float4(current.rgb, 1.0));
        return;
    }
    history /= weights;
    // What the neighborhood shows now bounds the history: light that changed must not linger.
    float3 m1 = float3(0.0), m2 = float3(0.0);
    // Of shadows only as far as the penumbra is wide: beyond, neighbors say nothing about this point.
    float total = 0.0, radius = 1e6;
    float3 right = float3(0.0), down = float3(0.0);
    if (isShadow()) {
        float widths = 0.0, blocked = 0.0;
        for (int y = -3; y <= 3; ++y) {
            for (int x = -3; x <= 3; ++x) {
                const float4 c = signalAt(clamp(p + int2(x, y), int2(0), size - 1));
                widths += c.g;
                blocked += 1.0 - c.r;
            }
        }
        right = onPlane(p + int2(1, 0), depth, position, normal) - position;
        down = onPlane(p + int2(0, 1), depth, position, normal) - position;
        radius = widths / max(blocked, 1.0) + 1e-4;
    }
    for (int y = -3; y <= 3; ++y) {
        for (int x = -3; x <= 3; ++x) {
            const float3 c = signalAt(clamp(p + int2(x, y), int2(0), size - 1)).rgb;
            const float3 offset = right * float(x) + down * float(y);
            const float w = exp(-2.0 * dot(offset, offset) / (radius * radius));
            m1 += c * w;
            m2 += c * c * w;
            total += w;
        }
    }
    m1 /= total;
    const float3 sigma = sqrt(max(m2 / total - m1 * m1, 0.0));
    // Mirrors show other things as the camera moves, and have little noise.
    const float frames = isReflection() ? lerp(2.0, gDenoise.maxFrames, saturate(geometry.b * 4.0)) : gDenoise.maxFrames;
    const float spread = isReflection() ? 1.0 : 1.5;
    const float3 bounded = clamp(history.rgb, m1 - sigma * spread, m1 + sigma * spread);
    // History that had to be corrected counts less.
    const float corrected = isReflection() ? 0.0 : saturate(abs(bounded.r - history.r) * 4.0);
    const float count = max(min(history.a + 1.0, frames) * (1.0 - corrected), 1.0);
    gOut.Store(p, float4(lerp(bounded, current.rgb, 1.0 / count), count));
}

[shader("compute")]
[numthreads(8, 8, 1)]
void denoiseSpatial(uint3 id : SV_DispatchThreadID) {
    const int2 p = int2(id.xy);
    const int2 size = int2(gFrame.viewport.xy);
    if (any(p >= size)) return;
    const float4 center = gSignal.Load(int3(p, 0));
    const float depth = gDepth.Load(int3(p, 0));
    const float4 geometry = gNormals.Load(int3(p, 0));
    const bool last = (gDenoise.mode & 4) != 0;
    const float roughness = geometry.b;
    if (depth <= 0.0) {
        gOut.Store(p, last ? float4(isReflection() ? float3(0.0) : float3(1.0), isReflection() ? 0.0 : 1.0) : center);
        return;
    }
    const float3 normal = decodeOctahedral(geometry.rg);
    const float3 position = positionAt(p, depth);
    const float distance = linearDepth(depth, gFrame.inverseProjection);
    const float pixel = 2.0 * (gFrame.lod.y != 0.0 ? distance : 1.0) / (abs(gFrame.projection[1][1]) * gFrame.viewport.y); // its size there
    // The noise left: from the two moments, smoothed (they are noisy themselves), or for reflections from the neighbors.
    float mean = 0.0, square = 0.0, taps = 0.0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            const float4 c = gSignal.Load(int3(clamp(p + int2(x, y), int2(0), size - 1), 0));
            const float l = isReflection() ? luminance(c.rgb) : c.r;
            mean += l;
            square += isReflection() ? l * l : c.g;
            taps += 1.0;
        }
    }
    mean /= taps;
    // Rays to the sun find it or not, which gives the variance; and around a point only the penumbra has to be averaged.
    const float variance = isShadow() ? mean * (1.0 - mean) : square / taps - mean * mean;
    const float penumbra = isShadow() ? square / max(taps * (1.0 - mean), 1e-3) + pixel * 0.5 : 1e6;
    if (isShadow() && variance < 1e-4) {
        gOut.Store(p, last ? float4(float3(center.r), 1.0) : center);
        return;
    }
    const float deviation = sqrt(max(variance, 0.0) / max(isReflection() ? 1.0 : center.a, 1.0));
    const float centerValue = isReflection() ? luminance(center.rgb) : center.r;
    const float tolerance = (isReflection() ? 4.0 : 2.0) * deviation + 0.02 * (isReflection() ? max(mean, 1e-4) : 1.0);
    const float step = isReflection() ? gDenoise.direction.x * saturate(roughness * 3.0) : gDenoise.direction.x;
    const float kernel[3] = {0.375, 0.25, 0.0625};
    float4 sum = center * kernel[0] * kernel[0];
    float weights = kernel[0] * kernel[0];
    for (int y = -2; y <= 2; ++y) {
        for (int x = -2; x <= 2; ++x) {
            if (x == 0 && y == 0) continue;
            const int2 q = p + int2(round(float2(float(x), float(y)) * step));
            if (any(q < 0) || any(q >= size) || all(q == p)) continue;
            const float otherDepth = gDepth.Load(int3(q, 0));
            if (otherDepth <= 0.0) continue;
            const float4 other = gNormals.Load(int3(q, 0));
            const float4 c = gSignal.Load(int3(q, 0));
            const float3 offset = positionAt(q, otherDepth) - position;
            const float plane = abs(dot(normal, offset));
            const float value = isReflection() ? luminance(c.rgb) : c.r;
            float w = kernel[abs(x)] * kernel[abs(y)];
            w *= exp(-plane / (pixel * step + 0.002 * distance));
            w *= pow(saturate(dot(normal, decodeOctahedral(other.rg))), 64.0);
            w *= exp(-abs(value - centerValue) / tolerance);
            if (isShadow()) w *= exp(-2.0 * dot(offset, offset) / (penumbra * penumbra));
            if (isReflection()) w *= exp(-abs(other.b - roughness) * 20.0);
            sum += c * w;
            weights += w;
        }
    }
    float4 result = sum / weights;
    result.a = center.a;
    if (last) result = isReflection() ? float4(result.rgb, saturate((0.7 - roughness) * 4.0)) : float4(float3(saturate(result.r)), 1.0);
    gOut.Store(p, result);
}
