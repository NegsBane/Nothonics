// Foliage: grass blades instanced from a placement list. A compute pass culls the list each frame
// (frustum, distance, density thinning with distance) into a visible list and the instance count
// of an indirect draw; the vertex shader builds each blade and sways it in the wind.
#include "Render/Lighting.slang"

struct FoliageParams {
    float4 blade;     // height, width, bend, segments
    float4 baseColor; // rgb, roughness
    float4 tipColor;  // rgb, translucency
    float4 wind;      // direction xz, strength, frequency
    float4 cull;      // max distance, distance where thinning starts, instance count, minimum density kept
    float4 origin;    // subtracted from the instances' positions
};
struct FoliageInstance {
    float4 positionYaw; // xyz, yaw
    float4 scale;       // scale, color variation (0..1), 0, 0
};
[[vk::binding(0, 2)]] ConstantBuffer<FoliageParams> gFoliage;
[[vk::binding(1, 2)]] StructuredBuffer<FoliageInstance> gFoliageInstances;
[[vk::binding(2, 2)]] StructuredBuffer<uint> gVisible;
[[vk::binding(3, 2)]] RWStructuredBuffer<uint> gVisibleOut;
[[vk::binding(4, 2)]] RWStructuredBuffer<Atomic<uint>> gDrawArgs; // vertexCount, instanceCount, firstVertex, firstInstance

struct FoliagePush {
    uint shadowLayer;
    uint mode; // 1: shadow pass
    uint padding0;
    uint padding1;
};
[[vk::push_constant]] ConstantBuffer<FoliagePush> gFoliagePush;

static const uint kBladeSegments = 3;
static const uint kBladeVertices = kBladeSegments * 6 + 3;

[shader("compute")]
[numthreads(1, 1, 1)]
void resetFoliage(uint3 id : SV_DispatchThreadID) {
    gDrawArgs[0].store(kBladeVertices);
    gDrawArgs[1].store(0);
    gDrawArgs[2].store(0);
    gDrawArgs[3].store(0);
}

bool foliageInFrustum(float4x4 m, float3 center, float radius) {
    const float4 r0 = float4(m[0][0], m[0][1], m[0][2], m[0][3]);
    const float4 r1 = float4(m[1][0], m[1][1], m[1][2], m[1][3]);
    const float4 r2 = float4(m[2][0], m[2][1], m[2][2], m[2][3]);
    const float4 r3 = float4(m[3][0], m[3][1], m[3][2], m[3][3]);
    const float4 planes[5] = {r3 + r0, r3 - r0, r3 + r1, r3 - r1, r3 - r2};
    for (uint i = 0; i < 5; ++i) {
        if (dot(planes[i].xyz, center) + planes[i].w < -radius * length(planes[i].xyz)) return false;
    }
    return true;
}

[shader("compute")]
[numthreads(64, 1, 1)]
void cullFoliage(uint3 id : SV_DispatchThreadID) {
    const uint index = id.x;
    if (index >= uint(gFoliage.cull.z)) return;
    const FoliageInstance instance = gFoliageInstances[index];
    const float3 p = instance.positionYaw.xyz - gFoliage.origin.xyz;
    const float distance = length(p - gFrame.cameraPosition.xyz);
    if (distance > gFoliage.cull.x) return;
    // Thin out with distance (stable per instance).
    const float keep = lerp(1.0, gFoliage.cull.w, saturate((distance - gFoliage.cull.y) / max(gFoliage.cull.x - gFoliage.cull.y, 1e-3)));
    if (random01(hash(index * 2654435761u)) > keep) return;
    const float height = gFoliage.blade.x * instance.scale.x;
    if (!foliageInFrustum(gFrame.unjitteredViewProjection, p + float3(0.0, height * 0.5, 0.0), height)) return;
    const uint slot = gDrawArgs[1].add(1);
    gVisibleOut[slot] = index;
}

struct FoliageOut {
    float4 position : SV_Position;
    float3 world : WORLD;
    float3 normal : NORMAL;
    float height : HEIGHT; // 0 at the root, 1 at the tip
    float variation : VARIATION;
    float above : ABOVE; // the ground at its root, in meters
    float4 current : CURRENT;
    float4 previous : PREVIOUS;
};

// Blade vertex `v` in blade space (x across, y up), t = height fraction.
float2 bladeVertex(uint v, out float t) {
    if (v >= kBladeSegments * 6) { // the tip triangle
        const uint corner = v - kBladeSegments * 6;
        t = corner == 2 ? 1.0 : float(kBladeSegments) / float(kBladeSegments + 1);
        const float w = 1.0 - t;
        return float2(corner == 0 ? -w : corner == 1 ? w : 0.0, t);
    }
    const uint segment = v / 6;
    const uint c = v % 6;
    const uint2 quad[6] = {uint2(0, 0), uint2(1, 0), uint2(1, 1), uint2(0, 0), uint2(1, 1), uint2(0, 1)};
    t = float(segment + quad[c].y) / float(kBladeSegments + 1);
    const float w = 1.0 - t;
    return float2(quad[c].x == 0 ? -w : w, t);
}

// Pixel art: how many meters a square is wide at a blade.
float squareAt(FoliageInstance instance) {
    const float away = gFrame.lod.y != 0.0 ? length(instance.positionYaw.xyz - gFoliage.origin.xyz - gFrame.cameraPosition.xyz) : 1.0;
    return 2.0 * away / (abs(gFrame.projection[1][1]) * gFrame.viewport.y);
}

float3 bladeWorld(FoliageInstance instance, float2 local, float t, float time) {
    const float scale = instance.scale.x;
    // A blade stands for a few of them, some squares wide: thin ones would be there in one row and gone in the next, and the dark
    // ground between them would make strokes of a calm patch
    if ((gFrame.flags & kFramePixelArt) != 0) local.x *= max(2.5, 5.0 * squareAt(instance) / max(gFoliage.blade.y * scale, 1e-4));
    const float yaw = instance.positionYaw.w;
    const float3 across = float3(cos(yaw), 0.0, -sin(yaw));
    const float3 facing = float3(sin(yaw), 0.0, cos(yaw));
    const float3 root = instance.positionYaw.xyz - gFoliage.origin.xyz;
    const float2 windDir = gFoliage.wind.xy;
    const float phase = dot(instance.positionYaw.xz, windDir) * 0.35 + time * gFoliage.wind.w;
    const float sway = (sin(phase) * 0.7 + sin(phase * 2.3 + 1.7) * 0.3) * gFoliage.wind.z;
    const float bend = gFoliage.blade.z + sway;
    const float t2 = t * t;
    float3 p = root + across * (local.x * gFoliage.blade.y * 0.5 * scale) + float3(0.0, t * gFoliage.blade.x * scale, 0.0);
    p += (facing * gFoliage.blade.z + float3(windDir.x, 0.0, windDir.y) * sway) * t2 * gFoliage.blade.x * scale;
    p.y -= abs(bend) * t2 * 0.3 * gFoliage.blade.x * scale; // bending shortens the blade
    return p;
}

[shader("vertex")]
FoliageOut foliageVertex(uint vertexId : SV_VertexID, uint instanceIndex : SV_InstanceID) {
    const FoliageInstance instance = gFoliageInstances[gVisible[instanceIndex]];
    float t;
    const float2 local = bladeVertex(vertexId, t);
    const float time = gFrame.cameraPosition.w;
    const float3 world = bladeWorld(instance, local, t, time);
    const float3 previousWorld = bladeWorld(instance, local, t, time - gFrame.exposure.w);
    const float yaw = instance.positionYaw.w;
    FoliageOut out;
    out.world = world;
    out.normal = normalize(float3(sin(yaw), 0.6, cos(yaw)));
    out.height = t;
    out.variation = instance.scale.y;
    // Drawn grass is lighter and darker in clumps, not blade by blade
    if ((gFrame.flags & kFrameAnime) != 0) out.variation = 0.85 * drawnChance(instance.positionYaw.xz * 0.6) + 0.15 * instance.scale.y;
    out.above = world.y - (instance.positionYaw.y - gFoliage.origin.y);
    // Pixel art: single tufts stand out (2 to 3), as long as a blade is some squares high. Of the others only chance is left
    if ((gFrame.flags & kFramePixelArt) != 0) {
        out.variation = instance.scale.y;
        if (drawnChance(instance.positionYaw.xz * 1.7 + 71.0) > 0.86 && gFoliage.blade.x * instance.scale.x > 5.0 * squareAt(instance)) out.variation += 2.0;
    }
    out.position = gFoliagePush.mode == 1 ? mul(gShadowMatrices[gFoliagePush.shadowLayer], float4(world, 1.0))
                                          : mul(gFrame.viewProjection, float4(world, 1.0));
    out.current = mul(gFrame.unjitteredViewProjection, float4(world, 1.0));
    out.previous = mul(gFrame.previousViewProjection, float4(previousWorld, 1.0));
    return out;
}

Surface foliageSurface(FoliageOut input, bool frontFacing) {
    Surface s;
    s.skin = false, s.figure = 0.0, s.tender = 0.0;
    s.position = input.world;
    s.normal = normalize(frontFacing ? input.normal : -input.normal);
    s.normal = normalize(s.normal + float3(0.0, 0.8, 0.0)); // grass reads as a lit canopy, not cards
    s.view = normalize(gFrame.cameraPosition.xyz - input.world);
    s.albedo = lerp(gFoliage.baseColor.rgb, gFoliage.tipColor.rgb, input.height) * lerp(0.8, 1.2, input.variation);
    s.metallic = 0.0;
    s.roughness = gFoliage.baseColor.w;
    s.occlusion = lerp(0.35, 1.0, input.height);
    if ((gFrame.flags & kFrameAnime) != 0) {
        // Drawn blades have three greens, are lit as the ground they grow on, and begin in about its color
        const float up = 0.15 + 0.30 * step(0.28, input.height) + 0.30 * step(0.68, input.height) + 0.25 * smoothstep(0.42, 0.46, input.variation) - 0.05 * (1.0 - smoothstep(0.36, 0.40, input.variation));
        s.albedo = lerp(gFoliage.baseColor.rgb, gFoliage.tipColor.rgb, saturate(up));
        if ((gFrame.flags & kFramePixelArt) != 0) {
            const bool tuft = input.variation > 1.5;
            // Patches of three greens lie on the ground, and a blade has the green of the ground that is seen through it: neighbors
            // are one patch, whichever of them is in front, and the borders are a little frayed. Far away only wide patches are left
            const float2 away = -s.view.xz * min(input.above / max(s.view.y, 0.05), 5.0);
            const float2 at = input.world.xz + gFoliage.origin.xz + away * (0.94 + 0.06 * input.variation);
            const float fine = 0.4 * (1.0 - smoothstep(10.0, 22.0, length(gFrame.cameraPosition.xyz - input.world)));
            const float chance = (1.0 - fine) * drawnChance(at * 0.35) + fine * drawnChance(at * 1.3 + 31.0);
            const float tone = 0.38 + 0.10 * step(0.40, chance) + 0.10 * step(0.62, chance) + (tuft ? 0.30 * step(0.45, input.height) : 0.0);
            s.albedo = lerp(gFoliage.baseColor.rgb, gFoliage.tipColor.rgb, tone);
        }
        s.normal = float3(0.0, 1.0, 0.0);
        s.occlusion = 1.0;
    }
    s.emissive = float3(0.0);
    s.alpha = 1.0;
    s.baked = float4(0.0);
    return s;
}

[shader("fragment")]
float4 foliageDepthNormalFragment(FoliageOut input, bool frontFacing : SV_IsFrontFace) : SV_Target {
    const Surface s = foliageSurface(input, frontFacing);
    return float4(encodeOctahedral(s.normal), s.roughness, (gFrame.flags & kFrameAnime) != 0 ? 1.0 : s.metallic); // 1: no lines (Ink.slang)
}

[shader("fragment")]
void foliageShadowFragment(FoliageOut input) {}

struct FoliageTargets {
    float4 color : SV_Target0;
    float2 motion : SV_Target1;
};

[shader("fragment")]
FoliageTargets foliageForwardFragment(FoliageOut input, bool frontFacing : SV_IsFrontFace) {
    Surface s = foliageSurface(input, frontFacing);
    const float viewDepth = -mul(gFrame.view, float4(input.world, 1.0)).z;
    float3 color = shadeSurface(s, input.position.xy, viewDepth);
    // Light through the blade from behind.
    const float back = (gFrame.flags & kFrameAnime) != 0 ? 0.0 : saturate(dot(-s.view, gFrame.sunDirection.xyz));
    color += s.albedo * gFrame.sunColor.rgb * gFrame.sunDirection.w * (back * back * gFoliage.tipColor.w / kPi) * input.height;
    const float4 fog = heightFog(input.world);
    FoliageTargets out;
    out.color = float4(color * fog.a + fog.rgb, 1.0);
    const float2 current = input.current.xy / input.current.w;
    const float2 previous = input.previous.xy / input.previous.w;
    out.motion = (current - previous) * float2(0.5, -0.5);
    return out;
}
