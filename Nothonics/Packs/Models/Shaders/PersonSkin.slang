// The skin of somebody with a configuration (People/Skin.cpp): plain skin, scales and stranger stuff, and what is painted on it. It
// begins where the material and the art style have ended, so that a tattoo is as clear in a drawn picture as in a realistic one.
//
// Two sets of coordinates: one is a place in the pictures that are painted for this person alone (the "chart"), the other goes
// around the body and down it, as large everywhere as the limb is thick, and is whole where it comes around (the "tile"): scales
// and pores close behind an arm without a seam. A head has its chart first, since its own pictures are laid out so; all else has
// it second.
//
//   customTexture1  marks, premultiplied; 2: r roughness (0.5: as it is), g glow, b height (0.5: none), a how the glow moves
//   customTexture3  scales: r their pattern, g belly, b darker or lighter, a how much of the skin they cover
//   custom0..3      numbers, packed three to one: see pack() in Skin.cpp
#define NT_MATERIAL_SURFACE 1
#include "Render/Material.slang"

static const uint kOwnChart = 1, kMarks = 2, kMarkData = 4, kScaled = 8, kGlowBetween = 1 << 17, kGilded = 1 << 18, kAllBelly = 1 << 22;
static const float kAround = 0.62831853; // of the tile's coordinates, once around

float3 three(float v) {
    const uint n = uint(v); // a whole number, and too large for a half to be added
    return float3(float(n >> 16 & 255), float(n >> 8 & 255), float(n & 255)) / 255.0;
}
float3 colorIn(float v) { return srgbToLinear(three(v)); }

// Chance that comes around with the tile: `period` cells
uint cellHash(int2 cell, int period) {
    const int x = cell.x - period * int(floor(float(cell.x) / float(period)));
    return hash(uint(x) * 7919u + uint(cell.y + 4096) * 104729u);
}
float2 cellPoint(uint h) { return float2(float(h & 0xFFFF), float(h >> 16)) / 65536.0; }

float softChance(float2 p, int period) {
    const float2 cell = floor(p), f = p - cell, w = f * f * (3.0 - 2.0 * f);
    const int2 c = int2(cell);
    const float a = cellPoint(cellHash(c, period)).x, b = cellPoint(cellHash(c + int2(1, 0), period)).x;
    const float d = cellPoint(cellHash(c + int2(0, 1), period)).x, e = cellPoint(cellHash(c + int2(1, 1), period)).x;
    return lerp(lerp(a, b, w.x), lerp(d, e, w.x), w.y);
}

struct Cells {
    float middle;     // distance to the middle of the cell
    float border;     // and to its border
    float2 outwards;  // from the middle
    float2 across;    // towards the border, of length 1
    float chance;     // 0 to 1, of the cell
};
Cells cellsAt(float2 p, int period) {
    const int2 cell = int2(floor(p));
    const float2 f = p - floor(p);
    float first = 9.0, second = 9.0;
    float2 one = float2(0.0), two = float2(0.0);
    uint who = 0;
    for (int i = 0; i < 9; ++i) {
        const int2 at = int2(i % 3 - 1, i / 3 - 1);
        const uint h = cellHash(cell + at, period);
        const float2 to = float2(at) + 0.12 + 0.76 * cellPoint(h) - f;
        const float d = dot(to, to);
        if (d < first) second = first, two = one, first = d, one = to, who = h;
        else if (d < second) second = d, two = to;
    }
    Cells c;
    c.middle = sqrt(first);
    c.outwards = -one;
    c.across = normalize(two - one + 1e-5);
    c.border = dot(0.5 * (one + two), c.across);
    c.chance = float(hash(who + 17u) & 0xFFFF) / 65536.0;
    return c;
}

// --- Scales ---------------------------------------------------------------------------------------------------------------

struct Scale {
    float2 middle; // from here to its middle, in scales
    float2 slope;  // how it rises, to the right and downwards
    float border;  // how far inside of it this is
    float shade;   // 1: in the open, 0: right below the edge of the one above
    float tip;     // 0 where it begins, 1 at its end
    float chance;
};

// Half the width of a scale that hangs from its row, `t` below it
float scaleWidth(uint shape, float t) {
    if (shape == 1) return t < 0.40 ? 0.5 : 0.5 * sqrt(saturate(1.0 - (t - 0.40) * (t - 0.40) / 0.36)); // round
    if (shape == 2) return t < 0.55 ? 0.5 : 0.5 * saturate(1.0 - (t - 0.55) / 1.05);                      // pointed
    if (shape == 4) return t < 1.30 ? 0.485 : 0.485 * sqrt(saturate(1.0 - (t - 1.30) * (t - 1.30) / 0.04)); // plates
    if (shape == 5) return t < 0.50 ? 0.5 : 0.5 * pow(saturate(1.0 - (t - 0.50) / 1.0), 0.72);              // keeled
    return t < 0.42 ? 0.5 : 0.5 * pow(saturate(1.0 - (t - 0.42) / 0.82), 0.6);                              // usual
}

Scale scaleAt(float2 p, uint shape, int period) {
    Scale s;
    s.shade = 1.0;
    if (shape == 3) {
        // Six corners, side by side
        const float2 size = float2(1.0, 1.7320508);
        const float2 a = p - size * floor(p / size + 0.5);
        const float2 b = p + 0.5 * size - size * floor(p / size + 1.0);
        const bool first = dot(a, a) < dot(b, b);
        const float2 q = first ? a : b;
        const float2 at = p - q;
        const float2 side = abs(q);
        const float slanted = dot(side, float2(0.5, 0.8660254));
        s.border = 0.5 - max(side.x, slanted);
        s.middle = -q;
        const float2 out = slanted > side.x ? float2(0.5, 0.8660254) * sign(q) : float2(sign(q.x), 0.0);
        s.slope = -out * (1.0 - smoothstep(0.02, 0.17, s.border)) * 0.9 - q * 0.35;
        s.shade = smoothstep(0.0, 0.07, s.border);
        s.tip = 0.5;
        s.chance = float(cellHash(int2(floor(at * 2.0 / size + 0.5)), period * 2) & 0xFFFF) / 65536.0;
        return s;
    }
    const float high = shape == 1 ? 0.50 : shape == 2 ? 0.80 : shape == 4 ? 0.75 : shape == 5 ? 0.75 : 0.62;
    const int row = int(floor(p.y / high));
    float beside = 9.0; // the edge of the upper one is that far away
    for (int k = 1; k >= 0; --k) {
        const int r = row - k;
        const float t = p.y - float(r) * high, off = (r & 1) != 0 ? 0.5 : 0.0;
        const float cell = floor(p.x - off), x = p.x - off - cell - 0.5;
        const float w = scaleWidth(shape, t), inside = w - abs(x);
        if (k == 1 && inside <= 0.0) {
            beside = -inside;
            continue;
        }
        s.middle = float2(-x, high * 0.95 - t);
        s.border = min(inside, 2.0 * high - t);
        s.tip = saturate(t / (2.0 * high));
        // It lies on the one below: rises to its end, is round across, and falls off at the edge
        const float edge = (1.0 - smoothstep(0.0, 0.13, s.border));
        const float bent = clamp((scaleWidth(shape, t - 0.05) - scaleWidth(shape, t + 0.05)) * 10.0, 0.0, 3.0);
        const float2 fall = normalize(float2(x < 0.0 ? -1.0 : 1.0, bent));
        s.slope = float2(-x * 0.9, 0.30) - fall * edge * 1.1;
        if (shape == 5) s.slope.x -= sign(x) * (1.0 - smoothstep(0.03, 0.17, abs(x))) * 0.9;
        s.shade = k == 1 ? 1.0 : smoothstep(0.0, 0.26, beside) * smoothstep(-0.05, 0.14, t);
        s.chance = float(cellHash(int2(int(cell), r), period) & 0xFFFF) / 65536.0;
        return s;
    }
    s.middle = float2(0.0), s.slope = float2(0.0), s.border = 0.5, s.tip = 0.0, s.chance = 0.5;
    return s;
}

// --- Glow -----------------------------------------------------------------------------------------------------------------

// How bright something glows now. how: 0 still, 1 pulsing, 2 flowing, 3 flickering, 4 with the breath. `along`: down the limb
float moving(uint how, float time, float along, uint who) {
    if (how == 1) return 0.35 + 0.65 * pow(0.5 + 0.5 * sin(time * 3.4), 2.0);
    if (how == 2) return 0.25 + 0.95 * pow(0.5 + 0.5 * sin(time * 2.6 - along * 26.0), 3.0);
    if (how == 3) {
        const uint t = uint(max(time, 0.0) * 11.0);
        return 0.35 + 0.75 * lerp(random01(t + who * 31u), random01(t + 1u + who * 31u), frac(time * 11.0));
    }
    if (how == 4) return 0.45 + 0.55 * smoothstep(-0.8, 0.9, sin(time * 1.5));
    return 1.0;
}
// Light as strong as it has to be to glow in this picture, by day, by night and in a cave: brighter than what the sun makes white
float3 glowing(float3 color, float much) {
    const float3 sky = (gFrame.flags & kFrameIbl) != 0 ? max(gIrradianceSH[0].rgb * 0.282095, 0.0) * gFrame.ambient.w : gFrame.ambient.rgb;
    const float white = max(luminance(gFrame.sunColor.rgb) * gFrame.sunDirection.w / kPi + luminance(sky), 120.0);
    return color * much * white * 0.9;
}

// ----------------------------------------------------------------------------------------------------------------------------

struct Frame {
    float3 right; // along the tile's coordinates, on the surface
    float3 down;
};
Frame frameOf(float3 dpdx, float3 dpdy, UvGradients g, float3 normal) {
    Frame f;
    const float turned = g.dx.x * g.dy.y - g.dx.y * g.dy.x < 0.0 ? -1.0 : 1.0;
    f.right = (dpdx * g.dy.y - dpdy * g.dx.y) * turned;
    f.down = (dpdy * g.dx.x - dpdx * g.dy.x) * turned;
    f.right -= normal * dot(f.right, normal), f.down -= normal * dot(f.down, normal);
    f.right *= rsqrt(max(dot(f.right, f.right), 1e-20)), f.down *= rsqrt(max(dot(f.down, f.down), 1e-20));
    return f;
}

// Head and trunk have pictures of their own, which are not alike: on the neck, where one lies on the other, both become plain skin
void joinNeck(inout Surface s, MaterialInput input, float2 tile) {
    const float plain = smoothstep(0.575, 0.66, tile.y) * (1.0 - smoothstep(0.80, 0.87, tile.y));
    if (plain <= 0.0 || input.material.baseColorTexture == kNoTexture) return;
    const float3 here = max(sampleColor(input.material.baseColorTexture, input.uv, input.gradients).rgb, 0.05);
    s.albedo *= lerp(float3(1.0), float3(0.76, 0.70, 0.66) / here, plain);
    s.normal = normalize(lerp(s.normal, input.normal, plain));
}

// Collarbones, the hollow between them, and the muscles that go from there up to behind the ears: finer than the triangles are.
// at: radians around the neck from the front, and down it, as in the tile. Returns how high it is, from -1 to 1
float bump(float x) { return exp(-x * x); }
float neckRelief(float2 at) {
    const float a = abs(at.x);
    const float bone = 8.27 - 0.10 * smoothstep(0.1, 0.5, a) - 0.16 * smoothstep(0.8, 1.4, a);
    float high = smoothstep(0.07, 0.24, a) * (1.0 - smoothstep(1.15, 1.50, a)) * (bump((at.y - bone) / 0.10) - 0.75 * bump((at.y - bone + 0.31) / 0.17));
    high -= 0.9 * bump(a / 0.14) * bump((at.y - 8.02) / 0.16);
    const float t = saturate((7.95 - at.y) / 2.0), beside = (a - lerp(0.15, 1.75, t)) / lerp(0.10, 0.22, t);
    return high + 0.75 * bump(beside) * (1.0 - smoothstep(7.15, 7.68, at.y)) * smoothstep(5.9, 6.6, at.y);
}

// The face as OwnFaces.py paints it, the same in all styles: shade and warm tones in its colors, and lines that do not get thinner than a
// pixel, so that eyes and mouth are still there across a street. `brow`: the color of the brows, and how much of them is painted.
// Of the picture of distances: r lines, g lips, b under a half the brow.
float3 paintedFace(GpuMaterial m, float3 tint, float2 uv, UvGradients g, float2 chart, UvGradients gc, float3 brow, float much, bool woman) {
    const float covers = max(length(gc.dx), length(gc.dy)), far = smoothstep(0.004, 0.030, covers);
    float3 color = sampleColor(m.baseColorTexture, uv, g).rgb;
    if (m.tuftTexture == kNoTexture) return color * tint;
    const float4 f = sampleData(m.tuftTexture, uv, g);
    const float lips = smoothstep(0.44, 0.56, f.g);
    color *= lerp(float3(1.0), woman ? float3(1.00, 0.68, 0.78) : float3(0.98, 0.94, 0.92), lips);
    color *= lerp(float3(1.0), max(color / float3(0.76, 0.70, 0.66), 0.05), lerp(1.3, 0.3, lips) * far); // the same shade in less room has to be deeper
    // On dark skin nothing is darker than itself: what stands out catches light instead, and the lower lip is a warmer one
    const float dark = 1.0 - smoothstep(0.045, 0.17, luminance(tint) * 0.7), raised = saturate((luminance(color) / 0.706 - 1.0) * 14.0);
    color *= 1.0 + dark * (0.30 + 0.45 * far) * raised;
    color *= tint;
    color += dark * (0.25 + 0.75 * far) * lips * float3(0.060, 0.016, 0.016);
    const float dense = smoothstep(0.16, 0.70, (0.5 - f.b) * 2.0) * step(f.b, 0.498);
    brow = lerp(brow, min(brow, tint * 0.30), dark);
    color = lerp(color, brow * 0.85 + color * 0.05, dense * much * lerp(0.85, 1.0, far));
    const float soft = clamp(covers * 26.0, 0.02, 0.42);
    const float ink = smoothstep(0.5 - soft * lerp(0.9, 1.15, far), 0.5 + soft * lerp(0.6, 0.25, far), f.r);
    return lerp(color, min(color, float3(0.016, 0.008, 0.007)), ink * 0.985);
}

void materialPixel(inout Surface s, MaterialInput input) {
    const GpuMaterial m = input.material;
    const uint flags = uint(m.custom0.x + 0.5);
    const bool drawn = (gFrame.flags & kFrameAnime) != 0, squares = (gFrame.flags & kFramePixelArt) != 0;

    // The two places
    float2 chart, tile;
    UvGradients gc, gt;
    if ((flags & kOwnChart) != 0) {
        const uint where = uint(m.custom0.w + 0.5) & 31; // which part of a picture that heads share
        const float scale = float(where & 7);
        chart = input.uv * scale - float2(float(where >> 3 & 1), float(where >> 4 & 1));
        gc.dx = input.gradients.dx * scale, gc.dy = input.gradients.dy * scale;
        tile = input.uv2, gt = input.gradients2;
    } else {
        chart = input.uv2, gc = input.gradients2;
        tile = input.uv / m.uvScale;
        gt.dx = input.gradients.dx / m.uvScale, gt.dy = input.gradients.dy / m.uvScale;
    }
    const bool face = (flags & kOwnChart) != 0 && !squares;
    const Frame along = frameOf(input.dpdx, input.dpdy, gt, input.normal);
    const float covers = max(length(gt.dx), length(gt.dy)); // of the tile, by a pixel
    const float3 V = s.view, L = gFrame.sunDirection.xyz;
    const float NoV = saturate(dot(input.normal, V));
    const float3 skin0 = three(m.custom0.y), skin1 = three(m.custom0.z), scale0 = three(m.custom1.y), scale1 = three(m.custom1.z);
    const uint detail = flags >> 4 & 15, shape = flags >> 8 & 7, stuff = flags >> 11 & 7, breath = flags >> 14 & 7, between = flags >> 19 & 7;
    float2 slope = float2(0.0);
    if (face && m.baseColorTexture != kNoTexture) {
        const uint brow = uint(m.custom0.w + 0.5) >> 5; // a bit for women, and the color: 6, 6 and 5 bits
        s.albedo = paintedFace(m, m.baseColor.rgb * input.color, input.uv, input.gradients, chart, gc, srgbToLinear(float3(float(brow >> 11 & 63) / 63.0, float(brow >> 5 & 63) / 63.0, float(brow & 31) / 31.0)), three(m.custom0.z).z, (brow >> 17) != 0);
        if (drawn) s.normal = input.normal;
    } else if (drawn && m.baseColorTexture != kNoTexture) {
        // Drawn skin is one color all over, and the same on head and body, whose pictures are not quite alike
        const float wide = max(0.25, max(length(input.gradients.dx), length(input.gradients.dy)) * 4.0);
        UvGradients far;
        far.dx = float2(wide, 0.0), far.dy = float2(0.0, wide);
        s.albedo *= lerp(float3(1.0), float3(0.76, 0.70, 0.66) / max(sampleColor(m.baseColorTexture, input.uv, far).rgb, 0.05), animeSimplify());
    }
    if (!drawn && ((flags & kOwnChart) != 0 || (chart.x < 0.6 && chart.y < 0.16))) joinNeck(s, input, tile);
    const float bony = m.custom3.w;
    if (bony > 0.0 && !squares && stuff == 0 && tile.y > 0.585 && tile.y < 0.90 && ((flags & kOwnChart) != 0 || (chart.x < 0.6 && chart.y < 0.16))) {
        const float2 at = tile * 10.0;
        const float here = neckRelief(at);
        const float2 rise = float2(neckRelief(at + float2(0.02, 0.0)) - here, neckRelief(at + float2(0.0, 0.02)) - here) / 0.02;
        const float2 steep = rise * 0.046 * bony;
        s.normal = normalize(s.normal - along.right * steep.x - along.down * steep.y);
        s.occlusion *= 1.0 - 0.55 * bony * saturate(-here);
    }
    float rough = s.roughness * exp2((skin0.x - 0.5) * 2.2);
    float shine = 0.0; // drawn: how much of it shows as a light spot
    float3 glow = float3(0.0);
    const float time = input.time;
    const float lie = tile.y * 0.32;

    // Other stuff than flesh
    if (stuff != 0) {
        const float size = stuff == 4 ? 26.0 : stuff == 5 ? 22.0 : stuff == 6 ? 40.0 : stuff == 2 ? 24.0 : 18.0; // cells once around
        const float count = size / kAround, seen = 1.0 - smoothstep(0.25, 0.7, covers * count);
        const float2 bend = float2(softChance(tile * count * 2.0, 32), softChance(tile * count * 2.0 + 77.0, 32)) - 0.5;
        const Cells c = cellsAt(tile * count + bend * (stuff == 5 ? 0.0 : 0.55), int(size) / 4 * 1);
        const float gray = luminance(s.albedo);
        const float soft = max(covers * count, 0.01);
        const float line = (1.0 - smoothstep(0.025, 0.05 + soft, c.border)) * seen;
        if (stuff == 1) { // stone
            s.albedo = lerp(float3(gray), s.albedo, 0.45) * (0.70 + 0.35 * c.chance * seen + 0.25 * (softChance(tile * count * 9.0, 64) - 0.5) * seen);
            s.albedo *= 1.0 - 0.65 * line;
            slope += c.across * (1.0 - smoothstep(0.0, 0.10, c.border)) * -0.9 * seen + (cellPoint(uint(c.chance * 65535.0) * 65537u) - 0.5) * 0.35 * seen;
            rough = 0.96;
        } else if (stuff == 2) { // ember: a crust, and what burns under it
            const float hot = 0.55 + 0.45 * sin(time * 1.3 + c.chance * 9.0 + tile.y * 9.0);
            s.albedo = lerp(float3(0.030, 0.022, 0.020), s.albedo * 0.16, 0.4) * (0.7 + 0.6 * c.chance);
            const float crack = (1.0 - smoothstep(0.015, 0.065 + soft * 0.7, c.border)) * lerp(0.6, 1.0, seen);
            glow += glowing(lerp(float3(1.0, 0.10, 0.01), float3(1.0, 0.55, 0.12), crack * hot), (crack * (0.35 + 0.75 * hot) + 0.05 * hot) * lerp(0.35, 1.0, seen) * (drawn ? 1.0 : 0.45)); // (brighter it would become white)
            slope += c.across * (1.0 - smoothstep(0.0, 0.16, c.border)) * -0.8 * seen;
            rough = 0.9;
        } else if (stuff == 3) { // shadow
            const float smoke = softChance(tile * 14.0 + float2(0.0, time * 0.5), 2) * 0.6 + softChance(tile * 30.0 - float2(0.0, time * 0.8), 4) * 0.4;
            s.albedo = s.albedo * 0.05 + 0.012 * smoke;
            const float rim = pow(1.0 - NoV, 2.5);
            glow += glowing(lerp(float3(0.22, 0.10, 0.42), saturateColor(m.baseColor.rgb, 1.5) * 0.5, 0.35), rim * (0.25 + 0.5 * smoke) + 0.10 * smoothstep(0.62, 0.80, smoke));
            rough = 0.75;
        } else if (stuff == 4) { // ice
            const float3 cold = lerp(float3(0.42, 0.68, 0.82), s.albedo, 0.30);
            s.albedo = cold * (0.80 + 0.35 * c.chance * seen) + 0.30 * line + 0.18 * pow(1.0 - NoV, 3.0);
            slope += (cellPoint(uint(c.chance * 65535.0) * 40503u) - 0.5) * 0.5 * seen;
            rough = 0.14, shine = 0.9;
            glow += glowing(float3(0.25, 0.55, 0.75), 0.035 + 0.06 * line);
        } else if (stuff == 5) { // crystal: flat faces, each with a hue of its own
            const float hue = c.chance * 1.7 + NoV * 1.4;
            const float3 bow = 0.5 + 0.5 * cos(6.2831853 * (hue + float3(0.0, 0.33, 0.67)));
            s.albedo = lerp(s.albedo * (0.55 + 0.9 * c.chance), bow * (0.35 + gray), 0.30) + 0.22 * line;
            slope += (cellPoint(uint(c.chance * 65535.0) * 40503u) - 0.5) * 1.5 * seen;
            rough = 0.08, shine = 1.0;
            glow += glowing(saturateColor(m.baseColor.rgb, 1.4), 0.05 + 0.10 * line);
        } else { // metal
            s.albedo = saturateColor(s.albedo, 0.9) * (0.92 + 0.16 * c.chance * seen);
            s.metallic = 1.0;
            slope += c.outwards * 0.22 * seen;
            rough = 0.30;
        }
        rough *= exp2((skin0.x - 0.5) * 1.4);
    }

    // What skin is like from near: `strength` is that of the pores, or of the texture that was chosen
    const float strength = skin1.y * (face && detail == 0 ? 0.35 : 1.0);
    float scaled = 0.0;
    float3 plain = s.albedo;

    // Scales
    if ((flags & kScaled) != 0 && m.customTexture3 != kNoTexture) {
        // Many small ones. Where they have no room for a few pixels each, a drawn picture has larger ones, fainter, twice and four
        // times as large: a scaled skin is never one flat color. A realistic one becomes smooth
        const float fine = covers * m.custom1.x;
        const float coarser = drawn ? clamp(log2(max(fine, 1e-4) / (squares ? 0.34 : 0.19)), 0.0, 2.0) : clamp(log2(max(fine, 1e-4) / 0.24), 0.0, 2.0);
        const float larger = floor(coarser + 0.5), halfway = abs(coarser - larger) * 2.0; // 1: right between two sizes, where both are faint
        const float below = (flags & kAllBelly) != 0 ? 1.0 : sampleData(m.customTexture3, chart, gc).g;
        // Across the belly lie wide ones, in rows
        const bool plates = below > 0.90 && shape != 3;
        const float2 count = m.custom1.x * exp2(-larger) * (plates ? float2(0.25, 0.80) : float2(1.0));
        const int period = max(int(count.x * kAround / 2.0 + 0.5), 1);
        const float wide = covers * max(count.x, count.y), seen = (1.0 - smoothstep(0.45, 1.0, wide)) * (drawn ? exp2(-0.55 * larger) * (1.0 - 0.45 * halfway * halfway) : exp2(-0.30 * larger) * (1.0 - 0.45 * halfway * halfway * step(0.01, coarser)));
        const Scale c = scaleAt(tile * count, plates ? 1 : shape, period);
        // Each has one color all over: that of the place where its middle is
        const float2 off = c.middle / count;
        const float turned = gt.dx.x * gt.dy.y - gt.dx.y * gt.dy.x;
        float2 there = float2(0.0);
        if (abs(turned) > 1e-9 * dot(gt.dx, gt.dx) + 1e-12) there = gc.dx * ((off.x * gt.dy.y - off.y * gt.dy.x) / turned) + gc.dy * ((off.y * gt.dx.x - off.x * gt.dx.y) / turned);
        const float far = length(there);
        if (!(far < 0.03)) there = far < 1e6 ? there * (0.03 / far) : float2(0.0);
        const float4 b = sampleData(m.customTexture3, chart + there * seen, gc);
        // At the edge of the scaled skin they are fewer and smaller, with skin between them
        const float grown = smoothstep(0.0, 0.75, b.a * 1.45 - c.chance * 0.45);
        scaled = b.a > 0.985 ? 1.0 : lerp(smoothstep(0.25, 0.75, b.a), smoothstep(0.0, 0.07 + wide * 0.4, c.border - 0.46 * (1.0 - grown)) * step(0.02, grown), seen);
        const float3 main = colorIn(m.custom1.w), belly = colorIn(m.custom2.x), accent = colorIn(m.custom2.y);
        float3 color = lerp(main, accent, saturate(b.r) * scale1.z);
        color = lerp(color, belly, b.g);
        color *= exp2((b.b - 0.5) * 1.6 * (0.4 + 0.6 * scale0.z));
        // Three shades of one color, and a lighter rim: each is a thing of its own, also from some steps away
        const float differs = drawn ? floor(c.chance * 3.0) * 0.5 - 0.5 : (floor(c.chance * 3.0) * 0.5 - 0.5) * 0.8 + (frac(c.chance * 3.0) - 0.5) * 0.3;
        color *= exp2(differs * (drawn ? 0.16 : 0.42) * (1.0 + 4.0 * scale0.z) * (squares ? 0.25 : 1.0) * seen);
        const float rim = (1.0 - smoothstep(0.05, 0.17 + wide * 0.2, c.border)) * smoothstep(0.35, 0.75, c.tip) * seen;
        color = lerp(color, saturateColor(color, 0.82) * 1.35 + 0.035, rim * (drawn ? 0.55 : 0.75) * (squares ? 0.0 : 1.0));
        // (Accents at the ends of the scales)
        color = lerp(color, lerp(color, accent, 0.55), smoothstep(0.55, 1.0, c.tip) * 0.35 * scale0.z * seen);
        const float ridge = 0.95 + 1.5 * scale0.x;
        if (drawn) {
            // An arc below each row, and the lower half of each a little lighter
            const float line = (1.0 - toneEdge(c.shade, 0.50, 0.12 + wide * 0.5)) * seen;
            color *= 1.0 - (0.42 + 0.30 * scale0.x) * (squares ? 0.5 : 1.0) * line;
            color *= 1.0 + (0.16 + 0.10 * scale0.x) * toneEdge(c.tip, 0.55, 0.05 + wide * 0.3) * seen;
        } else {
            color *= lerp(1.0, 0.16 + 0.84 * c.shade, (0.70 + 0.3 * scale0.x) * seen) * (0.84 + 0.30 * c.tip * seen);
            slope = lerp(slope, c.slope * ridge, scaled * seen);
        }
        const float bow = scale0.y;
        if (bow > 0.0) {
            const float hue = (drawn ? floor(NoV * 5.0) * 0.2 : NoV) * 1.6 + c.chance * 0.35;
            const float3 colors = 0.5 + 0.5 * cos(6.2831853 * (hue + float3(0.0, 0.33, 0.67)));
            color = lerp(color, color * 0.62 + colors * (0.08 + 0.42 * luminance(color)), bow * 0.70);
        }
        // Gold on their edges
        const float3 paint = three(m.custom3.y);
        const float edge = (1.0 - smoothstep(0.05, 0.10 + wide * 0.5, c.border)) * seen + 0.18 * (1.0 - seen);
        s.albedo = lerp(s.albedo, color, scaled);
        rough = lerp(rough, lerp(0.22, 0.98, scale1.x) * lerp(1.0, 0.45, scale1.y), scaled);
        shine = lerp(shine, saturate(scale1.y * 1.5 - 0.25) * (1.0 - 0.7 * scale1.x), scaled);
        if (scale1.y > 0.0) s.albedo += scaled * scale1.y * 0.10 * pow(1.0 - NoV, 3.0);
        if ((flags & kGilded) != 0) {
            const float gold = edge * scaled * paint.y;
            s.albedo = lerp(s.albedo, colorIn(m.custom3.z), gold);
            if (!drawn) s.metallic = max(s.metallic, gold * paint.z);
            rough = lerp(rough, lerp(0.6, 0.18, paint.z), gold);
        }
        if ((flags & kGlowBetween) != 0) {
            const float gap = lerp(0.22, 1.0 - smoothstep(0.10, 0.55 + wide * 0.4, c.shade), seen) * scaled;
            const float alive = gap * paint.x * moving(between, time, lie, 1u);
            s.albedo *= 1.0 - 0.8 * alive;
            glow += glowing(saturateColor(colorIn(m.custom3.x), 1.25), alive);
        }
    } else if ((flags & kGlowBetween) != 0) {
        // Without scales: the net that they would leave
        const float count = 72.0 / kAround, wide = covers * count, seen = 1.0 - smoothstep(0.30, 0.85, wide);
        const Scale c = scaleAt(tile * count, 3, 36);
        const float gap = lerp(0.16, 1.0 - smoothstep(0.02, 0.07 + wide * 0.6, c.border), seen);
        const float alive = gap * three(m.custom3.y).x * moving(between, time, lie, 1u);
        s.albedo *= 1.0 - 0.8 * alive;
        glow += glowing(saturateColor(colorIn(m.custom3.x), 1.25), alive);
    }

    // Pores and textures
    const float bare = 1.0 - scaled;
    if (bare > 0.0 && stuff != 1 && stuff != 5) {
        const float around = detail == 0 ? 220.0 : detail == 1 ? 72.0 : detail == 2 ? 96.0 : detail == 3 ? 100.0 : detail == 4 ? 64.0 : detail == 5 ? 28.0 : detail == 6 ? 40.0 : 32.0;
        const float count = around / kAround;
        const float seen = (1.0 - smoothstep(0.30, 0.80, covers * count)) * bare;
        if (seen > 0.0 && strength > 0.0) {
            const float2 p = tile * count;
            const float2 bend = detail == 1 || detail >= 5 ? (float2(softChance(p * 1.7, int(around) / 4), softChance(p * 1.7 + 77.0, int(around) / 4)) - 0.5) * 0.9 : float2(0.0);
            const Cells c = cellsAt((detail == 1 ? p * float2(0.55, 1.6) : p) + bend, max(int(around) / 4, 1));
            const float soft = covers * count;
            float line = 0.0, spot = 0.0;
            if (detail == 0) {
                spot = 1.0 - smoothstep(0.10, 0.34 + soft, c.middle);
                slope += c.outwards * spot * 2.2 * strength * seen;
                line = spot * 0.30;
            } else if (detail == 1) {
                line = 1.0 - smoothstep(0.0, 0.16 + soft, c.border);
                slope -= c.across * line * 0.75 * strength * seen;
            } else if (detail == 2) {
                slope -= c.outwards * 0.9 * strength * seen;
                line = smoothstep(0.35, 0.60, c.middle) * 0.7;
            } else if (detail == 3) {
                line = 1.0 - smoothstep(0.02, 0.20 + soft, c.border);
                slope -= (c.across * line * 0.9 + c.outwards * 0.35) * strength * seen;
            } else if (detail == 4) {
                line = 1.0 - smoothstep(0.02, 0.22 + soft, c.border);
                slope -= c.outwards * 1.5 * strength * seen;
            } else if (detail == 5) {
                line = 1.0 - smoothstep(0.01, 0.09 + soft, c.border);
                slope -= (c.across * line * 1.0 - (cellPoint(uint(c.chance * 65535.0) * 40503u) - 0.5) * 0.6) * strength * seen;
                s.albedo *= 1.0 + (c.chance - 0.5) * 0.45 * strength * seen;
            } else if (detail == 6) {
                const float ash = smoothstep(0.35, 0.75, softChance(p * 0.45, max(int(around) / 8, 1)) + 0.25 * (c.chance - 0.5));
                s.albedo = lerp(s.albedo, lerp(float3(luminance(s.albedo)), float3(0.34, 0.33, 0.32), 0.45), (0.25 + 0.6 * ash) * strength * bare);
                line = (1.0 - smoothstep(0.0, 0.06 + soft, c.border)) * 0.6;
            } else {
                line = 1.0 - smoothstep(0.015, 0.075 + soft, c.border);
                slope -= c.across * (1.0 - smoothstep(0.0, 0.16, c.border)) * 1.1 * strength * seen;
            }
            const float dark = detail == 0 ? 0.45 : detail == 7 ? 0.80 : detail == 5 ? 0.6 : detail == 3 ? 0.42 : detail == 4 ? 0.40 : 0.34;
            // (A drawn one has them as lines, and pores not at all)
            const float inked = drawn ? (detail == 0 ? 0.0 : toneEdge(line, 0.5, 0.12 + soft * 0.5) * 0.75) : line;
            s.albedo *= lerp(float3(1.0), lerp(float3(0.62, 0.42, 0.36), float3(0.4), detail >= 5 ? 0.7 : 0.0), inked * dark * strength * seen * 1.4);
            if (detail != 0) rough = lerp(rough, min(rough * 1.25 + 0.08, 1.0), strength * bare);
        }
        if (drawn && squares == false && detail == 0 && strength > 0.72) {
            // Drawn pores: a few dots, only where one is right before them
            const Cells c = cellsAt(tile * 90.0 / kAround, 22);
            const float near = (1.0 - smoothstep(0.10, 0.25, covers * 90.0 / kAround)) * smoothstep(0.72, 1.0, strength) * bare;
            s.albedo *= 1.0 - 0.16 * near * (1.0 - smoothstep(0.08, 0.13, c.middle)) * step(0.4, c.chance);
        }
    }

    // What was painted for this one
    if ((flags & kMarks) != 0 && m.customTexture1 != kNoTexture) {
        const float4 mark = sampleColor(m.customTexture1, chart, gc);
        float4 data = float4(0.5, 0.0, 0.5, 0.0);
        float3 bump = float3(0.0);
        if ((flags & kMarkData) != 0 && m.customTexture2 != kNoTexture) {
            data = sampleData(m.customTexture2, chart, gc);
            // (Heights of a fiftieth of a millimeter, by hand: what a pixel to the right and one below have)
            const float right = sampleData(m.customTexture2, chart + gc.dx, gc).b, below = sampleData(m.customTexture2, chart + gc.dy, gc).b;
            const float3 r1 = cross(input.dpdy, input.normal), r2 = cross(input.normal, input.dpdx);
            const float det = dot(input.dpdx, r1);
            const float2 rise = clamp((float2(right, below) - data.b) * 0.006, -0.02, 0.02);
            bump = (r1 * rise.x + r2 * rise.y) * sign(det) / max(abs(det), 1e-12);
            const float steep = length(bump);
            if (steep > 1.6) bump *= 1.6 / steep;
        }
        float4 laid = mark;
        if (drawn && mark.a > 0.0) {
            // As ink on a drawing: full, or not there. Between the two only what is meant to be a veil
            const float hard = squares ? 0.75 : 0.55;
            const float a = lerp(mark.a, smoothstep(0.08, 0.92, mark.a), hard);
            laid *= a / max(mark.a, 1e-4);
        }
        s.albedo = s.albedo * (1.0 - laid.a) + laid.rgb;
        s.metallic *= 1.0 - laid.a;
        rough = clamp(rough * exp2((data.r - 0.5) * 5.0), 0.05, 1.0);
        shine = max(shine, saturate((0.5 - data.r) * 2.6));
        if (data.g > 0.004) {
            const float3 own = mark.rgb / max(mark.a, 0.02);
            const float bright = max(own.r, max(own.g, own.b));
            const float alive = data.g * moving(uint(data.a * 4.0 + 0.5), time, lie, 7u);
            // (Light keeps its color when what it comes from is not lit as well)
            s.albedo *= 1.0 - 0.8 * alive;
            glow += glowing(saturateColor(own / max(bright, 0.2), 1.25), alive);
        }
        s.normal = normalize(s.normal - bump * (drawn ? 0.35 : 1.0));
    }

    // Grease and sweat, the fuzz that catches light at the rim, and light that goes through
    const float oil = skin0.z, sheen = skin0.y, through = skin1.x;
    if (!drawn) {
        rough *= lerp(1.0, 0.34, oil * bare);
        s.albedo += (0.5 * s.albedo + 0.10) * sheen * bare * pow(1.0 - NoV, 2.2) * 1.6;
        if (stuff == 0 && gFrame.sunDirection.w > 0.0) {
            const float NoL = dot(input.normal, L);
            const float edge = exp(-NoL * NoL * 22.0) * step(-0.6, NoL);
            const float3 blood = lerp(float3(1.0), float3(1.42, 0.86, 0.74), saturate(through * 1.25) * bare);
            s.albedo *= lerp(float3(1.0), blood, edge);
            // Against the light a thin rim of it comes through
            const float back = pow(saturate(dot(-L, V)), 4.0) * pow(1.0 - NoV, 2.0) * saturate(0.3 - NoL);
            s.emissive += s.albedo * float3(1.0, 0.35, 0.22) * gFrame.sunColor.rgb * gFrame.sunDirection.w * back * through * bare * 0.10;
        }
        s.normal = normalize(s.normal - along.right * slope.x * 0.45 - along.down * slope.y * 0.45);
    } else {
        // Drawn: a light spot where the sun is mirrored, with a hard edge; the rim; and a red band at the border of the shadow
        shine = max(shine, smoothstep(0.25, 1.0, oil) * bare);
        const float3 N = normalize(input.normal - (along.right * slope.x + along.down * slope.y) * 0.12);
        const float spot = dot(N, normalize(V + (gFrame.sunDirection.w > 0.0 ? L : float3(0.0, 1.0, 0.0))));
        const float size = lerp(0.990, 0.948, shine);
        s.albedo = lerp(s.albedo, min(s.albedo * 1.5 + 0.06 + 0.16 * luminance(s.albedo), float3(0.95)), toneEdge(spot, size, 0.004) * saturate(shine * 1.6) * 0.75);
        s.albedo = lerp(s.albedo, min(s.albedo * 1.25 + 0.06, float3(0.92)), toneEdge(1.0 - NoV, 0.70, 0.03) * smoothstep(0.3, 1.0, sheen) * bare * 0.7);
        if (stuff == 0 && gFrame.sunDirection.w > 0.0) {
            const float NoL = dot(s.normal, L);
            const float band = toneEdge(NoL, 0.08, 0.05) * (1.0 - toneEdge(NoL, 0.23, 0.02));
            s.albedo *= lerp(float3(1.0), float3(1.35, 0.82, 0.70), band * smoothstep(0.35, 1.0, through) * bare);
        }
        const float grain = skin0.x - 0.62; // rough skin
        if (grain > 0.0) {
            const float at = softChance(tile * 60.0 / kAround, 15) * 0.6 + softChance(tile * 150.0 / kAround, 38) * 0.4;
            s.albedo *= 1.0 - 0.16 * grain * 2.6 * toneEdge(at, 0.60, 0.03) * bare * (1.0 - smoothstep(0.2, 0.7, covers * 100.0));
        }
    }

    // Blood below the skin: without it skin is wax
    if (!drawn && stuff == 0) s.albedo = lerp(s.albedo, saturateColor(s.albedo, 1.25) * float3(1.03, 0.99, 0.97), 1.0 - scaled);
    s.tender = drawn && !squares && stuff == 0 ? 1.0 - 0.35 * scaled : 0.0; // (scales keep some of the hard light)

    // The skin itself glows
    const float lit = m.custom2.w;
    if (lit > 0.0) {
        const float3 color = colorIn(m.custom2.z);
        const float alive = moving(breath, time, lie, 3u);
        glow += glowing(color, lit * alive * (0.16 + 0.75 * pow(1.0 - NoV, 2.0)));
        s.albedo = lerp(s.albedo, s.albedo * 0.7 + color * 0.3, lit * 0.6);
    }
    s.emissive += glow;
    s.roughness = clamp(rough, 0.05, 1.0);
}
