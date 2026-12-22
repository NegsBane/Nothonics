// A matrix over the colors of a finished picture, in linear light.

struct Filter {
    float4 red, green, blue; // no array: WGSL does not allow them here
    uint outputSpace; // 0 sRGB (sampling and writing convert), 1 HDR10 PQ, 2 scRGB linear
};
[[vk::push_constant]] ConstantBuffer<Filter> gFilter;
[[vk::binding(0, 0)]] Texture2D<float4> gPicture;

struct FullscreenOut {
    float4 position : SV_Position;
};

[shader("vertex")]
FullscreenOut filterVertex(uint vertexId : SV_VertexID) {
    FullscreenOut out;
    out.position = float4(float2((vertexId << 1) & 2, vertexId & 2) * 2.0 - 1.0, 0.0, 1.0);
    return out;
}

static const float kM1 = 0.1593017578125, kM2 = 78.84375, kC1 = 0.8359375, kC2 = 18.8515625, kC3 = 18.6875;
float3 pqEncode(float3 v) {
    const float3 y = pow(saturate(v), kM1);
    return pow((kC1 + kC2 * y) / (1.0 + kC3 * y), kM2);
}
float3 pqDecode(float3 v) {
    const float3 p = pow(saturate(v), 1.0 / kM2);
    return pow(max(p - kC1, 0.0) / (kC2 - kC3 * p), 1.0 / kM1);
}

[shader("fragment")]
float4 filterFragment(FullscreenOut input) : SV_Target {
    const float4 picture = gPicture.Load(int3(int2(input.position.xy), 0));
    float3 c = picture.rgb;
    if (gFilter.outputSpace == 1) {
        const float3x3 from2020 = {1.6604910, -0.5876411, -0.0728499, -0.1245505, 1.1328999, -0.0083494, -0.0181508, -0.1005789, 1.1187297};
        c = mul(from2020, pqDecode(c));
    }
    c = max(float3(dot(gFilter.red.xyz, c), dot(gFilter.green.xyz, c), dot(gFilter.blue.xyz, c)), 0.0);
    if (gFilter.outputSpace == 1) {
        const float3x3 to2020 = {0.6274040, 0.3292820, 0.0433136, 0.0690970, 0.9195400, 0.0113612, 0.0163916, 0.0880132, 0.8955950};
        c = pqEncode(mul(to2020, c));
    }
    return float4(c, picture.a);
}
