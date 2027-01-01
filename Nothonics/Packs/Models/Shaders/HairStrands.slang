// Hair that is put together of locks (Source/People/HairWeaver.h). Nobody needs a picture for it: the strands are made here, and the
// colors are those of the vertices, from the root to the tip of each lock.
//
//   uv.x: the number of the lock (whole part; its lowest six bits are its chance, three more how deep it lies: 0 outside, 7 on the
//         scalp) and how far across it (fraction)
//   uv.y: what it is (whole part, below) and how far from root to tip (fraction)
//   custom0: strands across a lock, how frayed its edges and tips are, shine, how restless the strands are
//   custom1: how much of a lock is missing (thin hair), how much its tones differ, the skin below as a number (sRGB, 0xF1C7A5)
#define NT_MATERIAL_SURFACE 1
#include "Render/Material.slang"

static const uint kLock = 0;
static const uint kScalp = 1;   // hair close to the skin; its border frays
static const uint kRope = 2;    // braids and locs: closed all around
static const uint kFrizz = 4;   // a mass of small curls
static const uint kLoose = 5;   // a few single hairs, with nothing between them

struct Strands {
    float high;   // 0 between two strands, 1 on the back of one
    float slope;  // which way it leans there, -1 to 1
    float chance; // of the strand
};
// `at`: across, in strands; `along`: 0 to 1. `covers`: how many of them a pixel shows; many of them are one gray.
Strands strandsAt(float at, float along, float covers, float restless, uint seed) {
    const float wander = restless * (sin(along * 9.0 + float(seed % 17)) + 0.6 * sin(along * 23.0 + at * 0.7));
    // None is as wide as its neighbor: equal ones would be a comb from near and a moire from afar
    const float x = at + wander + 0.25 * sin(at * 1.93 + float(seed % 23)) + 0.09 * sin(at * 4.3 + float(seed % 7)), cell = floor(x), f = x - cell;
    Strands s;
    s.chance = random01(uint(int(cell) + 4096) + seed * 977u);
    const float clear = saturate(1.5 - covers * 2.0);
    const float across = f * 2.0 - 1.0;
    s.high = lerp(0.62, (1.0 - across * across) * (0.5 + 0.5 * s.chance), clear);
    s.slope = across * clear;
    s.chance = lerp(0.5, s.chance, saturate(2.0 - covers));
    return s;
}

// Hair ends in fewer and fewer pixels, and not at a line: 0 to 1 becomes that share of them
float thinned(float much, float3 world) {
    const float4 clip = mul(gFrame.viewProjection, float4(world, 1.0));
    const float noise = interleavedGradientNoise((clip.xy / clip.w * 0.5 + 0.5) * gFrame.viewport.xy, (gFrame.flags & kFrameTemporal) != 0 ? gFrame.frameIndex : 0);
    return much > noise * 0.96 + 0.02 ? 1.0 : 0.0;
}

void materialPixel(inout Surface s, MaterialInput input) {
    const GpuMaterial m = input.material;
    const float number = floor(input.uv.x), a = input.uv.x - number;
    const uint what = uint(floor(input.uv.y)), lock = uint(number) & 63, deep = uint(number) / 64;
    const float t = input.uv.y - floor(input.uv.y), x = a * 2.0 - 1.0;
    const float pixelAcross = length(float2(input.gradients.dx.x, input.gradients.dy.x)), pixelAlong = length(float2(input.gradients.dx.y, input.gradients.dy.y));
    const bool drawn = (gFrame.flags & kFrameAnime) != 0, squares = (gFrame.flags & kFramePixelArt) != 0;
    const float wide = m.custom0.x * (what == kScalp ? 0.4 : what == kRope ? 0.5 : 1.0);
    const uint seed = uint(number) + what * 131u;
    const float under = float(deep) / 7.0;
    const float3 color = s.albedo;
    s.alpha = 1.0;

    if (what == kLoose) {
        // Long ones are two cards that cross: only the one that looks here is there, or each hair would be seen twice
        const float3 way = normalize(input.tangent.xyz), beside = normalize(input.view - way * dot(input.view, way) + 1e-5);
        if (deep == 2 && abs(dot(s.normal, beside)) < (drawn ? 0.7071 : 0.64)) {
            s.alpha = 0.0;
            return;
        }
        // It has the light of a hair, and not that of the card
        const float3 toward = normalize((gFrame.sunDirection.w > 0.0 ? gFrame.sunDirection.xyz : float3(0.0, 1.0, 0.0)) + input.view);
        s.normal = normalize(toward - way * dot(toward, way) * 0.8 + 1e-5);
        // A wisp: two to four hairs (drawn: one or two, thick at the root) of their own width, length and way. They leave the root together and part,
        // or cross, and each gets thinner until it is gone
        const uint own = uint(number) * 31u + 5u, several = (drawn ? 1u : 2u) + uint(random01(own + 3u) * (drawn ? 1.6 : 2.99));
        float best = 0.0, chance = 0.5;
        for (uint i = 0; i < several; ++i) {
            const float c = random01(own + i * 977u), c2 = random01(own + i * 131u + 17u), c3 = random01(own + i * 613u + 41u);
            const float aim = (float(i) + 0.5 + (c2 - 0.5) * 1.5) / float(several), begins = drawn ? 0.0 : 0.16 * c3 * c3, ends = lerp(0.52, 1.0, i == 0 ? 1.0 : c);
            const float along = (t - begins) / (ends - begins);
            if (along <= 0.0 || along >= 1.0) continue;
            const float bend = (0.07 * sin(t * (3.0 + 4.0 * c) + c2 * 6.0) + 0.03 * sin(t * (11.0 + 6.0 * c2) + c * 6.0)) * smoothstep(0.0, 0.3, t);
            const float middle = clamp(lerp(0.5 + (aim - 0.5) * 0.5, aim, smoothstep(0.0, 0.8, t)) + bend, 0.1, 0.9);
            const float thick = (drawn ? (deep == 2 ? 0.27 : 0.13) : 0.052) * (drawn ? 0.75 + 0.5 * c3 : 0.5 + 1.1 * c3) * pow(1.0 - along, drawn ? 0.7 : 0.8) * smoothstep(0.0, 0.08, along);
            // Below the width of a pixel it stays as wide as one and gets paler
            const float wide_ = max(thick, pixelAcross * (squares ? 0.9 : 0.62)), much = min(thick / wide_, 1.0) * (1.0 - smoothstep(0.45, 1.0, abs(a - middle) / wide_));
            if (much > best) best = much, chance = c2;
        }
        s.alpha = drawn ? (best > (squares ? 0.4 : 0.35) ? 1.0 : 0.0) : thinned(saturate(best * 2.0), input.world);
        const float band_ = dot(s.normal, normalize(input.view + float3(0.0, 0.9, 0.0) + gFrame.sunDirection.xyz * 0.4));
        s.albedo = min(color * (drawn ? 0.9 + 0.22 * step(0.55, chance) + 0.3 * toneEdge(band_, 0.88, 0.02) : (0.62 + 0.38 * smoothstep(0.0, 0.3, t)) * (0.8 + 0.35 * chance)), 0.92);
        s.roughness = lerp(0.75, 0.5, m.custom0.z);
        return;
    }
    if (drawn) {
        // Tufts, each of one tone with a point at both ends, and a thin line where one lock lies on another
        if (what == kFrizz) {
            // Curls as a painter puts them down: round dabs of three tones
            const float2 at = float2((number + a) * 1.1, t * 17.0);
            const float here = drawnChance(at), clear = saturate(1.8 - 2.0 * max(pixelAcross * 1.1, pixelAlong * 17.0));
            s.albedo = min(color * (1.0 + clear * (0.20 * toneEdge(here, 0.68, 0.03) - 0.24 * toneEdge(1.0 - here, 0.60, 0.03) - 0.06)), 0.92);
            s.normal = normalize(s.normal + gFrame.sunDirection.xyz * (here - 0.5) * 0.5 * clear);
            return;
        }
        const Strands tuft = strandsAt(a * (what == kLock ? 3.0 : 5.0) + float(lock), t, pixelAcross * 5.0, 0.2, seed);
        if (what == kScalp) s.alpha = t > 0.15 + 0.30 * tuft.chance * tuft.chance * (1.15 - tuft.high) ? 1.0 : 0.0; // it ends in points of any length, on a scalp that is painted in its color (HairPaint.cpp)
        if (what == kLock && t < 0.06 && abs(x) > 0.15 + 0.85 * t / 0.06) s.alpha = 0.0; // it begins in a point, too
        const float ends = 1.0 - abs(t * 2.0 - 1.0);
        const float light = toneEdge(tuft.high * (0.6 + 0.4 * tuft.chance) + 0.3 * ends, 0.92, 0.03) * step(0.45, tuft.chance);
        const float dark = toneEdge(1.0 - tuft.high * 0.8 + 0.25 * ends, 0.98, 0.03);
        // Every lock has one of three tones of its own, so that one sees how they lie over each other
        const float own = random01(seed * 7u + 3u), soft = 1.0 - 0.75 * m.custom1.w /* of a beard: many short locks with a line each would be scales */, lit = what == kLock ? 1.0 + soft * (own > 0.72 ? 0.16 : own < 0.30 ? -0.16 : 0.0) : 1.0;
        float tone = (1.0 + 0.20 * light - 0.16 * dark) * (what == kScalp ? 0.84 : lit);
        tone *= lerp(1.0, 0.70, toneEdge(under + 0.35 * (1.0 - smoothstep(0.0, 0.35, t)) * (what == kLock ? 1.0 : 0.0), 0.55, 0.04));
        if (!squares && what == kLock) {
            const float beside = (1.0 - abs(x)) * 0.5 / max(pixelAcross, 1e-5), room = smoothstep(7.0, 16.0, 1.0 / max(pixelAcross, 1e-5));
            tone *= 1.0 - 0.50 * soft * room * (1.0 - smoothstep(0.8, 1.7, beside)) * smoothstep(0.03, 0.12, t);
        }
        float edge_ = 0.0;
        if (!squares && what == kLock) {
            // Each lock is round: light along its middle, dark where it goes below its neighbors, with fine lines along it. Its tip
            // is darker, and the side that looks at the sun has a bright edge
            const float clear = smoothstep(6.0, 18.0, 1.0 / max(pixelAcross, 1e-5));
            const float body = 1.0 - x * x;
            const Strands line_ = strandsAt(a * 8.0 + float(lock) * 2.3, t, pixelAcross * 8.0, 0.25, seed + 11u);
            tone *= lerp(1.0, 0.66 + 0.46 * smoothstep(0.05, 0.75, body), clear * lerp(0.45, 1.0, soft));
            tone *= 1.0 + clear * (0.34 * (line_.high - 0.55) + 0.16 * (line_.chance - 0.5));
            tone *= 1.0 - 0.22 * smoothstep(0.66, 1.0, t);
            const float3 along_ = normalize(input.tangent.xyz - s.normal * dot(s.normal, input.tangent.xyz) + 1e-5);
            const float side = dot(cross(along_, s.normal), gFrame.sunDirection.xyz) > 0.0 ? 1.0 : -1.0;
            edge_ = clear * smoothstep(0.62, 0.74, x * side) * (1.0 - smoothstep(0.84, 0.94, x * side)) * smoothstep(0.10, 0.3, t) * (1.0 - smoothstep(0.6, 0.85, t)) * step(0.5, own) * saturate(dot(s.normal, gFrame.sunDirection.xyz) * 1.5 + 0.3) * (1.0 - under);
        }
        // A band of light around the head, whose edge the locks fray
        const float band = dot(s.normal, normalize(input.view + float3(0.0, 0.9, 0.0) + gFrame.sunDirection.xyz * 0.4)) + (tuft.chance - 0.5) * 0.05 + (random01(seed) - 0.5) * 0.03;
        tone *= 1.0 + (0.18 + 0.5 * m.custom0.z) * (toneEdge(band, 0.87, 0.02) - toneEdge(band, 0.965, 0.02)) * (1.0 - under);
        // (In black hair these tones would be nothing)
        const float black = 1.0 - smoothstep(0.02, 0.10, luminance(color));
        s.albedo = min(color * lerp(tone, tone * tone, black) + float3(0.010, 0.011, 0.014) * black * max(tone - 0.9, 0.0) * 6.0 + (color * 0.55 + 0.05) * edge_ * (0.4 + 0.6 * m.custom0.z), 0.92);
        s.normal = normalize(s.normal + gFrame.sunDirection.xyz * (tuft.chance * 2.0 - 1.0) * 0.10);
        return;
    }

    if (what == kFrizz) {
        // Small knots, light on top and dark between them
        const float2 at = float2((number + a) * 1.7, t * 26.0);
        const float covers = max(pixelAcross * 1.7, pixelAlong * 26.0), clear = saturate(1.8 - 2.0 * covers);
        const float here = drawnChance(at) * 0.65 + drawnChance(at * 2.7 + 5.0) * 0.35, beside = drawnChance(at + float2(0.25, 0.0)) * 0.65 + drawnChance((at + float2(0.25, 0.0)) * 2.7 + 5.0) * 0.35, above = drawnChance(at + float2(0.0, 0.25)) * 0.65 + drawnChance((at + float2(0.0, 0.25)) * 2.7 + 5.0) * 0.35;
        const float3 n = s.normal, along = normalize(input.tangent.xyz - n * dot(n, input.tangent.xyz) + 1e-5), aside = cross(n, along);
        s.normal = normalize(n + (aside * (here - beside) + along * (here - above)) * 2.6 * clear);
        s.albedo = color * lerp(0.62, 0.30 + 0.75 * smoothstep(0.25, 0.75, here), clear) * lerp(1.0, 0.5, under);
        s.occlusion = min(s.occlusion, lerp(0.8, 0.45 + 0.55 * here, clear));
        s.roughness = 0.85;
        return;
    }
    const Strands fine = strandsAt(a * wide + float(lock) * 3.7, t, pixelAcross * wide, m.custom0.w, seed);
    const Strands coarse = strandsAt(a * wide * 0.23 + float(lock) * 1.3, t, pixelAcross * wide * 0.23, m.custom0.w * 0.4, seed + 7u);
    const float high = fine.high * (0.45 + 0.55 * coarse.high);
    if (what == kLock || what == kScalp) {
        // Strands end one by one: at the edges of a lock, at its tip and at the hairline. Where there are few of them there are few pixels
        const float fray = m.custom0.y;
        float much = 1.0;
        if (what == kLock) {
            const float beside = (1.0 - abs(x)) / max(fray * (0.55 + 0.9 * smoothstep(0.35, 1.0, t)), 0.08);
            const float wanders = 0.35 * sin(t * (5.0 + 6.0 * fine.chance) + fine.chance * 40.0);
            much = saturate(beside * 1.15 + (fine.chance - 0.55) * 0.9 + wanders * saturate(1.3 - beside) + (high - 0.5) * 0.5);
            const float last = 1.0 - fray * (0.35 + 0.9 * fine.chance) * (0.45 + 0.7 * coarse.chance);
            much *= saturate((last - t) * 7.0 + 0.5) * saturate(t * 14.0 + high * 0.6);
        } else {
            much = saturate((t * 4.2 - 0.12 + 0.75 * (fine.chance - 0.5) * (1.0 - t)) * 1.5);
        }
        const float missing = m.custom1.x * (what == kScalp ? 0.6 : 1.0) * (0.35 + 0.65 * t);
        if (coarse.chance < missing) much *= saturate((high - missing * 0.9) * 4.0 + 0.5);
        s.alpha = thinned(much, input.world);
    }
    // Light and dark strands over a round body: what goes below its neighbors gets little light, and so does what is near the skin
    const float own = random01(seed * 7u + 3u), body = what == kLock ? 1.0 - x * x : 0.8;
    float tone = (0.62 + 0.52 * high) * lerp(1.0, 0.74 + 0.52 * fine.chance, m.custom1.y) * (what == kLock ? 0.84 + 0.32 * own : 1.0);
    tone *= lerp(0.52, 1.08, smoothstep(0.0, 0.8, body)) * lerp(1.0, 0.45, under);
    tone *= lerp(what == kLock ? 0.50 : 0.95, 1.0, smoothstep(0.0, 0.42, t)) * (1.0 + 0.12 * smoothstep(0.6, 1.0, t));
    s.albedo = color * tone;
    s.occlusion = min(s.occlusion, lerp(1.0, 0.5, under) * (0.55 + 0.25 * high + 0.20 * body));

    // Light runs around a hair and not along it: what lights a lock is a band across all of its strands. The normal is turned to
    // where the strand mirrors the light, a little higher or lower from one strand to the next
    const float3 n = s.normal;
    const float3 off = input.tangent.xyz - n * dot(n, input.tangent.xyz), along = normalize(off + 1e-5);
    const float lies = smoothstep(0.2, 0.5, length(off)); // hair that stands up has the light of the skin below it
    const float3 aside = cross(n, along);
    const float3 bumped = normalize(n + aside * (fine.slope * 0.16 + coarse.slope * 0.20 + (what == kLock ? x * 0.35 : 0.0)) * lies);
    const float3 light = gFrame.sunDirection.w > 0.0 ? gFrame.sunDirection.xyz : float3(0.0, 1.0, 0.0);
    const float3 between = normalize(light + input.view);
    const float3 strand = normalize(along + n * ((fine.chance - 0.5) * 0.22 + (coarse.chance - 0.5) * 0.16));
    const float3 around = normalize(between - strand * dot(between, strand) + 1e-5);
    const float faces = smoothstep(0.35, 0.95, dot(n, between));
    s.normal = normalize(lerp(bumped, around, 0.55 * faces * lies * m.custom0.z));
    s.roughness = lerp(0.78, 0.42, m.custom0.z) * (0.85 + 0.3 * fine.chance);
    s.metallic = 0.30 * m.custom0.z;
}
