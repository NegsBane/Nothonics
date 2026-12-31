// Post-processing: auto exposure, bloom, temporal anti-aliasing and upscaling, depth of field,
// motion blur, tonemapping and color grading, and output encoding (sRGB, HDR10 PQ, scRGB).
#include "Render/Common.slang"

[[vk::binding(0, 0)]] ConstantBuffer<FrameConstants> gFrame;
[[vk::binding(1, 0)]] SamplerState gLinear;
[[vk::binding(2, 0)]] SamplerState gPoint;

// --- Fullscreen triangle -----------------------------------------------------------------------------

struct FullscreenOut {
    float4 position : SV_Position;
    float2 uv : UV;
};

[shader("vertex")]
FullscreenOut fullscreenVertex(uint vertexId : SV_VertexID) {
    const float2 p = float2(float((vertexId << 1) & 2), float(vertexId & 2));
    FullscreenOut out;
    out.position = float4(p * 2.0 - 1.0, 0.0, 1.0);
    out.uv = float2(p.x, 1.0 - p.y);
    return out;
}

// --- Tonemapping and grading -----------------------------------------------------------------------

struct TonemapParams {
    uint operatorKind;  // 0 ACES (fitted), 1 AgX, 2 Khronos PBR Neutral, 3 none (clamp), 4 flat
    uint outputSpace;   // 0 sRGB (the target encodes), 1 HDR10 PQ, 2 scRGB linear
    float paperWhite;   // HDR: nits of diffuse white
    float maxNits;      // HDR: display peak
    float saturation;
    float contrast;
    float vignette;
    uint gradingLut;    // 1 when a 3D LUT is bound
    float4 lift;        // shadows (rgb)
    float4 gamma;       // midtones (rgb)
    float4 gain;        // highlights (rgb)
    float filmGrain;
    float bloomStrength;
    float chromaticAberration;
    uint debugView;     // 0 off
};
[[vk::binding(3, 0)]] ConstantBuffer<TonemapParams> gTonemap;
[[vk::binding(4, 0)]] Texture2D<float4> gHdr;
[[vk::binding(5, 0)]] Texture2D<float4> gBloom;
[[vk::binding(6, 0)]] Texture3D<float4> gGradingLut;
[[vk::binding(7, 0)]] StructuredBuffer<float> gExposure; // [0] the exposure multiplier from auto exposure (or 1)

float3 acesFitted(float3 x) {
    // Narkowicz's fit of the ACES RRT+ODT (sRGB, 1000-nit-ish shoulder), which he gives away under CC0.
    const float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
    return saturate((x * (a * x + b)) / (x * (c * x + d) + e));
}

float3 agxContrast(float3 x) {
    // Polynomial fit of the AgX base contrast curve. This and agx() are after "Minimal AgX Implementation", copyright (c)
    // 2024 Missing Deadlines (Benjamin Wrensch), MIT License: see THIRD_PARTY_NOTICES.txt.
    const float3 x2 = x * x;
    const float3 x4 = x2 * x2;
    return 15.5 * x4 * x2 - 40.14 * x4 * x + 31.96 * x4 - 6.868 * x2 * x + 0.4298 * x2 + 0.1191 * x - 0.00232;
}

float3 agx(float3 color) {
    const float3x3 inset = float3x3(0.842479062253094, 0.0423282422610123, 0.0423756549057051,
                                    0.0784335999999992, 0.878468636469772, 0.0784336,
                                    0.0792237451477643, 0.0791661274605434, 0.879142973793104);
    const float3x3 outset = float3x3(1.19687900512017, -0.0528968517574562, -0.0529716355144438,
                                     -0.0980208811401368, 1.15190312990417, -0.0980434501171241,
                                     -0.0990297440797205, -0.0989611768448433, 1.15107367264116);
    const float minEv = -12.47393, maxEv = 4.026069;
    float3 c = mul(color, inset);
    c = clamp(log2(max(c, 1e-10)), minEv, maxEv);
    c = (c - minEv) / (maxEv - minEv);
    c = agxContrast(c);
    c = mul(c, outset);
    return saturate(pow(max(c, 0.0), 2.2)); // back to linear
}

// Copyright 2024 The Khronos Group, Inc., Apache License 2.0: see THIRD_PARTY_NOTICES.txt. Translated from GLSL.
float3 pbrNeutral(float3 color) {
    const float startCompression = 0.8 - 0.04;
    const float desaturation = 0.15;
    const float x = min(color.r, min(color.g, color.b));
    const float offset = x < 0.08 ? x - 6.25 * x * x : 0.04;
    color -= offset;
    const float peak = max(color.r, max(color.g, color.b));
    if (peak < startCompression) return color;
    const float d = 1.0 - startCompression;
    const float newPeak = 1.0 - d * d / (peak + d - startCompression);
    color *= newPeak / peak;
    const float g = 1.0 - 1.0 / (desaturation * (peak - newPeak) + 1.0);
    return lerp(color, float3(newPeak), g);
}

// Colors as they are up to 0.8; above, the brightest channel nears 1 and the others keep their share of it, less so the
// brighter it is.
float3 flatTone(float3 color) {
    const float start = 0.8, peak = max(color.r, max(color.g, color.b));
    if (peak <= start) return color;
    const float mapped = 1.0 - (1.0 - start) * exp(-(peak - start) / (1.0 - start));
    return lerp(color * (mapped / peak), float3(mapped), saturate((peak - 1.0) * 0.12));
}

float3 pqEncode(float3 nits) {
    const float m1 = 0.1593017578125, m2 = 78.84375, c1 = 0.8359375, c2 = 18.8515625, c3 = 18.6875;
    const float3 y = pow(saturate(nits / 10000.0), m1);
    return pow((c1 + c2 * y) / (1.0 + c3 * y), m2);
}

float3 rec709ToRec2020(float3 c) {
    const float3x3 m = float3x3(0.6274040, 0.3292820, 0.0433136, 0.0690970, 0.9195400, 0.0113612, 0.0163916, 0.0880132, 0.8955950);
    return mul(m, c);
}

float3 grade(float3 c) {
    // Lift / gamma / gain (ASC CDL-like), then saturation and contrast around mid grey.
    c = pow(max(c * gTonemap.gain.rgb + gTonemap.lift.rgb * (1.0 - c), 0.0), 1.0 / max(gTonemap.gamma.rgb, 1e-3));
    const float l = luminance(c);
    c = lerp(float3(l), c, gTonemap.saturation);
    c = (c - 0.18) * gTonemap.contrast + 0.18;
    return max(c, 0.0);
}

[shader("fragment")]
float4 tonemapFragment(FullscreenOut input) : SV_Target {
    float2 uv = input.uv;
    float3 hdr;
    if (gTonemap.chromaticAberration > 0.0) {
        const float2 d = (uv - 0.5) * gTonemap.chromaticAberration * 0.01;
        hdr = float3(gHdr.SampleLevel(gLinear, uv + d, 0).r, gHdr.SampleLevel(gLinear, uv, 0).g, gHdr.SampleLevel(gLinear, uv - d, 0).b);
    } else {
        hdr = gHdr.SampleLevel(gPoint, uv, 0).rgb;
    }
    if (gTonemap.bloomStrength > 0.0) hdr = lerp(hdr, gBloom.SampleLevel(gLinear, uv, 0).rgb, gTonemap.bloomStrength);
    const float exposure = gFrame.exposure.x * gExposure[0];
    float3 color = hdr * exposure;
    if (gTonemap.vignette > 0.0) {
        const float2 v = (uv - 0.5) * 2.0;
        color *= saturate(1.0 - dot(v, v) * gTonemap.vignette * 0.25);
    }
    color = grade(color);

    float3 mapped;
    if (gTonemap.outputSpace == 0) {
        switch (gTonemap.operatorKind) {
        case 0: mapped = acesFitted(color); break;
        case 1: mapped = agx(color); break;
        case 2: mapped = saturate(pbrNeutral(color)); break;
        case 4: mapped = saturate(flatTone(color)); break;
        default: mapped = saturate(color); break;
        }
        if (gTonemap.gradingLut != 0) {
            uint w, h, d;
            gGradingLut.GetDimensions(w, h, d);
            const float scale = (float(w) - 1.0) / float(w);
            const float offset = 0.5 / float(w);
            mapped = gGradingLut.SampleLevel(gLinear, linearToSrgb(mapped) * scale + offset, 0).rgb;
            mapped = srgbToLinear(mapped);
        }
        if (gTonemap.filmGrain > 0.0) {
            const float noise = random01(uint(input.position.x) * 1973 + uint(input.position.y) * 9277 + gFrame.frameIndex * 26699) - 0.5;
            mapped = saturate(mapped + noise * gTonemap.filmGrain * 0.05);
        }
        return float4(mapped, 1.0); // the sRGB target encodes
    }
    if (gTonemap.outputSpace == 3) return float4(hdr, 1.0); // raw scene radiance (reflection probe captures)
    // HDR: a gentle shoulder at the display peak, then PQ (Rec.2020) or scRGB (80-nit units).
    const float3 nits = color * gTonemap.paperWhite;
    const float3 shoulder = nits / (1.0 + nits / max(gTonemap.maxNits, 1.0));
    if (gTonemap.outputSpace == 1) return float4(pqEncode(rec709ToRec2020(shoulder)), 1.0);
    return float4(shoulder / 80.0, 1.0);
}

// =====================================================================================================
// Compute post-processing on HDR (before tonemapping). Bindings of these passes:
[[vk::binding(8, 0)]] Texture2D<float4> gInputA;
[[vk::binding(9, 0)]] Texture2D<float4> gInputB;
[[vk::binding(10, 0)]] Texture2D<float> gDepthInput;

// Depth is unfilterable (and WebGPU forbids sampling it with a filtering sampler): load the nearest texel.
float loadDepth(float2 uv) {
    uint w, h;
    gDepthInput.GetDimensions(w, h);
    const int2 p = clamp(int2(uv * float2(w, h)), int2(0), int2(int(w) - 1, int(h) - 1));
    return gDepthInput.Load(int3(p, 0));
}
[[vk::binding(11, 0)]] [format("rgba16f")] WTexture2D<float4> gOutput;
[[vk::binding(12, 0)]] RWStructuredBuffer<Atomic<uint>> gHistogram; // 256 bins
[[vk::binding(13, 0)]] RWStructuredBuffer<float> gExposureOut; // [0] exposure multiplier, [1] average luminance

struct PostPush {
    float4 params;  // pass-specific
    float4 params2;
    uint2 size;     // output size
    uint mode;
    uint padding;
};
[[vk::push_constant]] ConstantBuffer<PostPush> gPost;

static const float kMinLogLum = -10.0;
static const float kLogLumRange = 22.0;

// --- Auto exposure: a log-luminance histogram, then an adapted average --------------------------------

[shader("compute")]
[numthreads(16, 16, 1)]
void luminanceHistogram(uint3 id : SV_DispatchThreadID) {
    // size: how many pixels are measured across and down; mode: every which one; params.xy: the first
    if (all(id.xy < gPost.size)) {
        const float l = luminance(gInputA.Load(int3(id.xy * max(gPost.mode, 1) + uint2(gPost.params.xy), 0)).rgb);
        if (l > 1e-5) {
            const uint bin = uint(clamp((log2(l) - kMinLogLum) / kLogLumRange, 0.0, 1.0) * 254.0 + 1.0);
            gHistogram[bin].add(1);
        }
    }
}

groupshared float gWeighted[256];
groupshared float gCounted[256];

// params: x compensation EV, y how fast it follows a brighter picture (1/s), z delta time, w min EV;
// params2: x max EV, y how fast it follows a darker picture (1/s), z how much a bright part counts beyond its share,
// w stops that the picture may be off before the exposure follows
[shader("compute")]
[numthreads(256, 1, 1)]
void averageExposure(uint3 id : SV_GroupThreadID) {
    const uint i = id.x;
    const uint count = gHistogram[i].load();
    gWeighted[i] = float(count) * float(i);
    gCounted[i] = float(count);
    gHistogram[i].store(0); // ready for the next frame
    GroupMemoryBarrierWithGroupSync();
    for (uint stride = 128; stride > 0; stride >>= 1) {
        if (i < stride) gWeighted[i] += gWeighted[i + stride];
        GroupMemoryBarrierWithGroupSync();
    }
    if (i == 0) {
        const float pixels = float(gPost.size.x * gPost.size.y);
        const float zero = float(count); // bin 0: black pixels
        const float meanBin = gWeighted[0] / max(pixels - zero, 1.0);
        const float logLum = (meanBin - 1.0) / 254.0 * kLogLumRange + kMinLogLum;
        const float average = exp2(logLum);
        // The average above is one of stops: a door to the day in a dark room, a tenth of the picture, hardly moves it,
        // though it is all that an eye would see. The average of the light itself says how much brighter the bright part
        // is: where the two are more than a stop apart, the exposure goes some of the way to the bright part. The
        // brightest fiftieth of the picture is left out: flames, sparks, the sun on metal.
        const float most = 0.98 * max(pixels - zero, 1.0);
        float kept = 0.0, light = 0.0;
        for (uint b = 1; b < 256 && kept < most; ++b) {
            const float some = min(gCounted[b], most - kept);
            kept += some;
            light += some * exp2((float(b) - 1.0) / 254.0 * kLogLumRange + kMinLogLum);
        }
        const float contrast = max(log2(max(light / max(kept, 1.0), 1e-9) / max(average, 1e-9)), 0.0);
        const float metered = log2(average * 100.0 / 12.5) + gPost.params2.z * clamp(contrast - 1.0, 0.0, 3.0);
        // EV100 from the average luminance (calibration K = 12.5), clamped and compensated.
        const float ev100 = clamp(metered, gPost.params.w, gPost.params2.x) - gPost.params.x;
        // Like an eye, and in stops: a multiplier that goes evenly from a dark room's to a sunny day's, a thousand times
        // smaller, is still far too large after most of the way. Fast to a brighter picture, slowly to a darker one. What
        // is more than a stop off comes faster, as a pupil moves: nothing stays white or black for long.
        const float previous = gExposureOut[0];
        float ev = ev100;
        if (previous > 0.0) {
            const float before = -log2(1.2 * previous);
            const float rate = (ev100 > before ? gPost.params.y : gPost.params2.y) * (1.0 + 0.5 * max(abs(ev100 - before) - 1.0, 0.0));
            ev = before + (ev100 - before) * (1.0 - exp(-gPost.params.z * rate));
            // It rests while it is nearly right, and once it moves it goes all the way
            if (gPost.params2.w > 0.0) {
                const float off = abs(ev100 - before);
                const bool follows = gExposureOut[3] > 0.0 ? off > 0.03 : off > gPost.params2.w;
                if (!follows) ev = before;
                gExposureOut[3] = follows ? 1.0 : 0.0;
            }
        }
        gExposureOut[0] = 1.0 / (1.2 * exp2(ev));
        gExposureOut[1] = average;
        gExposureOut[2] = contrast;
    }
}

// --- Bloom: a 13-tap downsample chain, then a tent-filtered upsample ----------------------------------

[shader("compute")]
[numthreads(8, 8, 1)]
void bloomDownsample(uint3 id : SV_DispatchThreadID) {
    if (any(id.xy >= gPost.size)) return;
    const float2 texel = 1.0 / float2(gPost.size * 2);
    const float2 uv = (float2(id.xy) + 0.5) / float2(gPost.size);
    float3 a = gInputA.SampleLevel(gLinear, uv + texel * float2(-2, -2), 0).rgb;
    float3 b = gInputA.SampleLevel(gLinear, uv + texel * float2(0, -2), 0).rgb;
    float3 c = gInputA.SampleLevel(gLinear, uv + texel * float2(2, -2), 0).rgb;
    float3 d = gInputA.SampleLevel(gLinear, uv + texel * float2(-2, 0), 0).rgb;
    float3 e = gInputA.SampleLevel(gLinear, uv, 0).rgb;
    float3 f = gInputA.SampleLevel(gLinear, uv + texel * float2(2, 0), 0).rgb;
    float3 g = gInputA.SampleLevel(gLinear, uv + texel * float2(-2, 2), 0).rgb;
    float3 h = gInputA.SampleLevel(gLinear, uv + texel * float2(0, 2), 0).rgb;
    float3 i = gInputA.SampleLevel(gLinear, uv + texel * float2(2, 2), 0).rgb;
    float3 j = gInputA.SampleLevel(gLinear, uv + texel * float2(-1, -1), 0).rgb;
    float3 k = gInputA.SampleLevel(gLinear, uv + texel * float2(1, -1), 0).rgb;
    float3 l = gInputA.SampleLevel(gLinear, uv + texel * float2(-1, 1), 0).rgb;
    float3 m = gInputA.SampleLevel(gLinear, uv + texel * float2(1, 1), 0).rgb;
    float3 color = e * 0.125 + (a + c + g + i) * 0.03125 + (b + d + f + h) * 0.0625 + (j + k + l + m) * 0.125;
    // The first level limits fireflies (Karis average of luminance).
    if (gPost.mode == 1) color /= 1.0 + luminance(color) * gFrame.exposure.x;
    gOutput.Store(id.xy, float4(max(color, 0.0), 1.0));
}

// Upsample the coarser level (B) with a 3x3 tent and add this level (A).
[shader("compute")]
[numthreads(8, 8, 1)]
void bloomUpsample(uint3 id : SV_DispatchThreadID) {
    if (any(id.xy >= gPost.size)) return;
    const float2 uv = (float2(id.xy) + 0.5) / float2(gPost.size);
    const float2 r = gPost.params.x / float2(gPost.size);
    float3 sum = gInputB.SampleLevel(gLinear, uv, 0).rgb * 4.0;
    sum += (gInputB.SampleLevel(gLinear, uv + float2(-r.x, 0), 0).rgb + gInputB.SampleLevel(gLinear, uv + float2(r.x, 0), 0).rgb +
            gInputB.SampleLevel(gLinear, uv + float2(0, -r.y), 0).rgb + gInputB.SampleLevel(gLinear, uv + float2(0, r.y), 0).rgb) * 2.0;
    sum += gInputB.SampleLevel(gLinear, uv + float2(-r.x, -r.y), 0).rgb + gInputB.SampleLevel(gLinear, uv + float2(r.x, -r.y), 0).rgb +
           gInputB.SampleLevel(gLinear, uv + float2(-r.x, r.y), 0).rgb + gInputB.SampleLevel(gLinear, uv + float2(r.x, r.y), 0).rgb;
    const float3 color = gInputA.SampleLevel(gLinear, uv, 0).rgb + sum / 16.0;
    gOutput.Store(id.xy, float4(color, 1.0));
}

// --- Temporal anti-aliasing and upscaling ----------------------------------------------------------
// A: current (render resolution), B: history (output resolution), depth: render resolution.
// params: x = blend of the current frame, y = render/output scale; motion vectors in params2 binding.
[[vk::binding(14, 0)]] Texture2D<float4> gMotion;

float3 toYCoCg(float3 c) { return float3(dot(c, float3(0.25, 0.5, 0.25)), dot(c, float3(0.5, 0.0, -0.5)), dot(c, float3(-0.25, 0.5, -0.25))); }
float3 fromYCoCg(float3 c) { return float3(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z); }

// Catmull-Rom history sample (5 bilinear taps).
float3 sampleHistory(float2 uv, float2 size) {
    const float2 position = uv * size;
    const float2 center = floor(position - 0.5) + 0.5;
    const float2 f = position - center;
    const float2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
    const float2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    const float2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
    const float2 w3 = f * f * (-0.5 + 0.5 * f);
    const float2 w12 = w1 + w2;
    const float2 tc12 = (center + w2 / w12) / size;
    const float2 tc0 = (center - 1.0) / size;
    const float2 tc3 = (center + 2.0) / size;
    float3 result = gInputB.SampleLevel(gLinear, float2(tc12.x, tc0.y), 0).rgb * (w12.x * w0.y);
    result += gInputB.SampleLevel(gLinear, float2(tc0.x, tc12.y), 0).rgb * (w0.x * w12.y);
    result += gInputB.SampleLevel(gLinear, tc12, 0).rgb * (w12.x * w12.y);
    result += gInputB.SampleLevel(gLinear, float2(tc3.x, tc12.y), 0).rgb * (w3.x * w12.y);
    result += gInputB.SampleLevel(gLinear, float2(tc12.x, tc3.y), 0).rgb * (w12.x * w3.y);
    const float weight = w12.x * w0.y + w0.x * w12.y + w12.x * w12.y + w3.x * w12.y + w12.x * w3.y;
    return max(result / weight, 0.0);
}

[shader("compute")]
[numthreads(8, 8, 1)]
void temporalResolve(uint3 id : SV_DispatchThreadID) {
    if (any(id.xy >= gPost.size)) return;
    const float2 outputSize = float2(gPost.size);
    const float2 uv = (float2(id.xy) + 0.5) / outputSize;
    uint w, h;
    gInputA.GetDimensions(w, h);
    const float2 renderSize = float2(w, h);
    // The current frame at this output pixel (unjittered position in render pixels).
    const float2 renderPosition = uv * renderSize - gFrame.jitter.xy * float2(1.0, -1.0);
    const int2 nearest = clamp(int2(renderPosition), int2(0), int2(renderSize) - 1);
    // Neighborhood statistics in YCoCg for variance clipping; closest-depth motion vector.
    float3 m1 = 0.0, m2 = 0.0;
    float closest = 0.0;
    int2 closestPixel = nearest;
    // Colors are in nits, from starlight to the sun: they are compressed relative to what is around here. A fixed scale
    // would lose what is bright to rounding.
    float scale = 0.0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) scale += luminance(gInputA.Load(int3(clamp(nearest + int2(x, y), int2(0), int2(renderSize) - 1), 0)).rgb);
    }
    scale = max(scale / 9.0, 1e-4);
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            const int2 q = clamp(nearest + int2(x, y), int2(0), int2(renderSize) - 1);
            const float3 color = gInputA.Load(int3(q, 0)).rgb;
            const float3 c = toYCoCg(color / (scale + luminance(color)));
            m1 += c;
            m2 += c * c;
            const float d = gDepthInput.Load(int3(q, 0));
            if (d > closest) {
                closest = d;
                closestPixel = q;
            }
        }
    }
    const float3 mean = m1 / 9.0;
    const float3 sigma = sqrt(max(m2 / 9.0 - mean * mean, 0.0));
    const float3 current = gInputA.SampleLevel(gLinear, (renderPosition) / renderSize, 0).rgb;
    const float2 motion = gMotion.Load(int3(closestPixel, 0)).rg;
    const float2 historyUv = uv - motion;
    float3 history = sampleHistory(historyUv, outputSize);
    const bool offscreen = any(historyUv < 0.0) || any(historyUv > 1.0) || gPost.mode == 1;
    // Clip the history towards the neighborhood mean (tonemapped space reduces flicker).
    float3 hist = toYCoCg(history / (scale + luminance(history)));
    const float3 lo = mean - sigma * 1.25, hi = mean + sigma * 1.25;
    const float3 toCenter = hist - mean;
    const float3 extent = max(hi - mean, 1e-5);
    const float3 unit = abs(toCenter / extent);
    const float maxUnit = max(unit.x, max(unit.y, unit.z));
    if (maxUnit > 1.0) hist = mean + toCenter / maxUnit;
    float3 clipped = fromYCoCg(hist);
    clipped = clipped * (scale / max(1.0 - luminance(clipped), 1e-4));
    // Upscaling: trust the current frame more where its sample lands close to this output pixel.
    const float2 offset = (frac(renderPosition) - 0.5);
    const float closeness = exp(-2.0 * dot(offset, offset) / max(gPost.params.y * gPost.params.y, 1e-3));
    const float alpha = offscreen ? 1.0 : clamp(gPost.params.x * lerp(0.5, 2.0, closeness), 0.02, 1.0);
    gOutput.Store(id.xy, float4(lerp(clipped, current, alpha), 1.0));
}

// --- Depth of field: circle of confusion, then a gather blur, then a composite -------------------------
// params: x focus distance (m), y aperture f-number, z focal length (m), w max CoC (pixels)

float circleOfConfusion(float depth) {
    const float z = depth <= 0.0 ? 1e4 : linearDepth(depth, gFrame.inverseProjection);
    const float f = gPost.params.z;
    const float coc = (f * f / gPost.params.y) * (z - gPost.params.x) / (z * (gPost.params.x - f));
    const float sensorPixels = gFrame.viewport.y / 0.024; // a 24 mm sensor height
    return clamp(coc * sensorPixels, -gPost.params.w, gPost.params.w);
}

[shader("compute")]
[numthreads(8, 8, 1)]
void depthOfField(uint3 id : SV_DispatchThreadID) {
    if (any(id.xy >= gPost.size)) return;
    const float2 uv = (float2(id.xy) + 0.5) / float2(gPost.size);
    uint w, h;
    gDepthInput.GetDimensions(w, h);
    const float centerCoc = circleOfConfusion(loadDepth(uv));
    const float radius = abs(centerCoc);
    const float3 center = gInputA.SampleLevel(gLinear, uv, 0).rgb;
    if (radius < 0.5) {
        gOutput.Store(id.xy, float4(center, 1.0));
        return;
    }
    float3 sum = center;
    float weights = 1.0;
    const uint samples = 32;
    const float rotation = interleavedGradientNoise(float2(id.xy), gFrame.frameIndex) * 2.0 * kPi;
    for (uint i = 0; i < samples; ++i) {
        // Golden-angle disk.
        const float r = sqrt((float(i) + 0.5) / float(samples)) * radius;
        const float a = float(i) * 2.39996 + rotation;
        const float2 offset = float2(cos(a), sin(a)) * r / float2(gPost.size);
        const float sampleCoc = circleOfConfusion(loadDepth(uv + offset));
        // A sample contributes if its own blur reaches here (background does not bleed over sharp foreground).
        const float weight = saturate(abs(sampleCoc) - r + 1.0) * (sampleCoc < centerCoc - 1.0 && centerCoc > 0.0 ? 0.0 : 1.0);
        sum += gInputA.SampleLevel(gLinear, uv + offset, 0).rgb * weight;
        weights += weight;
    }
    gOutput.Store(id.xy, float4(sum / weights, 1.0));
}

// --- Motion blur: samples along the motion vector, depth-aware -------------------------------------
// params: x strength (fraction of the frame's motion), y max length (pixels)

[shader("compute")]
[numthreads(8, 8, 1)]
void motionBlur(uint3 id : SV_DispatchThreadID) {
    if (any(id.xy >= gPost.size)) return;
    const float2 uv = (float2(id.xy) + 0.5) / float2(gPost.size);
    float2 motion = gMotion.SampleLevel(gPoint, uv, 0).rg * gPost.params.x;
    const float lengthPixels = length(motion * float2(gPost.size));
    if (lengthPixels > gPost.params.y) motion *= gPost.params.y / lengthPixels;
    const float3 center = gInputA.SampleLevel(gLinear, uv, 0).rgb;
    if (lengthPixels < 0.5) {
        gOutput.Store(id.xy, float4(center, 1.0));
        return;
    }
    const float centerDepth = loadDepth(uv);
    float3 sum = center;
    float weights = 1.0;
    const uint samples = 12;
    const float jitter = interleavedGradientNoise(float2(id.xy), gFrame.frameIndex);
    for (uint i = 0; i < samples; ++i) {
        const float t = (float(i) + jitter) / float(samples) - 0.5;
        const float2 q = uv - motion * t;
        const float d = loadDepth(q);
        // Background samples do not smear over a closer (sharper) pixel.
        const float weight = d >= centerDepth - 1e-4 ? 1.0 : 0.5;
        sum += gInputA.SampleLevel(gLinear, q, 0).rgb * weight;
        weights += weight;
    }
    gOutput.Store(id.xy, float4(sum / weights, 1.0));
}

// Copies a rendered view into a cube face: cube faces are addressed left-handed, so the image is
// mirrored horizontally (reflection probe captures).
[shader("compute")]
[numthreads(8, 8, 1)]
void mirrorCopy(uint3 id : SV_DispatchThreadID) {
    if (any(id.xy >= gPost.size)) return;
    gOutput.Store(id.xy, gInputA.Load(int3(int(gPost.size.x - 1 - id.x), int(id.y), 0)));
}
