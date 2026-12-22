#pragma once

#include <Nothonics/Audio/Sound.h>

namespace nt::audio {

// A sound whose samples arrive while it plays: another player's voice, a video, a synthesizer.
//
//   LiveSound radio = LiveSound::create(1, 16000);
//   audio.play(radio.sound(), {.bus = speech});
//   whenever some arrive: radio.push(samples);
//
// It plays silence until there are samples, and again when they run out; it never ends by itself. One voice at a time.
// One thread pushes.
class LiveSound {
public:
    // `latency`: seconds to collect before they are heard, against samples that come late.
    static LiveSound create(u32 channels, u32 sampleRate, f32 latency = 0.08f);

    bool valid() const { return m_sound.valid(); }
    const Sound& sound() const { return m_sound; }
    // Interleaved. False: they were dropped, because too many wait already.
    bool push(Span<const i16> samples);
    bool push(Span<const f32> samples);
    f32 buffered() const; // seconds not heard yet
    u32 gaps() const;     // how often samples ran out

private:
    Sound m_sound;
};

} // namespace nt::audio
