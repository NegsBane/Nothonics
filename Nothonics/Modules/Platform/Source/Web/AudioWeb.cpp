// Audio on the Web: an AudioWorklet (Features/50-audio.js) plays blocks rendered here, on the main
// thread, during pumpEvents. The loader reports how many frames it needs to stay ~100 ms ahead.

#include "../PlatformInternal.h"
#include "WebImports.h"

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Array.h>
#include <Nothonics/Platform/Audio.h>

extern "C" {
// Creates an AudioContext and worklet. Returns a handle > 0 (0: Web Audio unavailable) and writes
// the context's sample rate.
NT_WEB_IMPORT(audioOpen) int ntJsAudioOpen(nt::u32 sampleRate, nt::u32 channels, nt::u32 latencyFrames, nt::u32* actualRate, const char* device, nt::usize deviceLength);
NT_WEB_IMPORT(audioClose) void ntJsAudioClose(int handle);
// Frames the worklet needs now (0 until it is running).
NT_WEB_IMPORT(audioFramesNeeded) nt::u32 ntJsAudioFramesNeeded(int handle);
NT_WEB_IMPORT(audioSubmit) void ntJsAudioSubmit(int handle, const nt::f32* samples, nt::u32 frames);
// Lines of "id\tname\tdefault". Returns the length of all.
NT_WEB_IMPORT(audioDevices) nt::usize ntJsAudioDevices(int input, char* text, nt::usize capacity);
NT_WEB_IMPORT(audioInputOpen) int ntJsAudioInputOpen(nt::u32 sampleRate, nt::u32 channels, nt::u32* actualRate, const char* device, nt::usize deviceLength);
NT_WEB_IMPORT(audioInputClose) void ntJsAudioInputClose(int handle);
// 0: waiting for the user, 1: records, 2: refused
NT_WEB_IMPORT(audioInputState) int ntJsAudioInputState(int handle);
// Moves up to `frames` recorded frames to `samples`; returns how many.
NT_WEB_IMPORT(audioInputRead) nt::u32 ntJsAudioInputRead(int handle, nt::f32* samples, nt::u32 frames);
}

namespace nt::platform {
namespace {

struct Stream {
    int handle = 0;
    AudioDesc desc;
    AudioFormat format;
    u64 rendered = 0;
    Array<f32> buffer;
    Stream* next = nullptr;
};

Stream* g_streams = nullptr;

struct Input {
    int handle = 0;
    AudioInputDesc desc;
    AudioFormat format;
    u64 recorded = 0;
    Input* next = nullptr;
};

Input* g_inputs = nullptr;

} // namespace

namespace internal {

// Called from pumpEvents: renders what each open stream's worklet needs.
void updateAudio() {
    for (Stream* stream = g_streams; stream; stream = stream->next) {
        const u32 frames = ntJsAudioFramesNeeded(stream->handle);
        if (frames == 0) {
            continue;
        }
        stream->buffer.resize(frames * stream->format.channels);
        __builtin_memset(stream->buffer.data(), 0, sizeof(f32) * stream->buffer.size());
        stream->desc.callback(stream->buffer.data(), frames, stream->format.channels, stream->desc.user);
        ntJsAudioSubmit(stream->handle, stream->buffer.data(), frames);
        stream->rendered += frames;
    }
    f32 block[1024];
    for (Input* input = g_inputs; input; input = input->next) {
        const u32 most = 1024 / input->format.channels;
        while (const u32 frames = ntJsAudioInputRead(input->handle, block, most)) {
            input->desc.callback(block, frames, input->format.channels, input->desc.user);
            input->recorded += frames;
        }
    }
}

} // namespace internal

bool AudioDevice::open(const AudioDesc& desc) {
    close();
    if (!desc.callback) {
        return false;
    }
    const u32 channels = desc.channels ? desc.channels : 2;
    u32 rate = 0;
    const int handle = ntJsAudioOpen(desc.sampleRate, channels, desc.latencyFrames, &rate, desc.device, desc.device ? StringView(desc.device).size() : 0);
    if (handle <= 0) {
        return false;
    }
    Stream* stream = newObject<Stream>(heapAllocator());
    stream->handle = handle;
    stream->desc = desc;
    stream->format = AudioFormat{rate, channels};
    stream->next = g_streams;
    g_streams = stream;
    m_state = stream;
    return true;
}

void AudioDevice::close() {
    Stream* stream = static_cast<Stream*>(m_state);
    if (!stream) {
        return;
    }
    for (Stream** link = &g_streams; *link; link = &(*link)->next) {
        if (*link == stream) {
            *link = stream->next;
            break;
        }
    }
    ntJsAudioClose(stream->handle);
    deleteObject(heapAllocator(), stream);
    m_state = nullptr;
}

AudioFormat AudioDevice::format() const { return m_state ? static_cast<const Stream*>(m_state)->format : AudioFormat{}; }

u64 AudioDevice::framesRendered() const { return m_state ? static_cast<const Stream*>(m_state)->rendered : 0; }

namespace {
void listDevices(bool input, Array<AudioDeviceInfo>& devices) {
    devices.clear();
    String text;
    const usize length = ntJsAudioDevices(input, nullptr, 0);
    text.resize(static_cast<u32>(length));
    ntJsAudioDevices(input, text.data(), length + 1);
    StringView rest = text;
    while (!rest.empty()) {
        const usize end = rest.find('\n'), tab = rest.find('\t');
        const StringView line = rest.substr(0, end);
        const usize second = line.find('\t', tab + 1);
        AudioDeviceInfo device;
        device.id = line.substr(0, tab);
        device.name = line.substr(tab + 1, second - tab - 1);
        device.isDefault = line.back() == '1';
        devices.push(nt::move(device));
        rest = end == StringView::kNotFound ? StringView() : rest.removePrefix(end + 1);
    }
}
} // namespace

void audioOutputs(Array<AudioDeviceInfo>& devices) { listDevices(false, devices); }
void audioInputs(Array<AudioDeviceInfo>& devices) { listDevices(true, devices); }

bool AudioInput::open(const AudioInputDesc& desc) {
    close();
    if (!desc.callback) return false;
    const u32 channels = desc.channels ? desc.channels : 1;
    u32 rate = 0;
    const int handle = ntJsAudioInputOpen(desc.sampleRate, channels, &rate, desc.device, desc.device ? StringView(desc.device).size() : 0);
    if (handle <= 0) return false;
    Input* input = newObject<Input>(heapAllocator());
    input->handle = handle;
    input->desc = desc;
    input->format = AudioFormat{rate, channels};
    input->next = g_inputs;
    g_inputs = input;
    m_state = input;
    return true;
}

void AudioInput::close() {
    Input* input = static_cast<Input*>(m_state);
    if (!input) return;
    for (Input** link = &g_inputs; *link; link = &(*link)->next) {
        if (*link == input) {
            *link = input->next;
            break;
        }
    }
    ntJsAudioInputClose(input->handle);
    deleteObject(heapAllocator(), input);
    m_state = nullptr;
}

bool AudioInput::refused() const { return m_state && ntJsAudioInputState(static_cast<const Input*>(m_state)->handle) == 2; }
AudioFormat AudioInput::format() const { return m_state ? static_cast<const Input*>(m_state)->format : AudioFormat{}; }
u64 AudioInput::framesRecorded() const { return m_state ? static_cast<const Input*>(m_state)->recorded : 0; }

} // namespace nt::platform
