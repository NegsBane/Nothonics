#include <Nothonics/Characters/Auras.h>

#include <Nothonics/Core/Profiler.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Runtime/Engine.h>

namespace nt::characters {

using namespace render;

void AuraPlayer::stop(runtime::Engine& engine) {
    if (!m_playing.empty() && !engine.headless()) {
        for (const EffectId id : m_playing) engine.effects().stop(id);
    }
    m_playing.clear();
}

// Light is as bright as it was made for when an eye is used to a room with lamps. By day it would not be seen, and in a cave it
// would blind: so it goes with what the eye is used to.
static f32 brightness(Renderer& renderer) {
    f32 ev = renderer.settings.manualEv100;
    if (Renderer::Exposure seen; renderer.settings.autoExposure && renderer.exposure(seen)) ev = seen.ev100;
    return clamp(1.2f * exp(ev * 0.6931f) / 800.0f, 0.03f, 100.0f);
}

void AuraPlayer::update(runtime::Engine& engine, Span<const Aura> auras, u32 revision, const Transform& place, Span<const Transform> joints, f32 speed, f32 dt) {
    if (revision != m_revision) stop(engine), m_revision = revision; // they look different now
    if (auras.empty() || engine.headless()) return;
    NT_PROFILE_ZONE("aura");
    m_time += dt, m_since += dt;
    // Somebody far away has none of it. (A little farther for those who have it already, so that it does not come and go)
    Ray look;
    const Vec3 middle = place.transformPoint({0, 1, 0});
    const f32 far = kSeen * max(place.scale.y, 0.5f) * (plays() ? 1.1f : 1.0f);
    const bool seen = engine.rayThrough({}, look) && distanceSquared(look.origin, middle) < far * far;
    if (!seen) return stop(engine);
    ParticleEffects& effects = engine.effects();
    if (m_playing.size() != auras.size()) {
        stop(engine);
        for (u32 i = 0; i < auras.size(); ++i) m_playing.push(kInvalidEffect);
        m_since = 0.0f;
    }
    const f32 bright = brightness(engine.renderer());
    for (u32 i = 0; i < auras.size(); ++i) {
        const Aura& aura = auras[i];
        if (aura.joint >= joints.size()) continue;
        const Transform& joint = joints[aura.joint];
        const Transform at{place.transformPoint(aura.turns ? joint.transformPoint(aura.at) : joint.translation + aura.at), place.rotation, place.scale};
        const bool plays = !aura.steps || speed > 0.4f;
        if (!plays) {
            effects.stop(m_playing[i]), m_playing[i] = kInvalidEffect;
            continue;
        }
        if (!effects.alive(m_playing[i])) m_playing[i] = effects.play(aura.effect, at.toMat4());
        else effects.move(m_playing[i], at.toMat4());
        for (u32 e = 0; e < aura.effect.emitters.size(); ++e) {
            if (aura.effect.emitters[e].lit || aura.effect.emitters[e].intensity <= 1.0f) continue;
            for (EffectParticle& p : effects.particles(m_playing[i], e)) p.tint = {bright, bright, bright, 1.0f};
        }
        if (aura.led != Aura::Led::No) lead(effects, aura, m_playing[i], place, dt);
    }
}

// Where a led one is, from the feet of the person
static Vec3 ledPlace(const Aura& aura, const EffectParticle& p, f32 time) {
    const auto share = [&](u32 of, u32 more = 0) { return static_cast<f32>(((p.seed + more) * 2654435761u + of * 40503u) >> 16 & 1023u) / 1023.0f; };
    if (aura.led == Aura::Led::Climb) {
        const f32 own = share(3), a = time * lerp(1.1f, 1.9f, own) * (own > 0.5f ? 1.0f : -1.0f) + own * 37.0f, up = 0.5f + 0.5f * sin(time * lerp(0.5f, 0.9f, share(5)) + own * 21.0f);
        const f32 out = aura.wide * (0.8f + 0.25f * sin(time * 1.7f + own * 9.0f));
        return {cos(a) * out, lerp(aura.from, aura.to, up), sin(a) * out};
    }
    // Both ends lie on the body; between them it jumps
    const f32 t = saturate(p.age / max(p.lifetime, 1e-3f)), a = share(7) * kTwoPi, b = a + lerp(0.7f, 2.6f, share(9));
    const Vec3 from{cos(a) * aura.wide, lerp(aura.from, aura.to, share(11)), sin(a) * aura.wide * 0.7f}, to{cos(b) * aura.wide, lerp(aura.from, aura.to, share(13)), sin(b) * aura.wide * 0.7f};
    const u32 jag = static_cast<u32>(time * 90.0f);
    const Vec3 off{share(17, jag) - 0.5f, share(19, jag) - 0.5f, share(23, jag) - 0.5f};
    Vec3 at = lerp(from, to, t) * (1.0f + 0.5f * t * (1.0f - t)) + off * (0.55f * aura.wide * (0.3f + 4.0f * t * (1.0f - t)));
    at.y = max(at.y, 0.02f);
    return at;
}

void AuraPlayer::lead(ParticleEffects& effects, const Aura& aura, EffectId id, const Transform& place, f32 dt) {
    const bool orbits = aura.led == Aura::Led::Orbit;
    for (u32 e = 0; e < aura.count; ++e) {
        // Trails begin where they belong: these are not made by the emitter, but here
        if (!orbits && effects.particles(id, e).size() < aura.many) {
            m_seed = m_seed * 1664525u + 1013904223u;
            if (static_cast<f32>(m_seed >> 8 & 0xFFFFu) / 65535.0f < aura.often * dt) {
                if (EffectParticle* const born = effects.spawn(id, e, place.translation, {})) born->position = place.transformPoint(ledPlace(aura, *born, m_time));
            }
        }
        const Span<EffectParticle> all = effects.particles(id, e);
        for (u32 k = 0; k < all.size(); ++k) {
            EffectParticle& p = all[k];
            p.velocity = {};
            if (!orbits) {
                p.position = place.transformPoint(ledPlace(aura, p, m_time));
                continue;
            }
            // Those that are there from the beginning are spread around at once
            if (m_since < 0.15f + 2.0f * dt && p.age < 0.2f + 2.0f * dt) p.age = p.lifetime * modulo((static_cast<f32>(k) + static_cast<f32>(e) / static_cast<f32>(aura.count)) / static_cast<f32>(all.size()) + 0.02f, 0.98f);
            // They come and go behind the back; evenly spaced if they are born evenly
            const f32 a = saturate(p.age / max(p.lifetime, 1e-3f)) * kTwoPi;
            p.position = {sin(a) * aura.wide, aura.high * sin(m_time * 1.3f + static_cast<f32>(e) * 1.7f + static_cast<f32>(p.seed >> 24) * 0.02f), cos(a) * aura.wide};
            p.seed = (p.seed & 0xFF000000u) | 0x7FFF7Fu, p.rotation = a; // meshes turn around y, and look out
        }
    }
}

} // namespace nt::characters
