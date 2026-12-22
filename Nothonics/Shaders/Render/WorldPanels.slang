// Pictures on flat panels in the world, in the colors of the display: exposure is undone, as in DebugDraw.slang.
#include "Render/Bindings.slang"

[[vk::binding(0, 2)]] Texture2D<float4> gPicture; // premultiplied
[[vk::binding(1, 2)]] SamplerState gPictureSampler;
[[vk::binding(2, 2)]] StructuredBuffer<float> gPanelExposure;

struct PanelCorner {
    [[vk::location(0)]] float4 position : POSITION; // w: brightness
    [[vk::location(1)]] float4 previous : PREVIOUS;
    [[vk::location(2)]] float4 uv : TEXCOORD;
};

struct PanelOut {
    float4 position : SV_Position;
    float3 uvBrightness : TEXCOORD0;
    float4 current : CURRENT;
    float4 previous : PREVIOUS;
};

[shader("vertex")]
PanelOut panelVertex(PanelCorner v) {
    PanelOut out;
    out.position = mul(gFrame.viewProjection, float4(v.position.xyz, 1.0));
    out.uvBrightness = float3(v.uv.xy, v.position.w);
    out.current = mul(gFrame.unjitteredViewProjection, float4(v.position.xyz, 1.0));
    out.previous = mul(gFrame.previousViewProjection, float4(v.previous.xyz, 1.0));
    return out;
}

struct PanelTargets {
    float4 color : SV_Target0;
    float4 motion : SV_Target1; // a: whether it covers what is behind
};

[shader("fragment")]
PanelTargets panelFragment(PanelOut input) {
    const float4 picture = gPicture.Sample(gPictureSampler, input.uvBrightness.xy);
    const float exposure = max(gFrame.exposure.x * gPanelExposure[0], 1e-8);
    PanelTargets out;
    out.color = float4(picture.rgb * input.uvBrightness.z / exposure, picture.a);
    const float2 motion = (input.current.xy / input.current.w - input.previous.xy / input.previous.w) * float2(0.5, -0.5);
    out.motion = float4(motion, 0.0, picture.a > 0.5 ? 1.0 : 0.0);
    return out;
}
