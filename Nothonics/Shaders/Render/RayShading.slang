// The color of what a ray hits.
#pragma once
#include "Render/Lighting.slang"
#include "Render/Materials.slang"
#include "Render/RayScene.slang"

// Diffuse light (over pi) a lamp sends to a surface, if nothing is in the way: towards L, for `reach`.
float3 lampAtHit(GpuLight light, float3 position, float3 N, out float3 L, out float reach) {
    L = -light.direction;
    float3 E = light.color;
    reach = 1e4;
    if (light.type != kLightDirectional) {
        const float3 toLight = light.position - position;
        const float d2 = dot(toLight, toLight);
        if (d2 > light.range * light.range) return float3(0.0);
        const float d = sqrt(max(d2, 1e-8));
        L = toLight / d;
        reach = max(d - 0.02, 0.0);
        E *= distanceAttenuation(d2, light.range);
        if (light.type == kLightSpot) {
            const float spot = saturate(dot(-L, light.direction) * light.spotScale + light.spotOffset);
            E *= spot * spot;
        } else if (light.type == kLightRectArea) {
            E *= saturate(dot(-L, light.direction)) * 4.0 * light.radius * light.height;
        }
    }
    E *= saturate(dot(N, L)) / kPi;
    return E;
}

// Hit shading for reflections and GI: the hit's material lit by the sun and the lamps (shadowed by
// more rays), by the sky or the GI probes, and with a reflection of the environment.
float3 shadeHit(RayHit hit, float3 direction) {
    const GpuMaterial material = gMaterials[hit.material];
    float3 albedo = material.baseColor.rgb;
    if (material.baseColorTexture != kNoTexture) albedo *= sampleColorCoarse(material.baseColorTexture, hit.uv * material.uvScale).rgb;
    const float3 N = dot(hit.normal, direction) > 0.0 ? -hit.normal : hit.normal;
    const float NoL = saturate(dot(N, gFrame.sunDirection.xyz));
    float3 light = float3(0.0); // over pi
    const bool shadows = (gFrame.flags & kFrameShadows) != 0;
    if (NoL > 0.0 && !(shadows && occludedRay(hit.position + N * 0.01, gFrame.sunDirection.xyz, 1e4))) {
        light = gFrame.sunColor.rgb * gFrame.sunDirection.w * NoL / kPi;
    }
    float3 L;
    float reach;
#if NT_HARDWARE_RAYS
    for (uint i = 0; i < gFrame.lightCount; ++i) {
        const float3 E = lampAtHit(gLights[i], hit.position, N, L, reach);
        if (any(E > 0.0) && !(gLights[i].shadow >= 0 && occludedRay(hit.position + N * 0.01, L, reach))) light += E;
    }
#else
    // One ray for all lamps that cast shadows, to one that is picked by its share of the light.
    float total = 0.0, brightest = 0.0;
    float3 picked = float3(0.0), pickedL = float3(0.0, 1.0, 0.0);
    float pickedReach = 0.0;
    uint seed = hash(asuint(hit.position.x) ^ hash(asuint(hit.position.y) ^ hash(asuint(hit.position.z) ^ gFrame.frameIndex)));
    for (uint i = 0; i < gFrame.lightCount; ++i) {
        const float3 E = lampAtHit(gLights[i], hit.position, N, L, reach);
        const float strength = luminance(E);
        if (strength <= 0.0) continue;
        if (gLights[i].shadow < 0) {
            light += E;
            continue;
        }
        total += strength;
        seed = hash(seed + 1);
        if (random01(seed) * total < strength) {
            picked = E;
            pickedL = L;
            pickedReach = reach;
            brightest = strength;
        }
    }
    if (brightest > 0.0 && !occludedRay(hit.position + N * 0.01, pickedL, pickedReach)) light += picked * total / brightest;
#endif
    // The probes hold the sky's light too, and every further bounce.
    if ((gFrame.flags & kFrameGi) != 0) light += probeIrradiance(hit.position, N);
    else light += irradianceSH(N) * gFrame.ambient.w;
    // No further reflection rays: the environment, tinted by metals.
    const float3 f0 = lerp(float3(0.04), albedo, material.metallic);
    const float lod = material.roughness * float(gFrame.envMipCount - 1);
    const float3 reflected = gEnvironment.SampleLevel(gLinearClamp, reflect(direction, N), lod).rgb * gFrame.ambient.w;
    return albedo * (1.0 - material.metallic) * light + f0 * reflected + material.emissive;
}
