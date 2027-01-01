// The art style Anime (Render/ArtStyle.h): what it makes of light and of textures. Lines are drawn by Ink.slang.
// Included by Lighting.slang and Mesh.slang; everything here is used only with kFrameAnime.
#pragma once
#include "Render/Lighting.slang"

// The numbers of AnimeLook, as FrameConstants::anime has them.
float animeShadowTone() { return gFrame.anime[0].x; }
float animeMiddleTone() { return gFrame.anime[0].y; }
float animeDeepTone() { return gFrame.anime[0].z; }
float animeSoftness() { return gFrame.anime[0].w; }
float animeShadowSaturation() { return gFrame.anime[1].x; }
float animeHighlight() { return gFrame.anime[1].y; }
float animeSimplify() { return gFrame.anime[1].z; }
float animeBrush() { return gFrame.anime[1].w; }
float animeBumps() { return gFrame.anime[2].x; }
float animeSaturation() { return gFrame.anime[2].y; }
float animeTufts() { return gFrame.anime[3].w; }

// How many meters a pixel covers at this depth. In pixel art one is a square of the picture.
float pixelSize(float viewDepth) { return 2.0 / (abs(gFrame.projection[1][1]) * gFrame.viewport.y) * (gFrame.lod.y != 0.0 ? viewDepth : 1.0); }
// Pixel art: 0 for a figure that fills the picture, 1 for one some 60 squares high, which has no room for more than its colors.
float smallness(float square) { return smoothstep(0.015, 0.027, square); }
// And 1 where a head is less than some 25 squares wide, so that an eye has no room for its white.
float eyesClose(float square) { return smoothstep(0.006, 0.010, square); }

float3 saturateColor(float3 c, float amount) { return max(lerp(float3(luminance(c)), c, amount), 0.0); }
// A hard border with a little softness, so that it does not crawl.
float toneEdge(float value, float at, float softness) { return smoothstep(at - softness, at + softness, value); }

// Smoke, glow and sparks: how much of them there is, in two steps with clean borders instead of a gradient. `left`: how much of
// a particle is left; it is eaten away from its border, as drawn smoke is, rather than growing pale.
float drawnPuff(float much, float left) {
    const float worn = lerp(0.5, 0.0, saturate(left * 1.4));
    return 0.55 * smoothstep(0.10 + worn, 0.16 + worn, much) + 0.45 * smoothstep(0.42 + worn, 0.49 + worn, much);
}

// Pixel art: a quad over the one square of the picture that the point is in, so that a small thing is always one whole square.
float4 onOneSquare(float4 clip, float2 corner) {
    const float2 square = (floor((clip.xy / clip.w * 0.5 + 0.5) * gFrame.viewport.xy) + 0.5 + corner * 0.5) * gFrame.viewport.zw;
    return float4((square * 2.0 - 1.0) * clip.w, clip.zw);
}
// How large a square is at that point, in meters
float squareAt(float3 world) {
    return 2.0 / (abs(gFrame.projection[1][1]) * gFrame.viewport.y) * (gFrame.lod.y != 0.0 ? max(-mul(gFrame.view, float4(world, 1.0)).z, 1e-3) : 1.0);
}

// Chance that changes slowly from place to place, 0 to 1: where a painter would put another tone. One step of `p` is as large
// as its shapes are.
float drawnChance(float2 p) {
    const float2 cell = floor(p);
    const float2 f = (p - cell) * (p - cell) * (3.0 - 2.0 * (p - cell));
    const uint x = uint(int(cell.x)) * 7919u, y = uint(int(cell.y)) * 104729u;
    return lerp(lerp(random01(x + y), random01(x + 7919u + y), f.x), lerp(random01(x + y + 104729u), random01(x + 7919u + y + 104729u), f.x), f.y);
}

// Skin that is painted softly (Surface::tender): light wraps around what is round in three tones that go over into each other, with a
// warm edge where it goes into the shade, and the shade is a deeper color of the skin itself. `seen`: of the sun; shade: how bright
// it is without it
float3 shadeTender(Surface s, float3 albedo, float3 full, float shade, float NoL, float seen, float ao) {
    const float NoV = saturate(dot(s.normal, s.view));
    // (Right where a surface turns away from the sun a shadow map is frayed, and it is dark there already)
    const float sun = lerp(1.0, seen, smoothstep(0.02, 0.38, NoL));
    const float tone = (0.40 * smoothstep(-0.42, 0.18, NoL) + 0.60 * smoothstep(0.02, 0.72, NoL)) * sun;
    albedo = saturateColor(albedo, 0.80); // (the look makes all colors stronger: skin would become orange)
    const float high = max(max(albedo.r, max(albedo.g, albedo.b)), 1e-4);
    const float3 deep = albedo * pow(max(albedo / high, 0.02), float3(0.16)) * 0.86;
    float3 color = lerp(deep * lerp(shade, 1.0, 0.22), albedo, tone);
    const float edge = 4.0 * tone * (1.0 - tone);
    color = lerp(color, saturateColor(color, 1.16) * 1.01, 0.75 * edge);
    // What lies in a hollow: beside the collarbones, under the chin, between two muscles
    color *= lerp(deep / max(albedo, 1e-4) * 0.66, float3(1.0), smoothstep(0.15, 0.92, ao));
    color *= 0.96 + 0.07 * s.normal.y;
    // A soft shine, and light from behind at the rim
    const float rim = pow(1.0 - NoV, 3.0) * saturate(0.55 + 0.6 * s.normal.y);
    color += (0.5 * albedo + 0.03) * 0.30 * rim;
    if (gFrame.sunDirection.w > 0.0) color += (0.16 * albedo + 0.018) * pow(saturate(dot(s.normal, normalize(gFrame.sunDirection.xyz + s.view))), 18.0) * tone * lerp(0.5, 1.6, saturate(1.0 - s.roughness));
    return color * full;
}

// Radiance of a surface in flat tones: lit, a band between, shadow, and a deep one for corners and undersides. How bright
// they are comes from the scene's light, so that day, night, rooms and exposure work as they do in the realistic style.
float3 shadeAnime(Surface s, float2 pixel, float viewDepth, uint cluster) {
    const float soft = max(animeSoftness(), 0.002);
    const float3 N = s.normal, V = s.view;
    const float NoV = saturate(dot(N, V));
    const float2 uv = pixel * gFrame.viewport.zw;

    // Light from everywhere, the same on all sides: the tones make the shape
    float3 around = (gFrame.flags & kFrameIbl) != 0 ? max(gIrradianceSH[0].rgb * 0.282095, 0.0) * gFrame.ambient.w : gFrame.ambient.rgb;
    if (s.baked.a > 0.0) around = s.baked.rgb;
    else if ((gFrame.flags & kFrameGi) != 0) around = probeIrradiance(s.position, N);

    // The sun
    const float3 L = gFrame.sunDirection.xyz;
    // (A flat tone stands for surfaces that face the sun more and less: as bright as they are together)
    const float3 sun = gFrame.sunColor.rgb * gFrame.sunDirection.w / kPi * 0.75;
    const float3 full = sun + around;
    float lit = 0.0, middle = 0.0, facesSun = 0.0, seen = 1.0;
    if (gFrame.sunDirection.w > 0.0) {
        float visibility = 1.0;
        if ((gFrame.flags & kFrameShadows) != 0) {
            // What is a few centimeters away from skin (hair, a nose) throws no shadow on it: the border of the light on a
            // face is one clean curve, which a shadow map would fray
            Surface caught = s;
            if (s.skin) caught.position += L * (s.tender > 0.0 ? 0.13 : 0.05); // (the shade below a chin is painted)
            visibility = cascadeShadow(caught, viewDepth, pixel);
        }
        if ((gFrame.flags & kFrameRayTracedShadows) != 0) visibility = gShadowMask.SampleLevel(gPointClamp, uv, 0).r;
        seen = smoothstep(0.08, 0.92, visibility);
        visibility = smoothstep(0.35, 0.65, visibility);
        const float NoL = dot(N, L);
        facesSun = NoL;
        lit = toneEdge(NoL, s.skin ? 0.22 : 0.42, soft) * visibility;
        middle = s.skin ? lit : toneEdge(NoL, 0.10, soft) * visibility;
    }
    // Under an open sky shadowTone holds; the less light there is from around, the darker it gets, down to a cave's black
    const float open = saturate(luminance(around) / max(luminance(full), 1e-6));
    const float shadowTone = lerp(pow(open, 0.35), 1.0, saturate(open * 5.0)) * animeShadowTone();
    float shade = lerp(shadowTone, 1.0, smoothstep(0.7, 1.0, open)); // no sun at all: what is around is the light
    shade = lerp(shade, 1.0, 0.25 * s.figure);

    // Corners and what looks down
    float ao = s.occlusion;
    if ((gFrame.flags & kFrameAo) != 0) ao = min(ao, gAmbientOcclusion.SampleLevel(gLinearClamp, uv, 0).r);
    const float deep = (1.0 - toneEdge(ao, 0.5, soft * 3.0) * (s.skin ? 1.0 : toneEdge(N.y, -0.55, soft))) * (1.0 - 0.7 * s.figure);

    // Metal has no color of its own but what it mirrors: dark, with hard streaks of light
    const float metal = saturate(s.metallic);
    const float3 albedo = s.albedo * lerp(1.0, 0.4, metal);
    const float3 shadowColor = saturateColor(albedo, animeShadowSaturation());
    float3 color = shadowColor * full * shade * lerp(1.0, animeDeepTone(), deep);
    // Somebody who stands against the light is no dark cutout: the sky across from the sun gives the shadow a shape
    if (s.figure > 0.0) color *= 1.0 + s.figure * (0.34 * toneEdge(dot(N, normalize(float3(-L.x, 0.9, -L.z))), 0.45, soft) - 0.08);
    color = lerp(color, lerp(shadowColor, albedo, 0.5) * full * max(animeMiddleTone(), shade), middle * (1.0 - 0.6 * deep));
    color = lerp(color, albedo * full, lit * (1.0 - 0.6 * deep));
    if (s.tender > 0.0) color = lerp(color, shadeTender(s, albedo, full, shade, facesSun, seen, ao), s.tender);
    // Snow in the shade is blue: in the warm light of a low sun it would be taken for sand
    const float high = max(albedo.r, max(albedo.g, albedo.b)), low = min(albedo.r, min(albedo.g, albedo.b));
    const float pale = smoothstep(0.55, 0.75, low) * smoothstep(0.22, 0.10, high - low) * (1.0 - saturate(s.figure * 4.0)) * (s.skin ? 0.0 : 1.0);
    const float away = pale * (1.0 - lit) * saturate(luminance(sun) / max(luminance(full), 1e-6));
    color *= lerp(float3(1.0), float3(0.80, 0.95, 1.22), away);
    // Pixel art has one tone more: where the light falls straight on
    if ((gFrame.flags & kFramePixelArt) != 0 && gFrame.sunDirection.w > 0.0) color *= 1.0 + 0.42 * lit * toneEdge(dot(N, L), 0.60, soft);

    // A few highlights, as hard shapes: on metal a wide streak where the sun is mirrored, on what is polished a small spot
    const float gloss = saturate(1.0 - s.roughness);
    const float mirrored = dot(reflect(-V, N), L);
    const float spot = toneEdge(mirrored, lerp(0.95, 0.99, gloss), soft) * smoothstep(0.3, 0.7, gloss) * (1.0 - metal) * (s.skin ? 0.0 : 1.0);
    const float between = dot(N, normalize(L + V));
    const float streak = toneEdge(between, lerp(0.76, 0.93, gloss), soft) * metal;
    const float glint = toneEdge(between, lerp(0.79, 0.96, gloss), soft) * metal;
    const float3 shine = (saturateColor(albedo, 0.8) + 0.08) * spot + (s.albedo + 0.03) * (0.9 * streak + 1.6 * glint);
    color += shine * full * middle * animeHighlight() * (1.0 - 0.6 * s.figure);

    // Lamps and fires: their light in two tones. In squares all of it together falls off in a few rings
    const bool squares = (gFrame.flags & kFramePixelArt) != 0;
    float3 lamps = float3(0.0);
    const uint4 cell = gClusterGrid[cluster];
    for (uint i = 0; i < cell.y; ++i) {
        const GpuLight light = gLights[gClusterItems[cell.x + i]];
        const float3 to = light.position - s.position;
        const float d2 = dot(to, to);
        const bool directional = light.type == kLightDirectional;
        if (!directional && d2 > light.range * light.range) continue;
        const float3 l = directional ? -light.direction : to * rsqrt(max(d2, 1e-8));
        float3 e = light.color;
        // (Whoever carries a torch has it half a meter from their own hair, which would burn out to white)
        if (!directional) e *= distanceAttenuation(max(d2, max(squares ? 0.35 : 0.04, 2.6 * s.figure)), light.range) * smoothstep(0.3, 0.7, localShadow(light, s, pixel));
        if (light.type == kLightSpot) {
            const float cone = saturate(dot(-l, light.direction) * light.spotScale + light.spotOffset);
            e *= toneEdge(cone * cone, 0.25, 0.1);
        } else if (light.type == kLightRectArea) {
            e *= saturate(dot(-l, light.direction)) * 4.0 * light.radius * light.height;
        }
        const float facing = dot(N, l);
        // What the lamp lights shines back from walls and ceiling: a dim, warm tone all around, as in a painted room by night.
        // Without a lamp it stays dark.
        if (!directional) {
            const float near = saturate(1.0 - d2 / (light.range * light.range)), wide = max(0.3 * light.range, 1.0);
            color += shadowColor * light.color / kPi * ((squares ? 1.7 : 0.9) * near * near / (d2 + wide * wide)) * lerp(1.0, animeDeepTone(), deep);
        }
        const float round = lerp(soft, 0.42, s.tender);
        const float3 lamp = e / kPi * (0.55 * toneEdge(facing, 0.05, round) + 0.45 * toneEdge(facing, 0.45, round));
        if (squares && !directional) lamps += lamp;
        else color += albedo * lamp;
    }
    if (squares) {
        const float bright = luminance(lamps);
        if (bright > 1e-6) color += albedo * lamps * (exp2(floor(log2(bright) / 1.1 + 0.5) * 1.1) / bright);
    }
    return color + s.emissive;
}
