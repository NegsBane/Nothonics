// Post-processing passes of games (Renderer::addPostPass): a compute shader over the whole picture.
//
//   #include "Render/PostPass.slang"
//
//   [shader("compute")]
//   [numthreads(8, 8, 1)]
//   void scanlines(uint3 id : SV_DispatchThreadID) {
//       if (any(id.xy >= gPost.size)) return;
//       const float2 uv = (float2(id.xy) + 0.5) / float2(gPost.size);
//       const float3 color = pictureAt(uv);
//       putPixel(id.xy, color * (1.0 - gPost.params.x * float(id.y & 1)));
//   }
//
// gPost.params and params2 come from PostPass. Colors are linear: before tonemapping scene radiance, after it 0 to 1.
#pragma once
#include "Render/Common.slang"

[[vk::binding(0, 0)]] ConstantBuffer<FrameConstants> gFrame;
[[vk::binding(1, 0)]] SamplerState gLinear;
[[vk::binding(2, 0)]] SamplerState gPoint;
[[vk::binding(8, 0)]] Texture2D<float4> gPicture;
[[vk::binding(9, 0)]] Texture2D<float4> gCustomTexture; // PostPass::texture, else the picture
[[vk::binding(10, 0)]] Texture2D<float> gDepth;         // of the rendered size, reversed (1 near, 0 the sky)
[[vk::binding(11, 0)]] [format("rgba16f")] WTexture2D<float4> gOutput;
[[vk::binding(14, 0)]] Texture2D<float4> gMotion;       // since the last frame, in units of the picture

struct PostPush {
    float4 params;
    float4 params2;
    uint2 size; // of the output
    uint frame;
    float time; // seconds
};
[[vk::push_constant]] ConstantBuffer<PostPush> gPost;

float3 pictureAt(float2 uv) { return gPicture.SampleLevel(gLinear, uv, 0).rgb; }
void putPixel(uint2 p, float3 color) { gOutput.Store(p, float4(color, 1.0)); }
// Distance along the view direction in meters; very far for the sky.
float distanceAt(float2 uv) {
    uint w, h;
    gDepth.GetDimensions(w, h);
    const int2 p = clamp(int2(uv * float2(float(w), float(h))), int2(0), int2(int(w), int(h)) - 1);
    const float4 v = mul(gFrame.inverseProjection, float4(0.0, 0.0, max(gDepth.Load(int3(p, 0)), 1e-7), 1.0));
    return -v.z / v.w;
}
