#pragma once

#include <Nothonics/Core/Types.h>
#include <Nothonics/Math/Scalar.h>

// Effects on the sound of a bus. See AudioSystem::addEffect.
namespace nt::audio {

// Loudness: 0 dB is unchanged, -6 dB about half the amplitude.
inline f32 fromDecibels(f32 db) { return db <= -100.0f ? 0.0f : exp(db * 0.115129255f); }
inline f32 toDecibels(f32 gain) { return gain <= 1e-5f ? -100.0f : ln(gain) * 8.6858896f; }

enum class FilterType : u8 { LowPass, HighPass, BandPass, Notch, Peak, LowShelf, HighShelf };

struct FilterDesc {
    FilterType type = FilterType::LowPass;
    f32 frequency = 1000.0f; // Hz
    f32 q = 0.7071f;         // the higher, the narrower; resonance
    f32 gain = 0.0f;         // dB, of Peak and the shelves
};

struct ReverbDesc {
    f32 decay = 1.5f;       // seconds until it is 60 dB quieter
    f32 size = 1.0f;        // of the room: 0.3 (closet) to 2 (cathedral)
    f32 damping = 0.4f;     // 0 to 1: how much faster high tones fade
    f32 preDelay = 0.015f;  // seconds, up to 0.2
    f32 wet = 0.3f;
    f32 dry = 1.0f;         // 0 on a bus that voices send to
};

struct DelayDesc {
    f32 time = 0.35f;     // seconds, up to 2
    f32 feedback = 0.4f;  // 0 to 0.95
    f32 damping = 0.3f;   // each echo is duller than the last
    f32 wet = 0.35f;
    f32 dry = 1.0f;
    bool pingPong = false; // echoes change sides
};

struct CompressorDesc {
    f32 threshold = -18.0f; // dB
    f32 ratio = 4.0f;
    f32 attack = 0.005f;    // seconds
    f32 release = 0.15f;
    f32 makeup = 0.0f;      // dB
};

// Nothing gets louder than the ceiling. It looks ahead, so it delays by 5 ms. The master bus has one at its end.
struct LimiterDesc {
    f32 ceiling = -0.5f; // dB
    f32 release = 0.1f;  // seconds
};

} // namespace nt::audio
