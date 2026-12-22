// Reads every texel of a texture, to compare what the GPU sees with what was meant.

[[vk::binding(0, 0)]] Texture2D gTexture;
[[vk::binding(1, 0)]] RWStructuredBuffer<float4> gTexels;

[shader("compute")]
[numthreads(8, 8, 1)]
void loadTexels(uint3 id : SV_DispatchThreadID) {
    uint width, height;
    gTexture.GetDimensions(width, height);
    if (id.x < width && id.y < height) gTexels[id.y * width + id.x] = gTexture.Load(int3(id.xy, 0));
}
