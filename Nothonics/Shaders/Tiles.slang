// A layer of a tile map: one rectangle, whose pixels look up their tile and its picture.

struct SpriteView {
    float2 scale;
    float2 offset;
};
[[vk::push_constant]] ConstantBuffer<SpriteView> gSpriteView;

struct TileParams {
    float2 origin;    // top left corner
    float2 tileSize;  // y: negative where up is positive
    uint2 mapSize;
    uint columns;     // pictures in a row of the texture
    uint animations;
    float4 color;
    float2 pictureSize; // of the texture (0 to 1)
    float2 pictureStep;
    float2 margin;
    float2 halfTexel;
    float4 animation[16]; // first picture, how many, which is shown
};

[[vk::binding(0, 0)]] Texture2D<float4> gTileTexture;
[[vk::binding(1, 0)]] SamplerState gTileSampler;
[[vk::binding(0, 1)]] ConstantBuffer<TileParams> gTiles;
[[vk::binding(1, 1)]] StructuredBuffer<uint> gMap;

struct TileOut {
    float4 position : SV_Position;
    float2 at : AT; // tiles from the top left
};

static const float2 kCorners[6] = {float2(0, 0), float2(1, 0), float2(1, 1), float2(0, 0), float2(1, 1), float2(0, 1)};

[shader("vertex")]
TileOut tileVertex(uint vertexId : SV_VertexID) {
    TileOut out;
    out.at = kCorners[vertexId] * float2(gTiles.mapSize);
    const float2 world = gTiles.origin + out.at * gTiles.tileSize;
    out.position = float4(world * gSpriteView.scale + gSpriteView.offset, 0.0, 1.0);
    return out;
}

[shader("fragment")]
float4 tileFragment(TileOut input) : SV_Target {
    const float2 at = clamp(input.at, float2(0.0), float2(gTiles.mapSize) - 1e-3);
    const uint2 cell = uint2(at);
    const uint value = gMap[cell.y * gTiles.mapSize.x + cell.x];
    if (value == 0) discard;
    float2 inside = at - float2(cell);
    if ((value & 0x80000000u) != 0) inside.x = 1.0 - inside.x;
    if ((value & 0x40000000u) != 0) inside.y = 1.0 - inside.y;
    if ((value & 0x20000000u) != 0) inside = inside.yx;
    uint picture = (value & 0x1FFFFFFFu) - 1;
    for (uint i = 0; i < gTiles.animations; ++i) {
        if (float(picture) == gTiles.animation[i].x) {
            picture += uint(gTiles.animation[i].z);
            break;
        }
    }
    const float2 corner = gTiles.margin + float2(float(picture % gTiles.columns), float(picture / gTiles.columns)) * gTiles.pictureStep;
    // Half a texel inside: the neighbors in the texture must not shine through.
    const float2 uv = corner + clamp(inside * gTiles.pictureSize, gTiles.halfTexel, gTiles.pictureSize - gTiles.halfTexel);
    return gTileTexture.SampleLevel(gTileSampler, uv, 0) * gTiles.color;
}
