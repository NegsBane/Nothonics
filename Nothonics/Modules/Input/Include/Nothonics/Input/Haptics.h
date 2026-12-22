#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Platform/Gamepad.h>

// Rumble effects with envelopes. Effects on the same gamepad combine (the strongest wins per
// motor); update() sends the result to the hardware only when it changes.
//
//   haptics.play({0.8f, 0.3f, 0.25f});           // a hit: strong, short
//   haptics.play({0.2f, 0.2f, 2.0f, 0.5f, 1.0f}); // an engine: fades in and out
namespace nt::input {

struct HapticEffect {
    f32 lowFrequency = 0.5f;  // 0..1, the heavy motor
    f32 highFrequency = 0.5f; // 0..1, the light motor
    f32 duration = 0.2f;      // seconds; negative: until stopped
    f32 attack = 0.0f;        // seconds to ramp up
    f32 release = 0.0f;       // seconds to fade out at the end
    u8 gamepad = 0xFF;        // 0xFF: every connected gamepad
};

class Haptics {
public:
    using EffectId = u32;

    EffectId play(const HapticEffect& effect);
    void stop(EffectId id);
    void stopAll();
    // Advances the effects and drives the motors. Call once per frame.
    void update(f64 deltaSeconds);

    // A global strength (0..1, for an accessibility or comfort setting); 0 turns rumble off.
    f32 intensity = 1.0f;
    u32 activeEffects() const { return m_effects.size(); }
    // The strength last sent to a gamepad (low, high).
    void currentStrength(u32 gamepad, f32& low, f32& high) const;

private:
    struct Active {
        HapticEffect effect;
        f32 elapsed;
        EffectId id;
    };
    Array<Active> m_effects;
    EffectId m_nextId = 1;
    f32 m_sent[platform::kMaxGamepads][2] = {};
};

} // namespace nt::input
