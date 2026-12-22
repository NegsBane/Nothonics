#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/StringView.h>

// Mouth shapes for speech, found from the recording alone, or better from the recording and its text.
//
//   LipSyncTrack track = makeLipSync(samples, 48000, "Follow me to the bridge.");   // once, when cooking
//   f32 weights[kVisemeCount];  track.sample(voiceSeconds, weights);                 // each frame
//   face.setVisemes(weights);
//
// For voices as they arrive (voice chat), LipSyncAnalyzer does the same with a delay of a few hundredths of a second.
namespace nt::animation {

// The usual fifteen shapes, in the usual order: models made for lip sync have a morph target for each.
enum class Viseme : u8 { Silence, PP, FF, TH, DD, KK, CH, SS, NN, RR, AA, E, I, O, U };
inline constexpr u32 kVisemeCount = 15;
StringView visemeName(Viseme viseme); // "sil", "PP", "FF", ...

// Mouth shapes that follow each other: soft where they meet, as lips are.
struct LipSyncTrack {
    struct Key {
        f32 time = 0.0f; // when it starts, seconds
        Viseme viseme = Viseme::Silence;
        f32 strength = 1.0f; // how far the mouth opens: loud vowels more
    };
    Array<Key> keys;     // by time
    f32 duration = 0.0f;

    void sample(f32 time, Span<f32> weights) const; // kVisemeCount of them
};

// The text helps a lot: which sounds come is known then, and only their times are found. English spelling; words in
// slashes give the visemes themselves: "/HH AA L O U/".
LipSyncTrack makeLipSync(Span<const f32> monoSamples, u32 sampleRate, StringView text = {});
void visemesOf(StringView text, Array<Viseme>& out);

// Finds the shape of the moment from the sound as it comes.
class LipSyncAnalyzer {
public:
    explicit LipSyncAnalyzer(u32 sampleRate = 48000);
    void push(Span<const f32> monoSamples);
    Span<const f32> weights() const { return {m_weights, kVisemeCount}; }
    f32 loudness() const { return m_loudness; } // 0 to 1
    void reset();

private:
    void analyze();

    u32 m_rate;
    f32 m_position = 0.0f; // of the next sample of the analysis rate, in input samples
    f32 m_last = 0.0f;
    f32 m_smooth[2] = {};
    Array<f32> m_buffer;   // at the analysis rate
    f32 m_weights[kVisemeCount] = {1.0f};
    f32 m_loudness = 0.0f, m_peak = 0.02f;
};

} // namespace nt::animation
