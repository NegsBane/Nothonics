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

float3 saturateColor(float3 c, float amount) { return max(lerp(float3(luminance(c)), c, amount), 0.0); }
// A hard border with a little softness, so that it does not crawl.
float toneEdge(float value, float at, float softness) { return smoothstep(at - softness, at + softness, value); }

// Smoke, glow and sparks: how much of them there is, in two steps with clean borders instead of a gradient. `left`: how much of
// a particle is left; it is eaten away from its border, as drawn smoke is, rather than growing pale.
float drawnPuff(float much, float left) {
    const float worn = lerp(0.5, 0.0, saturate(left * 1.4));
    return 0.55 * smoothstep(0.10 + worn, 0.16 + worn, much) + 0.45 * smoothstep(0.42 + worn, 0.49 + worn, much);
}

// Chance that changes slowly from place to place, 0 to 1: where a painter would put another tone. One step of `p` is as large
// as its shapes are.
float drawnChance(float2 p) {
    const float2 cell = floor(p);
    const float2 f = (p - cell) * (p - cell) * (3.0 - 2.0 * (p - cell));
    const uint x = uint(int(cell.x)) * 7919u, y = uint(int(cell.y)) * 104729u;
    return lerp(lerp(random01(x + y), random01(x + 7919u + y), f.x), lerp(random01(x + y + 104729u), random01(x + 7919u + y + 104729u), f.x), f.y);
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
    float lit = 0.0, middle = 0.0;
    if (gFrame.sunDirection.w > 0.0) {
        float visibility = 1.0;
        if ((gFrame.flags & kFrameShadows) != 0) {
            // What is a few centimeters away from skin (hair, a nose) throws no shadow on it: the border of the light on a
            // face is one clean curve, which a shadow map would fray
            Surface caught = s;
            if (s.skin) caught.position += L * 0.05;
            visibility = cascadeShadow(caught, viewDepth, pixel);
        }
        if ((gFrame.flags & kFrameRayTracedShadows) != 0) visibility = gShadowMask.SampleLevel(gPointClamp, uv, 0).r;
        visibility = smoothstep(0.35, 0.65, visibility);
        const float NoL = dot(N, L);
        lit = toneEdge(NoL, s.skin ? 0.22 : 0.42, soft) * visibility;
        middle = s.skin ? lit : toneEdge(NoL, 0.10, soft) * visibility;
    }
    // Under an open sky shadowTone holds; the less light there is from around, the darker it gets, down to a cave's black
    const float open = saturate(luminance(around) / max(luminance(full), 1e-6));
    const float shadowTone = lerp(pow(open, 0.35), 1.0, saturate(open * 5.0)) * animeShadowTone();
    const float shade = lerp(shadowTone, 1.0, smoothstep(0.7, 1.0, open)); // no sun at all: what is around is the light

    // Corners and what looks down
    float ao = s.occlusion;
    if ((gFrame.flags & kFrameAo) != 0) ao = min(ao, gAmbientOcclusion.SampleLevel(gLinearClamp, uv, 0).r);
    const float deep = 1.0 - toneEdge(ao, 0.5, soft * 3.0) * (s.skin ? 1.0 : toneEdge(N.y, -0.55, soft));

    // Metal has no color of its own but what it mirrors: dark, with hard streaks of light
    const float metal = saturate(s.metallic);
    const float3 albedo = s.albedo * lerp(1.0, 0.4, metal);
    const float3 shadowColor = saturateColor(albedo, animeShadowSaturation());
    float3 color = shadowColor * full * shade * lerp(1.0, animeDeepTone(), deep);
    color = lerp(color, lerp(shadowColor, albedo, 0.5) * full * max(animeMiddleTone(), shade), middle * (1.0 - 0.6 * deep));
    color = lerp(color, albedo * full, lit * (1.0 - 0.6 * deep));

    // A few highlights, as hard shapes: on metal a wide streak where the sun is mirrored, on what is polished a small spot
    const float gloss = saturate(1.0 - s.roughness);
    const float mirrored = dot(reflect(-V, N), L);
    const float spot = toneEdge(mirrored, lerp(0.95, 0.99, gloss), soft) * smoothstep(0.3, 0.7, gloss) * (1.0 - metal) * (s.skin ? 0.0 : 1.0);
    const float between = dot(N, normalize(L + V));
    const float streak = toneEdge(between, lerp(0.76, 0.93, gloss), soft) * metal;
    const float glint = toneEdge(between, lerp(0.79, 0.96, gloss), soft) * metal;
    const float3 shine = (saturateColor(albedo, 0.8) + 0.08) * spot + (s.albedo + 0.03) * (0.9 * streak + 1.6 * glint);
    color += shine * full * middle * animeHighlight();

    // Lamps and fires: their light in two tones
    const uint4 cell = gClusterGrid[cluster];
    for (uint i = 0; i < cell.y; ++i) {
        const GpuLight light = gLights[gClusterItems[cell.x + i]];
        const float3 to = light.position - s.position;
        const float d2 = dot(to, to);
        const bool directional = light.type == kLightDirectional;
        if (!directional && d2 > light.range * light.range) continue;
        const float3 l = directional ? -light.direction : to * rsqrt(max(d2, 1e-8));
        float3 e = light.color;
        if (!directional) e *= distanceAttenuation(max(d2, 0.04), light.range) * smoothstep(0.3, 0.7, localShadow(light, s, pixel));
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
            color += shadowColor * light.color / kPi * (0.9 * near * near / (d2 + wide * wide)) * lerp(1.0, animeDeepTone(), deep);
        }
        color += albedo * e / kPi * (0.55 * toneEdge(facing, 0.05, soft) + 0.45 * toneEdge(facing, 0.45, soft));
    }
    return color + s.emissive;
}
