#pragma once

#include <Nothonics/Audio/AudioSystem.h>

namespace nt::audio {

// Music in layers that play together and can be faded one by one: calm strings always, drums when it gets dangerous.
struct Track {
    Array<Sound> layers; // of equal length
    f32 volume = 1.0f;
    f32 beatsPerMinute = 0.0f; // for changes on the beat; 0: unknown
    u32 beatsPerBar = 4;
    bool loop = true;
};

enum class MusicChange : u8 { Now, NextBeat, NextBar }; // of the track that is playing

// Plays one track at a time and crossfades to the next. The tracks can go away once they play.
class MusicPlayer {
public:
    explicit MusicPlayer(AudioSystem& audio, BusId bus = kMasterBus) : m_audio(audio), m_bus(bus) {}

    void play(const Track& track, f32 fadeSeconds = 2.0f, MusicChange change = MusicChange::Now);
    void stop(f32 fadeSeconds = 2.0f);
    // All layers but the first start silent.
    void setLayer(u32 layer, f32 volume, f32 fadeSeconds = 1.0f);
    void setPaused(bool paused);
    // Once per frame.
    void update();
    bool playing() const { return !m_layers.empty(); }
    // Beats since the track began
    f64 beat() const;

private:
    struct Layer {
        VoiceId voice;
        f32 volume = 0.0f;
    };
    u64 nextChange(MusicChange change) const;

    AudioSystem& m_audio;
    BusId m_bus;
    Array<Layer> m_layers;
    f32 m_volume = 1.0f;
    u64 m_start = 0; // mixer time
    f32 m_beatsPerMinute = 0.0f;
    u32 m_beatsPerBar = 4;
    // A track that has started but not yet replaced the last one
    Array<VoiceId> m_leaving;
    u64 m_leaveAt = 0;
    f32 m_leaveFade = 0.0f;
};

} // namespace nt::audio
