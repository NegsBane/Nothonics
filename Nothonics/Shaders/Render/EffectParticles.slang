// Particles of ParticleEffects, simulated on the CPU: camera-facing or stretched quads, one instance each, trails,
// and flames.
#include "Render/Lighting.slang"

struct EffectPush {
    float softness; // fades where the scene is this near behind (m)
    uint lit;       // by the sky and sun
    uint padding0;
    uint padding1;
};
[[vk::push_constant]] ConstantBuffer<EffectPush> gEffect;

[[vk::binding(0, 2)]] Texture2D<float4> gPicture;
[[vk::binding(1, 2)]] SamplerState gPictureSampler;
[[vk::binding(2, 2)]] Texture2D<float> gSceneDepth;

struct EffectQuad {
    [[vk::location(0)]] float4 positionSize : POSITION_SIZE;
    [[vk::location(1)]] float4 axisRotation : AXIS_ROTATION; // half the length of a streak, or zero; rotation of others
    [[vk::location(2)]] float4 uvRect : UV_RECT;
    [[vk::location(3)]] float4 color : COLOR;
};
struct TrailVertex {
    [[vk::location(0)]] float3 position : POSITION;
    [[vk::location(1)]] float2 uv : UV;
    [[vk::location(2)]] float4 color : COLOR;
};

struct EffectOut {
    float4 position : SV_Position;
    float2 uv : UV;
    float4 color : COLOR;
    float viewDepth : VIEW_DEPTH;
};

static const float2 kCorners[6] = {float2(-1, -1), float2(1, -1), float2(1, 1), float2(-1, -1), float2(1, 1), float2(-1, 1)};

EffectOut effectVertex(float3 world, float2 uv, float4 color) {
    EffectOut out;
    out.position = mul(gFrame.viewProjection, float4(world, 1.0));
    out.uv = uv;
    out.color = color;
    out.viewDepth = -mul(gFrame.view, float4(world, 1.0)).z;
    return out;
}

[shader("vertex")]
EffectOut quadVertex(EffectQuad quad, uint vertexId : SV_VertexID) {
    const float2 corner = kCorners[vertexId];
    const float3 center = quad.positionSize.xyz;
    float halfSize = quad.positionSize.w * 0.5;
    float2 uv = float2(lerp(quad.uvRect.x, quad.uvRect.z, corner.x * 0.5 + 0.5), lerp(quad.uvRect.w, quad.uvRect.y, corner.y * 0.5 + 0.5));
    const float3 right = gFrame.view[0].xyz, up = gFrame.view[1].xyz;
    float3 world;
    const bool along = dot(quad.axisRotation.xyz, quad.axisRotation.xyz) > 1e-12;
    // Pixel art: a spark is a square, and a streak a line that wide
    const float square = squareAt(center);
    const bool small = (gFrame.flags & kFramePixelArt) != 0 && halfSize < square * 0.8;
    if (small) {
        const float2 middle = (quad.uvRect.xy + quad.uvRect.zw) * 0.5;
        if (halfSize < square * 0.04) { // burnt out
            EffectOut none;
            none.position = float4(2.0, 2.0, 2.0, 1.0);
            none.uv = middle;
            none.color = float4(0.0);
            none.viewDepth = 0.0;
            return none;
        }
        halfSize = square * 0.525;
        if (!along || length(quad.axisRotation.xyz) < halfSize) {
            EffectOut one = effectVertex(center, middle, quad.color);
            one.position = onOneSquare(one.position, corner);
            return one;
        }
        uv.x = middle.x;
    }
    if (along) {
        // Along the axis, and as wide as it is, seen from the camera.
        const float3 axis = quad.axisRotation.xyz;
        const float3 across = cross(axis, center - gFrame.cameraPosition.xyz);
        const float size = length(across);
        const float3 side = size > 1e-9 ? across / size : right;
        world = center + side * (corner.x * halfSize) + (axis + normalize(axis) * halfSize) * corner.y;
    } else {
        const float s = sin(quad.axisRotation.w), c = cos(quad.axisRotation.w);
        const float2 turned = float2(corner.x * c - corner.y * s, corner.x * s + corner.y * c);
        world = center + (right * turned.x + up * turned.y) * halfSize;
    }
    return effectVertex(world, uv, quad.color);
}

[shader("vertex")]
EffectOut trailVertex(TrailVertex v) { return effectVertex(v.position, v.uv, v.color); }

struct EffectTargets {
    float4 color : SV_Target0;
    float2 motion : SV_Target1; // masked
};

float flameSlope(int2 cell, float2 from) {
    uint h = uint(cell.x) * 374761393u + uint(cell.y) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return dot(float2(float(h & 0xFFFFu), float(h >> 16)) * (2.0 / 65535.0) - 1.0, from);
}

// About -1 to 1
float flameNoise(float2 p) {
    const float2 cell = floor(p), f = p - cell;
    const float2 w = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    const int2 c = int2(cell);
    return 1.6 * lerp(lerp(flameSlope(c, f), flameSlope(c + int2(1, 0), f - float2(1, 0)), w.x),
                      lerp(flameSlope(c + int2(0, 1), f - float2(0, 1)), flameSlope(c + int2(1, 1), f - float2(1, 1)), w.x), w.y);
}

EffectTargets shadeEffect(EffectOut input, bool additive) {
    const float4 picture = gPicture.Sample(gPictureSampler, input.uv);
    const bool drawn = (gFrame.flags & kFrameAnime) != 0;
    float alpha = input.color.a * picture.a;
    if (drawn) {
        // Lumps along the border: a puff is no circle. (Each is turned another way, and the lumps with it.) What is left of it
        // covers more than it would, and overlaps of many show less.
        const float lumps = flameNoise(input.uv * 5.0 + 3.7) + 0.5 * flameNoise(input.uv * 11.0);
        alpha = drawnPuff(saturate(picture.a + 0.16 * lumps * saturate(picture.a * 5.0)), input.color.a) * (additive ? input.color.a : pow(input.color.a, 0.6));
    }
    const float sceneDepth = gSceneDepth.Load(int3(int2(input.position.xy), 0));
    if (sceneDepth > 0.0 && gEffect.softness > 0.0) {
        alpha *= saturate((linearDepth(sceneDepth, gFrame.inverseProjection) - input.viewDepth) / gEffect.softness);
    }
    float3 rgb = input.color.rgb * picture.rgb;
    if (gEffect.lit != 0) {
        const float3 sun = gFrame.sunColor.rgb * gFrame.sunDirection.w * (0.25 / kPi);
        rgb *= irradianceSH(float3(0.0, 1.0, 0.0)) * gFrame.ambient.w + sun;
        // Light above and dark below, with a border between that bends around the puff
        if (drawn && !additive) rgb *= lerp(0.62, 1.1, smoothstep(0.44, 0.50, picture.a * 0.5 + (0.5 - input.uv.y) * 0.6 + 0.12));
    }
    EffectTargets out;
    out.color = additive ? float4(rgb * alpha, 0.0) : float4(rgb, alpha);
    out.motion = float2(0.0);
    return out;
}

[shader("fragment")]
EffectTargets additiveFragment(EffectOut input) { return shadeEffect(input, true); }

[shader("fragment")]
EffectTargets alphaFragment(EffectOut input) { return shadeEffect(input, false); }

// --- Flames -------------------------------------------------------------------------------------------------------------------------
// One quad is a sheet of fire. Its outline is a row of peaks along x, seen through noise that streams upwards: what rises is
// pushed aside, more the higher it is, and so the peaks become tongues that curl. Where such a sheet is folded, or turns its
// edge to the eye, there is more of it in the way, and it is brighter.

struct FlameOut {
    float4 position : SV_Position;
    float2 at : AT; // from the middle of the foot, in heights
    nointerpolation float4 color : COLOR;
    nointerpolation float4 look : LOOK; // time, width, wildness, how much covers
    nointerpolation float seed : SEED;
    float viewDepth : VIEW_DEPTH;
};

static const float kFlameFoot = -0.05, kFlameTop = 1.3; // of the quad, in heights

[shader("vertex")]
FlameOut flameVertex(EffectQuad quad, uint vertexId : SV_VertexID) {
    const float2 corner = kCorners[vertexId];
    const float wide = quad.uvRect.y * 0.5 + 0.06 + 0.3 * quad.uvRect.z; // room for what licks out to the sides
    const float2 at = float2(corner.x * wide, corner.y > 0.0 ? kFlameTop : kFlameFoot);
    // Upright, and turned a little towards those who look from above
    const float3 up = normalize(float3(0, 1, 0) + gFrame.view[1].xyz * 0.6);
    const float3 across = cross(up, gFrame.cameraPosition.xyz - quad.positionSize.xyz);
    const float size = length(across);
    const float3 side = size > 1e-6 ? across / size : gFrame.view[0].xyz;
    const float3 world = quad.positionSize.xyz + (side * at.x + up * at.y) * quad.positionSize.w + quad.axisRotation.xyz * at.y;
    FlameOut out;
    out.position = mul(gFrame.viewProjection, float4(world, 1.0));
    out.at = at;
    out.color = quad.color;
    out.look = quad.uvRect;
    out.seed = quad.axisRotation.w;
    out.viewDepth = -mul(gFrame.view, float4(world, 1.0)).z;
    return out;
}

float flameRidge(float n, float narrow, float power) { return pow(saturate(1.0 - abs(n) * narrow), power); }

[shader("fragment")]
EffectTargets flameFragment(FlameOut input) {
    const float x = input.at.x, y = max(input.at.y, 0.0), t = input.look.x, wide = input.look.y, wild = input.look.z, s = input.seed * 1.37;
    const float there = input.color.a;
    EffectTargets out;
    out.color = float4(0.0);
    out.motion = float2(0.0);

    // Pushed aside
    const float pushed = wild * 1.35 * y / (y + 0.35);
    const float w2 = flameNoise(float2(x * 3.6 - s, y * 3.0 - t * 1.9 + s * 3.0));
    const float q = x + pushed * (0.24 * flameNoise(float2(x * 1.5 + s, y * 1.7 - t * 1.25 + s)) + 0.13 * w2 + 0.035 * flameNoise(float2(x * 8.0 + s, y * 5.5 - t * 2.8))) +
                    (1.0 - wild) * 0.05 * y * flameNoise(float2(s, y * 1.2 - t * 1.4));
    const float high = y + pushed * 0.1 * flameNoise(float2(x * 3.1 + s * 5.0, y * 2.6 - t * 1.7));

    // The outline
    const float narrower = lerp(lerp(0.35, 0.7, wild), 1.0, smoothstep(0.0, lerp(0.35, 0.2, wild), y)); // at the foot
    const float side = 2.0 * q / (wide * narrower);
    const float middle = saturate(1.0 - side * side);
    const float peaks = 0.34 + 0.66 * pow(saturate(1.0 - 1.5 * abs(flameNoise(float2(q * 3.1 + s * 7.0, t * 0.5 - y * 0.5 + s)))), 1.3) +
                        0.22 * saturate(1.0 - 2.0 * abs(flameNoise(float2(q * 7.0 + s * 5.0, t * 0.9 - y * 0.7))));
    const float inside = there * lerp(middle * sqrt(middle), middle * peaks, wild) - high;
    if (inside <= 0.0) return out;
    const float edge = smoothstep(0.0, 0.03 + 0.1 * y, inside) * smoothstep(-0.05, 0.04, input.at.y + 0.02 * w2);

    // How much of it is in the way
    const float sheets = flameNoise(float2(q * 3.2 + s * 3.0, y * 1.7 - t * 1.35 + s * 2.0));
    const float folds = flameRidge(flameNoise(float2(q * 5.0 + s * 2.0, y * 1.4 - t * 1.2 - s)), 1.25, 5.0);
    const float fine = flameRidge(flameNoise(float2(q * 10.0 - s, y * 1.9 - t * 1.5 + s)), 1.4, 9.0);
    const float low = 1.0 - smoothstep(0.0, 0.6, y);
    float heat = 0.17 + 0.2 * sheets + 0.16 * low + 0.26 * exp(-inside / 0.05) + (0.3 + 0.22 * low) * folds + 0.11 * fine * (1.0 + sheets);
    heat = lerp(0.35 + 0.45 * saturate(inside * 2.0), max(heat, 0.03), wild) * (1.0 - 0.45 * y);

    // Little of it is dark red, much of it nearly white.
    const float3 hue = input.color.rgb / max(max(input.color.r, max(input.color.g, input.color.b)), 1e-6);
    const float bright = max(input.color.r, max(input.color.g, input.color.b));
    float3 color = pow(max(hue, 1e-4), lerp(1.8, 0.4, saturate(heat * 1.25))) * (bright * 2.0 * heat * (0.25 + heat));
    float alpha = edge;
    if ((gFrame.flags & kFrameAnime) != 0) {
        // Three flat colors, one inside of the other: deep orange, orange, and a pale heart
        const float body = smoothstep(0.012, 0.022, inside), inner = smoothstep(0.10, 0.115, inside + 0.05 * sheets - 0.10 * y), heart = smoothstep(0.24, 0.255, inside + 0.07 * sheets - 0.22 * y);
        const float3 outer = pow(max(hue, 1e-4), 1.7) * 0.42, main = pow(max(hue, 1e-4), 0.95) * 0.85, core = pow(max(hue, 1e-4), 0.35) * 1.25;
        color = lerp(lerp(outer, main, inner), core, heart) * bright * 0.8;
        alpha = body * smoothstep(-0.05, 0.0, input.at.y + 0.02 * w2);
        heat = 0.6;
    }
    const float sceneDepth = gSceneDepth.Load(int3(int2(input.position.xy), 0));
    if (sceneDepth > 0.0 && gEffect.softness > 0.0) alpha *= saturate((linearDepth(sceneDepth, gFrame.inverseProjection) - input.viewDepth) / gEffect.softness);
    out.color = float4(color * alpha, alpha * input.look.w * saturate(0.4 + heat));
    return out;
}
