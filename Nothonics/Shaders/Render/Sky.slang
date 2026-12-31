// Physically based sky and atmosphere (after Hillaire 2020, "A Scalable and Production Ready Sky
// and Atmosphere Rendering Technique"): transmittance, multiple-scattering and sky-view lookup
// tables in compute, then the sky drawn behind the scene and captured into the environment cube.
// Distances in kilometers.
#include "Render/Bindings.slang"

struct AtmosphereParams {
    float4 rayleighScattering; // per km (rgb), scale height km (w)
    float4 mieScattering;      // per km (rgb), scale height km (w)
    float4 mieAbsorption;      // per km (rgb), phase g (w)
    float4 ozoneAbsorption;    // per km (rgb), layer center km (w)
    float4 groundAlbedo;       // rgb, ozone layer width km (w)
    float4 radii;              // bottom, top (km), camera height offset (km), sun disc intensity
    float4 sun;                // direction towards the sun (xyz), illuminance (w)
    float4 sunColor;           // rgb, angular radius (w)
    float4 skybox;             // intensity (0: none), sine and cosine of its rotation, mip level of the environment
    float4 skyboxTint;         // rgb, whether the ground below the horizon shows (w)
    float4 other;              // a second light of the sky, as `sun`: the moon while the sun sets. 0 lux: none
    float4 otherColor;
};
[[vk::binding(0, 2)]] ConstantBuffer<AtmosphereParams> gAtmosphere;
[[vk::binding(1, 2)]] Texture2D<float4> gTransmittanceLut;
[[vk::binding(2, 2)]] Texture2D<float4> gMultiScatteringLut;
[[vk::binding(3, 2)]] Texture2D<float4> gSkyViewLut;
[[vk::binding(4, 2)]] [format("rgba16f")] WTexture2D<float4> gLutOut;
[[vk::binding(6, 2)]] TextureCube<float4> gSkybox;

static const uint2 kTransmittanceSize = uint2(256, 64);
static const uint2 kMultiScatteringSize = uint2(32, 32);
static const uint2 kSkyViewSize = uint2(192, 108);

float bottomRadius() { return gAtmosphere.radii.x; }
float topRadius() { return gAtmosphere.radii.y; }

struct Medium {
    float3 scattering;  // rayleigh + mie
    float3 extinction;
    float3 rayleigh;
    float3 mie;
};

Medium sampleMedium(float height) {
    const float densityRayleigh = exp(-height / gAtmosphere.rayleighScattering.w);
    const float densityMie = exp(-height / gAtmosphere.mieScattering.w);
    const float densityOzone = max(0.0, 1.0 - abs(height - gAtmosphere.ozoneAbsorption.w) / (gAtmosphere.groundAlbedo.w * 0.5));
    Medium m;
    m.rayleigh = gAtmosphere.rayleighScattering.rgb * densityRayleigh;
    m.mie = gAtmosphere.mieScattering.rgb * densityMie;
    m.scattering = m.rayleigh + m.mie;
    m.extinction = m.scattering + gAtmosphere.mieAbsorption.rgb * densityMie + gAtmosphere.ozoneAbsorption.rgb * densityOzone;
    return m;
}

// Distance to a sphere of `radius` centered at the origin (-1 when missed); the far hit.
float raySphere(float3 origin, float3 direction, float radius) {
    const float b = dot(origin, direction);
    const float c = dot(origin, origin) - radius * radius;
    const float d = b * b - c;
    if (d < 0.0) return -1.0;
    const float s = sqrt(d);
    const float near = -b - s;
    const float far = -b + s;
    return near >= 0.0 ? near : far >= 0.0 ? far : -1.0;
}

// --- Lookup table parameterizations (Bruneton) ------------------------------------------------------

float2 transmittanceUv(float r, float mu) {
    const float H = sqrt(topRadius() * topRadius() - bottomRadius() * bottomRadius());
    const float rho = sqrt(max(0.0, r * r - bottomRadius() * bottomRadius()));
    const float discriminant = r * r * (mu * mu - 1.0) + topRadius() * topRadius();
    const float d = max(0.0, -r * mu + sqrt(max(discriminant, 0.0)));
    const float dMin = topRadius() - r;
    const float dMax = rho + H;
    return float2((d - dMin) / (dMax - dMin), rho / H);
}

void transmittanceParams(float2 uv, out float r, out float mu) {
    const float H = sqrt(topRadius() * topRadius() - bottomRadius() * bottomRadius());
    const float rho = H * uv.y;
    r = sqrt(rho * rho + bottomRadius() * bottomRadius());
    const float dMin = topRadius() - r;
    const float dMax = rho + H;
    const float d = dMin + uv.x * (dMax - dMin);
    mu = d == 0.0 ? 1.0 : clamp((H * H - rho * rho - d * d) / (2.0 * r * d), -1.0, 1.0);
}

float3 transmittanceToTop(float r, float mu) {
    return gTransmittanceLut.SampleLevel(gLinearClamp, transmittanceUv(r, mu), 0).rgb;
}

float3 multiScattering(float r, float mu) {
    const float2 uv = float2(mu * 0.5 + 0.5, (r - bottomRadius()) / (topRadius() - bottomRadius()));
    return gMultiScatteringLut.SampleLevel(gLinearClamp, uv, 0).rgb;
}

float rayleighPhase(float cosTheta) { return 3.0 / (16.0 * kPi) * (1.0 + cosTheta * cosTheta); }
float miePhase(float cosTheta, float g) {
    // Cornette-Shanks.
    const float k = 3.0 / (8.0 * kPi) * (1.0 - g * g) / (2.0 + g * g);
    return k * (1.0 + cosTheta * cosTheta) / pow(1.0 + g * g - 2.0 * g * cosTheta, 1.5);
}

// --- Transmittance LUT -------------------------------------------------------------------------------

[shader("compute")]
[numthreads(8, 8, 1)]
void transmittanceLut(uint3 id : SV_DispatchThreadID) {
    if (any(id.xy >= kTransmittanceSize)) return;
    const float2 uv = (float2(id.xy) + 0.5) / float2(kTransmittanceSize);
    float r, mu;
    transmittanceParams(uv, r, mu);
    const float3 origin = float3(0, r, 0);
    const float3 direction = float3(sqrt(1.0 - mu * mu), mu, 0);
    const float distance = raySphere(origin, direction, topRadius());
    float3 opticalDepth = float3(0.0);
    const uint steps = 40;
    const float dt = distance / steps;
    for (uint i = 0; i < steps; ++i) {
        const float3 p = origin + direction * (float(i) + 0.5) * dt;
        opticalDepth += sampleMedium(length(p) - bottomRadius()).extinction * dt;
    }
    gLutOut.Store(id.xy, float4(exp(-opticalDepth), 1.0));
}

// --- Multiple-scattering LUT (isotropic second-order approximation, Hillaire section 5.5) ------------

[shader("compute")]
[numthreads(8, 8, 1)]
void multiScatteringLut(uint3 id : SV_DispatchThreadID) {
    if (any(id.xy >= kMultiScatteringSize)) return;
    const float2 uv = (float2(id.xy) + 0.5) / float2(kMultiScatteringSize);
    const float sunMu = uv.x * 2.0 - 1.0;
    const float r = bottomRadius() + uv.y * (topRadius() - bottomRadius());
    const float3 origin = float3(0, r, 0);
    const float3 sunDirection = float3(sqrt(1.0 - sunMu * sunMu), sunMu, 0);
    float3 luminanceSum = float3(0.0);
    float3 transferSum = float3(0.0);
    const uint directions = 64;
    for (uint d = 0; d < directions; ++d) {
        // Uniform sphere directions.
        const float2 xi = hammersley(d, directions);
        const float cosTheta = 1.0 - 2.0 * xi.x;
        const float sinTheta = sqrt(1.0 - cosTheta * cosTheta);
        const float phi = 2.0 * kPi * xi.y;
        const float3 direction = float3(sinTheta * cos(phi), cosTheta, sinTheta * sin(phi));
        float distance = raySphere(origin, direction, topRadius());
        const float ground = raySphere(origin, direction, bottomRadius());
        if (ground > 0.0) distance = ground;
        const uint steps = 20;
        const float dt = distance / steps;
        float3 transmittance = float3(1.0);
        float3 luminance = float3(0.0);
        float3 transfer = float3(0.0);
        for (uint i = 0; i < steps; ++i) {
            const float3 p = origin + direction * (float(i) + 0.5) * dt;
            const float height = length(p);
            const Medium m = sampleMedium(height - bottomRadius());
            const float mu = dot(p / height, sunDirection);
            const float3 sunTransmittance = transmittanceToTop(height, mu);
            const float3 stepTransmittance = exp(-m.extinction * dt);
            const float3 integral = (1.0 - stepTransmittance) / max(m.extinction, 1e-6);
            luminance += transmittance * integral * m.scattering * sunTransmittance / (4.0 * kPi);
            transfer += transmittance * integral * m.scattering;
            transmittance *= stepTransmittance;
        }
        if (ground > 0.0) {
            const float3 p = origin + direction * ground;
            const float mu = dot(normalize(p), sunDirection);
            luminance += transmittance * transmittanceToTop(bottomRadius(), mu) * saturate(mu) * gAtmosphere.groundAlbedo.rgb / kPi;
        }
        luminanceSum += luminance;
        transferSum += transfer;
    }
    const float3 secondOrder = luminanceSum / directions;
    const float3 transferFactor = transferSum / directions / (4.0 * kPi);
    // Infinite series of scattering orders: L / (1 - f).
    gLutOut.Store(id.xy, float4(secondOrder / (1.0 - min(transferFactor, 0.99)), 1.0));
}

// --- Sky-view LUT ------------------------------------------------------------------------------------

float3 viewPosition() { return float3(0.0, bottomRadius() + max(gAtmosphere.radii.z + gFrame.cameraPosition.y * 0.001, 0.001), 0.0); }

// Single + multiple scattering along a ray (luminance per unit sun illuminance).
float3 integrateScattering(float3 origin, float3 direction, float3 sunDirection, uint steps, out float3 transmittance) {
    float distance = raySphere(origin, direction, topRadius());
    const float ground = raySphere(origin, direction, bottomRadius());
    if (ground > 0.0) distance = ground;
    transmittance = float3(1.0);
    if (distance <= 0.0) return float3(0.0);
    const float cosTheta = dot(direction, sunDirection);
    const float phaseR = rayleighPhase(cosTheta);
    const float phaseM = miePhase(cosTheta, gAtmosphere.mieAbsorption.w);
    const float dt = distance / float(steps);
    float3 luminance = float3(0.0);
    for (uint i = 0; i < steps; ++i) {
        const float3 p = origin + direction * (float(i) + 0.5) * dt;
        const float height = length(p);
        const Medium m = sampleMedium(height - bottomRadius());
        const float mu = dot(p / height, sunDirection);
        const float3 sunTransmittance = transmittanceToTop(height, mu);
        // The planet shadows points below its horizon.
        const float earthShadow = raySphere(p, sunDirection, bottomRadius()) > 0.0 ? 0.0 : 1.0;
        const float3 scattering = (m.rayleigh * phaseR + m.mie * phaseM) * sunTransmittance * earthShadow + multiScattering(height, mu) * m.scattering;
        const float3 stepTransmittance = exp(-m.extinction * dt);
        luminance += transmittance * (scattering - scattering * stepTransmittance) / max(m.extinction, 1e-6);
        transmittance *= stepTransmittance;
    }
    // Rays that end on the planet see the sunlit ground.
    if (ground > 0.0) {
        const float3 p = origin + direction * ground;
        const float3 up = normalize(p);
        const float mu = dot(up, sunDirection);
        luminance += transmittance * transmittanceToTop(bottomRadius(), mu) * saturate(mu) * gAtmosphere.groundAlbedo.rgb / kPi;
    }
    return luminance;
}

// Sky-view parameterization: azimuth on u; elevation on v with more resolution near the horizon:
// v = 0.5 + 0.5 * sign(e) * sqrt(|e| / (pi / 2)).
float3 skyViewDirection(float2 uv) {
    const float s = uv.y * 2.0 - 1.0;
    const float elevation = sign(s) * s * s * kPi * 0.5;
    const float azimuth = uv.x * 2.0 * kPi;
    return float3(cos(elevation) * cos(azimuth), sin(elevation), cos(elevation) * sin(azimuth));
}

float2 skyViewUv(float3 direction) {
    const float elevation = asin(clamp(direction.y, -1.0, 1.0));
    const float v = 0.5 + 0.5 * sign(elevation) * sqrt(abs(elevation) / (kPi * 0.5));
    float u = atan2(direction.z, direction.x) / (2.0 * kPi);
    if (u < 0.0) u += 1.0;
    return float2(u, v);
}

[shader("compute")]
[numthreads(8, 8, 1)]
void skyViewLut(uint3 id : SV_DispatchThreadID) {
    if (any(id.xy >= kSkyViewSize)) return;
    const float2 uv = (float2(id.xy) + 0.5) / float2(kSkyViewSize);
    const float3 origin = viewPosition();
    const float3 direction = skyViewDirection(uv);
    // For one lux of the brighter light
    float3 transmittance;
    const float most = max(gAtmosphere.sun.w, gAtmosphere.other.w);
    float3 luminance = integrateScattering(origin, direction, gAtmosphere.sun.xyz, 30, transmittance);
    if (gAtmosphere.other.w > 0.0) luminance = (luminance * gAtmosphere.sun.w + integrateScattering(origin, direction, gAtmosphere.other.xyz, 30, transmittance) * gAtmosphere.other.w) / most;
    gLutOut.Store(id.xy, float4(luminance, 1.0));
}

bool hasSkybox() { return gAtmosphere.skybox.x > 0.0; }

float3 skyboxRadiance(float3 direction, float level) {
    const float s = gAtmosphere.skybox.y, c = gAtmosphere.skybox.z;
    const float3 d = float3(direction.x * c - direction.z * s, direction.y, direction.x * s + direction.z * c);
    return gSkybox.SampleLevel(gLinearClamp, d, level).rgb * gAtmosphere.skyboxTint.rgb * gAtmosphere.skybox.x;
}

float3 disc(float3 origin, float3 direction, float4 light, float4 color) {
    const float cosAngle = dot(direction, light.xyz);
    const float cosRadius = cos(color.w);
    if (light.w <= 0.0 || cosAngle <= cosRadius || raySphere(origin, direction, bottomRadius()) >= 0.0) return float3(0.0);
    const float edge = saturate((cosAngle - cosRadius) / (1.0 - cosRadius) * 8.0); // soft limb
    return color.rgb * light.w * transmittanceToTop(origin.y, direction.y) * gAtmosphere.radii.w * edge;
}

// Sky radiance in a world direction (the skybox, or the sky-view LUT + the discs of sun and moon).
float3 skyRadiance(float3 direction, bool sunDisc) {
    if (hasSkybox()) return skyboxRadiance(direction, sunDisc ? 0.0 : gAtmosphere.skybox.w);
    const float3 origin = viewPosition();
    const float2 uv = skyViewUv(direction);
    float3 radiance = gSkyViewLut.SampleLevel(gLinearClamp, uv, 0).rgb * max(gAtmosphere.sun.w, gAtmosphere.other.w);
    if (sunDisc) radiance += disc(origin, direction, gAtmosphere.sun, gAtmosphere.sunColor) + disc(origin, direction, gAtmosphere.other, gAtmosphere.otherColor);
    return radiance;
}

#include "Render/AnimeSky.slang"

// --- Sky pass: drawn where nothing else was (depth 0 with reversed Z) ---------------------------------

struct SkyOut {
    float4 position : SV_Position;
    float2 ndc : NDC;
};

[shader("vertex")]
SkyOut skyVertex(uint vertexId : SV_VertexID) {
    const float2 p = float2(float((vertexId << 1) & 2), float(vertexId & 2));
    SkyOut out;
    out.ndc = p * 2.0 - 1.0;
    out.position = float4(out.ndc, 0.0, 1.0); // far plane (reversed Z)
    return out;
}

struct SkyTargets {
    float4 color : SV_Target0;
    float2 motion : SV_Target1;
};

[shader("fragment")]
SkyTargets skyFragment(SkyOut input) {
    const float4 world = mul(gFrame.inverseViewProjection, float4(input.ndc, 0.0001, 1.0));
    const float3 direction = normalize(world.xyz / world.w - gFrame.cameraPosition.xyz);
    SkyTargets out;
    float3 seen = direction;
    if (!hasSkybox() && gAtmosphere.skyboxTint.w < 0.5) seen = normalize(float3(seen.x, max(seen.y, 0.004), seen.z));
    const bool painted = (gFrame.flags & kFrameAnime) != 0 && gFrame.anime[4].w > 0.0 && !hasSkybox();
    out.color = float4(painted ? animeSky(direction, gAtmosphere.skyboxTint.w >= 0.5, floor(input.position.xy)) : skyRadiance(seen, true), 1.0);
    // The sky moves only with camera rotation.
    const float4 previous = mul(gFrame.previousViewProjection, float4(gFrame.cameraPosition.xyz + direction * 1e4, 1.0));
    const float4 current = mul(gFrame.unjitteredViewProjection, float4(gFrame.cameraPosition.xyz + direction * 1e4, 1.0));
    out.motion = (current.xy / current.w - previous.xy / previous.w) * float2(0.5, -0.5);
    return out;
}

// --- Environment capture: the sky into a cube map (face per z) ----------------------------------------

[[vk::binding(5, 2)]] [format("rgba16f")] WTexture2DArray<float4> gCubeOut;

float3 cubeDirection(uint face, float2 uv) {
    const float2 p = uv * 2.0 - 1.0;
    switch (face) {
    case 0: return normalize(float3(1.0, -p.y, -p.x));
    case 1: return normalize(float3(-1.0, -p.y, p.x));
    case 2: return normalize(float3(p.x, 1.0, p.y));
    case 3: return normalize(float3(p.x, -1.0, -p.y));
    case 4: return normalize(float3(p.x, -p.y, 1.0));
    default: return normalize(float3(-p.x, -p.y, -1.0));
    }
}

struct CapturePush {
    uint size;
    uint padding0;
    uint padding1;
    uint padding2;
};
[[vk::push_constant]] ConstantBuffer<CapturePush> gCapture;

[shader("compute")]
[numthreads(8, 8, 1)]
void captureSky(uint3 id : SV_DispatchThreadID) {
    if (any(id.xy >= gCapture.size)) return;
    const float2 uv = (float2(id.xy) + 0.5) / float(gCapture.size);
    const float3 direction = cubeDirection(id.z, uv);
    float3 radiance = skyRadiance(direction, false);
    // Below the horizon: the ground, lit by the sun and sky.
    if (direction.y < 0.0 && !hasSkybox()) {
        const float3 origin = viewPosition();
        const float3 sunTransmittance = transmittanceToTop(origin.y, gAtmosphere.sun.y);
        float3 ground = gAtmosphere.groundAlbedo.rgb / kPi * gAtmosphere.sun.w * sunTransmittance * saturate(gAtmosphere.sun.y);
        if (gAtmosphere.other.w > 0.0) ground += gAtmosphere.groundAlbedo.rgb / kPi * gAtmosphere.other.w * transmittanceToTop(origin.y, gAtmosphere.other.y) * saturate(gAtmosphere.other.y);
        radiance = lerp(radiance, ground * 0.5 + radiance * 0.5, saturate(-direction.y * 20.0));
    }
    gCubeOut.Store(id, float4(min(radiance, 65000.0), 1.0)); // more would be infinite in this format
}
