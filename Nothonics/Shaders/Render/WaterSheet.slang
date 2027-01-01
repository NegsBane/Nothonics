// Water in the country and in buildings: rivers, ponds, canals, pools, and what stands in a basin. A mesh of the scene whose
// material is water (MaterialDesc::water, waterSheet() in Water.h), drawn over the opaque scene as the sea is: it shows the bed
// through it, darker with the depth, and mirrors what is in the picture, beyond that the sky. What lies in its vertices says
// where it runs to and how far its shore is. Unlike the sea it has no waves that lift it: a current, ripples and rings.
#include "Render/Lighting.slang"
#include "Render/WaterNoise.slang"

static const uint kMaxRings = 24; // Water.h

struct SheetParams {
    float4 place;            // where the ripples begin (xz), time, level of the sea nearby
    float4 count;            // of the rings
    float4 ringBox;          // around all of them: low and high xz
    float4 rings[kMaxRings]; // middle (xz), how wide now, how strong
};
[[vk::binding(0, 2)]] ConstantBuffer<SheetParams> gSheet;
[[vk::binding(1, 2)]] Texture2D<float4> gSceneColor;
[[vk::binding(2, 2)]] Texture2D<float> gSceneDepth;

struct SheetOut {
    float4 position : SV_Position;
    float3 world : WORLD;
    float3 normal : NORMAL;
    float4 told : TOLD; // current (xz, m/s), how far the shore is (m), how much of the frost gets here
    float4 current : CURRENT;
    float4 previous : PREVIOUS;
    uint material : MATERIAL;
};

[shader("vertex")]
SheetOut sheetVertex(uint vertexIndex : SV_VertexID, NT_INSTANCE_INPUTS) {
    const GpuInstance instance = gInstances[NT_INSTANCE_INDEX];
    const Vertex v = gVertices[gMeshes[instance.mesh].vertexOffset + vertexIndex];
    SheetOut out;
    out.world = transformPoint(instance.world, v.position);
    out.normal = transformNormal(instance.world, v.normal);
    out.told = float4(transformVector(instance.world, float3(v.u, 0.0, v.v)).xz, v.lightmapUv);
    out.position = mul(gFrame.viewProjection, float4(out.world, 1.0));
    out.current = mul(gFrame.unjitteredViewProjection, float4(out.world, 1.0));
    out.previous = mul(gFrame.previousViewProjection, float4(transformPoint(instance.previousWorld, v.position), 1.0));
    out.material = instance.material;
    return out;
}

struct SheetTargets {
    float4 color : SV_Target0;
    float2 motion : SV_Target1;
};

float sceneDistance(int2 pixel) {
    const float depth = gSceneDepth.Load(int3(pixel, 0));
    return depth > 0.0 ? linearDepth(depth, gFrame.inverseProjection) : 1e4;
}
// (Squares do not glide: their water moves in steps, eight a second)
float sheetTime() { return (gFrame.flags & kFramePixelArt) != 0 ? floor(gSheet.place.z * 8.0) * 0.125 : gSheet.place.z; }
int2 pixelAt(float2 uv) { return int2(min(saturate(uv) * gFrame.viewport.xy, gFrame.viewport.xy - 1.0)); }

// What of the picture a ray from the water meets: its color, and how sure that is (0: it left the picture). The steps grow, so
// that a few of them reach from a stone in the water to the hills
float4 mirrored(float3 from, float3 way, float stretch) {
    const float4 a = mul(gFrame.viewProjection, float4(from, 1.0)), d = mul(gFrame.viewProjection, float4(way, 0.0));
    const float za = -mul(gFrame.view, float4(from, 1.0)).z, zd = -mul(gFrame.view, float4(way, 0.0)).z;
    float before = 0.0, at = 0.0, stride = 0.22;
    for (uint i = 0; i < 16; ++i) {
        before = at;
        at += stride;
        const float4 clip = a + d * at;
        if (clip.w < 0.05) break;
        const float2 uv = float2(clip.x, -clip.y) / clip.w * 0.5 + 0.5;
        if (any(uv < 0.0) || any(uv > 1.0)) break;
        const float behind = za + zd * at - sceneDistance(pixelAt(uv));
        if (behind > 0.0 && behind < stride * 1.3 + 0.25) {
            float low = before, high = at;
            for (uint k = 0; k < 4; ++k) {
                const float middle = 0.5 * (low + high);
                const float4 c = a + d * middle;
                if (za + zd * middle > sceneDistance(pixelAt(float2(c.x, -c.y) / c.w * 0.5 + 0.5))) high = middle;
                else low = middle;
            }
            const float4 c = a + d * high;
            const float2 there = float2(c.x, -c.y) / c.w * 0.5 + 0.5;
            const float2 edge = smoothstep(0.0, 0.08, min(there, 1.0 - there));
            // Ripples too small to be seen draw out what is mirrored, up and down
            float3 sum = float3(0.0);
            for (uint n = 0; n < 4; ++n) sum += gSceneColor.SampleLevel(gLinearClamp, float2(there.x, saturate(there.y + (float(n) - 1.5) * stretch)), 0).rgb;
            return float4(sum * 0.25, edge.x * edge.y);
        }
        stride *= 1.42;
    }
    return float4(0.0);
}

// Noise that runs with the current, drawn out along it. A current turns from place to place, and noise that turned with it
// would be torn: it has 16 directions, each at rest in itself, and between two of them both are seen. Value, and slope in xz.
float3 streamNoise(float2 p, float2 flow, float speed, float size, float stretch) {
    const float turn = atan2(flow.y, flow.x + 1e-5) * (8.0 / kPi), whole = floor(turn), share = smoothstep(0.15, 0.85, turn - whole);
    float3 sum = float3(0.0);
    for (uint i = 0; i < 2; ++i) {
        const uint which = uint(int(whole) + int(i)) & 15; // (each keeps its own place, whether it comes or goes)
        const float angle = float(which) * (kPi / 8.0);
        const float2 along = float2(cos(angle), sin(angle)), across = float2(-along.y, along.x);
        const float2 scale = 1.0 / float2(size * stretch, size);
        const float3 n = noiseSlope(float2(dot(p, along) - speed * sheetTime(), dot(p, across)) * scale + float2(3.7, 1.9) * float(which));
        sum += float3(n.x, (along * n.y * scale.x + across * n.z * scale.y) * size) * (i == 0 ? 1.0 - share : share);
    }
    return sum / sqrt(share * share + (1.0 - share) * (1.0 - share)); // where both are seen they would be weaker
}

// Rings around who wades and what fell in: how high they stand (-1 to 1), and which way they fall off
float3 ringsAt(float2 xz) {
    if (gSheet.count.x < 0.5 || any(xz < gSheet.ringBox.xy) || any(xz > gSheet.ringBox.zw)) return float3(0.0);
    float3 sum = float3(0.0);
    const uint count = uint(gSheet.count.x);
    for (uint i = 0; i < count; ++i) {
        const float4 ring = gSheet.rings[i];
        const float2 away = xz - ring.xy;
        const float far = length(away), off = (far - ring.z) / 0.06;
        if (abs(off) > 3.0) continue;
        const float much = ring.w * exp(-off * off * 0.5);
        sum += float3(cos(off * 2.2) * much, away / max(far, 1e-3) * (-sin(off * 2.2) * much));
    }
    return sum;
}

float3 waterSun() { return gFrame.sunColor.rgb * gFrame.sunDirection.w * saturate(gFrame.sunDirection.y) / kPi; }

[shader("fragment")]
SheetTargets sheetFragment(SheetOut input) {
    const bool drawn = (gFrame.flags & kFrameAnime) != 0, squares = (gFrame.flags & kFramePixelArt) != 0;
    const GpuMaterial m = gMaterials[input.material];
    const float2 p = input.world.xz + gSheet.place.xy;
    const float time = sheetTime();
    const float3 toEye = gFrame.cameraPosition.xyz - input.world, V = normalize(toEye);
    const float2 uv = input.position.xy * gFrame.viewport.zw;
    const float waterZ = -mul(gFrame.view, float4(input.world, 1.0)).z;
    // How many meters of the water a pixel covers
    const float each = 2.0 * length(toEye) / (abs(gFrame.projection[1][1]) * gFrame.viewport.y), pixel = each / max(V.y, 0.04);
    const bool told = m.custom1.x > 0.5;
    const float2 flow = told ? input.told.xy : float2(0.0);
    const float shoreFar = told ? input.told.z : 9.0;
    const float runs = length(flow), moving = saturate(runs * 5.0 - 0.3), middle = smoothstep(0.35, 0.85, runs);
    const float fall = smoothstep(0.10, 0.30, length(input.normal.xz) / max(input.normal.y, 0.1)); // where it drops

    SheetTargets out;
    out.motion = (input.current.xy / input.current.w - input.previous.xy / input.previous.w) * float2(0.5, -0.5);

    // --- What moves on it. x: a value, yz: its slope
    // Still water: two noises that drift through each other very slowly
    const float2 wide = float2(p.x + 0.35 * p.y, p.y - 0.35 * p.x);
    float3 slow = float3(0.0), slower = float3(0.0);
    if (moving < 1.0) {
        slow = noiseSlope(wide * float2(0.55, 1.1) + float2(0.10, 0.06) * time);
        slower = noiseSlope(wide.yx * float2(1.3, 0.8) + float2(-0.13, 0.09) * time + 7.0);
    }
    const float farther = saturate(1.6 - pixel * 1.1), nearby = saturate((squares ? 0.26 : 0.36) / pixel - 0.6), close = saturate(0.16 / pixel - 0.5);
    float2 tilt = (float2(0.55 * slow.y - 0.385 * slow.z, 0.1925 * slow.y + 1.1 * slow.z) + float2(0.8 * slower.z - 0.455 * slower.y, 1.3 * slower.y + 0.28 * slower.z)) * 0.018 * m.custom1.y * farther;
    float broad = slow.x + 0.7 * slower.x; // long shapes of light and dark
    float lines = -1.0;
    float3 rough = float3(0.0), fine = float3(0.0);
    if (moving > 0.0) {
        // A current: long shapes that run with it, and thin lines over them, which are faster and more in the middle
        const float3 body = streamNoise(p, flow, 0.75, 0.85, 4.5);
        if (nearby > 0.0 || fall > 0.0) {
            if (middle < 1.0) rough = streamNoise(p + 31.0, flow, 0.45, 0.10, 14.0) * (1.0 - middle);
            if (middle > 0.0) rough += streamNoise(p + 77.0, flow, 1.35, 0.12, 15.0) * middle;
        }
        if (fall > 0.0) rough = lerp(rough, streamNoise(p + 11.0, flow, 2.4, 0.10, 12.0), fall);
        broad = lerp(broad, body.x * 1.35, moving);
        lines = lerp(-1.0, rough.x, moving);
        tilt = lerp(tilt, (body.yz * 0.055 * farther + rough.yz * (0.05 + 0.10 * fall) * nearby) * m.custom1.y, moving);
        if (!drawn) {
            fine = streamNoise(p + 53.0, flow, 0.9 + 1.4 * fall, 0.075, 2.6);
            tilt += fine.yz * (0.035 + 0.07 * fall) * close * moving;
        }
    } else if (!drawn) { // small ripples, near by
        fine = noiseSlope(p * 4.3 + float2(0.5, -0.35) * time);
        tilt += fine.yz * 0.012 * m.custom1.y * close;
    }
    const float3 rings = ringsAt(input.world.xz);
    tilt += rings.yz * 0.14 * nearby;
    const float3 normal = normalize(float3(input.normal.x - tilt.x, input.normal.y, input.normal.z - tilt.y));

    // --- What is seen through it
    const float along = max(sceneDistance(int2(input.position.xy)) / max(waterZ, 1e-3) - 1.0, 0.0) * length(toEye);
    const float below = along * V.y; // meters down to the bed there
    const float2 bent = uv + tilt * (drawn ? 0.05 : 0.09) * saturate(below * 2.0) * saturate(6.0 / max(waterZ, 1.0));
    const bool inFront = sceneDistance(pixelAt(bent)) < waterZ;
    const float3 behind = gSceneColor.SampleLevel(gLinearClamp, inFront ? uv : bent, 0).rgb;
    // How near its edge is: by the depth, which every bank and stone in it has, and beside walls, where it is deep, by what is told
    const float shore = min(below + 0.25 * min(along, 1.0) * (1.0 - V.y), m.custom1.x > 1.5 ? abs(shoreFar) * 0.45 : 9.0);

    // --- Light
    Surface s;
    s.skin = false, s.tender = 0.0;
    s.figure = 0.0;
    s.position = input.world;
    s.normal = float3(0.0, 1.0, 0.0);
    s.view = V;
    s.albedo = float3(0.0);
    s.metallic = 0.0;
    s.roughness = 0.12;
    s.occlusion = 1.0;
    s.emissive = float3(0.0);
    s.alpha = 1.0;
    s.baked = float4(0.0);
    float visibility = 1.0;
    if ((gFrame.flags & kFrameShadows) != 0 && gFrame.sunDirection.w > 0.0) visibility = cascadeShadow(s, waterZ, input.position.xy);
    if (drawn) visibility = smoothstep(0.35, 0.65, visibility);
    const float3 ambient = irradianceSH(float3(0.0, 1.0, 0.0)) * gFrame.ambient.w / kPi, sun = waterSun();
    // Torches and spells: what of them gets into the water, and what it mirrors of them. The nearer to the way that a calm
    // surface would throw them into the eye, the more: that is what draws their light out into a road
    float3 lamps = float3(0.0), glare = float3(0.0);
    float most = 0.0;
    const uint4 cell = gClusterGrid[clusterIndex(input.position.xy, waterZ)];
    const float steep = 0.10 + 0.10 * moving + 0.03 * m.custom1.y;
    for (uint i = 0; i < cell.y; ++i) {
        const GpuLight light = gLights[gClusterItems[cell.x + i]];
        if (light.type == kLightDirectional) continue;
        const float3 to = light.position - input.world;
        const float d2 = dot(to, to);
        if (d2 > light.range * light.range || to.y <= 0.0) continue;
        const float3 L = to * rsqrt(max(d2, 1e-4));
        float3 E = light.color * distanceAttenuation(max(d2, 0.04), light.range);
        if (light.type == kLightSpot) {
            const float spot = saturate(dot(-L, light.direction) * light.spotScale + light.spotOffset);
            E *= spot * spot;
        }
        lamps += E * (L.y / kPi);
        const float3 H = normalize(L + V);
        const float2 lean = H.xz / max(H.y, 0.05) - (drawn ? float2(0.0) : tilt * 1.5);
        const float road = exp(-dot(lean, lean) / (steep * steep * (drawn ? 1.0 : 0.35)));
        if (road < 0.02) continue;
        const float seen = road * localShadow(light, s, input.position.xy) * saturate(1.5 - 1.5 * d2 / (light.range * light.range));
        glare += E * seen;
        most = max(most, seen);
    }

    // --- The water itself
    const float3 absorption = m.custom0.rgb;
    float thick = drawn ? below * 1.35 : along;
    const float soft = squares ? 0.01 : 0.06;
    if (drawn) { // the deeper the darker, in a few bands whose borders the current shifts
        const float clear = 0.12 / max(absorption.g, 1e-3);
        const float band = max(stepped(log2(below / clear * 3.0 + 1.0) * 1.15 + broad * 0.35 * saturate(below * 3.0), soft + 0.02), 0.0);
        thick = (exp2(band / 1.15) - 1.0) / 3.0 * clear * 1.6;
    }
    const float3 left = exp(-absorption * thick);
    const float3 own = m.baseColor.rgb * (ambient * lerp(0.6, 1.0, m.custom0.w) + sun * lerp(0.15, 0.6, visibility) + lamps);
    float3 color = behind * left + (drawn ? saturateColor(own, 1.15) * 1.35 : own) * (1.0 - left);

    // --- What it mirrors
    const float NoV = saturate(dot(normal, V));
    float mirrors = 0.02 + 0.98 * pow(1.0 - NoV, 5.0);
    if (drawn) mirrors = 0.04 + 0.70 * pow(1.0 - saturate(V.y + 0.03), 3.5);
    if (squares) mirrors = (floor(mirrors * 8.0) + 0.5) / 8.0;
    // (Drawn: from a calm surface whose picture is torn along the shapes that run over it)
    const float torn = lerp(1.7, 0.6, moving);
    const float3 flat = drawn ? normalize(float3(-tilt.x * torn, 1.0, -tilt.y * torn)) : normal;
    float3 R = reflect(-V, flat);
    R.y = max(R.y, 0.03);
    R = normalize(R);
    float3 sky = gFrame.ambient.rgb;
    if ((gFrame.flags & kFrameIbl) != 0) {
        const float3 to = drawn ? normalize(float3(R.x, R.y + 0.25, R.z)) : R;
        sky = gEnvironment.SampleLevel(gLinearClamp, to, (drawn ? 0.45 : 0.15) * float(gFrame.envMipCount - 1)).rgb * gFrame.ambient.w;
        if (drawn) sky = saturateColor(sky, 1.35);
    }
    // Under a roof it is that which is mirrored, in the light that there is: dark stone, and nothing blue
    sky = lerp((luminance(ambient) * 0.35 + lamps * 0.16) * float3(1.0, 0.80, 0.60), sky, m.custom0.w);
    float3 mirror = sky;
    if (mirrors > 0.055) { // (steeper down one sees the bed instead)
        const float4 found = mirrored(input.world + float3(0.0, 0.02, 0.0), R, squares ? 0.0 : 0.007);
        // A flame that is mirrored in a single pixel would flicker: there is an end to how bright it is
        const float most = 12.0 * luminance(ambient + sun + lamps) + 2.0 * luminance(sky);
        mirror = lerp(sky, found.rgb * min(1.0, most / max(luminance(found.rgb), 1e-5)), found.a);
    }
    color = lerp(color, mirror, saturate(mirrors));

    const float3 bright = (ambient * lerp(0.5, 1.0, m.custom0.w) + sun * lerp(0.2, 0.9, visibility) + lamps) * 0.9;
    float foam = 0.0;
    if (drawn) {
        // Long shapes, one lighter and one darker, and thin lines of light that run with the current
        const float grazing = 1.0 - saturate(V.y), open = saturate(below * 3.0) * farther;
        color = lerp(color, max(sky, color), toneEdge(broad, 0.20, soft) * (0.10 + 0.12 * grazing) * open);
        color *= 1.0 - 0.13 * toneEdge(-broad, 0.22, soft) * open;
        const float thin = 0.50 - 0.10 * fall - 0.04 * middle;
        const float width = squares ? 0.01 : clamp(pixel * 0.35, 0.02, 0.12), afloat = nearby * saturate(shore * 8.0);
        const float line = toneEdge(lines, thin - 0.10, width) * afloat, peak = toneEdge(lines, thin + 0.03, width) * afloat;
        color = lerp(color, lerp(color, max(sky, color), 0.5) + 0.06 * bright, line);
        color = lerp(color, bright, peak * (0.45 + 0.2 * middle + 0.2 * fall));
        // Rings, as thin lines that are open here and there
        const float circle = toneEdge(rings.x, 0.24, squares ? 0.01 : 0.06) * toneEdge(noiseSlope(p * 2.1 + 0.2 * time).x, -0.12, 0.05) * nearby;
        color = lerp(color, bright, circle * (0.18 + 0.35 * saturate(rings.x)));
        // Light in strokes that lie across the way to it
        const float strokes = moving > 0.0 ? 1.5 * rough.x + 0.35 * broad : noiseSlope(wide * float2(1.1, 3.2) + float2(0.25, 0.12) * time).x + 0.7 * slow.x;
        const float glint = toneEdge(strokes, 0.80 - 0.80 * most, soft) * step(0.03, most);
        color = lerp(color, max(color, glare / max(most, 0.05) * 0.9), glint);
        if (gFrame.sunDirection.w > 0.0) {
            const float3 H = normalize(gFrame.sunDirection.xyz + V);
            const float lean = length(H.xz) / max(H.y, 0.05), width = 0.16 + 0.10 * moving, road = exp(-lean * lean / (width * width));
            const float glitter = toneEdge(strokes, 1.10 + 0.12 * moving - 0.60 * road, soft) * step(0.03, road) * (1.0 - 0.6 * fall) * visibility * saturate(gFrame.anime[4].y) * m.custom0.w;
            color = lerp(color, max(color, gFrame.sunColor.rgb * gFrame.sunDirection.w / kPi * 0.95), glitter);
        }
        // Where it ends: a line, torn by the current, and a second one that comes and goes
        float shreds = noiseSlope(p * (squares ? 1.1 : 1.9) + 0.12 * time).x;
        if (moving > 0.0) shreds = lerp(shreds, 1.3 * rough.x + 0.3 * shreds, moving);
        const float edge = squares ? 0.002 : max(each * 0.8, 0.008);
        float rim = 0.012 + 0.036 * shreds + 0.007 * sin(time * 0.8 + shreds * 3.0);
        if (squares) rim = rim > 0.012 ? max(rim, min(pixel, 0.3) * 0.5) : 0.0;
        foam = 0.72 * (1.0 - smoothstep(rim - edge, rim + edge, shore)) * saturate(rim * 100.0);
        const float at = 0.11 + 0.03 * sin(time * 0.6 + p.x * 0.7), second = abs(shore + 0.09 * shreds - at);
        foam = max(foam, 0.45 * (1.0 - smoothstep(0.008, 0.008 + edge, second)) * toneEdge(shreds, 0.05, 0.05) * nearby);
        foam = max(foam, 0.8 * toneEdge(rough.x + 0.4 * broad, 0.76 - 0.27 * fall, soft) * fall * moving * saturate(shore * 7.0));
        foam *= m.custom1.z;
    } else {
        s.normal = normal;
        if (gFrame.sunDirection.w > 0.0) color += evaluateBrdf(s, gFrame.sunDirection.xyz, gFrame.sunColor.rgb * gFrame.sunDirection.w * visibility, alphaFromRoughness(0.10 + 0.08 * moving), 1.0) * m.custom0.w;
        color += glare * lerp(0.35, 1.0, saturate(1.0 - V.y)) * 0.55;
        const float shreds = lerp(noiseSlope(p * 2.3 + 0.12 * time).x, rough.x, moving) + 0.8 * fine.x * close;
        foam = 0.5 * (1.0 - smoothstep(0.0, 0.07 + 0.05 * shreds, shore)) * saturate(0.7 + shreds) * (0.35 + 0.65 * moving);
        // White water in shreds, finer the nearer it is seen
        const float torrent = 1.1 * rough.x + 0.5 * broad + 0.9 * fine.x * close + 0.3 * noiseSlope(p * 9.0).x * close;
        foam = max(foam, smoothstep(0.12, 0.75, torrent + 0.22 * fall) * fall * moving * 0.75 * saturate(shore * 7.0));
        foam = max(foam, smoothstep(0.30, 0.55, lines) * 0.16 * middle * nearby);
        foam *= m.custom1.z;
    }
    // What pours, from the spout of a fountain or over an edge, is white with streaks that fall
    const float pours = 1.0 - smoothstep(0.35, 0.75, abs(input.normal.y));
    if (pours > 0.0) {
        const float streaks = noiseSlope(float2(dot(p, float2(9.0, 7.0)), input.world.y * 2.2 + time * 3.0)).x;
        foam = max(foam, pours * (0.45 + 0.35 * toneEdge(streaks, 0.05, drawn ? soft : 0.3)));
    }
    color = lerp(color, bright, saturate(foam));

    // --- Ice along the shore, with snow on it
    const float frost = m.custom1.w * (told ? input.told.w : 0.0);
    if (frost > 0.01) {
        const float ragged = noiseSlope(p * 0.9).x + 0.4 * noiseSlope(p * 2.6).x;
        const float reach = frost * (1.0 + 1.1 * ragged) * lerp(1.0, 0.75, moving), inside = reach - max(shoreFar, 0.0); // m from its edge
        const float edge = drawn ? max(each * 1.2, 0.012) : 0.05;
        const float ice = smoothstep(-edge, edge, inside) * step(0.05, reach);
        const float snowy = drawn ? toneEdge(inside + 0.5 * ragged, 0.28, 0.03) : smoothstep(0.1, 0.5, inside + 0.4 * ragged);
        float3 top = lerp(float3(0.42, 0.58, 0.66), float3(0.80, 0.85, 0.90), snowy) * (ambient + sun * visibility + lamps);
        if (drawn) top *= 1.0 - 0.35 * (1.0 - smoothstep(0.035, 0.035 + edge, inside)); // its edge, drawn
        color = lerp(color, lerp(top, mirror, 0.15 * (1.0 - snowy)), ice);
    }

    const float4 haze = heightFog(input.world);
    // Where the sea is higher, it covers the mouth of a river
    out.color = float4(color * haze.a + haze.rgb, smoothstep(-0.03, 0.07, input.world.y - gSheet.place.w));
    return out;
}
