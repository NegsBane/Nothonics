#include <Nothonics/Packs/Places/Weather.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::packs::places {

render::ParticleEmitterDesc weatherOf(Falling what, f32 strength) {
    render::ParticleEmitterDesc d;
    const f32 slant = clamp(strength - 1.0f, 0.0f, 1.5f);
    d.radius = 10.0f, d.softness = 0.2f, d.nearFade = 2.0f, d.additive = false, d.lit = true, d.intensity = 1.0f;
    d.direction = normalize(Vec3{0.25f * slant, -1, 0.12f * slant});
    if (what == Falling::Snow) {
        d.rate = 2600.0f * strength, d.speedMin = 1.6f, d.speedMax = 2.6f + slant * 3.0f, d.spread = 0.5f, d.drag = 0.0f, d.gravity = {0.5f * slant, 0, 0.3f * slant};
        d.lifetimeMin = 4.0f, d.lifetimeMax = 6.0f, d.sizeStart = 0.075f, d.sizeEnd = 0.06f;
        d.colorStart = {1.75f, 1.8f, 1.9f, 0.95f}, d.colorEnd = {1.75f, 1.8f, 1.9f, 0.8f};
    } else {
        d.rate = 5000.0f * strength, d.speedMin = 12.0f, d.speedMax = 15.0f, d.spread = 0.03f, d.drag = 0.0f, d.gravity = {};
        d.lifetimeMin = 0.7f, d.lifetimeMax = 1.0f, d.sizeStart = 0.02f, d.sizeEnd = 0.02f, d.stretch = 0.05f, d.softness = 0.05f;
        d.colorStart = {0.86f, 0.91f, 1.0f, 0.6f}, d.colorEnd = {0.86f, 0.91f, 1.0f, 0.5f};
    }
    d.enabled = what != Falling::Nothing;
    d.capacity = static_cast<u32>(d.rate * d.lifetimeMax) + 64;
    return d;
}

Vec3 weatherAbove(Vec3 eye, Vec3 ahead) { return eye + Vec3{ahead.x, 0, ahead.z} * 5.0f + Vec3{0, 6.0f, 0}; }

}
