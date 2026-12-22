// Multisampled scene targets into plain ones. Fragments of one sample per pixel: normals and depth of the first sample,
// for the screen-space passes; colors averaged so that very bright samples do not swallow the others.
#include "Render/Common.slang"

[[vk::binding(0, 0)]] Texture2DMS<float4> gFirst;  // normals; color
[[vk::binding(1, 0)]] Texture2DMS<float4> gSecond; // motion
[[vk::binding(2, 0)]] Texture2DMS<float> gDepth;

static const int kSamples = 4;

[shader("vertex")]
float4 resolveVertex(uint vertexId : SV_VertexID) : SV_Position {
    return float4(float2(float((vertexId << 1) & 2), float(vertexId & 2)) * 2.0 - 1.0, 0.0, 1.0);
}

struct GeometryOut {
    float4 normal : SV_Target0;
    float depth : SV_Depth;
};
[shader("fragment")]
GeometryOut resolveGeometry(float4 position : SV_Position) {
    const int2 p = int2(position.xy);
    GeometryOut out;
    out.normal = gFirst.Load(p, 0);
    out.depth = gDepth.Load(p, 0);
    return out;
}

struct ColorOut {
    float4 color : SV_Target0;
    float2 motion : SV_Target1;
};
[shader("fragment")]
ColorOut resolveColor(float4 position : SV_Position) {
    const int2 p = int2(position.xy);
    float4 sum = float4(0.0);
    float weights = 0.0;
    int nearest = 0;
    float depth = -1.0;
    float mean = 1e-6;
    for (int i = 0; i < kSamples; ++i) mean += luminance(gFirst.Load(p, i).rgb) / float(kSamples);
    for (int i = 0; i < kSamples; ++i) {
        const float4 c = gFirst.Load(p, i);
        const float w = 1.0 / (mean + luminance(c.rgb));
        sum += c * w;
        weights += w;
        const float d = gDepth.Load(p, i);
        if (d > depth) {
            depth = d;
            nearest = i;
        }
    }
    ColorOut out;
    out.color = sum / weights;
    out.motion = gSecond.Load(p, nearest).rg;
    return out;
}
