// Material textures: a bind group of their own (TexturePool). Set 2 for draws; shaders that use
// set 2 for something else define NT_MATERIAL_SET first.
//   NT_BINDLESS 1: the RHI's bindless heap. A texture index is a heap index: any size, format and count.
//   NT_BINDLESS 0: texture arrays in four sizes, for color (sRGB) and data. An index is
//                  size class << 16 | layer.
#pragma once
#include "Render/Bindings.slang"

#ifndef NT_MATERIAL_SET
#define NT_MATERIAL_SET 2
#endif
#ifndef NT_BINDLESS
#define NT_BINDLESS 0
#endif

// Explicit gradients: material textures are sampled in branches (per-material), and WGSL allows
// implicit-derivative sampling only in uniform control flow. Callers take ddx/ddy up front.
struct UvGradients {
    float2 dx;
    float2 dy;
};
UvGradients uvGradients(float2 uv) {
    UvGradients g;
    g.dx = ddx(uv);
    g.dy = ddy(uv);
    return g;
}

#if NT_BINDLESS
[[vk::binding(0, NT_MATERIAL_SET)]] Texture2D<float4> gMaterialTextures[];

float4 sampleColor(uint texture, float2 uv, UvGradients g) {
    return gMaterialTextures[NonUniformResourceIndex(texture)].SampleGrad(gLinearRepeat, uv, g.dx, g.dy);
}
float4 sampleData(uint texture, float2 uv, UvGradients g) {
    return sampleColor(texture, uv, g);
}
// Without mips: lightmaps, whose parts would run into each other.
float4 sampleDataFull(uint texture, float2 uv) {
    return gMaterialTextures[NonUniformResourceIndex(texture)].SampleLevel(gLinearClamp, uv, 0);
}
// A blurred sample (about 64 texels across the texture), for rays, which have no gradients.
float4 sampleColorCoarse(uint texture, float2 uv) {
    uint width, height, levels;
    gMaterialTextures[NonUniformResourceIndex(texture)].GetDimensions(0, width, height, levels);
    return gMaterialTextures[NonUniformResourceIndex(texture)].SampleLevel(gLinearRepeat, uv, max(float(levels) - 7.0, 0.0));
}
#else
[[vk::binding(0, NT_MATERIAL_SET)]] Texture2DArray<float4> gColor256;
[[vk::binding(1, NT_MATERIAL_SET)]] Texture2DArray<float4> gColor512;
[[vk::binding(2, NT_MATERIAL_SET)]] Texture2DArray<float4> gColor1024;
[[vk::binding(3, NT_MATERIAL_SET)]] Texture2DArray<float4> gColor2048;
[[vk::binding(4, NT_MATERIAL_SET)]] Texture2DArray<float4> gData256;
[[vk::binding(5, NT_MATERIAL_SET)]] Texture2DArray<float4> gData512;
[[vk::binding(6, NT_MATERIAL_SET)]] Texture2DArray<float4> gData1024;
[[vk::binding(7, NT_MATERIAL_SET)]] Texture2DArray<float4> gData2048;

float4 sampleColor(uint texture, float2 uv, UvGradients g) {
    const float3 at = float3(uv, float(texture & 0xFFFF));
    const uint size = texture >> 16;
    if (size == 0) return gColor256.SampleGrad(gLinearRepeat, at, g.dx, g.dy);
    if (size == 1) return gColor512.SampleGrad(gLinearRepeat, at, g.dx, g.dy);
    if (size == 2) return gColor1024.SampleGrad(gLinearRepeat, at, g.dx, g.dy);
    return gColor2048.SampleGrad(gLinearRepeat, at, g.dx, g.dy);
}
float4 sampleData(uint texture, float2 uv, UvGradients g) {
    const float3 at = float3(uv, float(texture & 0xFFFF));
    const uint size = texture >> 16;
    if (size == 0) return gData256.SampleGrad(gLinearRepeat, at, g.dx, g.dy);
    if (size == 1) return gData512.SampleGrad(gLinearRepeat, at, g.dx, g.dy);
    if (size == 2) return gData1024.SampleGrad(gLinearRepeat, at, g.dx, g.dy);
    return gData2048.SampleGrad(gLinearRepeat, at, g.dx, g.dy);
}
float4 sampleDataFull(uint texture, float2 uv) {
    const float3 at = float3(uv, float(texture & 0xFFFF));
    const uint size = texture >> 16;
    if (size == 0) return gData256.SampleLevel(gLinearClamp, at, 0);
    if (size == 1) return gData512.SampleLevel(gLinearClamp, at, 0);
    if (size == 2) return gData1024.SampleLevel(gLinearClamp, at, 0);
    return gData2048.SampleLevel(gLinearClamp, at, 0);
}
float4 sampleColorCoarse(uint texture, float2 uv) {
    const float3 at = float3(uv, float(texture & 0xFFFF));
    const uint size = texture >> 16;
    if (size == 0) return gColor256.SampleLevel(gLinearRepeat, at, 2.0);
    if (size == 1) return gColor512.SampleLevel(gLinearRepeat, at, 3.0);
    if (size == 2) return gColor1024.SampleLevel(gLinearRepeat, at, 4.0);
    return gColor2048.SampleLevel(gLinearRepeat, at, 5.0);
}
#endif
