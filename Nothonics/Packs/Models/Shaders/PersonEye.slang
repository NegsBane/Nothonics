// The eyes of somebody with a configuration (People/Eyes.cpp): iris, pupil and white from numbers alone, without a picture, in all
// styles. One material serves both eyes: the second coordinates say which one it is (x under 0: the left one).
//
//   custom0: x pattern | pupil << 4 | effect << 8, y color of the right iris, z of the left one, w second color
//   custom1: x white, y glow, z variation, redness, highlights, w reflections, how much it glows
//   custom2: x radius of the iris in the picture of an eye, y of the pupil as a part of that
#define NT_MATERIAL_SURFACE 1
#include "Render/Material.slang"

float3 three(float v) {
    const uint n = uint(v);
    return float3(float(n >> 16 & 255), float(n >> 8 & 255), float(n & 255)) / 255.0;
}
float3 colorIn(float v) { return srgbToLinear(three(v)); }
float3 glowing(float3 color, float much) { // as in PersonSkin.slang
    const float3 sky = (gFrame.flags & kFrameIbl) != 0 ? max(gIrradianceSH[0].rgb * 0.282095, 0.0) * gFrame.ambient.w : gFrame.ambient.rgb;
    return color * much * 0.9 * max(luminance(gFrame.sunColor.rgb) * gFrame.sunDirection.w / kPi + luminance(sky), 120.0);
}

// Below 0: inside of the pupil. q: 1 is the edge of the iris; x to the right, y down
float pupilAt(uint kind, float2 q, float size) {
    const float r = length(q);
    const float2 a = abs(q);
    if (kind == 1) return (length(float2(a.x / max(size * 0.42, 0.05), a.y / 0.93)) - 1.0) * size * 0.42;          // slit
    if (kind == 2) return (length(float2(a.x / max(size * 0.85, 0.08), a.y / 0.95)) - 1.0) * size * 0.85;          // wide slit
    if (kind == 3) {                                                                                               // horizontal, as goats have
        const float2 box = a - float2(0.74, size * 0.52) + 0.12;
        return length(max(box, 0.0)) + min(max(box.x, box.y), 0.0) - 0.12;
    }
    if (kind == 4) {                                                                                               // cross
        const float arm = size * 0.30, reach = size * 1.45;
        return min(max(a.x - arm * (1.25 - 0.6 * a.y), a.y - reach), max(a.y - arm * (1.25 - 0.6 * a.x), a.x - reach));
    }
    if (kind == 5) {                                                                                               // star
        const float turn = atan2(q.x, -q.y), part = 6.2831853 / 5.0;
        const float t = abs(turn - part * floor(turn / part + 0.5));
        const float outer = size * 1.55, inner = outer * 0.42;
        const float2 p = r * float2(cos(t), sin(t));
        const float2 tip = float2(outer, 0.0), dent = inner * float2(cos(part * 0.5), sin(part * 0.5));
        const float2 e = dent - tip;
        return dot(p - tip, normalize(float2(e.y, -e.x))) * -1.0;
    }
    if (kind == 6) return abs(r - size * 1.10) - size * 0.26;                                                       // ring
    if (kind == 7) return min(length(q - float2(size * 0.85, 0.0)), length(q + float2(size * 0.85, 0.0))) - size * 0.62; // two
    if (kind == 8) return 1.0;                                                                                     // none
    return r - size;
}

float lineTo(float2 p, float2 a, float2 b) {
    const float2 d = b - a;
    return length(p - a - d * saturate(dot(p - a, d) / dot(d, d)));
}

void materialPixel(inout Surface s, MaterialInput input) {
    const GpuMaterial m = input.material;
    const uint flags = uint(m.custom0.x + 0.5), pattern = flags & 15, pupil = flags >> 4 & 15, effect = flags >> 8 & 7;
    const bool drawn = (gFrame.flags & kFrameAnime) != 0;
    const float3 iris = colorIn(input.uv2.x < 0.0 ? m.custom0.z : m.custom0.y), second = colorIn(m.custom0.w), white = colorIn(m.custom1.x);
    const float3 much = three(m.custom1.z), more = three(m.custom1.w);
    const float variation = much.x, redness = much.y, highlight = much.z, reflection = more.x, glow = more.y;
    const float2 at = input.uv - 0.5;
    // Across a street an eye is a few pixels: a larger iris makes it look at somebody still
    const float covers = max(length(input.gradients.dx), length(input.gradients.dy)), far = (gFrame.flags & kFramePixelArt) != 0 ? 0.0 : smoothstep(0.018, 0.085, covers);
    const float fair = smoothstep(0.05, 0.20, m.custom2.z); // the skin around it: the white of an eye is darker than light skin from afar, but never as dark as dark skin
    const float wide = m.custom2.x * (1.0 + (0.20 + 0.30 * fair) * far);
    const float2 q = at / wide;
    const float r = length(q);
    const float2 way = r > 1e-4 ? q / r : float2(1.0, 0.0);
    const float pixel = max(max(length(input.gradients.dx), length(input.gradients.dy)) / wide, 0.004), soft = drawn ? pixel * 0.7 : pixel * 0.9 + 0.015;
    const float lid = input.color.r; // how dark the lid makes it
    const float time = input.time;

    // The white, with fine veins from the corners
    float3 ball = white * (drawn ? 0.68 : 0.54) * (1.0 - (0.30 + 0.48 * fair) * far);
    const float2 fine = float2(at.x * 9.0 + 0.6 * drawnChance(at * 30.0), at.y * 34.0);
    const float vein = pow(1.0 - abs(drawnChance(fine) * 2.0 - 1.0), drawn ? 7.0 : 5.0) * smoothstep(0.9, 1.9, r) * (1.0 - smoothstep(0.35, 0.9, pixel * 1.4));
    ball = lerp(ball, ball * float3(1.0, 0.62, 0.58), saturate(redness * (0.35 + 0.65 * smoothstep(0.8, 2.6, r))));
    ball = lerp(ball, float3(0.55, 0.05, 0.04), saturate(vein * (0.10 + 1.7 * redness)) * step(0.02, redness));
    if (!drawn) ball = lerp(ball, ball * float3(1.0, 0.80, 0.74), smoothstep(1.9, 3.0, r) * 0.5);

    // The iris: fibers, and the second color as the pattern says
    const float turn = atan2(q.x, -q.y);
    const float fiber = drawnChance(way * 13.0 + r * 1.3) * 0.6 + drawnChance(way * 29.0 + r * 2.0) * 0.4;
    float mix = 0.0, tone = 1.0, light = 0.0;
    const float edge = drawn ? 0.02 + pixel : 0.12;
    if (pattern == 0) mix = variation * (1.0 - smoothstep(0.50 - edge, 0.62 + edge, r + 0.22 * (fiber - 0.5)));
    else if (pattern == 1) { // rays
        const float rays = 0.5 + 0.5 * cos(turn * 14.0 + 2.0 * (fiber - 0.5));
        mix = (0.35 + 0.65 * variation) * smoothstep(0.55 - edge, 0.55 + edge, rays * (1.25 - 0.5 * r));
    } else if (pattern == 2) { // flecks
        const float2 cell = floor(q * 4.6 + 20.0);
        const uint h = hash(uint(cell.x) * 7919u + uint(cell.y) * 104729u);
        const float2 spot = cell + 0.25 + 0.5 * float2(random01(h), random01(h + 9u)) - 20.0 - q * 4.6;
        mix = step(1.0 - 0.25 - 0.6 * variation, random01(h + 5u)) * (1.0 - smoothstep(0.22, 0.22 + edge * 3.0, length(spot)));
    } else if (pattern == 3) mix = (0.3 + 0.7 * variation) * smoothstep(-edge * 3.0, edge * 3.0, cos(r * 19.0) - 0.1);
    else if (pattern == 4) mix = (0.45 + 0.55 * variation) * (1.0 - smoothstep(0.66 - edge * 0.6, 0.66 + edge * 0.6, r + 0.06 * (fiber - 0.5)));
    else if (pattern == 5) mix = (0.5 + 0.5 * variation) * (1.0 - smoothstep(0.75 - edge, 0.75 + edge, abs(turn - 2.1) + 0.15 * (fiber - 0.5)));
    else if (pattern == 6) {
        const float smoke = drawnChance(q * 2.4 + 9.0) * 0.6 + drawnChance(q * 5.5 + 3.0 + float2(time * 0.12, 0.0)) * 0.4;
        mix = (0.35 + 0.65 * variation) * smoothstep(0.52 - edge * 2.0, 0.52 + edge * 2.0, smoke), tone = 0.75 + 0.4 * smoke;
    } else if (pattern == 7) { // of a reptile: a net of veins, lighter towards the pupil
        const float net = 1.0 - abs(drawnChance(q * 6.5 + 40.0) * 2.0 - 1.0), grain = drawnChance(q * 17.0 + 11.0);
        mix = variation * (0.8 * smoothstep(0.72 - edge, 0.80 + edge, net) + 0.4 * (1.0 - r)), tone = (1.18 - 0.45 * r) * (0.86 + 0.28 * (drawn ? step(0.55, grain) : grain));
    } else if (pattern == 8) { // molten: it flows
        const float flow = drawnChance(q * 3.2 + float2(sin(time * 0.3), time * 0.35) + 20.0) * 0.65 + drawnChance(q * 8.0 - float2(0.0, time * 0.6) + 60.0) * 0.35;
        const float vent = smoothstep(0.50 - edge, 0.60 + edge, flow);
        mix = vent * (0.4 + 0.6 * variation), tone = 0.45 + 0.9 * vent, light = 0.35 * vent;
    } else if (pattern == 9) { // tongues of fire around the pupil
        const float tongue = 0.42 + 0.34 * pow(abs(sin(turn * 4.5 + 0.6 * sin(time * 1.4))), 1.5) + 0.16 * sin(turn * 11.0 - time * 2.0);
        mix = (0.55 + 0.45 * variation) * (1.0 - smoothstep(tongue - edge, tongue + edge, r)), tone = 0.55 + 0.6 * mix, light = 0.25 * mix;
    } else if (pattern == 10) { // nothing in there but a ring
        const float ring = smoothstep(0.76 - edge, 0.80, r) * (1.0 - smoothstep(0.92, 0.96 + edge, r));
        tone = 0.02 + ring * 1.3, mix = variation * ring * step(0.5, fiber), light = 0.3 * ring;
    } else if (pattern == 11) {
        const float arm = frac(turn / 6.2831853 * 3.0 + r * 1.6 - time * 0.06);
        mix = (0.45 + 0.55 * variation) * (smoothstep(0.0, edge * 2.0 + 0.05, arm) - smoothstep(0.5, 0.55 + edge * 2.0, arm)), tone = 0.7 + 0.5 * mix;
    } else if (pattern == 12) { // a star in a ring
        float d = 9.0;
        for (int i = 0; i < 5; ++i) {
            const float a = float(i) * 2.5132741, b = float(i + 1) * 2.5132741;
            d = min(d, lineTo(q, 0.84 * float2(sin(a), -cos(a)), 0.84 * float2(sin(b), -cos(b))));
        }
        d = min(d, abs(r - 0.84));
        const float sign = 1.0 - smoothstep(0.045, 0.06 + edge, d);
        mix = sign * (0.6 + 0.4 * variation), tone = 0.55 + 0.9 * sign, light = 0.35 * sign;
    }
    float3 inner = lerp(iris, second, saturate(mix)) * tone;
    if (drawn) {
        // Painted: dark below the lid, light where the light comes out again, fibers, and a dark ring
        inner *= lerp(1.75, 0.42, smoothstep(-0.55, 0.45, -q.y)) * (0.80 + 0.40 * fiber);
        inner *= lerp(1.0, 0.16, smoothstep(0.72, 0.98, r));
    } else {
        inner *= (0.62 + 0.76 * fiber) * (0.85 + 0.5 * (1.0 - smoothstep(-0.9, 0.1, -q.y))); // light collects across from where it comes in
        inner *= lerp(1.0, 0.22, smoothstep(0.76, 1.0, r));
        inner *= 1.35;
    }

    // The pupil
    const float hole = 1.0 - smoothstep(-soft * 0.5, soft, pupilAt(pupil, q, m.custom2.y));
    float3 dark = float3(0.010);

    if (effect == 1 || effect == 2) { // blind, clouded
        const float veil = effect == 1 ? 0.86 : 0.40 + 0.30 * smoothstep(0.35, 0.65, drawnChance(q * 1.7 + 5.0));
        const float3 milk = float3(0.66, 0.71, 0.74) * (0.82 + 0.18 * drawnChance(q * 2.2));
        inner = lerp(inner, milk * lerp(1.0, 0.72, smoothstep(0.80, 0.95, r)), veil), dark = lerp(dark, milk * 0.72, veil * 0.92);
    } else if (effect == 3) { // a made one: plates around a lens
        const float plate = frac(turn / 6.2831853 * 6.0 + 0.5), gap = min(plate, 1.0 - plate) * r;
        const float ring = min(abs(r - 0.62), abs(r - 0.90));
        const float3 steel = lerp(float3(0.42, 0.44, 0.47), iris, 0.25) * (0.75 + 0.4 * step(0.62, r));
        inner = lerp(float3(0.03), steel, smoothstep(0.012, 0.03 + pixel, gap) * smoothstep(0.02, 0.045 + pixel, ring));
        const float lens = 1.0 - smoothstep(0.05, 0.08 + pixel, abs(r - m.custom2.y * 1.18));
        light = max(light, lens * 0.9), inner = lerp(inner, iris * 1.4, lens);
        if (!drawn) s.metallic = 0.6 * (1.0 - smoothstep(0.98, 1.02, r)) * (1.0 - hole);
    } else if (effect == 4) { // a night sky, over the pupil too
        const float2 cell = floor(q * 5.0 + 30.0);
        const uint h = hash(uint(cell.x) * 7919u + uint(cell.y) * 104729u + 3u);
        const float2 star = cell + 0.2 + 0.6 * float2(random01(h), random01(h + 9u)) - 30.0 - q * 5.0;
        const float shines = (1.0 - smoothstep(0.06, 0.16 + pixel * 3.0, length(star))) * step(0.35, random01(h + 5u)) * (0.6 + 0.4 * sin(time * 2.0 + float(h & 15)));
        inner = lerp(inner * 0.28, float3(0.95), shines), dark = lerp(iris * 0.10, float3(0.95), shines), light = max(light, shines);
    }
    inner = lerp(inner, dark, hole);

    const float inside = 1.0 - smoothstep(1.0 - soft, 1.0 + soft, r);
    float3 color = lerp(ball, inner, inside);
    const float shade = drawn ? lerp(1.0, 0.42, 1.0 - smoothstep(0.45, 0.98, lid)) : lerp(0.22, 1.0, saturate(lid * 1.1));
    color *= lerp(shade, 1.0, inside * (drawn ? 1.0 : 0.35)) * (1.0 - 0.42 * fair * far);

    // What it mirrors: a bright spot, a small one across from it, and the sky as a veil
    const float spot = 1.0 - smoothstep(0.17 - soft, 0.17 + soft, length((q - float2(-0.34, -0.36)) * float2(1.0, 0.86)) - 0.07 * (highlight - 0.6));
    const float small = 1.0 - smoothstep(0.08 - soft, 0.08 + soft, length(q - float2(0.36, 0.40)));
    const float seen = smoothstep(0.02, 0.25, highlight);
    color = lerp(color, float3(1.0), saturate(spot * seen * (0.55 + 0.6 * highlight)) * (1.0 - 0.75 * far));
    color = lerp(color, float3(1.0), small * smoothstep(0.55, 1.0, highlight) * 0.75);
    if (drawn) {
        const float crescent = inside * (1.0 - hole) * toneEdge(q.y, 0.30, soft) * toneEdge(length(q - float2(0.0, -0.35)), 0.92, soft) * (1.0 - toneEdge(r, 0.80, soft));
        color = lerp(color, min(color * 1.7 + 0.10, float3(1.0)), crescent * smoothstep(0.30, 1.0, reflection));
        color = lerp(color, color * 0.6 + 0.4, inside * toneEdge(-q.y + 0.35 * q.x, 0.52, soft) * smoothstep(0.75, 1.0, reflection) * 0.5);
    } else {
        color += reflection * 0.10 * inside * (1.0 - smoothstep(-0.9, -0.1, q.y));
        s.roughness = lerp(lerp(0.60, 0.035, reflection), 0.75, far), s.occlusion = max(s.occlusion, 0.55);
    }

    // Glow: iris and white around it, and more of it where the pattern burns
    if (glow > 0.0) {
        const float3 fire = colorIn(m.custom1.y);
        const float much = glow * (inside * (1.0 - hole * (1.0 - 0.45 * glow)) * (0.75 + 0.8 * light) + (1.0 - inside) * 0.22 * glow * exp(-(r - 1.0) * 2.0) * smoothstep(0.05, 0.55, luminance(white)));
        s.emissive += glowing(lerp(fire, saturate(fire + 0.35), 0.5 * inside * glow * (1.0 - r)), much * 1.25);
        color = lerp(color, color * 0.5 + fire * 0.5, inside * glow * (1.0 - hole) * 0.7);
    } else s.emissive += glowing(lerp(iris, second, saturate(mix)), light * 0.35 * inside * (1.0 - hole));
    if (effect == 3) s.emissive += glowing(iris, light * 0.8 * inside);

    if ((gFrame.flags & kFramePixelArt) != 0) {
        const float square = pixelSize(-mul(gFrame.view, float4(input.world, 1.0)).z);
        const float far = (gInstances[input.instance].figure & kFigure) != 0 ? eyesClose(square) : smallness(square);
        // From afar an eye is a square or two: dark, or of the color of what glows in it. A pale one stays pale
        const float pale = effect == 1 ? 1.0 : 0.0, black = 1.0 - smoothstep(0.02, 0.12, luminance(white));
        float3 one = lerp(iris * 0.30, float3(0.55, 0.60, 0.63), pale);
        one = lerp(one, iris * 0.9, black);
        if (glow > 0.0) one = lerp(one, colorIn(m.custom1.y), glow);
        color = lerp(color, one, far);
    }
    s.albedo = color;
    if (drawn && (gFrame.flags & kFramePixelArt) == 0) s.skin = true, s.tender = 1.0; // light goes around it as around the face, and no line but that of the lid
    s.alpha = 1.0;
    s.normal = normalize(input.normal);
}
