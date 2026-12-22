#pragma once

#include "EffectUnits.h"
#include "SoundData.h"

#include <Nothonics/Audio/AudioSystem.h>
#include <Nothonics/Audio/HeadData.h>
#include <Nothonics/Platform/Thread.h>

namespace nt::audio {

inline constexpr u32 kMaxBuses = 32;
inline constexpr u32 kMaxBusEffects = 8;

// One thread pushes, one takes; neither waits.
template <typename T, u32 kCapacity>
class SpscQueue {
    static_assert((kCapacity & (kCapacity - 1)) == 0);

public:
    bool push(const T& value) {
        const u32 write = m_write.load(MemoryOrder::Relaxed);
        if (write - m_read.load(MemoryOrder::Acquire) == kCapacity) return false;
        m_items[write % kCapacity] = value;
        m_write.store(write + 1, MemoryOrder::Release);
        return true;
    }
    bool pop(T& value) {
        const u32 read = m_read.load(MemoryOrder::Relaxed);
        if (read == m_write.load(MemoryOrder::Acquire)) return false;
        value = m_items[read % kCapacity];
        m_read.store(read + 1, MemoryOrder::Release);
        return true;
    }

private:
    T m_items[kCapacity];
    alignas(64) Atomic<u32> m_write{0};
    alignas(64) Atomic<u32> m_read{0};
};

struct Command {
    enum class Type : u8 {
        Start, Stop, StopAll, Volume, Pitch, Pan, Pause, Position, Occlusion, Send, Seek, SetListener, ShiftOrigin, Headphones, Head,
        CreateBus, BusVolume, BusPause, Duck, AddEffect, SetEffect, RemoveEffect,
    };
    Type type = Type::Start;
    EffectKind kind = EffectKind::Filter;
    u32 index = 0, generation = 0;
    u32 other = 0;
    f32 values[10] = {}; // also effect descs
    EffectUnit* effect = nullptr;
    const HeadData* head = nullptr; // at the mixer's rate; stays until the end
};

// Unpacked blocks of a sound that is not plain samples. Sounds in memory are unpacked by the mixer when it needs them.
// For those in files a thread stays ahead of it.
struct BlockCache {
    static constexpr u32 kMemorySlots = 3, kStreamSlots = 8;
    struct Slot {
        Atomic<u32> tag{kMaxU32}; // the block; for streams its place in the order in which they play
        Array<i16> samples;
    };
    Slot slots[kStreamSlots];
    u32 slotCount = 0;
    Array<u8> scratch;
    // Streams
    platform::File file;
    Atomic<u32> wanted{0}; // the first place still needed
    Atomic<u32> jumps{0}, jumpsSeen{0}; // after a seek nothing is read until the thread knows
};

// How a sound's frames follow each other when it loops: "places" count on through the repeats.
struct PlayOrder {
    u64 frames = 0, loopStart = 0, loopEnd = 0;
    bool loop = false;

    PlayOrder() = default;
    PlayOrder(const SoundInfo& info, bool loops) : frames(info.frames), loopStart(info.loopStart), loopEnd(info.loopEnd), loop(loops) {}
    // Not past the end
    u64 frameAt(u64 place) const { return !loop || place < loopEnd ? place : loopStart + (place - loopEnd) % (loopEnd - loopStart); }
    u32 blockPlaceAt(u64 place) const {
        if (!loop || place < loopEnd) return static_cast<u32>(place / kBlockFrames);
        const u64 passes = (place - loopEnd) / (loopEnd - loopStart), first = loopStart / kBlockFrames, last = (loopEnd - 1) / kBlockFrames;
        return static_cast<u32>(last + 1 + passes * (last - first + 1) + frameAt(place) / kBlockFrames - first);
    }
    // kMaxU32: after the end
    u32 blockAt(u32 blockPlace) const {
        const u64 last = ((loop ? loopEnd : frames) - 1) / kBlockFrames;
        if (blockPlace <= last) return blockPlace;
        if (!loop) return kMaxU32;
        const u64 first = loopStart / kBlockFrames;
        return static_cast<u32>(first + (blockPlace - last - 1) % (last - first + 1));
    }
};
// Unpacks what a stream needs next, up to `most` blocks. On its thread.
void fillStream(const Sound::Data& data, const PlayOrder& order, BlockCache& cache, u32 most = BlockCache::kStreamSlots);

struct Voice {
    // Written by the game's thread while the voice is free
    Sound sound;
    VoiceDesc desc;
    BlockCache* cache = nullptr; // not for plain samples
    u32 generation = 0;

    // The mixer's
    bool active = false, stopping = false, fresh = true; // fresh: nothing heard yet
    PlayOrder order;
    u64 place = 0;
    f64 part = 0.0; // between frames
    f32 ratio = 0.0f; // frames per sample of the last block
    f32 fade = 1.0f, fadeStep = 0.0f; // in and out; the step is per block
    f32 volume = 1.0f, volumeStep = 0.0f; // toward desc.volume
    bool sounding = false; // the last block was not silent
    f32 occlusion = 0.0f, wantedOcclusion = 0.0f;
    f32 gains[2][kMaxChannels] = {}; // of the last block
    f32 sendGains[kMaxChannels] = {};
    BiquadCoefficients muffle;
    BiquadState muffleState[2];
    bool muffled = false;
    // Headphones: the last samples, and for each ear how far back and through which filter it hears them
    static constexpr u32 kHistory = 128;
    f32 history[kHistory] = {};
    struct Ear {
        f32 delay = 0.0f, gain = 0.0f, b0 = 1.0f, b1 = 0.0f, a1 = 0.0f;
        f32 in = 0.0f, out = 0.0f;
    } ears[2];
    bool binaural = false;
    // With measured data: what the last block used, taps from the last to the first, and the end of what reached the ears
    bool measured = false;
    f32 headTaps[2][HeadData::kTaps] = {};
    f32 headTail[2][HeadData::kTaps] = {};

    // For this block
    f32 gain = 0.0f;  // of volume, fades, distance and cone
    f32 speed = 1.0f; // Doppler
    f32 spread = 0.0f;
    Vec3 local{};     // direction from the listener
    f32 distance = 0.0f;

    // For the game
    Atomic<f64> seconds{0.0};
    Atomic<f32> loudness{0.0f};
};

struct Bus {
    bool used = false, paused = false;
    u32 parent = 0;
    f32 gain = 1.0f, gainTarget = 1.0f, gainStep = 0.0f; // the step is per block
    f32 applied = 1.0f; // with ducking, at the end of the last block
    // Ducking
    u32 duckedBy = kNoBus;
    f32 duckDepth = 1.0f, duckThreshold = 1.0f, duckAttack = 1.0f, duckRelease = 1.0f, duckGain = 1.0f;
    EffectUnit* effects[kMaxBusEffects] = {};
    f32* channels[kMaxChannels] = {};
    bool heard = false; // something was mixed into it
    f32 level = 0.0f;   // peak of the last block, before the volume
    bool pausedNow = false; // with its parents
    f32 gainNow = 1.0f;
    Atomic<f32> peak{0.0f};
};

struct Resampler {
    // Windowed sinc filters for steps between frames, for several ratios: higher ones need a lower cutoff.
    static constexpr u32 kTaps = 16, kPhases = 256, kFilters = 8;
    static constexpr u32 kBefore = kTaps / 2 - 1; // taps before the position
    Array<f32> table; // [filter][phase, one more][tap]
    void initialize();
    const f32* filterFor(f32 ratio) const;
};

// Everything on the mixer's side.
class Mixer {
public:
    void initialize(u32 sampleRate, u32 channels, u32 maxVoices, u32 maxAudible);
    // On the device's thread, or on whichever drives it; one at a time.
    void render(f32* out, u32 frames);

    u32 sampleRate = 48000;
    u32 channels = 2;
    u32 maxAudible = 64;
    Array<UniquePtr<Voice>> voices;
    SpscQueue<Command, 4096> commands;
    SpscQueue<u32, 4096> finished; // voices
    SpscQueue<EffectUnit*, 1024> removedEffects;
    Bus buses[kMaxBuses];
    Atomic<u64> time{0};
    Atomic<u32> playingCount{0}, audibleCount{0}, streamGaps{0};
    Atomic<f32> load{0.0f};

private:
    struct Candidate {
        u32 voice;
        i32 priority;
        f32 loudness;
    };
    void mixBlock();
    void execute(const Command& command);
    void prepareVoice(Voice& v);
    void mixVoice(Voice& v, bool audible);
    void mixBinaural(Voice& v, const f32* samples, f32 gain, f32* const* out);
    void mixMeasured(Voice& v, const f32* samples, f32 gain, f32* const* out);
    void fetch(Voice& v, i64 from, u32 count, f32* const* out);
    bool advance(Voice& v, f64 frames); // false: at the end
    void finish(Voice& v);
    void processBus(Bus& bus);
    void pan(Vec3 local, f32 spread, f32* gains) const;
    Voice* find(const Command& command);

    Resampler m_resampler;
    Listener m_listener;
    bool m_headphones = false;
    const HeadData* m_head = nullptr;
    Array<f32> m_busMemory;
    Array<Candidate> m_candidates;
    static constexpr u32 kMaxRatio = 16;
    f32 m_source[2][kMixFrames * kMaxRatio + 2 * Resampler::kTaps + 4];
    f32 m_block[kMixFrames * kMaxChannels] = {};
    u32 m_left = 0; // frames of m_block not handed out yet
};

} // namespace nt::audio
