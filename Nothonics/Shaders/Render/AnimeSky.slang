// The sky of the art style Anime: the computed sky in a few soft steps, painted clouds, a plain disc for the sun, and a moon
// and stars by night. Included by Sky.slang, and used only for what is seen: the light, the reflections and the environment
// come from the sky as it is. Everything here belongs to a direction in the sky, so that it stays where it is when the camera
// moves, and wanders only with the wind.
#pragma once

float animeClouds() { return gFrame.anime[4].x; } // how many, 0 to 1

float4 skyRandom(uint a, uint b) {
    uint4 h = uint4(a * 1597334677u ^ b * 3812015801u) + uint4(0u, 2654435769u, 1013904242u, 3668340011u);
    h = (h ^ (h >> 15)) * 2246822519u;
    h = (h ^ (h >> 13)) * 3266489917u;
    h ^= h >> 16;
    return float4(h & 0xFFFFFFu) / 16777216.0;
}

float skyNoise(float2 p) {
    const float2 cell = floor(p), f = p - cell, u = f * f * (3.0 - 2.0 * f);
    const uint2 i = uint2(int2(cell) + 4096);
    return lerp(lerp(skyRandom(i.x, i.y).x, skyRandom(i.x + 1, i.y).x, u.x), lerp(skyRandom(i.x, i.y + 1).x, skyRandom(i.x + 1, i.y + 1).x, u.x), u.y);
}

// Round bumps side by side, with creases between them: how high, 0 to 1.
float skyPuffs(float2 p, uint seed) {
    const float2 cell = floor(p);
    float best = 9.0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            const float2 at = cell + float2(float(x), float(y));
            const uint2 i = uint2(int2(at) + 4096);
            const float2 to = at + 0.18 + 0.64 * skyRandom(i.x + seed, i.y).xy - p;
            best = min(best, dot(to, to));
        }
    }
    return saturate(1.0 - best);
}

struct CloudLayer {
    uint count;     // places around the horizon where a cloud can be
    uint seed;
    float2 height;  // radians above the horizon: of their bases, lowest and highest
    float2 size;    // radians: half of their width, smallest and largest
    float chance;   // that there is one
    float drift;    // of the whole circle in a second
    float puffs;    // how small the bumps are along the edge
};

// What covers this direction: how much, how light (0 in the shade, 1 between, 2 lit), and how far down in the cloud it is.
struct CloudSeen {
    float cover;
    float tone;
    float low;
};

// Clouds are heaps of balls over a flat base, each cloud drawn on a plane of its own that faces the eye. One ball is in front
// of the others, and which way it looks there says how light it is.
CloudSeen cloudsIn(CloudLayer layer, float3 direction, float3 sun, float pixel) {
    CloudSeen seen;
    seen.cover = 0.0;
    seen.tone = 2.0;
    seen.low = 0.0;
    const float moved = frac(gFrame.cameraPosition.w * layer.drift);
    const float around = frac(atan2(direction.z, direction.x) / (2.0 * kPi) + 1.0 + moved) * float(layer.count);
    const int here = int(floor(around));
    for (int k = -1; k <= 1; ++k) {
        const uint id = uint((here + k + int(layer.count)) % int(layer.count));
        const float4 r = skyRandom(id, layer.seed), r2 = skyRandom(id, layer.seed + 1);
        if (r.x > layer.chance) continue;
        const float azimuth = ((float(id) + 0.5 + (r.y - 0.5) * 0.7) / float(layer.count) - moved) * 2.0 * kPi;
        const float elevation = lerp(layer.height.x, layer.height.y, r.z), size = lerp(layer.size.x, layer.size.y, r.w);
        const float3 middle = float3(cos(elevation) * cos(azimuth), sin(elevation), cos(elevation) * sin(azimuth));
        const float3 right = float3(-sin(azimuth), 0.0, cos(azimuth)), up = cross(right, middle);
        const float ahead = dot(direction, middle);
        if (ahead < 0.5) continue;
        const float tall = lerp(0.35, 0.95, r2.x * r2.x); // most are flat, some tower
        const float2 p = float2(dot(direction, right), dot(direction, up)) / (ahead * size);
        if (abs(p.x) > 1.25 || p.y < -0.25 || p.y > tall + 0.45) continue;

        const uint seed = id * 16 + layer.seed * 512;
        const float coarse = skyPuffs(p * layer.puffs, seed), fine = skyPuffs(p * layer.puffs * 2.3 + 7.0, seed + 5);
        const float bumps = 0.34 * coarse + 0.14 * fine - 0.30;
        // The heap: large balls in the middle, small ones at the ends
        float edge = -1e3;
        float3 normal = float3(0.0, 0.0, 1e-4);
        const float peak = (r2.y - 0.5) * 0.7;
        for (uint i = 0; i < 9; ++i) {
            const float4 b = skyRandom(seed + i, layer.seed + 2);
            const float x = (float(i) + 0.15 + 0.7 * b.x) / 9.0 * 2.0 - 1.0;
            const float away = saturate(abs(x - peak) / (x > peak ? 1.0 - peak : 1.0 + peak));
            const float top = tall * (1.0 - away * away) * (0.6 + 0.4 * b.y);
            const float radius = lerp(0.42, 0.13, away) * (0.8 + 0.4 * b.z);
            const float2 center = float2(x * 0.86, max(top - radius * 0.7, 0.02));
            // Down to the base below it, so that nothing shows through a tower
            const float2 to = float2(p.x - center.x, p.y - clamp(p.y, 0.0, center.y)) / radius;
            const float inside = 1.0 - dot(to, to);
            edge = max(edge, inside + bumps * (0.9 + 0.5 * away));
            const float2 ball = (p - center) / radius;
            const float d2 = dot(ball, ball);
            const float forward = sqrt(max(1.0 - d2, 0.0)) * radius - center.y * 0.55; // lower ones stand in front
            normal += float3(ball, sqrt(max(1.0 - d2, 0.0))) * (saturate((1.0 - d2) * 6.0) * exp2(forward * 22.0)); // what is in front wins, without a cut
        }
        const float soft = pixel / size * 5.0;
        const float wave = 0.035 * (coarse - 0.5) + 0.02 * sin(p.x * 9.0 + r.y * 20.0);
        const float cover = smoothstep(-soft, soft, edge) * smoothstep(-0.03, 0.05, p.y + wave);
        if (cover <= 0.0) continue;
        // How it is lit: from the sun's side, and always a little from above, as a painter would
        const float3 light = normalize(float3(dot(sun, right), dot(sun, up) + 0.55, 0.35 - 0.5 * dot(sun, middle)));
        const float facing = dot(normalize(normal), light) + 0.45 * saturate(p.y / tall) - 0.18 + 0.75 * (coarse - 0.72) + 0.28 * (fine - 0.7); // in scallops, as the edge is
        const float low = saturate(1.0 - p.y / tall);
        const float border = soft * 0.8 + 0.015;
        const float tone = smoothstep(0.10 - border, 0.10 + border, facing) + smoothstep(0.56 - border, 0.56 + border, facing);
        seen.tone = lerp(seen.tone, tone, cover);
        seen.low = lerp(seen.low, low, cover);
        seen.cover = lerp(seen.cover, 1.0, cover);
    }
    return seen;
}

// Points that stay in their place, some larger, a few with rays. Over which part of the sky they are is the caller's.
float starsAt(float3 direction, float pixel) {
    const float rows = 58.0;
    const float elevation = asin(clamp(direction.y, -1.0, 1.0)), row = floor(elevation / (kPi * 0.5) * rows);
    const float middle = (row + 0.5) / rows * kPi * 0.5;
    const float places = max(floor(cos(middle) * rows * 4.0), 1.0);
    const float around = frac(atan2(direction.z, direction.x) / (2.0 * kPi) + 1.0) * places;
    const float4 r = skyRandom(uint(around), uint(int(row) + 1000));
    if (r.x > 0.42) return 0.0;
    const float2 cell = kPi * 0.5 / rows * float2(1.0, 1.0);
    const float2 off = (float2(frac(around), elevation / (kPi * 0.5) * rows - row) - 0.25 - 0.5 * r.yz) * cell;
    const float large = r.w * r.w * r.w * r.w;
    const float twinkle = 0.8 + 0.2 * sin(gFrame.cameraPosition.w * (0.8 + 1.7 * r.x) + r.w * 60.0);
    const float radius = max(lerp(0.0005, 0.0017, large), pixel * lerp(0.7, 1.4, large));
    float light = saturate((radius - length(off)) / pixel + 0.5) * lerp(0.35, 1.0, saturate(r.w * 1.3));
    if (r.w > 0.93) { // four thin rays
        const float2 a = abs(off);
        light = max(light, saturate(1.0 - max(a.x, a.y) / (radius * 4.0)) * saturate((radius * 0.35 - min(a.x, a.y)) / pixel + 0.5));
    }
    return light * twinkle;
}

// What is seen in the direction. `ground`: whether the ground of the planet shows below the horizon.
float3 animeSky(float3 direction, bool ground) {
    const float pixel = 2.0 / (abs(gFrame.projection[1][1]) * gFrame.viewport.y); // radians
    const float3 origin = viewPosition();
    const float bright = max(gAtmosphere.sun.w, gAtmosphere.other.w);

    // The sky in soft steps from the horizon to the zenith, in deeper colors than the air has
    const float steps = 7.0;
    const float2 uv = skyViewUv(normalize(float3(direction.x, max(direction.y, 0.004), direction.z)));
    const float up = saturate(uv.y * 2.0 - 1.0) * steps;
    const float stepped = (floor(up) + smoothstep(0.1, 0.9, frac(up))) / steps;
    float3 sky = gSkyViewLut.SampleLevel(gLinearClamp, float2(uv.x, 0.53 + 0.47 * stepped), 0).rgb * bright;
    const float3 zenith = gSkyViewLut.SampleLevel(gLinearClamp, float2(uv.x, 0.88), 0).rgb * bright;
    const float day = saturate((log2(max(luminance(zenith), 1e-3)) - 4.0) / 5.0); // 0 at night, 1 by day
    sky = max(lerp(float3(luminance(sky)), sky, 1.0 + 0.45 * smoothstep(0.0, 0.5, stepped + 0.2)), 0.0);

    // The air by day is a clear blue down to the horizon, that of a night with a moon a dark one
    const float moonlit = (1.0 - day) * saturate(1.0 - gAtmosphere.sun.w * smoothstep(-0.3, -0.05, gAtmosphere.sun.y) / 3000.0);
    const float3 clear = lerp(lerp(float3(1.0), float3(0.80, 0.98, 1.14), day * saturate(gAtmosphere.sun.y * 3.0)), float3(1.0), moonlit);
    const float3 nightly = float3(0.42, 0.72, 1.55);
    sky = lerp(sky * clear, luminance(sky) * nightly, 0.8 * moonlit);

    // Stars, sun and moon
    const float above = smoothstep(0.02, 0.25, direction.y);
    const float dark = (1.0 - smoothstep(0.0, 0.12, day)) * smoothstep(-0.06, -0.16, gAtmosphere.sun.w > 3000.0 ? gAtmosphere.sun.y : -1.0); // not before it is dusk
    if (dark > 0.0 && direction.y > 0.0) sky += float3(0.95, 0.97, 1.0) * (starsAt(direction, pixel) * above * dark * (luminance(zenith) * 14.0 + 6.0));
    float3 light = float3(0.0), sunDirection = gAtmosphere.sun.xyz;
    for (uint i = 0; i < 2; ++i) {
        const float4 at = i == 0 ? gAtmosphere.sun : gAtmosphere.other, color = i == 0 ? gAtmosphere.sunColor : gAtmosphere.otherColor;
        if (at.w <= 0.0) continue;
        // What comes through the air, at least that of a sun on the horizon: clouds are high up, and see it for longer
        const float3 through = transmittanceToTop(origin.y, max(at.y, 0.03));
        const bool moon = at.w < 3000.0;
        const float3 hue = moon ? float3(1.0) : through / max(max(through.r, through.g), max(through.b, 1e-4));
        const float3 shines = color.rgb * hue * at.w;
        const float high = smoothstep(-0.16, 0.04, at.y);
        if (luminance(shines) * high > luminance(light)) sunDirection = at.xyz;
        light += shines * high;
        if (at.y < -0.05) continue;
        const float radius = moon ? 0.034 : max(color.w * 3.2, 0.012), angle = acos(clamp(dot(direction, at.xyz), -1.0, 1.0));
        const float disc = saturate((radius - angle) / pixel + 0.5);
        const float ring = 0.5 * (1.0 - smoothstep(0.0, 1.0, (angle - radius) / (radius * 1.6))) + 0.5 * (1.0 - smoothstep(0.0, 1.0, (angle - radius) / (radius * 6.0)));
        float3 face = float3(1.0);
        if (moon) {
            // Seas on the moon, a tone darker
            const float3 right = normalize(cross(float3(0.0, 1.0, 0.0), at.xyz)), top = cross(at.xyz, right);
            const float2 p = float2(dot(direction, right), dot(direction, top)) / radius;
            const float seas = max(max(0.42 - length(p - float2(-0.3, 0.32)), 0.30 - length(p - float2(0.22, 0.48))), max(0.26 - length(p - float2(-0.08, -0.2)), 0.16 - length(p - float2(0.5, -0.12))));
            face = lerp(float3(1.0), float3(0.80, 0.85, 0.95), saturate(seas * radius / pixel + 0.5));
        }
        const float strength = moon ? luminance(zenith) * 30.0 + at.w * 0.5 : at.w * 1.1;
        sky += hue * color.rgb * strength * ring * ring * (moon ? 0.10 : 0.16) * smoothstep(-0.02, 0.02, direction.y);
        sky = lerp(sky, lerp(hue, float3(1.0), 0.45) * color.rgb * strength * face, disc * smoothstep(-0.002, 0.002, direction.y));
    }

    // Clouds. High ones first: thin strokes of the wind
    float3 horizon = gSkyViewLut.SampleLevel(gLinearClamp, float2(uv.x, 0.56), 0).rgb * bright;
    horizon = lerp(horizon * clear, luminance(horizon) * nightly, 0.8 * moonlit);
    const float amount = saturate(animeClouds());
    const float3 around = (gFrame.flags & kFrameIbl) != 0 ? max(gIrradianceSH[0].rgb * 0.282095, 0.0) * gFrame.ambient.w : horizon;
    // As bright as white paper would be on the ground (shadeAnime), so that they fit to what stands there
    float3 lit = light / kPi * 0.75 * lerp(0.55, 0.95, day) + around * 0.9;
    lit = lerp(lit, float3(luminance(lit)) * float3(1.0, 1.0, 1.03), lerp(0.15, 0.45, day * saturate(sunDirection.y * 3.0))); // white by day, in the colors of the sun when it is low
    if (amount > 0.0 && direction.y > 0.0) {
        const float2 flat = direction.xz / (direction.y + 0.12) * 1.6 + float2(gFrame.cameraPosition.w * 0.0006, 0.0);
        const float2 turned = float2(flat.x * 0.94 + flat.y * 0.34, flat.y * 0.94 - flat.x * 0.34);
        const float bend = skyNoise(turned * 0.9 + 31.0);
        const float stroke = skyNoise(float2(turned.x * 0.9 + bend * 1.5, turned.y * 4.0 + bend * 4.0)) * 0.55 + skyNoise(float2(turned.x * 2.6 + 9.0, turned.y * 11.0 + bend * 9.0)) * 0.3 + skyNoise(float2(turned.x * 6.0 + 3.0, turned.y * 27.0 + bend * 20.0)) * 0.15;
        // (Fewer and thinner where there are none, so that each ends in a point)
        const float where = 0.22 * (1.0 - smoothstep(0.35, 0.65, skyNoise(turned * 0.55 + 60.0) + 0.3 * (amount - 0.5))) + 0.3 * (1.0 - smoothstep(0.16, 0.45, direction.y));
        sky = lerp(sky, lit * float3(0.92, 0.98, 1.10), 0.38 * smoothstep(0.50, 0.53, stroke - where) + 0.30 * smoothstep(0.60, 0.63, stroke - where));
        for (uint i = 0; i < 2; ++i) {
            CloudLayer layer;
            if (i == 0) { // a bank along the horizon, far away
                layer.count = 17; layer.seed = 11; layer.height = float2(-0.02, 0.05); layer.size = float2(0.16, 0.34);
                layer.chance = saturate(amount * 1.5); layer.drift = 0.00006; layer.puffs = 5.0;
            } else { // and large ones, near
                layer.count = 9; layer.seed = 23; layer.height = float2(0.17, 0.62); layer.size = float2(0.16, 0.42);
                layer.chance = saturate(amount * 1.1); layer.drift = 0.00014; layer.puffs = 5.0;
            }
            const CloudSeen seen = cloudsIn(layer, direction, sunDirection, pixel);
            if (seen.cover <= 0.0) continue;
            // Shade in blue and violet, with some of the sky in it, and paler where the haze is
            const float3 between = lerp(lit * float3(0.72, 0.77, 0.95), sky, 0.10), shade = lerp(lit * float3(0.52, 0.57, 0.84), sky, 0.20);
            float3 color = lerp(lerp(shade, between, saturate(seen.tone)), lit, saturate(seen.tone - 1.0));
            const float haze = (i == 0 ? 0.62 : 0.30) * (1.0 - smoothstep(0.0, 0.42, direction.y)) + 0.10 * seen.low + 0.5 * (1.0 - smoothstep(0.0, 0.05, direction.y));
            color = lerp(color, horizon, saturate(haze));
            sky = lerp(sky, color, seen.cover);
        }
    }
    // Below the horizon the far ground, lost in haze where it begins
    if (ground && direction.y < 0.0) {
        const float3 land = gSkyViewLut.SampleLevel(gLinearClamp, skyViewUv(float3(direction.x, min(direction.y, -0.1), direction.z)), 0).rgb * bright;
        sky = lerp(sky, lerp(horizon, land, 0.95 * smoothstep(0.02, 0.22, -direction.y)), smoothstep(0.0, pixel * 2.0, -direction.y));
    }
    return sky;
}
