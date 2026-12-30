#include <Nothonics/Packs/Places/Guide.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::packs::places {

using namespace render;

namespace {
constexpr f32 kDay = 26000.0f;     // nits of what glows, to be seen in daylight
constexpr f32 kHigh = 0.34f;       // m over the ground: out of the grass
constexpr f32 kEndHigh = 2.35f;    // of the light over the end: above everybody's head
constexpr f32 kPillar = 90.0f;     // m
constexpr f32 kAsks = 0.35f;       // s until the way is asked for again
constexpr f32 kForever = 1e6f;     // s: these particles are moved by hand and never die by themselves
constexpr f32 kStretch = 20.0f;    // s: a beam is a streak that nearly stands still
enum Part : u32 { Halo, Core, Over, Beam, Parts };

Vec3 flat(Vec3 v) { return {v.x, 0, v.z}; }

// All of it is one effect, whose particles are put where the lights are. Not additive: on snow at noon nothing gets brighter,
// but a color is still seen
EffectDesc trail() {
    EffectDesc effect;
    const auto part = [&](u32 most, f32 size, f32 soft) -> EffectEmitter& {
        EffectEmitter& e = effect.emitters.emplace();
        e.duration = kForever, e.rate = 0.0f, e.capacity = most, e.lifetime = kForever, e.speed = 0.0f, e.gravity = {}, e.scale = 1.0f, e.rotation = 0.0f;
        e.size = size, e.color = {LinearColor{1, 1, 1, 1}, LinearColor{1, 1, 1, 1}}, e.softness = soft, e.additive = false;
        return e;
    };
    part(Guide::kMost, 0.52f, 0.2f), part(Guide::kMost, 0.17f, 0.05f), part(2, 1.0f, 0.2f);
    EffectEmitter& beam = part(2, 1.0f, 1.5f);
    beam.draw = EffectDraw::Streaks, beam.stretch = kStretch;
    return effect;
}
} // namespace

void Guide::create(runtime::Engine& engine) {
    clear();
    m_engine = &engine;
}

void Guide::lead(Vec3 to, f32 reach) { m_to = to, m_reach = reach, m_leads = true, m_far = false, m_due = 0.0f; }
void Guide::point(Vec3 to, f32 reach) { m_to = to, m_reach = reach, m_leads = true, m_far = true, m_due = 0.0f; }
void Guide::end() { m_leads = false; }

void Guide::clear() {
    if (m_engine && !m_engine->headless() && m_effect != kInvalidEffect) m_engine->effects().remove(m_effect);
    m_effect = kInvalidEffect;
    m_lights.clear(), m_way.clear();
    m_leads = false, m_blocked = false, m_end = 0.0f;
}

bool Guide::update(f32 dt, Vec3 feet, Way way, Floor floor) {
    if (!m_engine || (!m_leads && m_lights.empty() && m_end <= 0.0f)) return false;
    m_time += dt;
    bool there = false;
    if (m_leads && length(flat(m_to - feet)) < m_reach) there = true, m_leads = false;
    for (Light& light : m_lights) light.wanted = false;
    if (m_leads && !m_far) {
        if ((m_due -= dt) <= 0.0f || length(flat(feet - m_asked)) > 1.0f) {
            m_due = kAsks, m_asked = feet;
            m_blocked = !way(feet, m_to, m_way);
            m_long = 0.0f;
            for (u32 i = 1; i < m_way.size(); ++i) m_long += length(flat(m_way[i] - m_way[i - 1]));
        }
        // Counted from the end of the way: as somebody walks along it, its lights stay where they are
        f32 toEnd = 0.0f;
        i32 index = 1;
        for (u32 i = m_blocked ? 0 : m_way.size(); i-- > 1;) {
            const Vec3 a = m_way[i], b = m_way[i - 1];
            const f32 piece = length(flat(b - a));
            for (; static_cast<f32>(index) * kApart <= toEnd + piece; ++index) {
                const f32 along = static_cast<f32>(index) * kApart, left = m_long - along;
                if (left > kShows || left < 1.3f) continue; // far away, or right at their feet
                Vec3 at = nt::lerp(a, b, piece > 1e-4f ? (along - toEnd) / piece : 0.0f);
                at.y = floor(at) + kHigh;
                Light* light = nullptr;
                for (Light& one : m_lights) {
                    if (one.index == index && !one.wanted) light = &one;
                }
                // The way has turned: that light goes out, and another one comes where it is now
                if (light && length(light->at - at) > 1.2f) light = nullptr;
                if (!light && m_lights.size() < kMost) light = &m_lights.emplace(), light->index = index, light->at = at;
                if (!light) continue;
                light->wanted = true;
                light->at = nt::lerp(at, light->at, exp(-7.0f * dt));
            }
            toEnd += piece;
        }
    }
    for (Light& light : m_lights) {
        const f32 left = length(flat(light.at - feet)); // near them they go out, and far away they are only guessed
        const f32 full = light.wanted ? smoothstep(1.0f, 2.4f, left) * (1.0f - 0.75f * smoothstep(0.55f * kShows, kShows, left)) : 0.0f;
        light.bright += (full - light.bright) * (1.0f - exp(-(light.wanted ? 5.0f : 8.0f) * dt));
    }
    m_lights.removeIf([](const Light& light) { return !light.wanted && light.bright < 0.02f; });
    m_end += ((m_leads ? 1.0f : 0.0f) - m_end) * (1.0f - exp(-4.0f * dt));
    if (!m_leads && m_end < 0.02f) m_end = 0.0f;
    if (m_leads) {
        m_shown = m_to;
        if (!m_far) m_shown.y = floor(m_to);
    }
    show(dt, feet);
    return there;
}

void Guide::show(f32 dt, Vec3 feet) {
    if (m_engine->headless()) return;
    static_cast<void>(dt);
    ParticleEffects& effects = m_engine->effects();
    if (m_lights.empty() && m_end <= 0.0f) {
        if (m_effect != kInvalidEffect) effects.remove(m_effect), m_effect = kInvalidEffect;
        return;
    }
    if (m_effect == kInvalidEffect || !effects.alive(m_effect)) m_effect = effects.play(trail(), Vec3{});
    // As bright as the day around it needs, and far less at night and under the earth
    const f32 lux = m_engine->renderer().settings.autoExposure ? m_engine->scene().daylight() : 0.0f;
    const f32 nits = kDay * clamp(pow(lux / 90000.0f, 0.6f), 0.022f, 1.0f);
    const LinearColor c = colorFromHex(color), pale{nt::lerp(c.r, 1.0f, 0.55f), nt::lerp(c.g, 1.0f, 0.55f), nt::lerp(c.b, 1.0f, 0.45f), 1};
    u32 used[Parts] = {};
    const auto put = [&](Part part, Vec3 at, Vec3 velocity, f32 size, LinearColor tint, f32 bright, f32 alpha) {
        Span<EffectParticle> all = effects.particles(m_effect, part);
        EffectParticle* const p = used[part] < all.size() ? &all[used[part]] : effects.spawn(m_effect, part, at, velocity);
        ++used[part];
        if (!p) return;
        p->position = at, p->velocity = velocity, p->age = 1.0f, p->scale = size;
        p->tint = {tint.r * bright * nits, tint.g * bright * nits, tint.b * bright * nits, saturate(alpha)};
    };
    for (const Light& light : m_lights) {
        // A swell runs along the way to its end
        const f32 swell = fract(static_cast<f32>(light.index) * kApart / 12.0f + m_time * 0.55f), high = exp(-16.0f * (swell - 0.5f) * (swell - 0.5f));
        const f32 much = light.bright * (0.62f + 0.38f * high);
        const Vec3 at = light.at + Vec3{0, 0.03f * sin(m_time * 1.7f + static_cast<f32>(light.index) * 0.9f), 0};
        put(Halo, at, {}, 0.8f + 0.35f * high, c, nt::lerp(0.42f, 1.1f, snow), nt::lerp(0.75f, 0.9f, snow) * much);
        put(Core, at, {}, 0.9f + 0.45f * high, LinearColor{nt::lerp(pale.r, c.r, snow), nt::lerp(pale.g, 0.8f * c.g, snow), nt::lerp(pale.b, 0.5f * c.b, snow), 1}, nt::lerp(0.8f, 1.9f, snow), much);
    }
    if (m_end > 0.0f) {
        const f32 breath = 0.9f + 0.1f * sin(m_time * 1.9f);
        if (m_far) {
            // Wider from afar, so that it stays a line that one sees, and narrow for who stands before it
            const f32 whole = length(flat(m_shown - feet)), away = min(whole, kSeen), wide = clamp(0.014f * away, 0.9f, 6.0f);
            Vec3 at = feet + flat(m_shown - feet) * (away / max(whole, 0.01f));
            at.y = m_shown.y;
            put(Beam, at + Vec3{0, 0.42f * kPillar, 0}, Vec3{0, kPillar / kStretch, 0}, wide * 1.9f, c, nt::lerp(0.5f, 0.9f, snow), 0.4f * m_end * breath);
            put(Beam, at + Vec3{0, 0.42f * kPillar, 0}, Vec3{0, kPillar / kStretch, 0}, wide * 0.6f, snow > 0.5f ? c : pale, nt::lerp(0.95f, 1.3f, snow), 0.85f * m_end * breath);
            put(Over, at + Vec3{0, 0.6f, 0}, {}, wide * 2.2f, c, 0.35f, 0.4f * m_end * breath);
        } else {
            const Vec3 at = m_shown + Vec3{0, kEndHigh + 0.08f * sin(m_time * 1.3f), 0};
            put(Over, at, {}, 1.15f * breath, c, nt::lerp(0.34f, 0.8f, snow), 0.6f * m_end), put(Over, at, {}, 0.34f, pale, 0.9f, m_end);
            put(Beam, m_shown + Vec3{0, 1.2f, 0}, Vec3{0, 3.0f / kStretch, 0}, 0.5f, c, 0.3f, 0.3f * m_end * breath);
        }
    }
    for (u32 part = 0; part < Parts; ++part) { // lights that went out
        Span<EffectParticle> all = effects.particles(m_effect, part);
        for (u32 i = used[part]; i < all.size(); ++i) all[i].tint.a = 0.0f, all[i].age = 2.0f * kForever;
    }
}

} // namespace nt::packs::places
