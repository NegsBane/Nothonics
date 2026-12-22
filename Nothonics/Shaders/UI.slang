// User interface: one instance per rectangle, line, glyph or image, in pixels with y down.

static const uint kShape = 0;    // rounded rectangle with gradient, border and soft edge
static const uint kLine = 1;     // with round ends
static const uint kGlyph = 2;    // coverage from the atlas
static const uint kDistance = 3; // signed distance from the atlas
static const uint kImage = 4;

struct Quad {
    [[vk::location(0)]] float4 rect : RECT;     // left, top, right, bottom; lines: from, to
    [[vk::location(1)]] float4 uv : UV_RECT;    // glyphs: in atlas pixels
    [[vk::location(2)]] float4 shape : SHAPE;   // corner radius or half the line's width, border width, softness, distance scale
    [[vk::location(3)]] uint4 colors : COLORS;  // sRGB 8 bit: top, bottom, border; the kind
};

struct View {
    float2 scale; // pixels -> clip
    float2 offset;
    uint outputSpace; // 0 sRGB (the target encodes), 1 HDR10 PQ, 2 scRGB linear
    float paperWhite; // HDR: nits of white
};
[[vk::push_constant]] ConstantBuffer<View> gView;

[[vk::binding(0, 0)]] Texture2D<float4> gAtlas;
[[vk::binding(1, 0)]] SamplerState gAtlasSampler;
[[vk::binding(0, 1)]] Texture2D<float4> gImage;
[[vk::binding(1, 1)]] SamplerState gImageSampler;

struct Vertex {
    float4 position : SV_Position;
    float2 local : LOCAL; // pixels from the middle; lines: along and across
    float2 uv : UV;
    nointerpolation float2 halfSize : HALF_SIZE;
    nointerpolation float4 shape : SHAPE;
    nointerpolation float4 top : TOP;
    nointerpolation float4 bottom : BOTTOM;
    nointerpolation float4 border : BORDER;
    nointerpolation uint kind : KIND;
};

float4 unpackColor(uint c) {
    const float4 s = float4(c & 255, (c >> 8) & 255, (c >> 16) & 255, c >> 24) / 255.0;
    const float3 low = s.rgb / 12.92, high = pow((s.rgb + 0.055) / 1.055, 2.4);
    return float4(select(s.rgb <= 0.04045, low, high), s.a);
}

static const float2 kCorners[6] = {float2(-1, -1), float2(1, -1), float2(1, 1), float2(-1, -1), float2(1, 1), float2(-1, 1)};

[shader("vertex")]
Vertex uiVertex(Quad quad, uint vertexId : SV_VertexID) {
    const float2 corner = kCorners[vertexId];
    Vertex out;
    out.kind = quad.colors.w;
    out.shape = quad.shape;
    out.top = unpackColor(quad.colors.x);
    out.bottom = unpackColor(quad.colors.y);
    out.border = unpackColor(quad.colors.z);
    const float2 middle = (quad.rect.xy + quad.rect.zw) * 0.5;
    float2 position;
    if (out.kind == kLine) {
        const float2 along = quad.rect.zw - quad.rect.xy;
        const float size = length(along);
        const float2 x = size > 1e-4 ? along / size : float2(1, 0);
        out.halfSize = float2(size * 0.5, 0);
        out.local = corner * (float2(size * 0.5, 0) + quad.shape.x + 1.0);
        position = middle + x * out.local.x + float2(-x.y, x.x) * out.local.y;
        out.uv = 0;
    } else {
        out.halfSize = (quad.rect.zw - quad.rect.xy) * 0.5;
        // Room for the smooth edge
        const float margin = out.kind == kShape || out.kind == kImage ? 1.0 + quad.shape.z : 0.0;
        out.local = corner * (out.halfSize + margin);
        position = middle + out.local;
        const float2 t = out.local / max(out.halfSize, 1e-4) * 0.5 + 0.5;
        out.uv = lerp(quad.uv.xy, quad.uv.zw, t);
    }
    out.position = float4(position * gView.scale + gView.offset, 0.0, 1.0);
    return out;
}

float2 atlasSize() {
    uint width, height;
    gAtlas.GetDimensions(width, height);
    return float2(width, height);
}

float roundedBox(float2 p, float2 halfSize, float radius) {
    const float2 q = abs(p) - halfSize + radius;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - radius;
}

float3 pqEncode(float3 nits) {
    const float m1 = 0.1593017578125, m2 = 78.84375, c1 = 0.8359375, c2 = 18.8515625, c3 = 18.6875;
    const float3 y = pow(saturate(nits / 10000.0), m1);
    return pow((c1 + c2 * y) / (1.0 + c3 * y), m2);
}

// For the target: see View::outputSpace.
float4 encode(float4 color) {
    if (gView.outputSpace == 1) {
        const float3x3 toRec2020 = {0.6274, 0.3293, 0.0433, 0.0691, 0.9195, 0.0114, 0.0164, 0.0880, 0.8956};
        color.rgb = pqEncode(mul(toRec2020, color.rgb) * gView.paperWhite);
    } else if (gView.outputSpace == 2) {
        color.rgb *= gView.paperWhite / 80.0;
    }
    return color;
}

// (Handing `input` to a function makes Slang write WGSL that browsers refuse.)
[shader("fragment")]
float4 uiFragment(Vertex input) : SV_Target {
    // Sampled for every kind: WebGPU wants derivatives in uniform control flow.
    const float4 image = gImage.Sample(gImageSampler, input.uv);
    const float atlas = gAtlas.SampleLevel(gAtlasSampler, input.uv / atlasSize(), 0).r;
    float4 color = input.top;
    if (input.kind == kGlyph || input.kind == kDistance) {
        float cover = atlas;
        if (input.kind == kDistance) cover = saturate((atlas - 0.5) * input.shape.w + 0.5);
        // Blending is in linear light, which makes light text look bolder than dark text: even that out.
        const float light = dot(color.rgb, float3(0.2126, 0.7152, 0.0722));
        color.a *= pow(cover, lerp(0.85, 1.35, sqrt(light)));
        return encode(color);
    }
    if (input.kind == kLine) {
        const float d = length(float2(max(abs(input.local.x) - input.halfSize.x, 0.0), input.local.y)) - input.shape.x;
        // Lines thinner than a pixel get paler instead
        color.a *= min(saturate(0.5 - d), input.shape.x * 2.0);
        return encode(color);
    }
    const float distance = roundedBox(input.local, input.halfSize, min(input.shape.x, min(input.halfSize.x, input.halfSize.y)));
    const float softness = input.shape.z;
    const float inside = softness > 0.0 ? 1.0 - smoothstep(-softness, softness, distance) : saturate(0.5 - distance);
    if (input.kind == kImage) {
        color *= image;
    } else {
        color = lerp(input.top, input.bottom, saturate(input.local.y / max(input.halfSize.y * 2.0, 1e-4) + 0.5));
        if (input.shape.y > 0.0) {
            const float edge = saturate(distance + input.shape.y + 0.5) * input.border.a; // over the filling
            const float alpha = edge + color.a * (1.0 - edge);
            color = float4((input.border.rgb * edge + color.rgb * color.a * (1.0 - edge)) / max(alpha, 1e-4), alpha);
        }
    }
    color.a *= inside;
    return encode(color);
}
