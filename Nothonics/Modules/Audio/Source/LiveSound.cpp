#include "SoundData.h"

#include <Nothonics/Audio/LiveSound.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::audio {

// Frames count on from the start; the ring holds the last ones. The mixer publishes what it has read, the pusher what it
// has written.
LiveSound LiveSound::create(u32 channels, u32 sampleRate, f32 latency) {
    NT_ASSERT((channels == 1 || channels == 2) && sampleRate >= 1000);
    LiveSound live;
    live.m_sound = Sound::makeLive(channels, sampleRate, static_cast<u32>(clamp(latency, 0.0f, 1.0f) * static_cast<f32>(sampleRate)));
    return live;
}

bool LiveSound::push(Span<const i16> samples) {
    if (!valid()) return false;
    const Sound::Data& d = *m_sound.data();
    const u32 channels = d.info.channels, ring = d.samples.size() / channels;
    const u64 read = d.liveRead.load(MemoryOrder::Acquire), before = d.liveWritten.load(MemoryOrder::Relaxed);
    u32 frames = static_cast<u32>(samples.size() / channels);
    u64 at = before;
    i16* to = const_cast<i16*>(d.samples.data()); // the ring is all that changes
    if (at <= read + (at > 0 ? d.liveLatency / 8 : 0)) { // the start, or they ran out: collect some again
        const u64 next = read + d.liveLatency;
        for (u64 i = max(at, next > ring ? next - ring : 0); i < next; ++i) zeroMemory(to + i % ring * channels, sizeof(i16) * channels);
        at = max(at, next);
    } else if (at - read > d.liveLatency * 3u + ring / 8) {
        return false;
    }
    frames = min(frames, static_cast<u32>(ring - min<u64>(at - read, ring)));
    for (u32 i = 0; i < frames; ++i) copyMemory(to + (at + i) % ring * channels, samples.data() + static_cast<usize>(i) * channels, sizeof(i16) * channels);
    d.liveWritten.store(at + frames, MemoryOrder::Release);
    return true;
}

bool LiveSound::push(Span<const f32> samples) {
    Array<i16> converted;
    converted.resize(static_cast<u32>(samples.size()));
    for (u32 i = 0; i < converted.size(); ++i) converted[i] = static_cast<i16>(roundEven(clamp(samples[i], -1.0f, 1.0f) * 32767.0f));
    return push(Span<const i16>(converted.data(), converted.size()));
}

f32 LiveSound::buffered() const {
    if (!valid()) return 0.0f;
    const Sound::Data& d = *m_sound.data();
    const u64 read = d.liveRead.load(MemoryOrder::Acquire), written = d.liveWritten.load(MemoryOrder::Relaxed);
    return written > read ? static_cast<f32>(written - read) / static_cast<f32>(d.info.sampleRate) : 0.0f;
}
u32 LiveSound::gaps() const { return valid() ? m_sound.data()->liveGaps.load(MemoryOrder::Relaxed) : 0; }

} // namespace nt::audio
