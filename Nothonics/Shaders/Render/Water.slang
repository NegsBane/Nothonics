// Water: a grid displaced by Gerstner waves, drawn over the opaque scene. It composites the scene
// behind it itself: refraction (offset by the wave normal) absorbed with depth, plus Fresnel
// reflection of the environment and the sun's highlight (with cascaded shadows). From below, light
// comes in only where it is not reflected back, and a veil in the color of the water lies over all.
#include "Render/Lighting.slang"

static const uint kMaxWaves = 16; // Waves.h
static const uint kMaxFoam = 112; // Water.h

static const uint kMaxDry = 4;    // Water.h
static const uint kDryUp = 6;     // DrySpace.h
static const uint kDryAlong = 16;

struct WaterDry { // the inside of a hull
    float4 place; // position, level of the water that has come in
    float4 turn;  // quaternion
    float4 along; // front, back
    float4 heights[(kDryUp + 3) / 4]; // of the rows, four in each
    float4 widths[kDryUp * kDryAlong / 4]; // half of them, four in each
};

struct WaterParams {
    float4 area;                // center x, z, size, surface height
    float4 waves[kMaxWaves];    // direction xy (unit), radians per meter, height
    float4 shape[kMaxWaves];    // phase now, swing back and forth, length, 0
    float4 shallow;             // rgb scattering color, roughness
    float4 deep;                // rgb absorption per meter, refraction strength
    float4 misc;                // grid resolution, time, foam strength, how far the surface is off its level on average
    float4 ripples;             // where the ripples begin (xz), their strength, density from inside
    float4 more;                // where the grid is finest (xz), highest crest, number of waves
    float4 foamBox;             // around all foam: low and high xz
    float4 foamCount;
    float4 foam[kMaxFoam * 2];  // both ends; how wide and how strong it is there
    float4 dryCount;
    WaterDry dry[kMaxDry];
};
[[vk::binding(0, 2)]] ConstantBuffer<WaterParams> gWater;
[[vk::binding(1, 2)]] Texture2D<float4> gSceneColor;
[[vk::binding(2, 2)]] Texture2D<float> gSceneDepth;

// The waves at xz: how far the point there has moved. Waves shorter than `finest` are left out, smoothly.
float3 waveOffset(float2 xz, float finest) {
    float3 offset = float3(0.0);
    const uint count = uint(gWater.more.w);
    for (uint i = 0; i < count; ++i) {
        const float4 w = gWater.waves[i];
        const float4 s = gWater.shape[i];
        const float f = w.z * dot(w.xy, xz) + s.x, much = saturate(s.z / finest - 1.0);
        offset += float3(w.x * s.y * cos(f), w.w * sin(f), w.y * s.y * cos(f)) * much;
    }
    return offset;
}

// Their normal. `lost`: the steepness of the waves that are too small to be seen, which make the water rougher instead.
float3 waveNormal(float2 xz, float pixel, out float lost) {
    float3 n = float3(0.0, 1.0, 0.0);
    lost = 0.0;
    const uint count = uint(gWater.more.w);
    for (uint i = 0; i < count; ++i) {
        const float4 w = gWater.waves[i];
        const float4 s = gWater.shape[i];
        const float f = w.z * dot(w.xy, xz) + s.x, much = saturate(s.z / (pixel * 3.0) - 0.7), steep = w.z * w.w;
        n -= float3(w.x * steep * cos(f), s.y * w.z * sin(f), w.y * steep * cos(f)) * much;
        lost += steep * steep * 0.5 * (1.0 - much * much);
    }
    return normalize(n);
}

float2 hashGradient(int2 p) {
    // Repeats every 1024 cells, so that it goes on when the origin shifts.
    uint2 q = uint2(p & 1023);
    uint h = q.x * 1597334677u ^ q.y * 3812015801u;
    h = (h ^ (h >> 15)) * 2246822519u;
    h ^= h >> 13;
    const float a = float(h & 0xFFFFu) * (2.0 * kPi / 65536.0);
    return float2(cos(a), sin(a));
}

// Gradient noise: value and slope.
float3 noiseSlope(float2 p) {
    const float2 cell = floor(p), f = p - cell;
    const int2 i = int2(cell);
    const float2 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0), du = 30.0 * f * f * (f * (f - 2.0) + 1.0);
    const float2 ga = hashGradient(i), gb = hashGradient(i + int2(1, 0)), gc = hashGradient(i + int2(0, 1)), gd = hashGradient(i + int2(1, 1));
    const float va = dot(ga, f), vb = dot(gb, f - float2(1, 0)), vc = dot(gc, f - float2(0, 1)), vd = dot(gd, f - float2(1, 1));
    const float value = va + u.x * (vb - va) + u.y * (vc - va) + u.x * u.y * (va - vb - vc + vd);
    const float2 slope = ga + u.x * (gb - ga) + u.y * (gc - ga) + u.x * u.y * (ga - gb - gc + gd) + du * (u.yx * (va - vb - vc + vd) + float2(vb, vc) - va);
    return float3(value, slope);
}

// Ripples of the wind: noise in several sizes that drift through each other, each turned against the others (by whole
// numbers, so that all repeat together), in patches where the wind touches the water. Returns their slope.
float2 rippleSlope(float2 flat, float pixel, inout float lost) {
    const float time = gWater.misc.y;
    const float2 p = (flat + gWater.ripples.xy) * 0.8; // 1024 cells are 1280 m
    const float2 wind = gWater.waves[0].xy;
    const float2 a = p, b = float2(2.0 * p.x + p.y, 2.0 * p.y - p.x), c = float2(3.0 * p.x + 4.0 * p.y, 3.0 * p.y - 4.0 * p.x);
    const float gust = saturate(0.65 + noiseSlope(p * 0.0625 - wind * time * 0.05).x * 1.6);
    const float2 sa = noiseSlope(a - wind * time * 0.55 + float2(0.21, -0.13) * time).yz;
    const float2 tb = noiseSlope(b + float2(-0.9, -1.3) * time).yz, tc = noiseSlope(c + float2(1.9, -1.1) * time).yz;
    // Back from the turned spaces
    const float2 sb = float2(2.0 * tb.x - tb.y, tb.x + 2.0 * tb.y), sc = float2(3.0 * tc.x - 4.0 * tc.y, 4.0 * tc.x + 3.0 * tc.y);
    const float3 much = saturate(float3(1.25, 0.56, 0.25) / (pixel * 2.0) - 0.5);
    const float3 size = float3(0.05, 0.022, 0.0085) * gWater.ripples.z * gust;
    lost += dot((1.0 - much * much) * size * size, float3(0.35, 1.7, 8.0));
    return sa * size.x * much.x + sb * size.y * much.y + sc * size.z * much.z;
}

// Wakes and splashes: how much foam there is, 0 to 1.
float foamAt(float2 xz) {
    if (any(xz < gWater.foamBox.xy) || any(xz > gWater.foamBox.zw)) return 0.0;
    float most = 0.0;
    const uint count = uint(gWater.foamCount.x);
    for (uint i = 0; i < count; ++i) {
        const float4 ends = gWater.foam[i * 2], how = gWater.foam[i * 2 + 1];
        const float2 along = ends.zw - ends.xy, from = xz - ends.xy;
        const float t = saturate(dot(from, along) / max(dot(along, along), 1e-4)), wide = lerp(how.x, how.y, t);
        const float off = length(from - along * t) / max(abs(wide), 1e-3);
        if (off >= 1.0) continue;
        const float shape = wide < 0.0 ? smoothstep(0.45, 0.8, off) * (1.0 - smoothstep(0.82, 1.0, off)) : 1.0 - off * off * off;
        most = max(most, shape * lerp(how.z, how.w, t));
    }
    return most;
}

float dryHeight(uint d, uint row) { return gWater.dry[d].heights[row / 4][row % 4]; }
// Whether a point is inside of a hull, where there is no water (as DryPlace::contains).
bool isDry(float3 p) {
    const uint count = uint(gWater.dryCount.x);
    for (uint d = 0; d < count; ++d) {
        const float3 away = p - gWater.dry[d].place.xyz;
        const float4 turn = gWater.dry[d].turn;
        const float2 ends = gWater.dry[d].along.xy;
        const float3 q = -turn.xyz; // back into the space of the hull
        const float3 at = away + 2.0 * cross(q, cross(q, away) + turn.w * away);
        if (p.y <= gWater.dry[d].place.w || at.y < dryHeight(d, 0) || at.y > dryHeight(d, kDryUp - 1) || at.z < ends.x || at.z > ends.y) continue;
        uint row = 0;
        while (row < kDryUp - 2 && at.y >= dryHeight(d, row + 1)) ++row;
        const float v = (at.y - dryHeight(d, row)) / max(dryHeight(d, row + 1) - dryHeight(d, row), 1e-6);
        const float u = (at.z - ends.x) / (ends.y - ends.x) * float(kDryAlong - 1);
        const uint i = min(uint(u), kDryAlong - 2);
        const uint low = row * kDryAlong + i, high = low + kDryAlong;
        const float2 below = float2(gWater.dry[d].widths[low / 4][low % 4], gWater.dry[d].widths[(low + 1) / 4][(low + 1) % 4]);
        const float2 above = float2(gWater.dry[d].widths[high / 4][high % 4], gWater.dry[d].widths[(high + 1) / 4][(high + 1) % 4]);
        const float2 across = lerp(below, above, v);
        if (abs(at.x) < lerp(across.x, across.y, u - float(i))) return true;
    }
    return false;
}

struct WaterOut {
    float4 position : SV_Position;
    float3 world : WORLD;
    float2 flat : FLAT; // undisplaced xz (normals)
    float4 current : CURRENT;
    float4 previous : PREVIOUS;
};

static const float2 kWaterQuad[6] = {float2(0, 0), float2(1, 0), float2(1, 1), float2(0, 0), float2(1, 1), float2(0, 1)};

[shader("vertex")]
WaterOut waterVertex(uint vertexId : SV_VertexID) {
    const uint n = uint(gWater.misc.x);
    const uint quad = vertexId / 6;
    const float2 at = (float2(float(quad % n), float(quad / n)) + kWaterQuad[vertexId % 6]) / float(n) * 2.0 - 1.0; // -1 to 1
    // Small cells around the finest place, large ones at the edges
    const float2 low = gWater.area.xy - gWater.area.z * 0.5, high = gWater.area.xy + gWater.area.z * 0.5, focus = gWater.more.xy;
    const float2 reach = select(at < 0.0, focus - low, high - focus);
    const float2 xz = focus + reach * at * (0.12 + 0.88 * at * at);
    const float2 cells = reach * (0.12 + 2.64 * at * at) * 2.0 / float(n);
    float3 world = float3(xz.x, gWater.area.w, xz.y) + waveOffset(xz, max(cells.x, cells.y) * 2.0);
    if ((gFrame.flags & kFramePixelArt) != 0) {
        // Where the highest crest is lower than a square the sea is flat: the horizon is a straight line, without single squares on it
        const float square = 2.0 * length(gFrame.cameraPosition.xz - xz) / (abs(gFrame.projection[1][1]) * gFrame.viewport.y);
        world.y = lerp(world.y, gWater.area.w, smoothstep(0.4, 1.0, square / max(gWater.more.z, 1e-3)));
    }
    WaterOut out;
    out.position = mul(gFrame.viewProjection, float4(world, 1.0));
    out.world = world;
    out.flat = xz;
    out.current = mul(gFrame.unjitteredViewProjection, float4(world, 1.0));
    out.previous = mul(gFrame.previousViewProjection, float4(world, 1.0));
    return out;
}

struct WaterTargets {
    float4 color : SV_Target0;
    float2 motion : SV_Target1;
};

// What light the water itself gives back, where it is deep.
float3 waterLight() {
    const float3 ambient = irradianceSH(float3(0.0, 1.0, 0.0)) * gFrame.ambient.w / kPi;
    const float3 sun = gFrame.sunColor.rgb * gFrame.sunDirection.w * saturate(gFrame.sunDirection.y) / kPi;
    return gWater.shallow.rgb * (ambient + sun * 0.5);
}
// Of the light from a point that far away in the water. Red goes first. (Anime: in layers, each half as far again as the last)
float3 throughWater(float distance) {
    if ((gFrame.flags & kFrameAnime) != 0) {
        const float at = log2(1.0 + distance) * 1.7, whole = floor(at);
        distance = exp2((whole + smoothstep(0.2, 0.8, at - whole)) / 1.7) - 1.0;
    }
    return exp(-gWater.deep.rgb * gWater.ripples.w * distance);
}


// --- The art style Anime ------------------------------------------------------------------------------------------------

// Noise whose cells stay some pixels wide: it lies on the water, and far away larger cells take over, one size after the other.
float seaNoise(float2 p, float2 moved, float finest, float pixel) {
    const float level = log2(max(pixel * 7.0 / finest, 1.0)), whole = floor(level);
    const float a = finest * exp2(whole);
    return lerp(noiseSlope((p + moved) / a).x, noiseSlope((p + moved) / (a * 2.0) + 0.37).x, level - whole);
}
// In steps with soft borders
float stepped(float x, float soft) {
    const float whole = floor(x);
    return whole + smoothstep(0.5 - soft, 0.5 + soft, x - whole);
}

// The surface from above, as a painter would do it: the color of the water in a few bands from the shore to the deep, waves
// with one lighter and one darker tone, the sky as one flat color over it, foam with hard edges, and the sun as strokes of light.
// Where the waves are and what they do is the same as in the realistic style.
float3 animeWater(WaterOut input, float3 normal, float3 V, float2 ripple, float pixel, float waterZ) {
    const bool squares = (gFrame.flags & kFramePixelArt) != 0;
    const float time = gWater.misc.y;
    const float2 p = input.flat + gWater.ripples.xy, wind = gWater.waves[0].xy;
    const float soft = squares ? 0.01 : 0.05;
    // (Of a calm sea: what a pixel covers changes from wave to wave, and with it the size of the cells would)
    const float calm = 2.0 * length(gFrame.cameraPosition.xyz - input.world) / (abs(gFrame.projection[1][1]) * gFrame.viewport.y) / max(V.y, 0.03);
    // Two noises that drift through each other make shapes that come and go
    const float2 across = float2(-wind.y, wind.x);
    const float2 laid = float2(dot(p, wind), dot(p, across) * 0.45); // strokes lie along the crests
    const float strokes = seaNoise(laid, float2(-0.55, 0.12) * time, 0.9, calm) + 0.8 * seaNoise(laid.yx + 17.0, float2(0.2, -0.35) * time, 0.6, calm);

    // What is behind, straight below the water
    const float depth = gSceneDepth.Load(int3(int2(input.position.xy), 0));
    const float sceneZ = depth > 0.0 ? linearDepth(depth, gFrame.inverseProjection) : 1e4;
    const float3 eye = gFrame.cameraPosition.xyz;
    const float along = max(sceneZ / max(waterZ, 1e-3) - 1.0, 0.0) * length(eye - input.world);
    const float below = along * V.y; // meters down to the ground there
    const float2 bent = input.position.xy * gFrame.viewport.zw + normal.xz * gWater.deep.w * saturate(below * 2.0);
    const float bentDepth = gSceneDepth.Load(int3(int2(min(saturate(bent) * gFrame.viewport.xy, gFrame.viewport.xy - 1.0)), 0));
    const bool inFront = bentDepth > 0.0 && linearDepth(bentDepth, gFrame.inverseProjection) < waterZ;
    const float3 behind = gSceneColor.SampleLevel(gLinearClamp, inFront ? input.position.xy * gFrame.viewport.zw : bent, 0).rgb;

    // The bands, each about twice as deep as the one before
    const float clear = 0.1 / max(gWater.deep.g, 1e-3); // how much deeper than in the usual water one sees
    const float deepness = log2(max(below / clear, 0.0) * 4.0 + 1.0) * 1.1 + strokes * 0.22 * saturate(below);
    const float band = max(stepped(deepness, soft + 0.02), 0.0);
    const float level = (exp2(band / 1.1) - 1.0) * 0.25 * clear;
    const float3 ambient = irradianceSH(float3(0.0, 1.0, 0.0)) * gFrame.ambient.w / kPi;
    float visibility = 1.0;
    if ((gFrame.flags & kFrameShadows) != 0 && gFrame.sunDirection.w > 0.0) {
        Surface s = {};
        s.position = input.world;
        s.normal = float3(0.0, 1.0, 0.0);
        visibility = smoothstep(0.35, 0.65, cascadeShadow(s, waterZ, input.position.xy));
    }
    const float3 sun = gFrame.sunColor.rgb * gFrame.sunDirection.w * saturate(gFrame.sunDirection.y) / kPi;
    const float3 deep = saturateColor(gWater.shallow.rgb * (ambient + sun * lerp(0.2, 0.55, visibility)), 1.15) * 1.45;
    const float3 left = exp(-gWater.deep.rgb * level * 2.2);
    float3 color = behind * left + deep * (1.0 - left);

    // The sky, as one color for each direction: that of a calm surface
    const float grazing = 1.0 - saturate(V.y + 0.05);
    float mirrors = 0.03 + 0.45 * pow(grazing, 4.0);
    if (squares) mirrors = (floor(mirrors * 8.0) + 0.5) / 8.0; // in few steps, or the last rows before the horizon would be stripes
    float3 sky = gFrame.ambient.rgb;
    if ((gFrame.flags & kFrameIbl) != 0) {
        const float3 R = normalize(float3(-V.x, max(V.y, 0.0) + 0.32, -V.z));
        sky = saturateColor(gEnvironment.SampleLevel(gLinearClamp, R, 0.45 * float(gFrame.envMipCount - 1)).rgb, 1.6) * gFrame.ambient.w;
    }

    // Waves: slopes that look away show more of the sky, those that look here more of the deep
    float energy = 1e-5;
    const uint count = uint(gWater.more.w);
    for (uint i = 0; i < count; ++i) energy += 0.5 * gWater.waves[i].z * gWater.waves[i].z * gWater.waves[i].w * gWater.waves[i].w;
    const float2 ahead = V.xz / max(length(V.xz), 1e-3);
    const float slope = -dot(normal.xz / max(normal.y, 0.1) + ripple * 0.5, ahead) / (sqrt(energy) + 0.02);
    const float wave = slope * 0.42 + strokes * 0.85;
    const float light = toneEdge(wave, 0.50, soft), lighter = toneEdge(wave, 0.88, soft), dark = toneEdge(-wave, 0.42, soft);
    const float open = saturate(below / clear * 0.8); // over shallow ground the tones are fainter
    color = lerp(color, sky, saturate(mirrors + (0.10 + 0.12 * grazing) * light + 0.10 * lighter));
    color *= 1.0 - (0.10 + 0.10 * open) * dark;

    // The sun, as strokes: hard and few near the eye, a road of light toward the horizon
    if (gFrame.sunDirection.w > 0.0) {
        const float3 L = gFrame.sunDirection.xyz;
        const float2 to = L.xz / max(length(L.xz), 1e-3);
        // How much the surface has to lean to mirror the sun into the eye, measured in what waves do lean
        const float3 H = normalize(L + V);
        const float lean = length(H.xz) / max(H.y, 0.05), width = 0.10 + 1.6 * sqrt(energy) + 0.05 * gWater.ripples.z;
        const float road = exp(-lean * lean / (width * width));
        const float lines = seaNoise(laid * float2(1.7, 0.8) + 5.0, float2(-0.9, 0.3) * time, 0.45, calm) + 0.6 * seaNoise(laid + 41.0, float2(0.5, -0.4) * time, 0.35, calm) + 0.18 * slope;
        const float glitter = toneEdge(lines, 1.15 - 0.95 * road, soft) * step(0.02, road);
        color = lerp(color, max(color, gFrame.sunColor.rgb * gFrame.sunDirection.w / kPi * 0.95), glitter * visibility * saturate(gWater.shallow.w > 0.5 ? 0.0 : 1.0) * saturate(gFrame.anime[4].y));
    }

    // Foam: a line where the water ends, and one that runs up to it again and again
    const float shore = below + 0.25 * min(along, 1.0) * (1.0 - V.y);
    float shreds = noiseSlope(p * 1.6 + 0.15 * time).x + 0.6 * noiseSlope(float2(3.0 * p.x + 4.0 * p.y, 3.0 * p.y - 4.0 * p.x) * 0.8).x * saturate(0.3 / pixel);
    // (In squares: shreds that are some of them wide, or it would be specks)
    if (squares) shreds = 1.5 * seaNoise(laid, float2(-0.2, 0.1) * time, 0.7, calm * 0.6);
    const float edge = squares ? 0.002 : max(pixel * 0.6, 0.012);
    float rim = 0.07 + 0.07 * shreds + 0.03 * sin(time * 0.9 + shreds * 2.0);
    if (squares) rim = rim > 0.03 ? max(rim, min(pixel, 0.4) * 1.3) : 0.0; // a square wide, or not there
    float foam = 1.0 - smoothstep(rim - edge, rim + edge, shore);
    const float turn = frac(time * 0.11 + 0.35 * noiseSlope(p * 0.11).x), at = lerp(0.62, 0.10, turn), wide = squares ? max(0.05, min(pixel, 0.4) * 0.6) * smoothstep(0.0, 0.3, sin(turn * kPi)) : 0.05 * sin(turn * kPi);
    const float line = abs(shore + 0.12 * shreds - at);
    foam = max(foam, (1.0 - smoothstep(wide - edge, wide + edge, line)) * step(0.004, wide) * toneEdge(shreds, -0.25, 0.08));
    // Crests that break, wakes and splashes: the same places as ever, with a border, and a paler one around it
    const float crest = (input.world.y - gWater.area.w) / gWater.misc.w;
    const float broken = smoothstep(2.0, 3.3, crest + shreds * 1.2) * gWater.misc.z * (squares ? 1.0 - smoothstep(0.5, 1.6, calm) : saturate(0.6 / pixel));
    const float churned = foamAt(input.world.xz);
    const float white = max(broken * 1.3, churned * (1.0 + 1.3 * shreds * (squares ? 1.0 : saturate(1.0 / pixel))));
    const float hard = squares ? 0.005 : 0.04;
    foam = max(foam, toneEdge(white, 0.42, hard));
    const float pale = toneEdge(white, 0.2, hard) * 0.35;
    const float3 bright = (ambient + sun * lerp(0.25, 0.9, visibility)) * 0.92;
    return lerp(color, bright, max(foam * 0.95, pale));
}

[shader("fragment")]
WaterTargets waterFragment(WaterOut input) {
    const float2 across = max(abs(ddx(input.flat)), abs(ddy(input.flat)));
    const float pixel = max(max(across.x, across.y), 1e-4);
    if (isDry(input.world)) discard;
    float lost;
    float3 normal = waveNormal(input.flat, pixel, lost);
    const float2 ripple = rippleSlope(input.flat, pixel, lost);
    normal = normalize(normal - float3(ripple.x, 0.0, ripple.y) * normal.y);
    const float3 toEye = gFrame.cameraPosition.xyz - input.world;
    const float3 V = normalize(toEye);
    const float2 uv = input.position.xy * gFrame.viewport.zw;
    const float waterZ = -mul(gFrame.view, float4(input.world, 1.0)).z;
    // What is too small to be seen makes the reflections wider.
    const float roughness = pow(saturate(pow(gWater.shallow.w, 4.0) + 2.0 * lost), 0.25);

    WaterTargets out;
    const float2 current = input.current.xy / input.current.w;
    const float2 previous = input.previous.xy / input.previous.w;
    out.motion = (current - previous) * float2(0.5, -0.5);

    float3 environment = gFrame.ambient.rgb;
    const float3 scattered = waterLight();
    bool fromBelow = dot(normalize(cross(ddx(input.world), ddy(input.world))) * sign(cross(ddx(input.world), ddy(input.world)).y), V) < 0.0;
    // (Far crests seem to turn the other way for a pixel or two. In flat colors that would be dots)
    const float over = gFrame.cameraPosition.y - gWater.area.w;
    if ((gFrame.flags & kFrameAnime) != 0 && abs(over) > gWater.more.z) fromBelow = over < 0.0;
    if (fromBelow) {

        // From below. Only what comes steeply from above gets in; the rest mirrors the deep.
        const float3 down = -normal;
        const float cosine = saturate(dot(down, V)), sine2 = 1.33 * 1.33 * (1.0 - cosine * cosine);
        // (It has no picture of what it mirrors: the light from above makes the waves seen.)
        float gleam = saturate(dot(reflect(-V, down), gFrame.sunDirection.xyz) * -0.5 + 0.1 + (1.0 - cosine) * 0.15);
        if ((gFrame.flags & kFrameAnime) != 0) gleam = 0.05 + 0.15 * toneEdge(gleam, 0.12, 0.03) + 0.25 * toneEdge(gleam, 0.32, 0.03);
        const float3 mirrored = scattered * (1.0 + 6.0 * gleam);

        float3 color = mirrored;
        if (sine2 < 1.0) {
            const float far = sqrt(1.0 - sine2);
            const float fresnel = 0.02 + 0.98 * pow(1.0 - far, 5.0);
            const float2 seen = saturate(uv + normal.xz * gWater.deep.w * 3.0);
            color = lerp(gSceneColor.SampleLevel(gLinearClamp, seen, 0).rgb, mirrored, fresnel);
        }
        const float3 left = throughWater(length(toEye));
        out.color = float4(color * left + scattered * (1.0 - left), 1.0);
        return out;
    }

    if ((gFrame.flags & kFrameAnime) != 0) {
        const float4 haze = heightFog(input.world);
        out.color = float4(animeWater(input, normal, V, ripple, pixel, waterZ) * haze.a + haze.rgb, 1.0);
        return out;
    }

    const float NoV = saturate(dot(normal, V));
    const float fresnel = 0.02 + 0.98 * pow(1.0 - NoV, 5.0) * (1.0 - 0.6 * roughness);

    // Reflection: the environment (above the horizon).
    float3 R = reflect(-V, normal);
    R.y = abs(R.y);
    float3 reflection = environment;
    if ((gFrame.flags & kFrameIbl) != 0) {
        reflection = gEnvironment.SampleLevel(gLinearClamp, R, roughness * float(gFrame.envMipCount - 1)).rgb * gFrame.ambient.w;
    }

    // Refraction: the scene behind, offset by the normal where the water is deep enough.
    float2 refractUv = uv + normal.xz * gWater.deep.w;
    float sceneDepth = gSceneDepth.Load(int3(int2(min(saturate(refractUv) * gFrame.viewport.xy, gFrame.viewport.xy - 1.0)), 0));
    float sceneZ = sceneDepth > 0.0 ? linearDepth(sceneDepth, gFrame.inverseProjection) : 1e4;
    if (sceneZ < waterZ) { // the offset sample is in front of the water: use the straight one
        refractUv = uv;
        sceneDepth = gSceneDepth.Load(int3(int2(input.position.xy), 0));
        sceneZ = sceneDepth > 0.0 ? linearDepth(sceneDepth, gFrame.inverseProjection) : 1e4;
    }
    const float thickness = max(sceneZ - waterZ, 0.0);
    const float3 transmittance = exp(-gWater.deep.rgb * thickness);
    const float3 behind = gSceneColor.SampleLevel(gLinearClamp, refractUv, 0).rgb;
    // In-scattering approaches the water's color as light travels further.
    const float3 refraction = behind * transmittance + scattered * (1.0 - transmittance);

    // The sun's highlight.
    Surface s;
    s.skin = false, s.figure = 0.0;
    s.position = input.world;
    s.normal = normal;
    s.view = V;
    s.albedo = float3(0.0);
    s.metallic = 0.0;
    s.roughness = roughness;
    s.occlusion = 1.0;
    s.emissive = float3(0.0);
    s.alpha = 1.0;
    s.baked = float4(0.0);
    float3 highlight = float3(0.0);
    if (gFrame.sunDirection.w > 0.0) {
        float visibility = 1.0;
        if ((gFrame.flags & kFrameShadows) != 0) visibility = cascadeShadow(s, waterZ, input.position.xy);
        highlight = evaluateBrdf(s, gFrame.sunDirection.xyz, gFrame.sunColor.rgb * gFrame.sunDirection.w * visibility,
                                 alphaFromRoughness(roughness), 1.0);
    }
    // Foam where the highest crests break, in shreds.
    const float2 q = (input.flat + gWater.ripples.xy) * 0.8;
    const float shreds = noiseSlope(float2(2.0 * q.x + q.y, 2.0 * q.y - q.x) + 0.15 * gWater.misc.y).x + 0.6 * noiseSlope(float2(3.0 * q.x + 4.0 * q.y, 3.0 * q.y - 4.0 * q.x)).x;
    const float crest = (input.world.y - gWater.area.w) / gWater.misc.w;
    const float crests = smoothstep(2.0, 3.3, crest + shreds * 1.2) * gWater.misc.z * saturate(0.6 / pixel);
    const float churned = foamAt(input.world.xz);
    const float foam = max(crests, smoothstep(0.12, 0.85, churned * (1.0 + 1.3 * shreds * saturate(1.0 / pixel))));
    const float3 ambient = irradianceSH(float3(0.0, 1.0, 0.0)) * gFrame.ambient.w / kPi;
    const float3 sunIrradiance = gFrame.sunColor.rgb * gFrame.sunDirection.w * saturate(gFrame.sunDirection.y) / kPi;
    float3 color = lerp(refraction, reflection, fresnel) + highlight;
    color = lerp(color, (ambient + sunIrradiance) * 0.8, saturate(foam));
    const float4 fog = heightFog(input.world);
    out.color = float4(color * fog.a + fog.rgb, 1.0);
    return out;
}

// --- From inside ------------------------------------------------------------------------------------------------------

struct VeilOut {
    float4 position : SV_Position;
};

[shader("vertex")]
VeilOut veilVertex(uint vertexId : SV_VertexID) {
    VeilOut out;
    out.position = float4(vertexId == 1 ? 3.0 : -1.0, vertexId == 2 ? 3.0 : -1.0, 0.5, 1.0);
    return out;
}

[shader("fragment")]
float4 veilFragment(VeilOut input) : SV_Target0 {
    const float2 uv = input.position.xy * gFrame.viewport.zw;
    // Whether this pixel's part of the lens is under the surface: the waterline goes through the picture.
    const float3 lens = reconstructPosition(uv, 0.999, gFrame.inverseViewProjection);
    float2 rest = lens.xz;
    for (uint i = 0; i < 2; ++i) rest = lens.xz - waveOffset(rest, 0.01).xz;
    if (lens.y > gWater.area.w + waveOffset(rest, 0.01).y || isDry(lens)) discard;

    const float depth = gSceneDepth.Load(int3(int2(input.position.xy), 0));
    const float3 eye = gFrame.cameraPosition.xyz, there = reconstructPosition(uv, max(depth, 1e-5), gFrame.inverseViewProjection);
    const float3 way = normalize(there - eye);
    float distance = depth > 0.0 ? length(there - eye) : 1e4;
    if (way.y > 1e-4) distance = min(distance, max(gWater.area.w - eye.y, 0.0) / way.y + 0.5); // beyond it is air
    const float3 left = throughWater(distance);
    const float3 scene = gSceneColor.Load(int3(int2(input.position.xy), 0)).rgb;
    return float4(scene * left + waterLight() * (1.0 - left), 1.0);
}
