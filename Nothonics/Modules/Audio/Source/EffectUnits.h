#pragma once

#include <Nothonics/Audio/Effects.h>
#include <Nothonics/Core/Array.h>

namespace nt::audio {

inline constexpr u32 kMixFrames = 256; // everything is mixed in blocks of this size
inline constexpr u32 kMaxChannels = 8;

enum class EffectKind : u8 { Filter, Reverb, Delay, Compressor, Limiter };

// An effect as the mixer runs it. Created and destroyed on the game's thread.
class EffectUnit {
public:
    explicit EffectUnit(EffectKind kind) : m_kind(kind) {}
    EffectKind kind() const { return m_kind; }
    virtual void set(const void* desc) = 0; // of its kind
    virtual void process(f32* const* channels, u32 channelCount) = 0; // kMixFrames each
    virtual f32 tail() const { return 0.1f; } // seconds it can be silent and still have something to say

    f32 silence = 1e9f; // seconds without input or output; the mixer skips the effect after `tail`

protected:
    ~EffectUnit() = default; // see destroyEffect

private:
    EffectKind m_kind;
};

// `desc` is the one of the kind.
EffectUnit* makeEffect(EffectKind kind, const void* desc, u32 channels, f32 sampleRate);
void destroyEffect(EffectUnit* unit);

struct BiquadCoefficients {
    f32 b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
};
BiquadCoefficients designFilter(const FilterDesc& desc, f32 sampleRate);
struct BiquadState {
    f32 s1 = 0.0f, s2 = 0.0f;
    f32 run(const BiquadCoefficients& c, f32 x) {
        const f32 y = c.b0 * x + s1;
        s1 = c.b1 * x - c.a1 * y + s2;
        s2 = c.b2 * x - c.a2 * y;
        return y;
    }
};

} // namespace nt::audio
