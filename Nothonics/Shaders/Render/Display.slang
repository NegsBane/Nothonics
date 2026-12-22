// The last passes, on what the tonemapper made: FXAA or a plain copy to the target, and outlines of marked instances.
#include "Render/Common.slang"

[[vk::binding(0, 0)]] Texture2D<float4> gPicture; // display-referred, linear
[[vk::binding(1, 0)]] SamplerState gLinear;
[[vk::binding(2, 0)]] Texture2D<float> gMarkDepth; // outlines: depth of the marked instances alone
[[vk::binding(3, 0)]] Texture2D<float> gSceneDepth;
[[vk::binding(4, 0)]] ConstantBuffer<OutlineParams> gOutlines;

struct OutlineParams {
    float4 color[8];   // by style; a: opacity
    float4 options[8]; // width in pixels, opacity where hidden, opacity of the fill
};

struct DisplayOut {
    float4 position : SV_Position;
    float2 uv : UV;
};

[shader("vertex")]
DisplayOut displayVertex(uint vertexId : SV_VertexID) {
    const float2 p = float2(float((vertexId << 1) & 2), float(vertexId & 2));
    DisplayOut out;
    out.position = float4(p * 2.0 - 1.0, 0.0, 1.0);
    out.uv = float2(p.x, 1.0 - p.y);
    return out;
}

[shader("fragment")]
float4 copyFragment(DisplayOut input) : SV_Target { return float4(gPicture.SampleLevel(gLinear, input.uv, 0).rgb, 1.0); }

// --- FXAA: finds edges from the brightness of a pixel's neighbors, follows them to both ends, and shifts the pixel's
// sample across the edge by where it is along it (after Timothy Lottes, NVIDIA).

float brightness(float2 uv) { return sqrt(saturate(luminance(gPicture.SampleLevel(gLinear, uv, 0).rgb))); }

[shader("fragment")]
float4 fxaaFragment(DisplayOut input) : SV_Target {
    uint w, h;
    gPicture.GetDimensions(w, h);
    const float2 texel = 1.0 / float2(float(w), float(h));
    const float2 uv = input.uv;
    const float3 color = gPicture.SampleLevel(gLinear, uv, 0).rgb;
    const float center = sqrt(saturate(luminance(color)));
    const float n = brightness(uv + float2(0, -1) * texel), s = brightness(uv + float2(0, 1) * texel);
    const float e = brightness(uv + float2(1, 0) * texel), west = brightness(uv + float2(-1, 0) * texel);
    const float most = max(center, max(max(n, s), max(e, west)));
    const float least = min(center, min(min(n, s), min(e, west)));
    const float range = most - least;
    if (range < max(0.0312, most * 0.125)) return float4(color, 1.0);

    const float nw = brightness(uv + float2(-1, -1) * texel), ne = brightness(uv + float2(1, -1) * texel);
    const float sw = brightness(uv + float2(-1, 1) * texel), se = brightness(uv + float2(1, 1) * texel);
    const float alongX = abs(nw + ne - 2.0 * n) + 2.0 * abs(west + e - 2.0 * center) + abs(sw + se - 2.0 * s);
    const float alongY = abs(nw + sw - 2.0 * west) + 2.0 * abs(n + s - 2.0 * center) + abs(ne + se - 2.0 * e);
    const bool isHorizontal = alongY >= alongX; // the brightness changes most from row to row
    // Across the edge: towards the neighbor that differs most.
    const float before = isHorizontal ? n : west, after = isHorizontal ? s : e;
    const float gradientBefore = abs(before - center), gradientAfter = abs(after - center);
    const bool towardsBefore = gradientBefore >= gradientAfter;
    const float2 across = (isHorizontal ? float2(0.0, texel.y) : float2(texel.x, 0.0)) * (towardsBefore ? -1.0 : 1.0);
    const float threshold = max(gradientBefore, gradientAfter) * 0.25;

    // Along the edge, both ways, until the brightness between the two rows changes.
    const float2 along = isHorizontal ? float2(texel.x, 0.0) : float2(0.0, texel.y);
    const float2 start = uv + across * 0.5;
    const float edge = brightness(start);
    const float steps[10] = {1.0, 1.5, 2.0, 2.0, 2.0, 2.0, 2.0, 4.0, 8.0, 8.0};
    float distanceA = 0.0, distanceB = 0.0, endA = 0.0, endB = 0.0;
    bool doneA = false, doneB = false;
    for (uint i = 0; i < 10 && !(doneA && doneB); ++i) {
        if (!doneA) {
            distanceA += steps[i];
            endA = brightness(start - along * distanceA) - edge;
            doneA = abs(endA) >= threshold;
        }
        if (!doneB) {
            distanceB += steps[i];
            endB = brightness(start + along * distanceB) - edge;
            doneB = abs(endB) >= threshold;
        }
    }
    const bool nearerA = distanceA < distanceB;
    const float nearest = min(distanceA, distanceB), length = distanceA + distanceB;
    // Shift only if the nearer end changes the way this pixel is off the edge.
    const bool consistent = ((nearerA ? endA : endB) < 0.0) != (center < edge);
    const float edgeShift = consistent ? 0.5 - nearest / length : 0.0;
    // Single pixels: from their contrast with all neighbors.
    const float average = (2.0 * (n + s + e + west) + nw + ne + sw + se) / 12.0;
    const float contrast = smoothstep(0.0, 1.0, saturate(abs(average - center) / range));
    const float shift = max(edgeShift, contrast * contrast * 0.75);
    return float4(gPicture.SampleLevel(gLinear, uv + across * shift, 0).rgb, 1.0);
}

// --- Outlines -----------------------------------------------------------------------------------------
// gPicture holds the number of the outline style of the marked instance that is nearest at a pixel (r, in 255ths).

uint styleAt(int2 p) { return uint(gPicture.Load(int3(p, 0)).r * 255.0 + 0.5) & 7; }

[shader("fragment")]
float4 outlineFragment(DisplayOut input) : SV_Target {
    uint w, h, dw, dh;
    gPicture.GetDimensions(w, h);
    gSceneDepth.GetDimensions(dw, dh);
    const int2 size = int2(int(w), int(h));
    const int2 p = clamp(int2(input.uv * float2(size)), int2(0), size - 1);
    const uint own = styleAt(p);
    // The nearest pixel of an instance whose outline reaches here.
    float best = 1e9;
    uint style = 0;
    int2 from = p;
    if (own == 0) {
        for (int y = -5; y <= 5; ++y) {
            for (int x = -5; x <= 5; ++x) {
                const int2 q = p + int2(x, y);
                if (any(q < 0) || any(q >= size)) continue;
                const uint other = styleAt(q);
                if (other == 0) continue;
                const float d = length(float2(float(x), float(y)));
                if (d < best && d < gOutlines.options[other].x + 0.5) {
                    best = d;
                    style = other;
                    from = q;
                }
            }
        }
    }
    const uint shown = own != 0 ? own : style;
    if (shown == 0) discard;
    float alpha = own != 0 ? gOutlines.options[own].z : saturate(gOutlines.options[style].x + 0.5 - best);
    // Hidden behind something else: the scene is nearer (its picture may have another size and be shifted by a fraction of a pixel).
    const float mark = gMarkDepth.Load(int3(from, 0));
    const int2 at = int2((float2(from) + 0.5) / float2(size) * float2(float(dw), float(dh)));
    float scene = 1.0;
    for (int i = 0; i < 9; ++i) {
        const int2 q = clamp(at + int2(i % 3 - 1, i / 3 - 1), int2(0), int2(int(dw), int(dh)) - 1);
        scene = min(scene, gSceneDepth.Load(int3(q, 0)));
    }
    if (scene > mark * 1.02) alpha *= gOutlines.options[shown].y;
    return float4(gOutlines.color[shown].rgb, gOutlines.color[shown].a * alpha);
}
