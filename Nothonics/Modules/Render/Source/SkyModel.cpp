// The atmosphere of Sky.slang on the CPU: see there for the method.

#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/LightBaker.h>

namespace nt::render {

namespace {

Vec3 exp3(Vec3 v) { return {exp(v.x), exp(v.y), exp(v.z)}; }

struct Atmosphere {
    AtmosphereDesc d;
    static constexpr u32 kSunSteps = 64, kLevels = 32;
    Array<Vec3> transmittance; // of sunlight, by its angle and the height
    Array<Vec3> multiple;      // scattering, in the same way

    struct Medium {
        Vec3 rayleigh, mie, extinction;
    };
    Medium medium(f32 height) const {
        const f32 r = exp(-height / d.rayleighScaleHeight), m = exp(-height / d.mieScaleHeight);
        const f32 o = max(0.0f, 1.0f - abs(height - d.ozoneCenter) / (d.ozoneWidth * 0.5f));
        Medium out{d.rayleighScattering * r, d.mieScattering * m, {}};
        out.extinction = out.rayleigh + out.mie + d.mieAbsorption * m + d.ozoneAbsorption * o;
        return out;
    }
    static f32 raySphere(Vec3 origin, Vec3 direction, f32 radius) {
        const f32 b = dot(origin, direction), c = dot(origin, origin) - radius * radius, discriminant = b * b - c;
        if (discriminant < 0.0f) return -1.0f;
        const f32 s = sqrt(discriminant);
        return -b - s >= 0.0f ? -b - s : -b + s >= 0.0f ? -b + s : -1.0f;
    }
    Vec3 opticalDepthToTop(f32 r, f32 mu) const {
        const Vec3 origin{0, r, 0}, direction{sqrt(max(1.0f - mu * mu, 0.0f)), mu, 0};
        const f32 dt = max(raySphere(origin, direction, d.topRadius), 0.0f) / 40.0f;
        Vec3 depth{};
        for (u32 i = 0; i < 40; ++i) depth += medium(length(origin + direction * ((static_cast<f32>(i) + 0.5f) * dt)) - d.bottomRadius).extinction * dt;
        return depth;
    }
    // Tables: more steps near the horizon and the ground.
    static f32 muOf(u32 i) {
        const f32 x = static_cast<f32>(i) / static_cast<f32>(kSunSteps - 1) * 2.0f - 1.0f;
        return x * abs(x);
    }
    f32 radiusOf(u32 level) const {
        const f32 y = static_cast<f32>(level) / static_cast<f32>(kLevels - 1);
        return d.bottomRadius + 0.001f + y * y * (d.topRadius - d.bottomRadius - 0.002f);
    }
    Vec3 lookup(const Array<Vec3>& table, f32 r, f32 mu) const {
        const f32 x = ((mu < 0.0f ? -sqrt(-mu) : sqrt(mu)) * 0.5f + 0.5f) * static_cast<f32>(kSunSteps - 1);
        const f32 y = sqrt(saturate((r - d.bottomRadius) / (d.topRadius - d.bottomRadius))) * static_cast<f32>(kLevels - 1);
        const u32 x0 = min(static_cast<u32>(max(x, 0.0f)), kSunSteps - 2), y0 = min(static_cast<u32>(y), kLevels - 2);
        const f32 fx = saturate(x - static_cast<f32>(x0)), fy = saturate(y - static_cast<f32>(y0));
        const Vec3 *a = &table[y0 * kSunSteps + x0], *b = a + kSunSteps;
        return lerp(lerp(a[0], a[1], fx), lerp(b[0], b[1], fx), fy);
    }

    explicit Atmosphere(const AtmosphereDesc& desc) : d(desc) {
        transmittance.resize(kSunSteps * kLevels);
        multiple.resize(kSunSteps * kLevels);
        jobs::parallelFor(kLevels, 1, [&](u32 begin, u32 end) {
            for (u32 level = begin; level < end; ++level) {
                for (u32 i = 0; i < kSunSteps; ++i) transmittance[level * kSunSteps + i] = exp3(-opticalDepthToTop(radiusOf(level), muOf(i)));
            }
        });
        jobs::parallelFor(kLevels, 1, [&](u32 begin, u32 end) {
            for (u32 level = begin; level < end; ++level) {
                for (u32 i = 0; i < kSunSteps; ++i) multiple[level * kSunSteps + i] = scatteredOften(radiusOf(level), muOf(i));
            }
        });
    }

    Vec3 scatteredOften(f32 r, f32 sunMu) const {
        const Vec3 origin{0, r, 0}, sun{sqrt(max(1.0f - sunMu * sunMu, 0.0f)), sunMu, 0};
        Vec3 light{}, transferred{};
        constexpr u32 kDirections = 64;
        for (u32 k = 0; k < kDirections; ++k) {
            const f32 y = 1.0f - 2.0f * (static_cast<f32>(k) + 0.5f) / static_cast<f32>(kDirections), s = sqrt(1.0f - y * y), phi = static_cast<f32>(k) * 2.399963f;
            const Vec3 direction{s * cos(phi), y, s * sin(phi)};
            const f32 ground = raySphere(origin, direction, d.bottomRadius);
            const f32 dt = (ground > 0.0f ? ground : max(raySphere(origin, direction, d.topRadius), 0.0f)) / 20.0f;
            Vec3 through{1, 1, 1};
            for (u32 i = 0; i < 20; ++i) {
                const Vec3 p = origin + direction * ((static_cast<f32>(i) + 0.5f) * dt);
                const f32 height = length(p);
                const Medium m = medium(height - d.bottomRadius);
                const Vec3 step = exp3(-m.extinction * dt), share = (Vec3{1, 1, 1} - step) / max(m.extinction, Vec3{1e-6f}) * (m.rayleigh + m.mie) * through;
                light += share * lookup(transmittance, height, dot(p, sun) / height) / (4.0f * kPi);
                transferred += share;
                through = through * step;
            }
            if (ground > 0.0f) {
                const f32 mu = dot(normalize(origin + direction * ground), sun);
                light += through * lookup(transmittance, d.bottomRadius, mu) * saturate(mu) * albedo() / kPi;
            }
        }
        const Vec3 factor = min(transferred / static_cast<f32>(kDirections) / (4.0f * kPi), Vec3{0.99f});
        return light / static_cast<f32>(kDirections) / (Vec3{1, 1, 1} - factor);
    }
    Vec3 albedo() const { return {d.groundAlbedo.r, d.groundAlbedo.g, d.groundAlbedo.b}; }

    Vec3 along(Vec3 origin, Vec3 direction, Vec3 sun) const {
        const f32 ground = raySphere(origin, direction, d.bottomRadius);
        const f32 distance = ground > 0.0f ? ground : raySphere(origin, direction, d.topRadius);
        if (distance <= 0.0f) return {};
        const f32 c = dot(direction, sun), g = d.mieAnisotropy;
        const f32 phaseR = 3.0f / (16.0f * kPi) * (1.0f + c * c);
        const f32 phaseM = 3.0f / (8.0f * kPi) * (1.0f - g * g) / (2.0f + g * g) * (1.0f + c * c) / pow(max(1.0f + g * g - 2.0f * g * c, 1e-6f), 1.5f);
        constexpr u32 kSteps = 32;
        const f32 dt = distance / static_cast<f32>(kSteps);
        Vec3 light{}, through{1, 1, 1};
        for (u32 i = 0; i < kSteps; ++i) {
            const Vec3 p = origin + direction * ((static_cast<f32>(i) + 0.5f) * dt);
            const f32 height = length(p), mu = dot(p, sun) / height;
            const Medium m = medium(height - d.bottomRadius);
            const Vec3 direct = raySphere(p, sun, d.bottomRadius) > 0.0f ? Vec3{} : lookup(transmittance, height, mu);
            const Vec3 scattered = (m.rayleigh * phaseR + m.mie * phaseM) * direct + lookup(multiple, height, mu) * (m.rayleigh + m.mie);
            const Vec3 step = exp3(-m.extinction * dt);
            light += through * (scattered - scattered * step) / max(m.extinction, Vec3{1e-6f});
            through = through * step;
        }
        if (ground > 0.0f) {
            const f32 mu = dot(normalize(origin + direction * ground), sun);
            light += through * lookup(transmittance, d.bottomRadius, mu) * saturate(mu) * albedo() / kPi;
        }
        return light;
    }
};

} // namespace

SkyModel::SkyModel(const AtmosphereDesc& desc, const SunDesc& sunDesc, f32 height) {
    const Atmosphere atmosphere(desc);
    const Vec3 sun = normalize(sunDesc.direction), origin{0, desc.bottomRadius + max(height * 0.001f, 0.001f), 0};
    // Lit ground below the horizon, as the renderer's environment has it.
    const Vec3 ground = atmosphere.albedo() / kPi * atmosphere.lookup(atmosphere.transmittance, origin.y, sun.y) * (saturate(sun.y) * sunDesc.illuminance);
    m_table.resize(kWidth * kHeight);
    jobs::parallelFor(kHeight, 4, [&](u32 begin, u32 end) {
        for (u32 y = begin; y < end; ++y) {
            const f32 v = static_cast<f32>(y) / static_cast<f32>(kHeight - 1) * 2.0f - 1.0f, elevation = v * abs(v) * kHalfPi;
            for (u32 x = 0; x < kWidth; ++x) {
                const f32 azimuth = static_cast<f32>(x) / static_cast<f32>(kWidth) * kTwoPi;
                const Vec3 direction{cos(elevation) * cos(azimuth), sin(elevation), cos(elevation) * sin(azimuth)};
                Vec3 light = atmosphere.along(origin, direction, sun) * sunDesc.illuminance;
                if (direction.y < 0.0f) light = lerp(light, ground * 0.5f + light * 0.5f, saturate(-direction.y * 20.0f));
                m_table[y * kWidth + x] = light;
            }
        }
    });
}

Vec3 SkyModel::radiance(Vec3 direction) const {
    const f32 elevation = asin(clamp(direction.y, -1.0f, 1.0f)) / kHalfPi;
    const f32 y = ((elevation < 0.0f ? -sqrt(-elevation) : sqrt(elevation)) * 0.5f + 0.5f) * static_cast<f32>(kHeight - 1);
    f32 x = atan2(direction.z, direction.x) / kTwoPi;
    x = (x < 0.0f ? x + 1.0f : x) * static_cast<f32>(kWidth);
    const u32 y0 = min(static_cast<u32>(y), kHeight - 2), x0 = min(static_cast<u32>(x), kWidth - 1), x1 = (x0 + 1) % kWidth;
    const f32 fx = x - static_cast<f32>(x0), fy = saturate(y - static_cast<f32>(y0));
    const Vec3 *a = &m_table[y0 * kWidth], *b = a + kWidth;
    return lerp(lerp(a[x0], a[x1], fx), lerp(b[x0], b[x1], fx), fy);
}

} // namespace nt::render
