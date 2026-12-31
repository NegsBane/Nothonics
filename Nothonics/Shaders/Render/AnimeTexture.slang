// The art style Anime: a material's picture as a painter would lay it down, in shapes of a few flat colors with hard borders,
// instead of the fine grain of a photograph. Worked out in the texture, not on the screen: shapes stay on the thing.
#pragma once
#include "Render/Materials.slang"
#include "Render/Anime.slang"

// `plain`: the picture as it is, at uv.
float3 paintedColor(uint texture, float2 uv, UvGradients g, float3 plain) {
    const float3 laid = paintedColor(texture, uv, g, plain, animeBrush());
    if ((gFrame.flags & kFramePixelArt) == 0) return laid;
    // In squares, grain and marks that have no room are left out: the average of three squares is there instead
    const float covers = max(length(g.dx), length(g.dy));
    UvGradients calm;
    calm.dx = float2(covers * 3.0, 0.0), calm.dy = float2(0.0, covers * 3.0);
    return lerp(laid, sampleColor(texture, uv, calm).rgb, smoothstep(0.018, 0.036, covers) * animeSimplify());
}
float3 paintedColor(uint texture, float2 uv, UvGradients g, float3 plain, float brush) {
    // How far apart the samples are: a part of the picture, but never less than what a pixel covers
    const float covers = max(length(g.dx), length(g.dy));
    const float apart = max(brush / 200.0, covers);
    UvGradients blur;
    blur.dx = float2(apart, 0.0), blur.dy = float2(0.0, apart);
    // Of eight sectors around the point, those with the least change in them give the color (a generalized Kuwahara filter):
    // grain goes, borders stay and become hard
    const float3 middle = sqrt(sampleColor(texture, uv, blur).rgb);
    float3 color = float3(0.0);
    float weights = 0.0;
    for (uint sector = 0; sector < 8; ++sector) {
        float3 sum = middle;
        float squares = luminance(middle) * luminance(middle);
        for (uint i = 0; i < 4; ++i) {
            const float angle = (float(sector) + (i == 0 ? 0.0 : i == 1 ? -0.3 : i == 2 ? 0.3 : 0.0)) * kPi * 0.25;
            const float radius = i == 0 ? 1.0 : i == 3 ? 3.0 : 2.1;
            const float3 c = sqrt(sampleColor(texture, uv + float2(cos(angle), sin(angle)) * radius * apart, blur).rgb);
            const float l = luminance(c);
            sum += c;
            squares += l * l;
        }
        const float3 mean = sum / 5.0;
        const float l = luminance(mean);
        const float spread = sqrt(max(squares / 5.0 - l * l, 0.0)) + 2e-3;
        const float weight = 1.0 / (spread * spread * spread * spread);
        color += mean * weight;
        weights += weight;
    }
    color /= weights;
    color *= color;

    // Few tones: steps of brightness around the color of the neighborhood
    const float wide = max(1.0 / 10.0, covers * 4.0);
    UvGradients far;
    far.dx = float2(wide, 0.0), far.dy = float2(0.0, wide);
    const float3 around = sampleColor(texture, uv, far).rgb;
    const float steps = log2(max(luminance(color), 1e-4) / max(luminance(around), 1e-4)) * 3.0;
    const float whole = floor(steps);
    const float tone = clamp(whole + smoothstep(0.38, 0.62, steps - whole), -5.0, 3.0) / 2.4;
    const float3 hue = lerp(around / max(luminance(around), 1e-4), color / max(luminance(color), 1e-4), 0.5);
    const float3 painted = hue * luminance(around) * exp2(tone);
    return lerp(plain, painted, animeSimplify());
}

// Walls, roofs and paving: pictures that are much larger than a thing, and repeat. The brush is wider there; in the distance
// stones and tiles become a calm pattern, not a wild one; and dark wood and stone are laid down lighter than they are, as
// backgrounds are painted, so that one can see something on them in the shade too.
// `floor`: 1 for what one walks on. Paving is wide and seen at a flat angle: its stones differ less, and less still farther away.
float3 paintedWall(uint texture, float2 uv, UvGradients g, float floor, float3 plain) {
    const float covers = max(length(g.dx), length(g.dy));
    UvGradients far;
    const float wide = max(1.0 / 6.0, covers * 4.0);
    far.dx = float2(wide, 0.0), far.dy = float2(0.0, wide);
    const float3 around = sampleColor(texture, uv, far).rgb;
    const float3 near = paintedColor(texture, uv, g, plain, animeBrush() * 1.5);
    float3 color = lerp(near, lerp(around, plain, 0.65), smoothstep(0.004, 0.014, covers) * animeSimplify());
    const float calm = floor * lerp(0.5, 0.85, smoothstep(0.004, 0.03, covers)) * animeSimplify();
    color = lerp(color, around * exp2(log2(max(color, 1e-4) / max(around, 1e-4)) * 0.6), calm);
    color = lerp(color, around, calm * 0.6);
    const float l = max(luminance(around), 1e-4);
    return color * lerp(1.0, clamp(pow(l / 0.22, -0.35), 1.0, 1.7), animeSimplify());
}

// The same in squares: each stone, tile or plank is one flat color of three, with a dark joint around it. The picture of the
// dark places (`shade`: its red) knows where they are. Where stones have no room any more, there are fewer and larger ones, as
// one draws a wall that is farther away: twice as large, four times, and then a calm color. Between two sizes both are
// weak, so that one comes out of the other.
float3 pixelWall(uint texture, uint shade, float2 uv, UvGradients g, float floor, float3 plain) {
    const float covers = max(length(g.dx), length(g.dy));
    const float least = lerp(5.5, 8.0, floor); // squares that a stone needs at least; it is about 0.11 of the picture wide
    const float larger = clamp(ceil(log2(least * covers / 0.11)), 0.0, 2.0);
    const float size = exp2(-larger), room = 0.11 / (covers * size);
    const float begins = smoothstep(least, least * 1.1, room), ends = larger > 0.0 ? 1.0 - smoothstep(least * 1.85, least * 2.0, room) : 1.0;
    const float clear = (larger > 1.5 ? begins : lerp(0.4, 1.0, begins)) * lerp(0.4, 1.0, ends) * (1.0 - 0.3 * larger);
    const float2 at = uv * size;
    UvGradients near, far, fine;
    near.dx = g.dx * size, near.dy = g.dy * size;
    far.dx = float2(1.0, 0.0), far.dy = float2(0.0, 1.0); // all of it
    const float3 around = sampleColor(texture, at, far).rgb;
    const float bright = max(luminance(around), 1e-4);

    const float3 stone = paintedColor(texture, at, near, plain, animeBrush() * 2.0);
    const float differs = log2(max(luminance(stone), 1e-4) / bright);
    const float tone = toneEdge(differs, 0.20, 0.02) - toneEdge(-differs, 0.26, 0.02);
    const float3 hue = lerp(around / bright, stone / max(luminance(stone), 1e-4), 0.5 * clear * abs(tone));
    float3 color = hue * bright * exp2(0.30 * tone * clear * lerp(1.0, 0.6, floor));

    // Farther away than that: a few flat marks, six to twelve squares apart
    const float scale = log2(covers * 6.0), along = frac(scale);
    const float mark = drawnChance(uv * float2(1.0, 2.2) * exp2(-ceil(scale)) + 71.0);
    color *= 1.0 - 0.13 * toneEdge(mark, 0.70, 0.02) * (larger > 1.5 ? 1.0 - smoothstep(least * 0.9, least, room) : 0.0) * smoothstep(0.0, 0.12, along) * (1.0 - smoothstep(0.88, 1.0, along));

    if (shade != kNoTexture) {
        const float line = max(covers * size * 0.5, 1.0 / 100.0);
        fine.dx = float2(line, 0.0), fine.dy = float2(0.0, line);
        const float usual = max(sampleData(shade, at, far).r, 0.05);
        const float deep = 1.0 - sampleData(shade, at, fine).r / usual;
        // A joint goes on on both sides, one square and a half away; what does not would be a dark dot
        const float2 ways[4] = {float2(1.0, 0.0), float2(0.0, 1.0), float2(0.7, 0.7), float2(0.7, -0.7)};
        float goesOn = 0.0;
        for (uint i = 0; i < 4; ++i) {
            const float2 side = ways[i] * max(covers * size, line) * 1.5;
            goesOn = max(goesOn, 1.0 - max(sampleData(shade, at + side, fine).r, sampleData(shade, at - side, fine).r) / usual);
        }
        color *= 1.0 - toneEdge(deep, 0.10, 0.02) * smoothstep(0.04, 0.07, goesOn) * clear * lerp(0.52, 0.28, floor);
    }
    return lerp(plain, color * clamp(pow(bright / 0.22, -0.35), 1.0, 1.7), animeSimplify());
}

// Normal maps: only the larger bumps. The finest ones would fray the borders between light and shadow.
UvGradients paintedBumps(UvGradients g) {
    const float apart = max(animeBrush() / 90.0, max(length(g.dx), length(g.dy)));
    UvGradients wide;
    wide.dx = float2(apart, 0.0), wide.dy = float2(0.0, apart);
    return wide;
}

// --- Ground ------------------------------------------------------------------------------------------------------------
// Pixel art: where the patches of paintedGround lie. It shows few squares of each repeat of the picture, and one sees it repeat:
// farther away chance alone makes the patches, and larger ones.
float groundPlace(float differs, float2 world, float covers) {
    const float near = 1.0 - smoothstep(0.012, 0.045, covers), middle = 1.0 - smoothstep(0.05, 0.15, covers);
    return clamp(differs * 0.7, -0.25, 0.25) * near + (0.4 + 0.2 * near) * middle * (drawnChance(world * 1.7 + 31.0) - 0.5) + 1.3 * (drawnChance(world * 0.45) - 0.5)
         + (1.0 - near) * 0.9 * (drawnChance(world * 0.13 + 5.0) - 0.5);
}

// Grass, earth and sand are laid down broadly: patches of a lighter and a darker tone, whose borders follow the picture. Where
// they lie is chance in the world, so that a picture that repeats does not show it. Far away it is one calm color.
float3 paintedGround(uint texture, float2 uv, UvGradients g, float2 world, float3 plain) {
    const float covers = max(length(g.dx), length(g.dy));
    // (Pixel art shows some twenty squares of each repeat: even a soft picture would be seen to repeat, so it asks for one color)
    const float wide = (gFrame.flags & kFramePixelArt) != 0 ? 1.0 : max(1.0 / 4.0, covers), some = max(1.0 / 30.0, covers);
    UvGradients far, near;
    far.dx = float2(wide, 0.0), far.dy = float2(0.0, wide);
    near.dx = float2(some, 0.0), near.dy = float2(0.0, some);
    const float3 around = sampleColor(texture, uv, far).rgb, here = sampleColor(texture, uv, near).rgb;
    const float differs = log2(max(luminance(here), 1e-4) / max(luminance(around), 1e-4));
    float place = clamp(differs * 1.3, -0.5, 0.5) + 1.5 * (drawnChance(world * 0.45) - 0.5) + 0.6 * (drawnChance(world * 1.7 + 31.0) - 0.5);
    if ((gFrame.flags & kFramePixelArt) != 0) place = groundPlace(differs, world, covers);
    const float edge = 0.03 + covers * 2.0;
    const float tone = smoothstep(0.42 - edge, 0.42 + edge, place) - smoothstep(0.38 - edge, 0.38 + edge, -place);
    const float3 color = lerp(around, here, 0.35 * (1.0 - smoothstep(0.02, (gFrame.flags & kFramePixelArt) != 0 ? 0.05 : 0.15, covers)));
    return lerp(plain, color * (1.0 + 0.13 * tone * (1.0 - smoothstep(0.02, 0.2, covers))), animeSimplify());
}

// --- Leaves ------------------------------------------------------------------------------------------------------------
// A drawn crown is a few clumps, each of one color, and its light and shadow end in the shapes of leaves. The normals say
// where the crown looks; the picture has leaves that are lighter and darker than others, and those fray the borders.

// How much of the picture is leaves, with the small gaps between them closed: clumps are full. `size`: how many meters the
// picture is large. Branches of trees are filled; grass, ears of grain and flowers stay the thin things they are.
float fullLeaves(uint texture, float2 uv, UvGradients g, float size, float alpha) {
    const float apart = max(1.0 / 80.0, max(length(g.dx), length(g.dy)));
    UvGradients wide;
    wide.dx = float2(apart, 0.0), wide.dy = float2(0.0, apart);
    return max(alpha, sampleColor(texture, uv, wide).a * 1.3 * smoothstep(1.2, 1.9, size));
}

// The same for pixel art: how much is leaves around here, over the cut of a half where the picture has clumps of them. A square is
// larger than a leaf; asked one by one, most squares of a branch would be holes. Near by, where a leaf has a few squares, it
// keeps its shape.
float leafClumps(uint texture, float2 uv, UvGradients g, float size, float alpha) {
    const float covers = max(length(g.dx), length(g.dy));
    const float near = alpha * (1.0 - smoothstep(0.012, 0.022, covers));
    UvGradients wide;
    if (size < 1.5) {
        // Grass, flowers and small plants stand on the lower side of their picture: gaps are closed only from blade to blade
        const float some = max(covers * 0.8, 1.0 / 256.0), beside = max(covers * 0.9, 1.0 / 128.0);
        wide.dx = float2(some, 0.0), wide.dy = float2(0.0, some);
        const float three = 0.4 * sampleColor(texture, uv, wide).a + 0.3 * sampleColor(texture, uv + float2(beside, 0.0), wide).a + 0.3 * sampleColor(texture, uv - float2(beside, 0.0), wide).a;
        return max(three * 0.5 / lerp(0.36, 0.14, saturate(covers * 12.0)), near);
    }
    const float apart = max(min(0.07 / size, 1.0 / 60.0), covers * 1.2);
    wide.dx = float2(apart, 0.0), wide.dy = float2(0.0, apart);
    return max(sampleColor(texture, uv, wide).a * 0.5 / lerp(0.40, 0.15, saturate(covers * 9.0)), near);
}

struct Leaves {
    float3 color;
    float chance; // -1 to 1, about the same all over a leaf
};

// Pixel art: all leaves of a crown have one green, and light alone makes others of it. Flowers and fruit are dots of their color.
// `size`: how many meters the picture is large; a picture of many meters shows many plants.
float3 leafColor(uint texture, float2 uv, UvGradients g, float size, float3 plain) {
    const float covers = max(length(g.dx), length(g.dy));
    const float wide = max(size > 20.0 ? 1.0 / 16.0 : 1.0 / 3.0, covers * 4.0), spot = max(1.0 / 60.0, covers);
    UvGradients far, some;
    far.dx = float2(wide, 0.0), far.dy = float2(0.0, wide);
    some.dx = float2(spot, 0.0), some.dy = float2(0.0, spot);
    const float3 around = sampleColor(texture, uv, far).rgb, here = sampleColor(texture, uv, some).rgb;
    const float3 a = around / max(luminance(around), 1e-4), h = here / max(luminance(here), 1e-4);
    return lerp(plain, lerp(around, saturateColor(here, 1.3) * 1.15, smoothstep(0.40, 0.55, length(a - h))), animeSimplify());
}

Leaves paintedLeaves(uint texture, float2 uv, UvGradients g, float3 plain) {
    const float covers = max(length(g.dx), length(g.dy));
    const float wide = max(1.0 / 24.0, covers * 4.0), leaf = max(1.0 / 110.0, covers);
    UvGradients far, some;
    far.dx = float2(wide, 0.0), far.dy = float2(0.0, wide);
    some.dx = float2(leaf, 0.0), some.dy = float2(0.0, leaf);
    const float3 around = sampleColor(texture, uv, far).rgb, here = sampleColor(texture, uv, some).rgb;
    const float differs = log2(max(luminance(here), 1e-4) / max(luminance(around), 1e-4));
    Leaves out;
    // Flowers and fruit keep their color; the green is that of the neighborhood
    const float3 a = around / max(luminance(around), 1e-4), h = here / max(luminance(here), 1e-4);
    const float other = smoothstep(0.35, 0.7, length(a - h));
    out.color = lerp(plain, lerp(around, here, other) * (1.0 + 0.10 * smoothstep(0.15, 0.25, differs) - 0.10 * smoothstep(0.15, 0.25, -differs)), animeSimplify());
    out.chance = clamp(differs * 2.0, -1.0, 1.0);
    return out;
}

// --- Hair --------------------------------------------------------------------------------------------------------------
// Drawn hair is laid down in tufts, each of one tone, whose points make the borders between light and dark. A picture has
// them (MaterialDesc::tuftTexture; the pack Models paints it with Blender/DrawnFur.py).

struct Tufts {
    float3 color;
    float chance; // -1 to 1, the same all over a tuft: it frays the border of a shadow into points
    float bare;   // over 0: smooth skin, with one border between light and shadow, where it faces the sun this much
};

// `contrast`: of the tufts, 1 for fur.
Tufts paintedHair(uint texture, uint tufts, float2 uv, UvGradients g, float3 plain, bool locks) {
    const float contrast = locks ? 0.5 : 1.0; // of a head of hair, whose alpha is its shape
    // The coat's own color: from far around, as a few tones are all that is left of the rest
    const float4 tuft = sampleData(tufts, uv, g);
    const float wide = max(1.0 / 14.0, max(length(g.dx), length(g.dy)) * 4.0);
    UvGradients far, some;
    far.dx = float2(wide, 0.0), far.dy = float2(0.0, wide);
    some.dx = float2(wide * 0.25, 0.0), some.dy = float2(0.0, wide * 0.25);
    const float3 around = sampleColor(texture, uv, far).rgb, here = sampleColor(texture, uv, some).rgb;
    const float3 hue = lerp(around, here * luminance(around) / max(luminance(here), 1e-4), 0.4);
    if (!locks && tuft.a < 0.75) {
        // Painted whole, with marks, scales, feathers and faces: how bright each place is, in stops (DrawnFur.py). Only the hue
        // is looked up in the soft picture: its brightness would lay rings of shade over flat tones
        some.dx = float2(wide * 0.12, 0.0), some.dy = float2(0.0, wide * 0.12);
        const float3 near = lerp(sampleColor(texture, uv, some).rgb, around, tuft.a < 0.375 ? 0.5 : 0.0);
        const float3 drawn = near / max(luminance(near), 1e-4) * exp2(tuft.r * 8.0 - 7.5);
        Tufts whole;
        whole.color = lerp(plain, drawn, animeSimplify());
        whole.chance = tuft.g * 2.0 - 1.0;
        whole.bare = tuft.a < 0.19 ? 0.02 : tuft.a < 0.375 ? 0.24 : 0.0; // on a face only what is turned away
        // On smooth skin the border would follow the triangles of the model: it swings a little instead, as a hand draws it
        const float2 at = uv * 34.0;
        if (whole.bare > 0.0) whole.chance = 0.3 * sin(at.x + 1.7 * sin(at.y * 0.7)) * sin(at.y * 1.1 + 1.3 * sin(at.x * 0.8));
        return whole;
    }
    const float light = smoothstep(0.60, 0.64, tuft.r), dark = 1.0 - smoothstep(0.36, 0.40, tuft.r), deep = 1.0 - smoothstep(0.14, 0.18, tuft.r);
    const float level = (1.0 + contrast * (0.70 * light - 0.46 * dark - 0.24 * deep)) * (1.0 - contrast * 0.6 * tuft.b);
    Tufts out;
    out.color = lerp(plain, hue * level * 1.3, animeSimplify());
    out.chance = tuft.g * 2.0 - 1.0;
    out.bare = 0.0;
    return out;
}

// --- People ------------------------------------------------------------------------------------------------------------

// Cloth and polished metal: the color of the whole picture, without its weave and noise.
float3 plainColor(uint texture, float2 uv, float3 plain) {
    UvGradients whole;
    whole.dx = float2(1.0, 0.0), whole.dy = float2(0.0, 1.0);
    return lerp(plain, sampleColor(texture, uv, whole).rgb, animeSimplify());
}

// Skin: one color, on which few lines make the face. The picture of its features (Blender/DrawnFaces.py) has distances to
// them, so that a line is sharp from near and, from far, never thinner than what a pixel shows of it.
float3 drawnSkin(uint texture, uint features, float2 uv, UvGradients g, float3 plain) {
    const float covers = max(length(g.dx), length(g.dy));
    const float wide = max(0.25, covers * 4.0);
    UvGradients far, near;
    far.dx = float2(wide, 0.0), far.dy = float2(0.0, wide);
    float3 color = sampleColor(texture, uv, far).rgb;
    if (features != kNoTexture) {
        const float3 f = sampleData(features, uv, g).rgb;
        const float pixel = clamp(covers * 62.0, 0.004, 0.3); // of these distances
        const float beard = 1.0 - smoothstep(0.30, 0.34, f.b);
        color *= lerp(float3(1.0), float3(0.80, 0.78, 0.80), beard * saturate(1.0 - f.b * 2.0));
        color *= lerp(float3(1.0), float3(1.0, 0.78, 0.74), smoothstep(0.5, 1.0, f.b));
        near.dx = float2(max(covers, 1.0 / 128.0), 0.0), near.dy = float2(0.0, max(covers, 1.0 / 128.0));
        const float3 lips = saturateColor(sampleColor(texture, uv, near).rgb, 1.35);
        color = lerp(color, min(lips, color * 0.95), smoothstep(0.5 - 0.5 * pixel, 0.5 + 0.5 * pixel, f.g));
        color *= lerp(float3(1.0), float3(0.20, 0.10, 0.08), smoothstep(0.5 - 0.75 * pixel, 0.5 + 0.3 * pixel, f.r));
    }
    return lerp(plain, color, animeSimplify());
}

// Pixel art: an eye that is a square or two is all dark, or what glows in it.
float3 distantEye(float3 tint) {
    const float white = smoothstep(0.75, 0.95, min(tint.r, min(tint.g, tint.b)));
    return lerp(tint * lerp(0.25, 1.0, smoothstep(0.2, 0.5, max(tint.r, max(tint.g, tint.b)))), float3(0.035, 0.018, 0.015), white);
}

// An eye: white, iris and pupil, each of one or two tones, and a spark. `shade`: how dark the lid makes it.
float3 drawnEye(float3 tint, float2 uv, UvGradients g, float shade) {
    const float2 at = uv - 0.5;
    const float r = length(at), soft = max(max(length(g.dx), length(g.dy)) * 0.7, 0.002);
    const float white = smoothstep(0.75, 0.95, min(tint.r, min(tint.g, tint.b))); // nobody chose a color
    const float3 iris = lerp(tint, float3(0.36, 0.20, 0.07), white);
    const float dark = 1.0 - smoothstep(0.66, 0.70, shade);
    float3 color = float3(0.82, 0.79, 0.75) * lerp(1.0, 0.62, dark);
    float3 inner = iris * lerp(1.25, 0.6, smoothstep(-0.03 - soft, -0.03 + soft, -at.y));
    inner *= lerp(1.0, 0.3, smoothstep(0.112 - soft, 0.112 + soft, r));
    inner = lerp(inner, float3(0.012), 1.0 - smoothstep(0.062 - soft, 0.062 + soft, r));
    color = lerp(color, inner, 1.0 - smoothstep(0.142 - soft, 0.142 + soft, r));
    return lerp(color, float3(1.0), 1.0 - smoothstep(0.026 - soft, 0.026 + soft, length(at - float2(-0.05, -0.05))));
}
