// Particles of ParticleEffects, simulated on the CPU: camera-facing or stretched quads, one instance each, and trails.
#include "Render/Lighting.slang"

struct EffectPush {
    float softness; // fades where the scene is this near behind (m)
    uint lit;       // by the sky and sun
    uint padding0;
    uint padding1;
};
[[vk::push_constant]] ConstantBuffer<EffectPush> gEffect;

[[vk::binding(0, 2)]] Texture2D<float4> gPicture;
[[vk::binding(1, 2)]] SamplerState gPictureSampler;
[[vk::binding(2, 2)]] Texture2D<float> gSceneDepth;

struct EffectQuad {
    [[vk::location(0)]] float4 positionSize : POSITION_SIZE;
    [[vk::location(1)]] float4 axisRotation : AXIS_ROTATION; // half the length of a streak, or zero; rotation of others
    [[vk::location(2)]] float4 uvRect : UV_RECT;
    [[vk::location(3)]] float4 color : COLOR;
};
struct TrailVertex {
    [[vk::location(0)]] float3 position : POSITION;
    [[vk::location(1)]] float2 uv : UV;
    [[vk::location(2)]] float4 color : COLOR;
};

struct EffectOut {
    float4 position : SV_Position;
    float2 uv : UV;
    float4 color : COLOR;
    float viewDepth : VIEW_DEPTH;
};

static const float2 kCorners[6] = {float2(-1, -1), float2(1, -1), float2(1, 1), float2(-1, -1), float2(1, 1), float2(-1, 1)};

EffectOut effectVertex(float3 world, float2 uv, float4 color) {
    EffectOut out;
    out.position = mul(gFrame.viewProjection, float4(world, 1.0));
    out.uv = uv;
    out.color = color;
    out.viewDepth = -mul(gFrame.view, float4(world, 1.0)).z;
    return out;
}

[shader("vertex")]
EffectOut quadVertex(EffectQuad quad, uint vertexId : SV_VertexID) {
    const float2 corner = kCorners[vertexId];
    const float3 center = quad.positionSize.xyz;
    const float halfSize = quad.positionSize.w * 0.5;
    const float2 uv = float2(lerp(quad.uvRect.x, quad.uvRect.z, corner.x * 0.5 + 0.5), lerp(quad.uvRect.w, quad.uvRect.y, corner.y * 0.5 + 0.5));
    const float3 right = gFrame.view[0].xyz, up = gFrame.view[1].xyz;
    float3 world;
    if (dot(quad.axisRotation.xyz, quad.axisRotation.xyz) > 1e-12) {
        // Along the axis, and as wide as it is, seen from the camera.
        const float3 axis = quad.axisRotation.xyz;
        const float3 across = cross(axis, center - gFrame.cameraPosition.xyz);
        const float size = length(across);
        const float3 side = size > 1e-9 ? across / size : right;
        world = center + side * (corner.x * halfSize) + (axis + normalize(axis) * halfSize) * corner.y;
    } else {
        const float s = sin(quad.axisRotation.w), c = cos(quad.axisRotation.w);
        const float2 turned = float2(corner.x * c - corner.y * s, corner.x * s + corner.y * c);
        world = center + (right * turned.x + up * turned.y) * halfSize;
    }
    return effectVertex(world, uv, quad.color);
}

[shader("vertex")]
EffectOut trailVertex(TrailVertex v) { return effectVertex(v.position, v.uv, v.color); }

struct EffectTargets {
    float4 color : SV_Target0;
    float2 motion : SV_Target1; // masked
};

EffectTargets shadeEffect(EffectOut input, bool additive) {
    const float4 picture = gPicture.Sample(gPictureSampler, input.uv);
    float alpha = input.color.a * picture.a;
    const float sceneDepth = gSceneDepth.Load(int3(int2(input.position.xy), 0));
    if (sceneDepth > 0.0 && gEffect.softness > 0.0) {
        alpha *= saturate((linearDepth(sceneDepth, gFrame.inverseProjection) - input.viewDepth) / gEffect.softness);
    }
    float3 rgb = input.color.rgb * picture.rgb;
    if (gEffect.lit != 0) {
        const float3 sun = gFrame.sunColor.rgb * gFrame.sunDirection.w * (0.25 / kPi);
        rgb *= irradianceSH(float3(0.0, 1.0, 0.0)) * gFrame.ambient.w + sun;
    }
    EffectTargets out;
    out.color = additive ? float4(rgb * alpha, 0.0) : float4(rgb, alpha);
    out.motion = float2(0.0);
    return out;
}

[shader("fragment")]
EffectTargets additiveFragment(EffectOut input) { return shadeEffect(input, true); }

[shader("fragment")]
EffectTargets alphaFragment(EffectOut input) { return shadeEffect(input, false); }
