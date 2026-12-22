// Debug drawing: lines and triangles in world space, and screen-space text quads, drawn over the
// scene in display-referred colors (exposure is undone so a color looks the same at any exposure).
#include "Render/Bindings.slang"

struct DebugVertex {
    [[vk::location(0)]] float4 position : POSITION; // w = 0: world position; w = 1: already in clip space (x, y, z)
    [[vk::location(1)]] float4 color : COLOR;
};

[[vk::binding(0, 2)]] StructuredBuffer<float> gDebugExposure;

struct DebugOut {
    float4 position : SV_Position;
    float4 color : COLOR;
};

[shader("vertex")]
DebugOut debugVertex(DebugVertex v) {
    DebugOut out;
    out.position = v.position.w == 0.0 ? mul(gFrame.viewProjection, float4(v.position.xyz, 1.0)) : float4(v.position.xyz, 1.0);
    out.color = v.color;
    return out;
}

struct DebugTargets {
    float4 color : SV_Target0;
    float2 motion : SV_Target1; // masked
};

[shader("fragment")]
DebugTargets debugFragment(DebugOut input) {
    const float exposure = max(gFrame.exposure.x * gDebugExposure[0], 1e-8);
    DebugTargets out;
    // A display value of 1 maps to about 1 after tonemapping when divided by the exposure.
    out.color = float4(input.color.rgb / exposure, input.color.a);
    out.motion = float2(0.0);
    return out;
}
