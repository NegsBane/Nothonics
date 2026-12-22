#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/String.h>

// Sounds: samples to play, from .wav, .ogg (Vorbis) and .mp3 files or, a fifth of the size of the first, from .qoa files
// ("Quite OK Audio": 3.2 bits per sample, cheap enough to unpack while playing). Vorbis and MP3 take too long for that:
// they are unpacked when they are loaded. NtCook makes QOA files of all of them.

namespace nt::asset {
class AssetManager;
}

namespace nt::audio {

struct SoundInfo {
    u32 sampleRate = 0;
    u32 channels = 0; // 1 or 2; files with more are mixed down
    u64 frames = 0;   // samples per channel
    // What repeats when it plays in a loop. WAV files can say so; otherwise everything.
    u64 loopStart = 0, loopEnd = 0;

    f64 seconds() const { return sampleRate > 0 ? static_cast<f64>(frames) / static_cast<f64>(sampleRate) : 0.0; }
};

// Shared and unchanging: copies are cheap, and what plays keeps its samples. Any thread can use one.
class Sound {
public:
    Sound() = default;
    Sound(const Sound& other);
    Sound(Sound&& other) noexcept : m_data(other.m_data) { other.m_data = nullptr; }
    Sound& operator=(Sound other) noexcept {
        Data* mine = m_data;
        m_data = other.m_data;
        other.m_data = mine;
        return *this;
    }
    ~Sound();

    // From a file in memory. QOA stays compressed. Vorbis files repeat as their comments LOOPSTART and LOOPLENGTH or
    // LOOPEND say.
    static bool load(Span<const u8> file, Sound& out, String* error = nullptr);
    // Reads the file bit by bit while it plays: for music and long speech. (On the Web, and
    // for Vorbis and MP3: loads all of it.)
    static bool openStream(const char* path, Sound& out, String* error = nullptr);
    // Interleaved, one or two channels.
    static Sound fromSamples(Span<const i16> samples, u32 channels, u32 sampleRate);
    static Sound fromSamples(Span<const f32> samples, u32 channels, u32 sampleRate);

    bool valid() const { return m_data != nullptr; }
    explicit operator bool() const { return valid(); }
    bool streams() const;
    const SoundInfo& info() const; // valid ones only
    u64 memoryUse() const;
    // Unpacks everything.
    bool decode(Array<i16>& samples) const;
    // The same samples with other loop points, in frames.
    Sound withLoop(u64 start, u64 end) const;

    struct Data; // see SoundData.h
    const Data* data() const { return m_data; }

private:
    friend class LiveSound;
    static Sound makeLive(u32 channels, u32 sampleRate, u32 latencyFrames);
    Data* m_data = nullptr;
};

// 16-bit PCM
void encodeWav(Span<const i16> samples, u32 channels, u32 sampleRate, Array<u8>& file);
// Up to 8 channels
void encodeQoa(Span<const i16> samples, u32 channels, u32 sampleRate, Array<u8>& file);
// Any sound as a QOA file that keeps its loop.
bool compressSound(const Sound& sound, Array<u8>& file);
bool isSoundFile(Span<const u8> file); // a kind that load() knows

// Lets the manager load Sound from all these files, whatever the name says.
void registerLoaders(asset::AssetManager& assets);

} // namespace nt::audio
