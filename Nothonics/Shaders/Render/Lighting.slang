// Physically based shading: metal/roughness GGX, punctual and area lights from the light
// clusters, cascaded and local shadows with filtering, image-based lighting, decals and fog.
#pragma once
#include "Render/Bindings.slang"

struct Surface {
    float3 position;
    float3 normal;
    float3 view; // towards the camera
    float3 albedo;
    float metallic;
    float roughness;
    float occlusion;
    float3 emissive;
    float alpha;
    float4 baked; // diffuse light over pi that was computed before; a: 1 if there is some, instead of the sky's and the probes'
    bool skin;    // for drawn styles: light and shadow only, nothing between (kDrawnSkin)
    float tender; // drawn skin, 0 to 1: how softly light goes over into shade on it, as on the skin of those who have a configuration (shadeTender)
    float figure; // pixel art, 0 to 1: how much it is set off from what is behind it, as somebody's body and clothes are
};

// --- BRDF ----------------------------------------------------------------------------------------

float distributionGgx(float NoH, float a) {
    const float a2 = a * a;
    const float d = NoH * NoH * (a2 - 1.0) + 1.0;
    return a2 / (kPi * d * d);
}

float visibilitySmithGgxCorrelated(float NoV, float NoL, float a) {
    const float a2 = a * a;
    const float v = NoL * sqrt(NoV * NoV * (1.0 - a2) + a2);
    const float l = NoV * sqrt(NoL * NoL * (1.0 - a2) + a2);
    return 0.5 / max(v + l, 1e-5);
}

float3 fresnelSchlick(float VoH, float3 f0) { return f0 + (1.0 - f0) * pow(1.0 - VoH, 5.0); }

float3 specularF0(Surface s) { return lerp(float3(0.04), s.albedo, s.metallic); }
float3 diffuseColor(Surface s) { return s.albedo * (1.0 - s.metallic); }

// Radiance reflected towards the viewer from light arriving along L with irradiance E.
// `a` may be widened by area lights (energy conservation of the representative point).
float3 evaluateBrdf(Surface s, float3 L, float3 E, float a, float normalization) {
    const float3 N = s.normal;
    const float3 V = s.view;
    const float3 H = normalize(L + V);
    const float NoL = saturate(dot(N, L));
    if (NoL <= 0.0) return float3(0.0);
    const float NoV = max(dot(N, V), 1e-4);
    const float NoH = saturate(dot(N, H));
    const float VoH = saturate(dot(V, H));
    const float3 F = fresnelSchlick(VoH, specularF0(s));
    const float3 specular = F * distributionGgx(NoH, a) * visibilitySmithGgxCorrelated(NoV, NoL, a) * normalization;
    const float3 diffuse = (1.0 - F) * diffuseColor(s) / kPi;
    return (diffuse + specular) * E * NoL;
}

float alphaFromRoughness(float roughness) {
    const float r = clamp(roughness, 0.045, 1.0);
    return r * r;
}

// --- Shadows -------------------------------------------------------------------------------------

// Points that keep their distance; the even ones, which alone look for blockers, are spread out too.
static const float2 kPoisson[16] = {
    float2(-0.05588, 0.08757), float2(0.38544, -0.39366), float2(0.31527, -1.10509), float2(-0.68461, 0.37880),
    float2(0.97249, 0.60094), float2(0.30839, 0.64837), float2(-0.66178, -0.82847), float2(-0.70792, -0.23468),
    float2(1.08977, -0.34676), float2(-0.21635, 0.66631), float2(-1.12612, 0.14831), float2(0.61738, 0.05955),
    float2(0.06381, 1.13823), float2(-0.12197, -0.76989), float2(-0.71825, 0.86588), float2(0.79915, -0.79197),
};

// Percentage-closer filtering over a rotated Poisson disk; with lightSize > 0, the radius
// follows the average blocker distance (percentage-closer soft shadows).
float filterShadow(uint layer, float3 shadowCoord, float2 pixel, float radiusTexels, float lightSize) {
    const float size = float(gFrame.shadowMapSize);
    float angle = interleavedGradientNoise(pixel, gFrame.frameIndex) * 2.0 * kPi;
    if ((gFrame.flags & kFramePixelArt) != 0) angle = 0.4; // noise would fray the border of the shadow into single squares
    const float2x2 rotation = float2x2(cos(angle), -sin(angle), sin(angle), cos(angle));
    float radius = radiusTexels;
    if (lightSize > 0.0) {
        // Blocker search: depths nearer the light than the receiver (reversed Z: greater).
        float blockerSum = 0.0;
        float blockers = 0.0;
        const float searchRadius = lightSize * 16.0;
        for (uint i = 0; i < 8; ++i) {
            const float2 uv = shadowCoord.xy + mul(rotation, kPoisson[i * 2]) * searchRadius / size;
            const int2 texel = int2(clamp(uv, 0.0, 1.0) * (size - 1.0));
            const float d = gShadowMaps.Load(int4(texel, int(layer), 0));
            if (d > shadowCoord.z) {
                blockerSum += d;
                blockers += 1.0;
            }
        }
        if (blockers == 0.0) return 1.0;
        const float blocker = blockerSum / blockers;
        radius = clamp((blocker - shadowCoord.z) / max(1.0 - blocker, 1e-3) * lightSize * size * 0.05, radiusTexels, 24.0);
    }
    float lit = 0.0;
    [unroll]
    for (uint i = 0; i < 16; ++i) {
        const float2 offset = mul(rotation, kPoisson[i]) * radius / size;
        lit += gShadowMaps.SampleCmpLevelZero(gShadowSampler, float3(shadowCoord.xy + offset, float(layer)), shadowCoord.z);
    }
    return lit / 16.0;
}

float3 projectShadow(float4x4 m, float3 position) {
    const float4 clip = mul(m, float4(position, 1.0));
    const float3 ndc = clip.xyz / clip.w;
    return float3(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5, ndc.z);
}

float cascadeShadow(Surface s, float viewDepth, float2 pixel) {
    const uint count = uint(gFrame.shadow.x);
    uint cascade = 0;
    while (cascade + 1 < count && viewDepth > gFrame.cascadeSplits[cascade]) ++cascade;
    // Normal offset scaled by the cascade's texel size keeps acne away without peter-panning.
    const float texelWorld = 2.0 / (abs(gFrame.cascades[cascade][0][0]) * float(gFrame.shadowMapSize));
    const float3 offsetPosition = s.position + s.normal * texelWorld * gFrame.shadow.w;
    const float3 coord = projectShadow(gFrame.cascades[cascade], offsetPosition);
    if (any(coord.xy < 0.0) || any(coord.xy > 1.0)) return 1.0;
    float lit = filterShadow(cascade, coord, pixel, gFrame.shadow.y, gFrame.shadow.z);
    // Blend into the next cascade near the edge.
    const float end = gFrame.cascadeSplits[cascade];
    const float fade = saturate((end - viewDepth) / (end * 0.1));
    if (cascade + 1 < count && fade < 1.0) {
        const float3 next = projectShadow(gFrame.cascades[cascade + 1], offsetPosition);
        const float nextLit = filterShadow(cascade + 1, next, pixel, gFrame.shadow.y, 0.0);
        lit = lerp(nextLit, lit, fade);
    }
    // Past the last cascade: no shadow.
    return lerp(1.0, lit, saturate((gFrame.cascadeSplits[count - 1] - viewDepth) / (gFrame.cascadeSplits[count - 1] * 0.05)));
}

float localShadow(GpuLight light, Surface s, float2 pixel) {
    if (light.shadow < 0) return 1.0;
    uint layer = uint(light.shadow);
    if (light.type != kLightSpot) {
        // Point lights: one layer per cube face (+X, -X, +Y, -Y, +Z, -Z).
        const float3 d = s.position - light.position;
        const float3 a = abs(d);
        const uint face = a.x >= a.y && a.x >= a.z ? (d.x > 0 ? 0 : 1) : a.y >= a.z ? (d.y > 0 ? 2 : 3) : (d.z > 0 ? 4 : 5);
        layer += face;
    }
    const float distance = length(s.position - light.position);
    const float fraction = gShadowFractions[layer].x;
    const float texel = 2.0 / (fraction * float(gFrame.shadowMapSize)); // at distance 1, for a right angle
    const float3 position = s.position + s.normal * distance * max(texel, 0.004) * gFrame.shadow.w;
    float3 coord = projectShadow(gShadowMatrices[layer], position);
    if (any(coord.xy < 0.0) || any(coord.xy > 1.0)) return 1.0;
    // The filter stays in the part of the layer that belongs to this view
    const float margin = (gFrame.shadow.y * 1.2 + 1.0) / float(gFrame.shadowMapSize);
    coord.xy = clamp(coord.xy * fraction, margin, fraction - margin);
    return filterShadow(layer, coord, pixel, gFrame.shadow.y, 0.0);
}

// --- Lights --------------------------------------------------------------------------------------

float distanceAttenuation(float distanceSquared, float range) {
    const float ratio = distanceSquared / (range * range);
    const float window = saturate(1.0 - ratio * ratio);
    return window * window / max(distanceSquared, 1e-4);
}

float3 evaluateLight(GpuLight light, Surface s, float2 pixel) {
    const float a = alphaFromRoughness(s.roughness);
    const float3 toLight = light.position - s.position;
    const float d2 = dot(toLight, toLight);
    if (light.type != kLightDirectional && d2 > light.range * light.range) return float3(0.0);
    float3 L = toLight * rsqrt(max(d2, 1e-8));
    float3 E = light.color * distanceAttenuation(d2, light.range);
    float widened = a;
    float normalization = 1.0;

    if (light.type == kLightSpot) {
        const float cd = dot(-L, light.direction);
        const float spot = saturate(cd * light.spotScale + light.spotOffset);
        E *= spot * spot;
    } else if (light.type == kLightSphereArea && light.radius > 0.0) {
        // Representative point: the point of the sphere closest to the reflection ray.
        const float3 R = reflect(-s.view, s.normal);
        const float3 centerToRay = dot(toLight, R) * R - toLight;
        const float3 closest = toLight + centerToRay * saturate(light.radius / length(centerToRay));
        L = normalize(closest);
        widened = saturate(a + light.radius / (2.0 * sqrt(d2)));
        normalization = (a / widened) * (a / widened);
    } else if (light.type == kLightRectArea) {
        // Representative point on the rectangle (facing `direction`, spanned by tangents).
        const float3 forward = light.direction;
        const float3 right = normalize(cross(abs(forward.y) < 0.99 ? float3(0, 1, 0) : float3(1, 0, 0), forward));
        const float3 up = cross(forward, right);
        const float3 R = reflect(-s.view, s.normal);
        const float denom = dot(R, -forward);
        float3 hit = light.position;
        if (abs(denom) > 1e-4) {
            const float t = dot(light.position - s.position, -forward) / denom;
            hit = s.position + R * max(t, 0.0);
        }
        const float3 local = hit - light.position;
        const float3 clamped = light.position + right * clamp(dot(local, right), -light.radius, light.radius) +
                               up * clamp(dot(local, up), -light.height, light.height);
        const float3 toPoint = clamped - s.position;
        const float pointDistance2 = max(dot(toPoint, toPoint), 1e-4);
        L = toPoint * rsqrt(pointDistance2);
        // Radiance times the rectangle's area, foreshortened; only the side it faces emits.
        const float ratio = d2 / (light.range * light.range);
        const float window = saturate(1.0 - ratio * ratio);
        E = light.color * saturate(dot(-L, forward)) * 4.0 * light.radius * light.height / pointDistance2 * window * window;
        widened = saturate(a + max(light.radius, light.height) / (3.0 * sqrt(d2)));
        normalization = (a / widened) * (a / widened);
    }
    if (light.type == kLightDirectional) {
        L = -light.direction;
        E = light.color;
    }
    if (light.type != kLightDirectional) E *= localShadow(light, s, pixel);
    return evaluateBrdf(s, L, E, widened, normalization);
}

uint clusterIndex(float2 pixel, float viewDepth) {
    const uint2 tile = uint2(pixel * float2(kClusterX, kClusterY) * gFrame.viewport.zw);
    const uint slice = uint(clamp(log2(max(viewDepth, 1e-4)) * gFrame.cluster.x + gFrame.cluster.y, 0.0, float(kClusterZ - 1)));
    return (min(slice, kClusterZ - 1) * kClusterY + min(tile.y, kClusterY - 1)) * kClusterX + min(tile.x, kClusterX - 1);
}

// --- Image-based lighting ------------------------------------------------------------------------

float3 irradianceSH(float3 n) {
    // Order-2 SH with the cosine lobe already convolved in (coefficients precomputed).
    float3 r = gIrradianceSH[0].rgb * 0.282095;
    r += gIrradianceSH[1].rgb * 0.488603 * n.y + gIrradianceSH[2].rgb * 0.488603 * n.z + gIrradianceSH[3].rgb * 0.488603 * n.x;
    r += gIrradianceSH[4].rgb * 1.092548 * n.x * n.y + gIrradianceSH[5].rgb * 1.092548 * n.y * n.z;
    r += gIrradianceSH[6].rgb * 0.315392 * (3.0 * n.z * n.z - 1.0);
    r += gIrradianceSH[7].rgb * 1.092548 * n.x * n.z + gIrradianceSH[8].rgb * 0.546274 * (n.x * n.x - n.y * n.y);
    return max(r, 0.0);
}

// Where the grid's first probe is in the atlas: the places go around, so that probes stay where they are.
uint3 probeWrap() { return uint3(gFrame.giWrap & 0x3FF, (gFrame.giWrap >> 10) & 0x3FF, gFrame.giWrap >> 20); }

// Irradiance from the probe grid (dynamic diffuse GI), trilinear over the 8 surrounding probes.
float3 probeIrradiance(float3 position, float3 normal) {
    const uint3 counts = uint3(gFrame.giProbeCounts & 0x3FF, (gFrame.giProbeCounts >> 10) & 0x3FF, gFrame.giProbeCounts >> 20);
    const float3 spacing = gFrame.gi.xyz;
    position += normal * spacing * 0.2; // in front of the surface: probes behind it know nothing about its light
    const float3 grid = (position - gFrame.giOrigin.xyz) / spacing;
    const int3 base = int3(floor(grid));
    const float3 f = grid - float3(base);
    float3 sum = float3(0.0);
    float weights = 0.0;
    uint w, h;
    gGiProbes.GetDimensions(w, h);
    const uint probesPerRow = uint(gFrame.giOrigin.w);
    for (uint i = 0; i < 8; ++i) {
        const int3 offset = int3(i & 1, (i >> 1) & 1, (i >> 2) & 1);
        const int3 probe = clamp(base + offset, int3(0), int3(counts) - 1);
        const float3 tri = lerp(1.0 - f, f, float3(offset));
        float weight = tri.x * tri.y * tri.z;
        const float3 toProbe = normalize(float3(probe) * spacing + gFrame.giOrigin.xyz - position + 1e-4);
        weight *= saturate(dot(toProbe, normal) * 0.5 + 0.5) + 0.05; // wrap shading: prefer probes in front
        const uint3 place = (uint3(probe) + probeWrap()) % counts;
        const uint index = (place.z * counts.y + place.y) * counts.x + place.x;
        // Each probe is an 8x8 octahedral tile (6x6 interior) in the atlas.
        const float2 tile = float2(index % probesPerRow, index / probesPerRow) * 8.0 + 1.0;
        const float2 uv = (tile + encodeOctahedral(normal) * 6.0) / float2(w, h);
        const float4 probeLight = gGiProbes.SampleLevel(gLinearClamp, uv, 0); // a: 0 inside of things and under the ground
        weight *= max(probeLight.a, 1e-3);
        sum += probeLight.rgb * weight;
        weights += weight;
    }
    return sum / max(weights, 1e-4) * gFrame.gi.w;
}

float3 ambientLighting(Surface s, float2 uv, float ao) {
    const float NoV = max(dot(s.normal, s.view), 1e-4);
    const float3 f0 = specularF0(s);
    const float2 brdf = gBrdfLut.SampleLevel(gLinearClamp, float2(NoV, s.roughness), 0).rg;
    const float3 specularWeight = f0 * brdf.x + brdf.y;
    float3 diffuseIrradiance;
    float3 specular;
    if ((gFrame.flags & kFrameIbl) != 0) {
        diffuseIrradiance = irradianceSH(s.normal) * gFrame.ambient.w;
        float3 R = reflect(-s.view, s.normal);
        if ((gFrame.flags & kFrameProbe) != 0) {
            // Box projection: the reflected ray hits the probe's box; look up the cube from the capture point.
            const float3 lo = (gFrame.probeBoxMin.xyz - s.position) / R;
            const float3 hi = (gFrame.probeBoxMax.xyz - s.position) / R;
            const float3 far = max(lo, hi);
            const float t = min(far.x, min(far.y, far.z));
            R = s.position + R * t - gFrame.probePosition.xyz;
        }
        const float lod = s.roughness * float(gFrame.envMipCount - 1);
        specular = gEnvironment.SampleLevel(gLinearClamp, R, lod).rgb * gFrame.ambient.w;
    } else {
        diffuseIrradiance = gFrame.ambient.rgb;
        specular = gFrame.ambient.rgb;
    }
    if (s.baked.a > 0.0) {
        // Where less light arrives than from the open sky, reflections of that sky are darker too.
        if ((gFrame.flags & kFrameProbe) == 0) specular *= saturate(luminance(s.baked.rgb) / max(luminance(diffuseIrradiance), 1e-6));
        diffuseIrradiance = s.baked.rgb;
    } else if ((gFrame.flags & kFrameGi) != 0) {
        diffuseIrradiance = probeIrradiance(s.position, s.normal);
    }
    if ((gFrame.flags & kFrameSsr) != 0) {
        const float4 reflection = gReflections.SampleLevel(gLinearClamp, uv, 0);
        specular = lerp(specular, reflection.rgb, reflection.a);
    }
    const float specularOcclusion = saturate(pow(NoV + ao, exp2(-16.0 * s.roughness - 1.0)) - 1.0 + ao);
    return diffuseIrradiance * diffuseColor(s) * ao + specular * specularWeight * specularOcclusion;
}

// --- Decals ----------------------------------------------------------------------------------------

void applyDecals(inout Surface s, uint cluster) {
    if ((gFrame.flags & kFrameDecals) == 0) return;
    const uint4 cell = gClusterGrid[cluster];
    for (uint i = 0; i < cell.w; ++i) {
        const GpuDecal decal = gDecals[gClusterItems[cell.z + i]];
        const float3 local = transformPoint(decal.worldToDecal, s.position);
        if (any(abs(local) > 0.5)) continue;
        const float3 up = normalize(float3(decal.worldToDecal[0].y, decal.worldToDecal[1].y, decal.worldToDecal[2].y));
        const float facing = saturate(dot(s.normal, up) * (1.0 + decal.normalFade) - decal.normalFade);
        const float4 texel = gDecalAtlas.SampleLevel(gLinearClamp, float3(local.x + 0.5, 0.5 - local.z, float(decal.texture)), 0);
        const float opacity = texel.a * decal.color.a * facing * saturate((0.5 - abs(local.y)) * 8.0);
        s.albedo = lerp(s.albedo, texel.rgb * decal.color.rgb, opacity);
        if (decal.roughness >= 0.0) s.roughness = lerp(s.roughness, decal.roughness, opacity);
    }
}

// --- Fog -------------------------------------------------------------------------------------------

// Exponential height fog integrated along the view ray; returns (in-scattered color, transmittance).
float4 heightFog(float3 position) {
    if ((gFrame.flags & kFrameFog) == 0) return float4(0, 0, 0, 1);
    const float3 eye = gFrame.cameraPosition.xyz;
    const float3 ray = position - eye;
    const float distance = length(ray);
    const float falloff = max(gFrame.fog.y, 1e-4);
    const float startDensity = gFrame.fog.x * exp(-falloff * (eye.y - gFrame.fog.z));
    const float dy = ray.y;
    const float integral = abs(dy) > 1e-3 ? (1.0 - exp(-falloff * dy)) / (falloff * dy) : 1.0;
    float transmittance = max(exp(-startDensity * distance * integral), 1.0 - gFrame.fog.w);
    float3 thick = gFrame.fogColor.rgb;
    if ((gFrame.flags & kFrameAnime) != 0) {
        // In flat layers one behind the other, in a deeper color: how the far hills of a painting stand apart
        const float layers = 6.0, at = (1.0 - transmittance) * layers;
        transmittance = lerp(transmittance, 1.0 - (floor(at) + smoothstep(0.25, 0.75, frac(at))) / layers, gFrame.anime[4].z);
        thick = saturateColor(thick, 1.0 + 0.35 * gFrame.anime[4].z);
    }
    const float3 V = ray / max(distance, 1e-4);
    const float g = gFrame.fogColor.w;
    const float cosTheta = dot(V, gFrame.sunDirection.xyz);
    const float phase = (1.0 - g * g) / (4.0 * kPi * pow(1.0 + g * g - 2.0 * g * cosTheta, 1.5));
    const float3 color = thick + gFrame.sunColor.rgb * gFrame.sunDirection.w * phase;
    return float4(color * (1.0 - transmittance), transmittance);
}

#include "Render/Anime.slang"

// --- Everything ------------------------------------------------------------------------------------

// Outgoing radiance of a surface: sun, clustered lights, ambient/IBL, emissive.
float3 shadeSurface(inout Surface s, float2 pixel, float viewDepth) {
    const float2 uv = pixel * gFrame.viewport.zw;
    const uint cluster = clusterIndex(pixel, viewDepth);
    applyDecals(s, cluster);
    if ((gFrame.flags & kFrameAnime) != 0) return shadeAnime(s, pixel, viewDepth, cluster);
    float3 color = s.emissive;
    // Sun (the directional light of the frame constants).
    if (gFrame.sunDirection.w > 0.0) {
        float visibility = 1.0;
        if ((gFrame.flags & kFrameShadows) != 0) visibility = cascadeShadow(s, viewDepth, pixel);
        if ((gFrame.flags & kFrameRayTracedShadows) != 0) visibility = gShadowMask.SampleLevel(gPointClamp, uv, 0).r;
        const float3 E = gFrame.sunColor.rgb * gFrame.sunDirection.w * visibility;
        // Angular size widens the highlight (a disc light).
        const float a = alphaFromRoughness(s.roughness);
        const float widened = saturate(a + gFrame.sunColor.w * 0.5);
        color += evaluateBrdf(s, gFrame.sunDirection.xyz, E, widened, (a / widened) * (a / widened));
    }
    const uint4 cell = gClusterGrid[cluster];
    for (uint i = 0; i < cell.y; ++i) color += evaluateLight(gLights[gClusterItems[cell.x + i]], s, pixel);
    float ao = s.occlusion;
    if ((gFrame.flags & kFrameAo) != 0) ao = min(ao, gAmbientOcclusion.SampleLevel(gLinearClamp, uv, 0).r);
    color += ambientLighting(s, uv, ao);
    return color;
}
