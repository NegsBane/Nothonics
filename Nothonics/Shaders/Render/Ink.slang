// The lines of the art style Anime: around things, where one is in front of another, and along their inner edges, where the
// surface turns or two materials meet. Found in depth and normals after the prepass, and drawn onto the scene's light before
// fog and transparency, so that fog dims them and temporal anti-aliasing smooths them. A line around a thing lies inside of
// it: nothing becomes larger. The output multiplies what is there: a line is a dark tone of its own thing.
#include "Render/Lighting.slang"

[[vk::binding(0, 2)]] Texture2D<float> gInkDepth;
[[vk::binding(1, 2)]] Texture2D<float4> gInkNormals; // octahedral normal, roughness, a number for the material (0: none)

static const float kSmallFigure = 0.016; // meters a square covers, from which on a figure counts as small: some 110 squares high

struct InkOut {
    float4 position : SV_Position;
};

[shader("vertex")]
InkOut inkVertex(uint vertexId : SV_VertexID) {
    const float2 p = float2(float((vertexId << 1) & 2), float(vertexId & 2));
    InkOut out;
    out.position = float4(p * 2.0 - 1.0, 0.0, 1.0);
    return out;
}

// Pixel art: the line around a small figure lies outside of it, on what is behind: inside it would eat an arm of three squares.
// How dark it is at p. `distance`: of what is there itself; of the sky more than anything.
float lineAroundFigure(int2 p, int2 size, float distance, float own) {
    float line = 0.0;
    const int2 sides[4] = {int2(1, 0), int2(0, 1), int2(-1, 0), int2(0, -1)};
    for (uint i = 0; i < 4; ++i) {
        const int2 q = p + sides[i];
        if (any(q < 0) || any(q >= size)) continue;
        const float otherDepth = gInkDepth.Load(int3(q, 0));
        if (otherDepth <= 0.0) continue;
        const float other = linearDepth(otherDepth, gFrame.inverseProjection), square = pixelSize(other);
        if (square < kSmallFigure || distance - other < square * 1.5 + max(0.012, other * 0.004)) continue;
        const float4 its = gInkNormals.Load(int3(q, 0));
        if (its.a * 255.0 < 1.0 || its.a * 255.0 > float(kFigureNumbers) - 0.5) continue;
        const float lit = gFrame.sunDirection.w > 0.0 ? smoothstep(-0.2, 0.6, dot(decodeOctahedral(its.rg), gFrame.sunDirection.xyz)) : 0.5;
        // An arm before the body: a hint is enough
        const bool body = own * 255.0 > 1.0 && own * 255.0 < float(kFigureNumbers) - 0.5 && distance - other < 0.8;
        line = max(line, gFrame.anime[3].x * lerp(1.0, 0.86, lit) * (body ? 0.35 : lerp(1.08, 0.6, smoothstep(0.04, 0.12, square))));
    }
    return line;
}

[shader("fragment")]
float4 inkFragment(InkOut input) : SV_Target {
    const int2 p = int2(input.position.xy);
    const int2 size = int2(gFrame.viewport.xy);
    const float depth = gInkDepth.Load(int3(p, 0));
    if (depth <= 0.0) { // the sky has no lines of its own
        const float figure = (gFrame.flags & kFramePixelArt) != 0 ? lineAroundFigure(p, size, 1e6, 0.0) : 0.0;
        return float4(float3(1.0) - figure * float3(0.97, 1.0, 1.0), 1.0);
    }
    const float4 own = gInkNormals.Load(int3(p, 0));
    if (abs(own.a * 255.0 - float(kGhostNumber)) < 0.5) return float4(1.0);
    const float3 normal = decodeOctahedral(own.rg);
    const float3 world = reconstructPosition(input.position.xy * gFrame.viewport.zw, depth, gFrame.inverseViewProjection);
    const float distance = linearDepth(depth, gFrame.inverseProjection);
    const bool perspective = gFrame.lod.y != 0.0;
    const float pixel = 2.0 / (abs(gFrame.projection[1][1]) * gFrame.viewport.y) * (perspective ? distance : 1.0); // in meters, here
    const float3 toEye = perspective ? normalize(gFrame.cameraPosition.xyz - world) : normalize(float3(gFrame.view[2][0], gFrame.view[2][1], gFrame.view[2][2]));
    const float NoV = clamp(abs(dot(normal, toEye)), 0.1, 1.0);
    const bool grazing = abs(dot(normal, toEye)) < 0.12;
    const float slope = sqrt(1.0 - NoV * NoV) / NoV; // how fast the surface itself goes back

    // Leaves and blades of grass have no lines between them: only the whole crown has one, thin, against what is far behind
    const bool leaves = own.a > 0.998;
    const float crown = leaves ? 2.5 : 0.0;

    // Thicker in the shade, thinner in the light, and thin far away
    const float away = saturate(distance / max(gFrame.anime[3].z, 1.0));
    const float lit = gFrame.sunDirection.w > 0.0 ? smoothstep(-0.2, 0.6, dot(normal, gFrame.sunDirection.xyz)) : 0.5;
    float around = gFrame.anime[2].z * lerp(1.15, 0.85, lit) * lerp(1.0, 0.45, away) * (leaves ? 0.45 : 1.0);
    // Around somebody a line is never wider than a fiftieth of their head: less than a pixel of it is a fainter one
    const float whose = own.a * 255.0;
    const bool somebody = (gFrame.flags & kFramePixelArt) == 0 && ((whose > 1.5 && whose < float(kFigureNumbers) - 0.5) || abs(whose - float(kTenderNumber)) < 0.5);
    const float room = somebody ? 0.0046 / pixel : 1e3, faint = smoothstep(0.15, 1.6, room);
    around = min(around, max(room, 0.55));
    const float inside = around * gFrame.anime[2].w * 0.5; // on both sides of the edge
    const float insideStrength = 1.0 - smoothstep(0.35, 1.0, away);
    const float gap = max(0.012, distance * 0.004);

    if ((gFrame.flags & kFramePixelArt) != 0) {
        // One square wide, whatever it is around: inside of the thing at its border, and on one side of an edge on it. A corner
        // is a step, without the square that would fill it. In the light a line is less dark.
        // Lines inside of a figure go as it gets smaller
        float line = lineAroundFigure(p, size, distance, own.a);
        const float number = own.a * 255.0;
        const bool figure = number > 1.0 && number < float(kFigureNumbers) - 0.5, small = figure && pixel >= kSmallFigure;
        const float few = figure ? 1.0 - smallness(pixel) : 1.0;
        const int2 sides[4] = {int2(1, 0), int2(0, 1), int2(-1, 0), int2(0, -1)};
        for (uint i = 0; i < 4; ++i) {
            const int2 q = p + sides[i];
            if (any(q < 0) || any(q >= size)) continue;
            const float otherDepth = gInkDepth.Load(int3(q, 0));
            const float4 other = gInkNormals.Load(int3(q, 0));
            const float behind = otherDepth <= 0.0 ? 1e6 : linearDepth(otherDepth, gFrame.inverseProjection) - distance;
            const float allowed = pixel * (1.0 + 1.5 * slope) + gap + crown;
            const bool same = abs(own.a - other.a) < 0.5 / 255.0;
            if (abs(own.a * 255.0 - float(kDrawnHair)) < 0.5 && otherDepth > 0.0 && same) continue;
            if (behind > allowed) {
                if (small) continue;
                const float before = gInkDepth.Load(int3(clamp(p - sides[i], int2(0), size - 1), 0));
                const bool plain = grazing && abs(otherDepth + before - 2.0 * depth) < 0.3 * abs(otherDepth - before);
                // What is only a square or two wide would be nothing but line
                const bool thin = before <= 0.0 || linearDepth(before, gFrame.inverseProjection) - distance > allowed;
                float much = thin ? 0.45 : 1.0;
                if (leaves) {
                    // A crown has a line around it, but none in a hole of a square and none on a single leaf
                    const float beyond = gInkDepth.Load(int3(clamp(p + sides[i] * 2, int2(0), size - 1), 0));
                    const bool hole = beyond > 0.0 && linearDepth(beyond, gFrame.inverseProjection) - distance < allowed;
                    much = thin || hole ? 0.0 : 0.85;
                }
                if (!plain) line = max(line, gFrame.anime[3].x * lerp(1.0, 0.86, lit) * much);
            } else if (i < 2 && !leaves && other.a < 0.998 && behind > -allowed) {
                // (An eye of two squares would vanish under a line of its own: the one of what is around it is enough)
                const float4 back = gInkNormals.Load(int3(clamp(p - sides[i] * 2, int2(0), size - 1), 0));
                const bool tiny = abs(back.a - own.a) > 0.5 / 255.0;
                const bool meets = own.a > 0.0 && other.a > 0.0 && !same && !tiny;
                if (meets || (same && dot(normal, decodeOctahedral(other.rg)) < gFrame.anime[3].y)) {
                    // Both sides need three squares of room on what is not near, or small parts would be nothing but lines
                    const float4 beyond = gInkNormals.Load(int3(clamp(q + sides[i] * 2, int2(0), size - 1), 0));
                    const bool room = !tiny && dot(normal, decodeOctahedral(back.rg)) > 0.8 && abs(beyond.a - other.a) < 0.5 / 255.0 && dot(decodeOctahedral(other.rg), decodeOctahedral(beyond.rg)) > 0.8;
                    line = max(line, gFrame.anime[2].w * min(few, room ? 1.0 : 1.0 - smoothstep(0.012, 0.045, pixel)) * (1.0 - smoothstep(0.35, 1.0, away)));
                }
            }
        }
        line *= heightFog(world).a;
        return float4(float3(1.0) - line * float3(0.97, 1.0, 1.0), 1.0);
    }

    const int reach = int(clamp(ceil(around), 1.0, 5.0));
    const bool skin = own.a * 255.0 < float(kDrawnSkin) + 0.5 || abs(own.a * 255.0 - float(kTenderNumber)) < 0.5;
    const bool hair = abs(own.a * 255.0 - float(kDrawnHair)) < 0.5; // locks have lines around all of them, not each
    float end = 1e3, seam = 1e3; // pixels to where the thing ends, and to the nearest edge on it
    for (int y = -reach; y <= reach; ++y) {
        for (int x = -reach; x <= reach; ++x) {
            if (x == 0 && y == 0) continue;
            const int2 q = p + int2(x, y);
            if (any(q < 0) || any(q >= size)) continue;
            const float steps = length(float2(float(x), float(y)));
            if (steps >= around + 1.0 || steps >= end) continue;
            const float otherDepth = gInkDepth.Load(int3(q, 0));
            const float behind = otherDepth <= 0.0 ? 1e6 : linearDepth(otherDepth, gFrame.inverseProjection) - distance;
            const float allowed = pixel * steps * (1.0 + 1.5 * slope) + gap + crown;
            if (hair && otherDepth > 0.0 && abs(gInkNormals.Load(int3(q, 0)).a - own.a) < 0.5 / 255.0) continue;
            if (behind > allowed) {
                // Ground that goes on to the horizon falls back as fast on both sides (depth is linear across a plane)
                const float before = gInkDepth.Load(int3(clamp(p - int2(x, y), int2(0), size - 1), 0));
                const bool plain = grazing && abs(otherDepth + before - 2.0 * depth) < 0.3 * abs(otherDepth - before);
                if (!plain) end = steps;
            } else if (!leaves && behind > -allowed && steps < min(seam, inside + 1.0)) {
                const float4 other = gInkNormals.Load(int3(q, 0));
                if (other.a > 0.998) continue;
                // (Where soft skin has scales it is the same skin still, and it has no creases)
                const bool tender = max(own.a, other.a) * 255.0 < 253.5 && max(own.a, other.a) * 255.0 > 252.5 && skin && (other.a * 255.0 < float(kDrawnSkin) + 0.5 || other.a * 255.0 > 252.5);
                if (tender) continue;
                const bool meets = own.a > 0.0 && other.a > 0.0 && abs(own.a - other.a) > 0.5 / 255.0;
                const float turns = 1.0 - smoothstep(gFrame.anime[3].y - 0.05, gFrame.anime[3].y + 0.05, dot(normal, decodeOctahedral(other.rg)));
                if (meets || turns > 0.5) seam = steps;
            }
        }
    }
    float ink = 0.0;
    if (min(end - around, seam - inside) < 1.0) {
        // Lines keep their width on the screen while things get smaller: what is small or thin would be nothing but lines.
        // So a line is as wide and dark as it has room, which a ring around the pixel tells: how much of it lies on the same
        // thing (half of it at a straight end), and how much on the same face of it.
        const float wide = 3.0 * around + 2.0;
        float thing = 0.0, face = 0.0;
        for (uint i = 0; i < 12; ++i) {
            const float angle = (float(i) + 0.5) * kPi / 6.0;
            const int2 q = clamp(p + int2(round(float2(cos(angle), sin(angle)) * wide)), int2(0), size - 1);
            const float otherDepth = gInkDepth.Load(int3(q, 0));
            if (otherDepth <= 0.0 || abs(linearDepth(otherDepth, gFrame.inverseProjection) - distance) > pixel * wide * (1.0 + 1.5 * slope) + gap * 2.0) continue;
            const float4 other = gInkNormals.Load(int3(q, 0));
            thing += 1.0 / 12.0;
            if (abs(own.a - other.a) < 0.5 / 255.0 && dot(normal, decodeOctahedral(other.rg)) > 0.6) face += 1.0 / 12.0;
        }
        const float roomAround = smoothstep(0.05, 0.40, thing), roomInside = smoothstep(0.10, 0.40, face);
        const float outer = saturate(around * lerp(0.3, 1.0, roomAround) + 1.0 - end) * lerp(0.3, 1.0, roomAround);
        const float inner = saturate(inside * lerp(0.4, 1.0, roomInside) + 1.0 - seam) * insideStrength * roomInside;
        ink = max(outer, inner);
    }
    ink *= heightFog(world).a * faint;
    return float4(lerp(float3(1.0), (1.0 - gFrame.anime[3].x) * float3(1.15, 0.97, 0.88), ink), 1.0);
}
