// 2D lights: a rectangle around each adds its light to a picture, and the target is multiplied by that.

struct LightView {
    float2 scale;
    float2 offset;
};
[[vk::push_constant]] ConstantBuffer<LightView> gView;
[[vk::binding(0, 0)]] StructuredBuffer<float> gShadows; // by row and angle: how far the light gets
[[vk::binding(0, 0)]] Texture2D<float4> gLight;
[[vk::binding(1, 0)]] SamplerState gLightSampler;

static const uint kAngles = 512; // must match kShadowAngles2D
static const float kPi = 3.14159265358979;

struct LightInstance {
    [[vk::location(0)]] float4 positionRadius : POSITION_RADIUS; // position, radius, falloff
    [[vk::location(1)]] float4 color : COLOR;                    // a: size of the lamp
    [[vk::location(2)]] float4 cone : CONE;                      // direction, cosine of the edge, and where it starts to fade
    [[vk::location(3)]] float4 shadow : SHADOW;                  // row, or -1
};

struct LightOut {
    float4 position : SV_Position;
    float2 offset : OFFSET; // from the lamp
    float4 positionRadius : POSITION_RADIUS;
    float4 color : COLOR;
    float4 cone : CONE;
    float row : ROW;
};

static const float2 kCorners[6] = {float2(-1, -1), float2(1, -1), float2(1, 1), float2(-1, -1), float2(1, 1), float2(-1, 1)};

[shader("vertex")]
LightOut lightVertex(LightInstance light, uint vertexId : SV_VertexID) {
    LightOut out;
    out.offset = kCorners[vertexId] * light.positionRadius.z;
    out.position = float4((light.positionRadius.xy + out.offset) * gView.scale + gView.offset, 0.0, 1.0);
    out.positionRadius = light.positionRadius;
    out.color = light.color;
    out.cone = light.cone;
    out.row = light.shadow.x;
    return out;
}

float reach(uint row, int angle) { return gShadows[row * kAngles + uint(angle + int(kAngles) * 2) % kAngles]; }

float lit(uint row, float2 offset, float distance, float size) {
    const float at = (atan2(offset.y, offset.x) + kPi) / (2.0 * kPi) * float(kAngles) - 0.5;
    const float perAngle = float(kAngles) / (2.0 * kPi);
    // What is in the way of a part of the lamp, and how near it is, tell how wide the edge of the shadow is.
    const float search = max(size / max(distance * 0.5, 1e-3) * perAngle, 1.0);
    float nearest = distance;
    for (int i = -3; i <= 3; ++i) nearest = min(nearest, reach(row, int(round(at + float(i) / 3.0 * search))));
    if (nearest >= distance) return 1.0;
    const float width = max(size * (distance - nearest) / max(distance * nearest, 1e-4) * perAngle, 0.75);
    float sum = 0.0;
    for (int i = 0; i < 16; ++i) {
        const float a = at + (float(i) + 0.5) / 8.0 * width - width;
        const float b = floor(a);
        // Between two angles: the visibility of both, not their distances.
        const float first = reach(row, int(b)) >= distance ? 1.0 : 0.0, second = reach(row, int(b) + 1) >= distance ? 1.0 : 0.0;
        sum += lerp(first, second, a - b);
    }
    return sum / 16.0;
}

[shader("fragment")]
float4 lightFragment(LightOut input) : SV_Target {
    const float radius = input.positionRadius.z;
    const float distance = length(input.offset);
    if (distance >= radius) discard;
    const float2 direction = input.offset / max(distance, 1e-5);
    const float inside = 1.0 - distance / radius;
    float strength = pow(inside * inside * (3.0 - 2.0 * inside), input.positionRadius.w);
    strength *= smoothstep(input.cone.z, input.cone.w, dot(direction, input.cone.xy));
    if (input.row >= 0.0 && strength > 0.0) strength *= lit(uint(input.row + 0.5), input.offset, distance, input.color.a);
    return float4(input.color.rgb * strength, 0.0);
}

struct ApplyOut {
    float4 position : SV_Position;
    float2 uv : UV;
};

[shader("vertex")]
ApplyOut applyVertex(uint vertexId : SV_VertexID) {
    const float2 p = float2(float((vertexId << 1) & 2), float(vertexId & 2));
    ApplyOut out;
    out.position = float4(p * 2.0 - 1.0, 0.0, 1.0);
    out.uv = float2(p.x, 1.0 - p.y);
    return out;
}

[shader("fragment")]
float4 applyFragment(ApplyOut input) : SV_Target {
    return float4(saturate(gLight.SampleLevel(gLightSampler, input.uv, 0).rgb * 0.5), 1.0); // the blending doubles it
}
