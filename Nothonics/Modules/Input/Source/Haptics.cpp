#include <Nothonics/Input/Haptics.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::input {

Haptics::EffectId Haptics::play(const HapticEffect& effect) {
    const EffectId id = m_nextId++;
    m_effects.push(Active{effect, 0.0f, id});
    return id;
}

void Haptics::stop(EffectId id) {
    for (u32 i = 0; i < m_effects.size(); ++i) {
        if (m_effects[i].id == id) {
            m_effects[i] = m_effects.back();
            m_effects.pop();
            return;
        }
    }
}

void Haptics::stopAll() {
    m_effects.clear();
    for (u32 g = 0; g < platform::kMaxGamepads; ++g) {
        if (m_sent[g][0] > 0 || m_sent[g][1] > 0) {
            platform::setGamepadRumble(g, 0, 0);
            m_sent[g][0] = m_sent[g][1] = 0;
        }
    }
}

void Haptics::update(f64 deltaSeconds) {
    f32 strength[platform::kMaxGamepads][2] = {};
    for (u32 i = 0; i < m_effects.size();) {
        Active& active = m_effects[i];
        active.elapsed += static_cast<f32>(deltaSeconds);
        const HapticEffect& e = active.effect;
        if (e.duration >= 0 && active.elapsed >= e.duration) {
            m_effects[i] = m_effects.back();
            m_effects.pop();
            continue;
        }
        // Envelope: ramp up over `attack`, fade over the last `release` seconds.
        f32 envelope = e.attack > 0 ? min(active.elapsed / e.attack, 1.0f) : 1.0f;
        if (e.release > 0 && e.duration >= 0) envelope = min(envelope, max((e.duration - active.elapsed) / e.release, 0.0f));
        for (u32 g = 0; g < platform::kMaxGamepads; ++g) {
            if (e.gamepad != 0xFF && e.gamepad != g) continue;
            strength[g][0] = max(strength[g][0], e.lowFrequency * envelope);
            strength[g][1] = max(strength[g][1], e.highFrequency * envelope);
        }
        ++i;
    }
    const f32 scale = saturate(intensity);
    for (u32 g = 0; g < platform::kMaxGamepads; ++g) {
        const f32 low = saturate(strength[g][0] * scale);
        const f32 high = saturate(strength[g][1] * scale);
        if (abs(low - m_sent[g][0]) > 1e-3f || abs(high - m_sent[g][1]) > 1e-3f) {
            platform::setGamepadRumble(g, low, high);
            m_sent[g][0] = low;
            m_sent[g][1] = high;
        }
    }
}

void Haptics::currentStrength(u32 gamepad, f32& low, f32& high) const {
    low = gamepad < platform::kMaxGamepads ? m_sent[gamepad][0] : 0;
    high = gamepad < platform::kMaxGamepads ? m_sent[gamepad][1] : 0;
}

} // namespace nt::input
