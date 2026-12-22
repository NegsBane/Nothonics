// Instanced 2D shapes (filled circles and rectangles) in world units.
// Each instance expands to a quad; circles are cut out with an anti-aliased distance test.

static const uint kShapeRect = 0;
static const uint kShapeCircle = 1;

struct ShapeInstance {
    [[vk::location(0)]] float2 center : CENTER;
    [[vk::location(1)]] float2 halfSize : HALF_SIZE;
    [[vk::location(2)]] float4 color : COLOR; // linear RGB, straight alpha
    [[vk::location(3)]] uint kind : KIND;
};

// World position -> clip space: clip = world * scale + offset.
struct ViewParams {
    float2 scale;
    float2 offset;
};

[[vk::push_constant]] ConstantBuffer<ViewParams> gView;

struct VertexOutput {
    float4 position : SV_Position;
    float2 local : LOCAL; // position relative to the shape center, world units
    nointerpolation float4 color : COLOR;
    nointerpolation float2 halfSize : HALF_SIZE;
    nointerpolation uint kind : KIND;
};

static const float2 kCorners[6] = {
    float2(-1.0, -1.0), float2(1.0, -1.0), float2(1.0, 1.0),
    float2(-1.0, -1.0), float2(1.0, 1.0), float2(-1.0, 1.0),
};

[shader("vertex")]
VertexOutput vertexMain(ShapeInstance shape, uint vertexId : SV_VertexID) {
    const float2 local = kCorners[vertexId] * shape.halfSize;
    const float2 world = shape.center + local;

    VertexOutput output;
    output.position = float4(world * gView.scale + gView.offset, 0.0, 1.0);
    output.local = local;
    output.color = shape.color;
    output.halfSize = shape.halfSize;
    output.kind = shape.kind;
    return output;
}

[shader("fragment")]
float4 fragmentMain(VertexOutput input) : SV_Target {
    // The derivative is taken for every shape: WebGPU only allows it in uniform control flow.
    const float distance = length(input.local) - input.halfSize.x;
    const float pixel = max(fwidth(distance), 1e-6);
    float alpha = input.color.a;
    if (input.kind == kShapeCircle) alpha *= saturate(0.5 - distance / pixel);
    return float4(input.color.rgb, alpha);
}
