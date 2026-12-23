#pragma once

// Plays sounds.
//
//   AudioSystem audio;
//   audio.initialize();
//   const BusId effects = audio.createBus("Effects");
//   audio.play(shot, {.bus = effects, .volume = 0.8f, .spatial = true, .position = gun});
//   each frame: audio.setListener({camera.position, camera.velocity, camera.rotation}); audio.update(dt);
//
// Voices (playing sounds) go through buses, which can have effects and go into other buses, up to the master bus.
// Of more voices than can be heard at once, the loudest and most important play; the others go on silently.
//
// The mixer runs on the audio device's thread. Calls only leave it messages, so they never wait. Call from one thread at
// a time. Changes of volume and position are smoothed.

#include <Nothonics/Audio/Effects.h>
#include <Nothonics/Audio/HeadData.h>
#include <Nothonics/Audio/Sound.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Math/Quaternion.h>
#include <Nothonics/Math/Vector.h>

namespace nt::audio {

// A voice's id stays unique after it ends; using it then does nothing.
struct VoiceId {
    u32 index = kMaxU32, generation = 0;
    bool valid() const { return index != kMaxU32; }
    bool operator==(const VoiceId&) const = default;
};
using BusId = u32;
inline constexpr BusId kMasterBus = 0;
inline constexpr BusId kNoBus = kMaxU32;
struct EffectId {
    u32 index = kMaxU32, generation = 0;
    bool valid() const { return index != kMaxU32; }
};

struct AudioSystemDesc {
    bool device = true;     // false: silent, for servers; or for render()
    const char* output = nullptr; // see setOutput
    u32 sampleRate = 48000; // wanted
    u32 channels = 2;       // 2, 4, 6 (5.1) or 8 (7.1)
    u32 maxVoices = 512;    // that play or go on silently
    u32 maxAudible = 64;
};

enum class Falloff : u8 {
    Inverse, // as in nature: half as loud at twice the distance
    Linear,  // down to silence at maxDistance
    None,
};

struct VoiceDesc {
    BusId bus = kMasterBus;
    f32 volume = 1.0f;
    f32 pitch = 1.0f; // speed: 2 is an octave higher
    f32 pan = 0.0f;   // -1 left to 1 right, if not spatial
    bool loop = false;
    i32 priority = 0;    // higher ones are heard first
    f32 fadeIn = 0.0f;   // seconds
    f64 start = 0.0;     // seconds into the sound
    u64 startTime = 0;   // mixer time (AudioSystem::time) to start at, to the sample; 0: at once
    bool paused = false;

    bool spatial = false;
    Vec3 position{};
    Vec3 velocity{}; // for the Doppler effect
    Falloff falloff = Falloff::Inverse;
    f32 minDistance = 1.0f; // full volume up to here; where the source fills its surroundings
    f32 maxDistance = 100.0f; // silent from here
    f32 rolloff = 1.0f;     // of Inverse: how fast it gets quieter
    f32 doppler = 1.0f;     // strength
    // Sources that are louder in one direction: the full cones in radians, and the volume outside
    Vec3 direction{0, 0, -1};
    f32 coneInner = 6.2831853f, coneOuter = 6.2831853f;
    f32 coneVolume = 0.0f;
    // To another bus, such as one with a reverb, besides `bus`
    BusId sendBus = kNoBus;
    f32 send = 0.0f;
};

struct Listener {
    Vec3 position{};
    Vec3 velocity{};
    Quat rotation = Quat::identity(); // looks along -z
};

// One of several takes, never the same twice in a row, each a little different: footsteps, shots, hits.
struct SoundEvent {
    Array<Sound> sounds;
    f32 volumeLow = 1.0f, volumeHigh = 1.0f; // multiply the volume
    f32 pitchLow = 1.0f, pitchHigh = 1.0f;
    f32 cooldown = 0.0f;    // seconds before it can play again
    u32 maxPlaying = 0;     // the oldest one fades out for the next; 0: any number
    VoiceDesc voice;        // what all have in common

private:
    friend class AudioSystem;
    u32 m_last = kMaxU32;
    f64 m_lastTime = -1e9;
    Array<VoiceId> m_playing;
};

struct AudioStats {
    u32 voices = 0;
    u32 audible = 0;
    f32 load = 0.0f; // part of the time that the mixer needs
    u32 streamGaps = 0; // blocks that did not arrive in time
    u64 time = 0;
};

struct VoiceInfo {
    VoiceId voice;
    BusId bus = kMasterBus;
    f64 position = 0.0, length = 0.0; // seconds
    f32 loudness = 0.0f;              // with its bus; 0: not heard
    bool spatial = false;
    bool loop = false;
};

class AudioSystem {
public:
    AudioSystem();
    ~AudioSystem();
    AudioSystem(const AudioSystem&) = delete;
    AudioSystem& operator=(const AudioSystem&) = delete;

    // Works without an output device too, silently. False only for impossible settings.
    bool initialize(const AudioSystemDesc& desc = {});
    void shutdown();
    // Once per frame, with real time.
    void update(f64 deltaSeconds);
    bool hasDevice() const; // sound can be heard
    // Moves to another device while everything plays on: an id from platform::audioOutputs, or null for the default one,
    // also when that changes. While a chosen device is not there, the default one plays. False if there is none.
    bool setOutput(const char* device);
    StringView output() const; // empty: the default one
    u32 sampleRate() const;
    u32 channels() const;

    // --- Voices -----------------------------------------------------------------------------------------------------
    // Invalid when there is no voice left, or no sound.
    VoiceId play(const Sound& sound, const VoiceDesc& desc = {});
    VoiceId play(SoundEvent& event); // as event.voice says
    VoiceId playAt(SoundEvent& event, Vec3 position, Vec3 velocity = {});
    void stop(VoiceId voice, f32 fadeSeconds = 0.01f);
    void stopAll(f32 fadeSeconds = 0.05f);
    bool isPlaying(VoiceId voice) const; // also while paused
    void setVolume(VoiceId voice, f32 volume, f32 fadeSeconds = 0.0f);
    void setPitch(VoiceId voice, f32 pitch);
    void setPan(VoiceId voice, f32 pan);
    void setPaused(VoiceId voice, bool paused);
    void setPosition(VoiceId voice, Vec3 position, Vec3 velocity = {}, Vec3 direction = {0, 0, -1});
    void setOcclusion(VoiceId voice, f32 amount); // 0: in sight, 1: behind a wall: quieter and duller
    void setSend(VoiceId voice, f32 amount);
    void seek(VoiceId voice, f64 seconds);
    f64 position(VoiceId voice) const; // seconds into the sound

    void setListener(const Listener& listener);
    // Moves the listener and all voices by -offset, unheard: for worlds that move back to the origin.
    void shiftOrigin(Vec3 offset);
    // For headphones, spatial voices reach each ear at its own time and through the head's shadow. Two channels only.
    void setHeadphones(bool headphones);
    // Real ears instead of a ball with two holes. Invalid data goes back to that.
    void setHeadData(const HeadData& head);

    // --- Buses ------------------------------------------------------------------------------------------------------
    // The parent comes first; up to 32.
    BusId createBus(StringView name, BusId parent = kMasterBus);
    BusId findBus(StringView name) const; // kNoBus
    u32 busCount() const;
    StringView busName(BusId bus) const;
    void setBusVolume(BusId bus, f32 volume, f32 fadeSeconds = 0.02f);
    f32 busVolume(BusId bus) const;
    void setBusMuted(BusId bus, bool muted);
    void setBusPaused(BusId bus, bool paused); // its voices, and those of the buses that go into it
    f32 busPeak(BusId bus) const;              // of the last moments, for meters
    // While `by` is louder than the threshold, `bus` gets quieter: music under speech. One per bus; depth 0 dB ends it.
    void duck(BusId bus, BusId by, f32 depthDecibels = -10.0f, f32 thresholdDecibels = -35.0f, f32 attack = 0.08f, f32 release = 0.5f);

    // Up to 8 for each bus, in the order they are added.
    EffectId addEffect(BusId bus, const FilterDesc& desc);
    EffectId addEffect(BusId bus, const ReverbDesc& desc);
    EffectId addEffect(BusId bus, const DelayDesc& desc);
    EffectId addEffect(BusId bus, const CompressorDesc& desc);
    EffectId addEffect(BusId bus, const LimiterDesc& desc);
    // The desc of its own kind.
    void setEffect(EffectId effect, const FilterDesc& desc);
    void setEffect(EffectId effect, const ReverbDesc& desc);
    void setEffect(EffectId effect, const DelayDesc& desc);
    void setEffect(EffectId effect, const CompressorDesc& desc);
    void setEffect(EffectId effect, const LimiterDesc& desc);
    void removeEffect(EffectId effect);

    // --- Mixer ------------------------------------------------------------------------------------------------------
    u64 time() const; // samples mixed so far
    AudioStats stats() const;
    void listVoices(Array<VoiceInfo>& voices) const;
    // Without a device: the next samples, interleaved, as a device would get them. For tests and for recording.
    void render(f32* samples, u32 frames);
    // Between calls of render() that are faster than reality: waits until sounds that are read from files are ahead again, so
    // that none has gaps.
    void waitForStreams();

private:
    struct Impl;
    UniquePtr<Impl> m;
};

} // namespace nt::audio
