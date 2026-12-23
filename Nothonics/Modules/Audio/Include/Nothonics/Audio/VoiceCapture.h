#pragma once

#include <Nothonics/Audio/LiveSound.h>
#include <Nothonics/Core/UniquePtr.h>

namespace nt::audio {

struct VoiceCaptureDesc {
    const char* device = nullptr; // an id from platform::audioInputs; null: the default one
    u32 sampleRate = 16000;       // enough for speech; up to 48000
    // Silent parts are left out: below this loudness, and longer than `hold` seconds. -100: never
    f32 gateDecibels = -45.0f;
    f32 hold = 0.35f;
    bool automaticGain = true; // quiet voices become louder, slowly
};

// The player's voice from the microphone, in packets of 20 ms for the network.
//
//   VoiceCapture capture;
//   capture.open();
//   each frame: capture.update(); while (capture.nextPacket(packet)) send(packet);
//   there:      playVoicePacket(packet, live);
//
// A packet stands alone, so lost ones do no harm; about 60 kbit/s at 16000 Hz while someone speaks.
class VoiceCapture {
public:
    VoiceCapture();
    ~VoiceCapture();

    bool open(const VoiceCaptureDesc& desc = {}); // see platform::AudioInput::open
    void close();
    bool isOpen() const;
    bool refused() const;
    // Takes what the device recorded. Call it once per frame.
    void update();
    // Samples from elsewhere, one channel at the rate of the desc; open() without a device: feed only.
    void feed(Span<const f32> samples);
    bool openWithoutDevice(const VoiceCaptureDesc& desc = {});

    f32 level() const;     // peak of the last moments before any gain, for a meter
    bool speaking() const; // the gate is open
    u32 sampleRate() const;
    bool nextPacket(Array<u8>& packet);

private:
    struct Impl;
    UniquePtr<Impl> m;
};

// Unpacks a packet of any origin; false if it is damaged or of another rate than the sound.
bool playVoicePacket(Span<const u8> packet, LiveSound& to);
u32 voicePacketRate(Span<const u8> packet); // samples per second, for LiveSound::create; 0: it is damaged

} // namespace nt::audio
