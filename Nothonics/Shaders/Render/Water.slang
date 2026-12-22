// Water: a grid displaced by Gerstner waves, drawn over the opaque scene. It composites the scene
// behind it itself: refraction (offset by the wave normal) absorbed with depth, plus Fresnel
// reflection of the environment and the sun's highlight (with cascaded shadows).
#include "Render/Lighting.slang"

struct WaterParams {
    float4 area;       // center x, z, size, surface height
    float4 waves[4];   // direction xy (unit), wavelength, amplitude
    float4 steepness;  // per wave, 0..1
    float4 shallow;    // rgb scattering color, roughness
    float4 deep;       // rgb absorption per meter, refraction strength
    float4 misc;       // grid resolution, time, foam strength, 0
    float4 phases;     // of the waves at the origin
    float4 ripples;    // where the ripples begin, xz
};
[[vk::binding(0, 2)]] ConstantBuffer<WaterParams> gWater;
[[vk::binding(1, 2)]] Texture2D<float4> gSceneColor;
[[vk::binding(2, 2)]] Texture2D<float> gSceneDepth;

// Sum of Gerstner waves at xz: displacement and normal.
float3 gerstner(float2 xz, float time, out float3 normal) {
    float3 offset = float3(0.0);
    float3 n = float3(0.0, 1.0, 0.0);
    for (uint i = 0; i < 4; ++i) {
        const float4 w = gWater.waves[i];
        if (w.w <= 0.0) continue;
        const float k = 2.0 * kPi / max(w.z, 0.01);
        const float c = sqrt(9.81 / k); // deep-water phase speed
        const float2 d = w.xy;
        const float f = k * (dot(d, xz) - c * time) + gWater.phases[i];
        const float q = gWater.steepness[i] / (k * w.w * 4.0);
        const float a = w.w;
        offset += float3(d.x * q * a * cos(f), a * sin(f), d.y * q * a * cos(f));
        const float wa = k * a;
        n -= float3(d.x * wa * cos(f), q * wa * sin(f), d.y * wa * cos(f));
    }
    normal = normalize(n);
    return offset;
}

struct WaterOut {
    float4 position : SV_Position;
    float3 world : WORLD;
    float2 flat : FLAT; // undisplaced xz (detail normals)
    float4 current : CURRENT;
    float4 previous : PREVIOUS;
};

static const float2 kWaterQuad[6] = {float2(0, 0), float2(1, 0), float2(1, 1), float2(0, 0), float2(1, 1), float2(0, 1)};

[shader("vertex")]
WaterOut waterVertex(uint vertexId : SV_VertexID) {
    const uint n = uint(gWater.misc.x);
    const uint quad = vertexId / 6;
    const float2 cell = float2(float(quad % n), float(quad / n)) + kWaterQuad[vertexId % 6];
    const float2 xz = gWater.area.xy + (cell / float(n) - 0.5) * gWater.area.z;
    float3 normal;
    const float3 offset = gerstner(xz, gWater.misc.y, normal);
    const float3 world = float3(xz.x, gWater.area.w, xz.y) + offset;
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

[shader("fragment")]
WaterTargets waterFragment(WaterOut input) {
    const float time = gWater.misc.y;
    float3 normal;
    gerstner(input.flat, time, normal);
    // Small ripples on top of the geometric waves.
    const float2 r = (input.flat + gWater.ripples.xy) * 1.7;
    const float3 ripple = float3(sin(r.x * 3.1 + time * 2.3) + sin(r.y * 2.7 - time * 1.9), 0.0,
                                 cos(r.y * 3.3 + time * 2.1) + cos(r.x * 2.9 - time * 1.7)) * 0.04;
    normal = normalize(normal + ripple);
    const float3 V = normalize(gFrame.cameraPosition.xyz - input.world);
    const float NoV = saturate(dot(normal, V));
    const float fresnel = 0.02 + 0.98 * pow(1.0 - NoV, 5.0);
    const float roughness = gWater.shallow.w;

    // Reflection: the environment (above the horizon).
    float3 R = reflect(-V, normal);
    R.y = abs(R.y);
    float3 reflection = gFrame.ambient.rgb;
    if ((gFrame.flags & kFrameIbl) != 0) {
        reflection = gEnvironment.SampleLevel(gLinearClamp, R, roughness * float(gFrame.envMipCount - 1)).rgb * gFrame.ambient.w;
    }

    // Refraction: the scene behind, offset by the normal where the water is deep enough.
    const float2 uv = input.position.xy * gFrame.viewport.zw;
    const float waterZ = -mul(gFrame.view, float4(input.world, 1.0)).z;
    float2 refractUv = uv + normal.xz * gWater.deep.w;
    float sceneDepth = gSceneDepth.Load(int3(int2(saturate(refractUv) * gFrame.viewport.xy), 0));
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
    const float3 ambient = irradianceSH(float3(0.0, 1.0, 0.0)) * gFrame.ambient.w / kPi;
    const float3 sunIrradiance = gFrame.sunColor.rgb * gFrame.sunDirection.w * saturate(gFrame.sunDirection.y) / kPi;
    const float3 scattered = gWater.shallow.rgb * (ambient + sunIrradiance * 0.5);
    const float3 refraction = behind * transmittance + scattered * (1.0 - transmittance);

    // The sun's highlight.
    Surface s;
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
    // Foam on wave crests.
    const float amplitude = gWater.waves[0].w + gWater.waves[1].w + gWater.waves[2].w + gWater.waves[3].w;
    const float crest = saturate(((input.world.y - gWater.area.w) / max(amplitude, 1e-3) - 0.75) * 4.0) * gWater.misc.z * 0.5;
    float3 color = lerp(refraction, reflection, fresnel) + highlight;
    color = lerp(color, ambient + sunIrradiance, saturate(crest));
    const float4 fog = heightFog(input.world);

    WaterTargets out;
    out.color = float4(color * fog.a + fog.rgb, 1.0);
    const float2 current = input.current.xy / input.current.w;
    const float2 previous = input.previous.xy / input.previous.w;
    out.motion = (current - previous) * float2(0.5, -0.5);
    return out;
}
