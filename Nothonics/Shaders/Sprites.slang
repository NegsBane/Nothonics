// Batched 2D sprites: one instance per sprite, one draw per run of sprites sharing a texture.
// Each instance expands to a rotated quad around its origin.

struct SpriteInstance {
    [[vk::location(0)]] float4 positionSize : POSITION_SIZE;     // position xy, size xy (world units or pixels)
    [[vk::location(1)]] float4 originRotation : ORIGIN_ROTATION; // origin within the sprite (0..1), rotation (radians), 0
    [[vk::location(2)]] float4 uvRect : UV_RECT;                 // u0, v0, u1, v1
    [[vk::location(3)]] float4 color : COLOR;                    // linear tint, straight alpha
};

struct SpriteView {
    float2 scale;  // world -> clip: clip = world * scale + offset
    float2 offset;
};
[[vk::push_constant]] ConstantBuffer<SpriteView> gSpriteView;

[[vk::binding(0, 0)]] Texture2D<float4> gSpriteTexture;
[[vk::binding(1, 0)]] SamplerState gSpriteSampler;

struct SpriteOut {
    float4 position : SV_Position;
    float2 uv : UV;
    float4 color : COLOR;
};

static const float2 kSpriteCorners[6] = {float2(0, 0), float2(1, 0), float2(1, 1), float2(0, 0), float2(1, 1), float2(0, 1)};

[shader("vertex")]
SpriteOut spriteVertex(SpriteInstance sprite, uint vertexId : SV_VertexID) {
    const float2 corner = kSpriteCorners[vertexId];
    const float2 local = (corner - sprite.originRotation.xy) * sprite.positionSize.zw;
    const float c = cos(sprite.originRotation.z);
    const float s = sin(sprite.originRotation.z);
    const float2 world = sprite.positionSize.xy + float2(local.x * c - local.y * s, local.x * s + local.y * c);
    SpriteOut out;
    out.position = float4(world * gSpriteView.scale + gSpriteView.offset, 0.0, 1.0);
    // v grows downward in the texture; corner.y grows along the sprite's +y.
    out.uv = float2(lerp(sprite.uvRect.x, sprite.uvRect.z, corner.x), lerp(sprite.uvRect.w, sprite.uvRect.y, corner.y));
    out.color = sprite.color;
    return out;
}

[shader("fragment")]
float4 spriteFragment(SpriteOut input) : SV_Target {
    return gSpriteTexture.Sample(gSpriteSampler, input.uv) * input.color;
}
