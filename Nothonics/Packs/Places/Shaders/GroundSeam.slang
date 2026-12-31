// Where two or three grounds meet, or a wall and what gathers at its foot. The vertices say how much each of them there is of (Seams.h);
// chance and the pictures' own dark places decide, pixel by pixel, which one is seen: grass comes in between paving stones, a slab
// loses its corner, snow lies over a road in tongues. No pixel is a mixture of two: each is drawn as its own material everywhere is.
//
//   custom0: the numbers of the three materials, from the lowest to the highest; the last one is -1 if there are two. And what they
//            are, four bits each: the line lies where it did the last time, whatever number a material has got today
//   custom1: how much the dark places of each count, and how far the line wanders; 0: it does not, and is a joint
#define NT_MATERIAL_CHOICE 1
#include "Render/Material.slang"

// From -0.5 to 0.5, by place (m): broad bays, then hands, then fingers
float wander(float2 at) { return 0.62 * (drawnChance(at * 0.8) - 0.5) + 0.40 * (drawnChance(at * 2.7 + 11.0) - 0.5) + 0.20 * (drawnChance(at * 9.0 + 5.0) - 0.5); }

uint materialChoice(VertexOut input, GpuMaterial seam, inout float3 color) {
    const float2 at = input.uv; // m, along the surface
    const UvGradients g = uvGradients(at);
    // (chance goes on around the corners of a wall, where the pictures begin anew)
    const float2 place = abs(input.normal.y) > 0.6 ? input.world.xz : float2(input.world.x + 0.6 * input.world.z, input.world.y);
    const bool drawn = (gFrame.flags & kFrameAnime) != 0;
    float3 much = float3(0.0, 1.0 - color.r, 1.0 - color.g);
    much.x = saturate(1.0 - much.y - much.z);
    color = float3(1.0);
    float best = -1.0, next = -1.0;
    uint first = 0, second = 0;
    for (uint i = 0; i < 3; ++i) {
        if (much[i] < 0.004 || seam.custom0[i] < 0.0) continue;
        const GpuMaterial m = gMaterials[uint(seam.custom0[i])];
        UvGradients own;
        own.dx = g.dx * m.uvScale, own.dy = g.dy * m.uvScale;
        float dark = 0.0;
        // (A drawn border is a clean one: what is finer than a finger is left out)
        if (m.metalRoughTexture != kNoTexture) dark = (0.86 - sampleData(m.metalRoughTexture, at * m.uvScale, drawn ? paintedBumps(own) : own).r) * seam.custom1[i];
        // Where there is nearly none of it, chance has no say either: at the end of the strip only the one is left
        const float score = much[i] + (wander(place + float(uint(seam.custom0.w) >> (4 * i) & 15) * 37.0) * seam.custom1.w - dark) * min(much[i] * 4.0, 1.0);
        if (score > best) next = best, second = first, best = score, first = i;
        else if (score > next) next = score, second = i;
    }
    if (next > -0.9 && seam.custom1.w == 0.0) {
        // Two floors that somebody laid: a joint
        const float beside = best - next, wide = max(0.07, 0.04 + 1.5 * (length(g.dx) + length(g.dy)));
        color *= lerp(0.5, 1.0, drawn ? smoothstep(0.9 * wide, wide, beside) : smoothstep(0.7 * wide, 1.3 * wide, beside));
    } else if (next > -0.9 && first < second) { // the higher one throws a little shade on the lower one beside it
        const float beside = best - next, wide = max(0.05, 1.5 * (length(g.dx) + length(g.dy)));
        color *= lerp(0.62, 1.0, drawn ? smoothstep(0.8 * wide, wide, beside) : smoothstep(0.0, 1.6 * wide, beside));
    }
    return uint(seam.custom0[first]);
}
