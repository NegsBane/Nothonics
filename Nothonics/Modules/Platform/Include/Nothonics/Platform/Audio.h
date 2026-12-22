#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/String.h>

// The audio output device: a callback fills interleaved 32-bit float samples (-1..1) whenever the
// device needs more. The Audio module's mixer sits on top of this.
//
// Windows: WASAPI shared mode, event driven, on a dedicated high-priority ("Pro Audio") thread;
// the callback runs on that thread. If the device disappears (headphones unplugged) the stream
// moves to the new default device.
// The Web: an AudioWorklet plays blocks that the callback renders on the main thread during
// pumpEvents (about 100 ms ahead). Browsers start audio only after the user interacts with the
// page; until then the device is open but silent.
namespace nt::platform {

using AudioCallback = void (*)(f32* samples, u32 frames, u32 channels, void* user);

struct AudioDesc {
    u32 sampleRate = 48000;  // requested; the system resamples if the device differs
    u32 channels = 2;        // 1 (mono), 2 (stereo), 4, 6 (5.1) or 8 (7.1)
    const char* device = nullptr; // an id from audioOutputs; null: the default device, also when that changes
    u32 latencyFrames = 0;   // buffer size hint; 0: about 20 ms (Windows) / 100 ms (the Web)
    AudioCallback callback = nullptr;
    void* user = nullptr;
};

struct AudioFormat {
    u32 sampleRate = 0;
    u32 channels = 0;
};

class AudioDevice {
public:
    AudioDevice() = default;
    ~AudioDevice() { close(); }
    AudioDevice(const AudioDevice&) = delete;
    AudioDevice& operator=(const AudioDevice&) = delete;

    // Opens the default output device and starts calling the callback. Returns false if there is
    // no output device or it cannot play the format.
    bool open(const AudioDesc& desc);
    void close();
    bool isOpen() const { return m_state != nullptr; }
    AudioFormat format() const;
    // Total frames delivered to the device so far (for diagnostics and tests).
    u64 framesRendered() const;

private:
    void* m_state = nullptr;
};

struct AudioDeviceInfo {
    String id;   // keep it to find the device again
    String name; // for people. The Web: empty until the user has allowed recording
    bool isDefault = false;
};

// The connected devices, for a settings page. The Web: they arrive a moment after the first call.
void audioOutputs(Array<AudioDeviceInfo>& devices);
void audioInputs(Array<AudioDeviceInfo>& devices);

// --- Recording -------------------------------------------------------------------------------

// Windows: called on a thread of its own. The Web: during pumpEvents.
using AudioInputCallback = void (*)(const f32* samples, u32 frames, u32 channels, void* user);

struct AudioInputDesc {
    u32 sampleRate = 48000;
    u32 channels = 1;
    const char* device = nullptr; // an id from audioInputs; null: the default one
    AudioInputCallback callback = nullptr;
    void* user = nullptr;
};

// A microphone or line input. Open it only while it is needed: the system shows that someone listens.
class AudioInput {
public:
    AudioInput() = default;
    ~AudioInput() { close(); }
    AudioInput(const AudioInput&) = delete;
    AudioInput& operator=(const AudioInput&) = delete;

    // False if there is no such device or Windows' privacy settings forbid it. The Web: the browser asks the user
    // first; until they agree nothing arrives.
    bool open(const AudioInputDesc& desc);
    void close();
    bool isOpen() const { return m_state != nullptr; }
    bool refused() const; // the Web: the user said no, or there is no microphone
    AudioFormat format() const;
    u64 framesRecorded() const;

private:
    void* m_state = nullptr;
};

} // namespace nt::platform
