// What the shaders of water share: the sea (Water.slang) and what lies in the country and in buildings (WaterSheet.slang).
#pragma once
#include "Render/Common.slang"

float2 hashGradient(int2 p) {
    // Repeats every 1024 cells, so that it goes on when the origin shifts.
    uint2 q = uint2(p & 1023);
    uint h = q.x * 1597334677u ^ q.y * 3812015801u;
    h = (h ^ (h >> 15)) * 2246822519u;
    h ^= h >> 13;
    const float a = float(h & 0xFFFFu) * (2.0 * kPi / 65536.0);
    return float2(cos(a), sin(a));
}

// Gradient noise: value and slope.
float3 noiseSlope(float2 p) {
    const float2 cell = floor(p), f = p - cell;
    const int2 i = int2(cell);
    const float2 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0), du = 30.0 * f * f * (f * (f - 2.0) + 1.0);
    const float2 ga = hashGradient(i), gb = hashGradient(i + int2(1, 0)), gc = hashGradient(i + int2(0, 1)), gd = hashGradient(i + int2(1, 1));
    const float va = dot(ga, f), vb = dot(gb, f - float2(1, 0)), vc = dot(gc, f - float2(0, 1)), vd = dot(gd, f - float2(1, 1));
    const float value = va + u.x * (vb - va) + u.y * (vc - va) + u.x * u.y * (va - vb - vc + vd);
    const float2 slope = ga + u.x * (gb - ga) + u.y * (gc - ga) + u.x * u.y * (ga - gb - gc + gd) + du * (u.yx * (va - vb - vc + vd) + float2(vb, vc) - va);
    return float3(value, slope);
}

// Noise whose cells stay some pixels wide: it lies on the water, and far away larger cells take over, one size after the other.
float seaNoise(float2 p, float2 moved, float finest, float pixel) {
    const float level = log2(max(pixel * 7.0 / finest, 1.0)), whole = floor(level);
    const float a = finest * exp2(whole);
    return lerp(noiseSlope((p + moved) / a).x, noiseSlope((p + moved) / (a * 2.0) + 0.37).x, level - whole);
}
// In steps with soft borders
float stepped(float x, float soft) {
    const float whole = floor(x);
    return whole + smoothstep(0.5 - soft, 0.5 + soft, x - whole);
}
