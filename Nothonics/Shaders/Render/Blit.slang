// Copies a texture over a render target of any size (linear filter): targets into the textures of materials,
// and those into their mips.

[[vk::binding(0, 0)]] Texture2D<float4> gSource;
[[vk::binding(1, 0)]] SamplerState gLinear;

struct BlitOut {
    float4 position : SV_Position;
    float2 uv : UV;
};

[shader("vertex")]
BlitOut blitVertex(uint vertexId : SV_VertexID) {
    const float2 p = float2(float((vertexId << 1) & 2), float(vertexId & 2));
    BlitOut out;
    out.position = float4(p * 2.0 - 1.0, 0.0, 1.0);
    out.uv = float2(p.x, 1.0 - p.y);
    return out;
}

[shader("fragment")]
float4 blitFragment(BlitOut input) : SV_Target {
    return float4(gSource.SampleLevel(gLinear, input.uv, 0).rgb, 1.0);
}
