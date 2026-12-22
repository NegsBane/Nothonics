#pragma once

#include <Nothonics/Audio/AudioSystem.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Scalar.h>

// Sounds for the tests, and ways to look at the result.
namespace nt::audio::test {

inline Array<f32> sine(f32 frequency, f32 seconds, u32 rate = 48000, f32 amplitude = 0.5f) {
    Array<f32> samples;
    samples.resize(static_cast<u32>(seconds * static_cast<f32>(rate)));
    for (u32 i = 0; i < samples.size(); ++i) samples[i] = amplitude * static_cast<f32>(sin(kTwoPiF64 * static_cast<f64>(frequency) * i / rate));
    return samples;
}
inline Array<f32> noise(f32 seconds, u32 rate = 48000, f32 amplitude = 0.3f) {
    Array<f32> samples;
    samples.resize(static_cast<u32>(seconds * static_cast<f32>(rate)));
    Pcg32 random{7};
    for (f32& s : samples) s = amplitude * (static_cast<f32>(random.nextU32() >> 8) / 8388608.0f - 1.0f);
    return samples;
}
inline Sound mono(const Array<f32>& samples, u32 rate = 48000) { return Sound::fromSamples(Span<const f32>(samples.data(), samples.size()), 1, rate); }

// What one channel plays.
struct Recording {
    u32 channels = 2;
    Array<f32> samples; // interleaved

    u32 frames() const { return samples.size() / channels; }
    f32 at(u32 frame, u32 channel) const { return samples[frame * channels + channel]; }
    f32 rms(u32 channel, u32 from, u32 to) const {
        f64 sum = 0.0;
        for (u32 i = from; i < to; ++i) sum += static_cast<f64>(at(i, channel)) * static_cast<f64>(at(i, channel));
        return static_cast<f32>(sqrt(sum / max(to - from, 1u)));
    }
    f32 peak(u32 channel, u32 from, u32 to) const {
        f32 most = 0.0f;
        for (u32 i = from; i < to; ++i) most = max(most, abs(at(i, channel)));
        return most;
    }
    // Amplitude of a tone, and of everything that is not this tone. A Hann window keeps tones apart.
    f32 tone(u32 channel, f32 frequency, u32 rate, u32 from, u32 to, f32* rest = nullptr) const {
        f64 re = 0.0, im = 0.0, weight = 0.0;
        const f64 w = kTwoPiF64 * static_cast<f64>(frequency) / rate;
        const auto window = [&](u32 i) { return 0.5 - 0.5 * cos(kTwoPiF64 * (i - from + 0.5) / (to - from)); };
        for (u32 i = from; i < to; ++i) {
            const f64 h = window(i), x = h * static_cast<f64>(at(i, channel));
            re += x * cos(w * i);
            im += x * sin(w * i);
            weight += h;
        }
        re *= 2.0 / weight;
        im *= 2.0 / weight;
        if (rest) {
            f64 sum = 0.0;
            for (u32 i = from; i < to; ++i) {
                const f64 off = static_cast<f64>(at(i, channel)) - re * cos(w * i) - im * sin(w * i);
                sum += window(i) * off * off;
            }
            *rest = static_cast<f32>(sqrt(2.0 * sum / weight));
        }
        return static_cast<f32>(sqrt(re * re + im * im));
    }
};

inline void record(AudioSystem& audio, Recording& out, f32 seconds) {
    out.channels = audio.channels();
    const u32 frames = static_cast<u32>(seconds * static_cast<f32>(audio.sampleRate())), before = out.samples.size();
    out.samples.resize(before + frames * out.channels);
    audio.render(out.samples.data() + before, frames);
}
inline Recording record(AudioSystem& audio, f32 seconds) {
    Recording out;
    record(audio, out, seconds);
    return out;
}

inline constexpr u32 kLatency = 239; // of the limiter on the master bus, at 48000 Hz

} // namespace nt::audio::test
