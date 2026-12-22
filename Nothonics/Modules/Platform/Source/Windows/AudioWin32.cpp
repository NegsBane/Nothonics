// Audio output and input through WASAPI (shared mode, event driven). Everything COM happens on the audio
// thread, which also reopens the stream on the new default device if the current one goes away.

#include "Win32Common.h"

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Platform/Audio.h>
#include <Nothonics/Platform/Thread.h>

#include <audioclient.h>
#include <avrt.h>
#include <mmdeviceapi.h>
#include <propsys.h>

namespace nt::platform {
namespace {

// COM identifiers, defined here rather than linking uuid.lib.
constexpr CLSID kMMDeviceEnumerator = {0xBCDE0395, 0xE52F, 0x467C, {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}};
constexpr IID kIMMDeviceEnumerator = {0xA95664D2, 0x9614, 0x4F35, {0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6}};
constexpr IID kIAudioClient = {0x1CB9AD4C, 0xDBFA, 0x4C32, {0xB1, 0x78, 0xC2, 0xF5, 0x68, 0xA7, 0x03, 0xB2}};
constexpr IID kIAudioRenderClient = {0xF294ACFC, 0x3146, 0x4483, {0xA7, 0xBF, 0xAD, 0xDC, 0xA7, 0xC2, 0x60, 0xE2}};
constexpr IID kIAudioCaptureClient = {0xC8ADBD64, 0xE71E, 0x48A0, {0xA4, 0xDE, 0x18, 0x5C, 0x39, 0x5C, 0xD3, 0x17}};
constexpr PROPERTYKEY kFriendlyName = {{0xA45C254E, 0xDF1C, 0x4EFD, {0x80, 0x20, 0x67, 0xD1, 0x46, 0xA8, 0x50, 0xE0}}, 14};
constexpr GUID kSubtypeFloat = {0x00000003, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71}};

template <typename T>
void release(T*& object) {
    if (object) {
        object->Release();
        object = nullptr;
    }
}

struct Stream {
    AudioDesc desc;
    AudioInputCallback record = nullptr; // set: it records
    String deviceId;                     // empty: the default device
    AudioFormat format;
    Thread thread;
    HANDLE ready = nullptr;     // signalled when the first open attempt finished
    HANDLE wake = nullptr;      // WASAPI's buffer event
    Atomic<bool> stop{false};
    bool opened = false;
    Atomic<u64> rendered{0};

    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDevice* device = nullptr;
    IAudioClient* client = nullptr;
    IAudioRenderClient* render = nullptr;
    IAudioCaptureClient* capture = nullptr;
    Array<f32> silence;
    UINT32 bufferFrames = 0;
};

void closeStream(Stream& stream) {
    if (stream.client) {
        stream.client->Stop();
    }
    release(stream.render);
    release(stream.capture);
    release(stream.client);
    release(stream.device);
}

bool openStream(Stream& stream) {
    closeStream(stream);
    // A chosen device that is not there gives way to the default one.
    if (!stream.deviceId.empty()) {
        wchar_t id[256];
        DWORD state = 0;
        win32::utf8ToWide(stream.deviceId.cStr(), id, 256);
        if (FAILED(stream.enumerator->GetDevice(id, &stream.device)) || FAILED(stream.device->GetState(&state)) || state != DEVICE_STATE_ACTIVE) release(stream.device);
    }
    if (!stream.device && FAILED(stream.enumerator->GetDefaultAudioEndpoint(stream.record ? eCapture : eRender, eConsole, &stream.device))) {
        return false;
    }
    if (FAILED(stream.device->Activate(kIAudioClient, CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&stream.client)))) {
        closeStream(stream);
        return false;
    }
    const u32 channels = stream.desc.channels ? stream.desc.channels : 2;
    WAVEFORMATEXTENSIBLE format{};
    format.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
    format.Format.nChannels = static_cast<WORD>(channels);
    format.Format.nSamplesPerSec = stream.desc.sampleRate ? stream.desc.sampleRate : 48000;
    format.Format.wBitsPerSample = 32;
    format.Format.nBlockAlign = static_cast<WORD>(channels * 4);
    format.Format.nAvgBytesPerSec = format.Format.nSamplesPerSec * format.Format.nBlockAlign;
    format.Format.cbSize = sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX);
    format.Samples.wValidBitsPerSample = 32;
    switch (channels) {
    case 1: format.dwChannelMask = SPEAKER_FRONT_CENTER; break;
    case 2: format.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT; break;
    case 4: format.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT | SPEAKER_BACK_LEFT | SPEAKER_BACK_RIGHT; break;
    case 6: format.dwChannelMask = KSAUDIO_SPEAKER_5POINT1; break;
    case 8: format.dwChannelMask = KSAUDIO_SPEAKER_7POINT1_SURROUND; break;
    default: format.dwChannelMask = 0; break;
    }
    format.SubFormat = kSubtypeFloat;

    const u32 latency = stream.desc.latencyFrames ? stream.desc.latencyFrames : format.Format.nSamplesPerSec / 50;
    const REFERENCE_TIME duration = static_cast<REFERENCE_TIME>(latency) * 10000000ll / format.Format.nSamplesPerSec;
    // The audio engine converts our format to the device's (sample rate and channel count).
    const DWORD flags = AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM |
                        AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
    if (FAILED(stream.client->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, duration, 0,
                                         reinterpret_cast<const WAVEFORMATEX*>(&format), nullptr)) ||
        FAILED(stream.client->SetEventHandle(stream.wake)) || FAILED(stream.client->GetBufferSize(&stream.bufferFrames)) ||
        FAILED(stream.record ? stream.client->GetService(kIAudioCaptureClient, reinterpret_cast<void**>(&stream.capture))
                             : stream.client->GetService(kIAudioRenderClient, reinterpret_cast<void**>(&stream.render)))) {
        closeStream(stream);
        return false;
    }
    stream.format = AudioFormat{format.Format.nSamplesPerSec, channels};

    // Start with a buffer of silence so the first period is not an underrun.
    BYTE* data = nullptr;
    if (stream.render && SUCCEEDED(stream.render->GetBuffer(stream.bufferFrames, &data))) {
        stream.render->ReleaseBuffer(stream.bufferFrames, AUDCLNT_BUFFERFLAGS_SILENT);
    }
    return SUCCEEDED(stream.client->Start());
}

// Fills whatever the device can take. Returns false if the device was lost.
bool fill(Stream& stream) {
    UINT32 padding = 0;
    HRESULT result = stream.client->GetCurrentPadding(&padding);
    if (result == AUDCLNT_E_DEVICE_INVALIDATED) {
        return false;
    }
    const UINT32 available = stream.bufferFrames - padding;
    if (FAILED(result) || available == 0) {
        return true;
    }
    BYTE* data = nullptr;
    result = stream.render->GetBuffer(available, &data);
    if (result == AUDCLNT_E_DEVICE_INVALIDATED) {
        return false;
    }
    if (FAILED(result)) {
        return true;
    }
    f32* samples = reinterpret_cast<f32*>(data);
    __builtin_memset(samples, 0, sizeof(f32) * available * stream.format.channels);
    stream.desc.callback(samples, available, stream.format.channels, stream.desc.user);
    stream.render->ReleaseBuffer(available, 0);
    stream.rendered.fetchAdd(available);
    return true;
}

// Hands over everything that was recorded. Returns false if the device was lost.
bool drain(Stream& stream) {
    for (;;) {
        BYTE* data = nullptr;
        UINT32 frames = 0;
        DWORD flags = 0;
        const HRESULT result = stream.capture->GetBuffer(&data, &frames, &flags, nullptr, nullptr);
        if (result == AUDCLNT_E_DEVICE_INVALIDATED) return false;
        if (result != S_OK || frames == 0) return true; // nothing new
        const f32* samples = reinterpret_cast<const f32*>(data);
        if (flags & AUDCLNT_BUFFERFLAGS_SILENT) {
            const u32 count = frames * stream.format.channels;
            if (stream.silence.size() < count) {
                stream.silence.resize(count);
                __builtin_memset(stream.silence.data(), 0, sizeof(f32) * count);
            }
            samples = stream.silence.data();
        }
        stream.record(samples, frames, stream.format.channels, stream.desc.user);
        stream.capture->ReleaseBuffer(frames);
        stream.rendered.fetchAdd(frames);
    }
}

void audioThread(void* user) {
    Stream& stream = *static_cast<Stream*>(user);
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    DWORD taskIndex = 0;
    HANDLE task = AvSetMmThreadCharacteristicsW(L"Pro Audio", &taskIndex);

    const bool created = SUCCEEDED(CoCreateInstance(kMMDeviceEnumerator, nullptr, CLSCTX_ALL, kIMMDeviceEnumerator,
                                                    reinterpret_cast<void**>(&stream.enumerator)));
    stream.opened = created && openStream(stream);
    SetEvent(stream.ready);

    if (stream.opened) {
        while (!stream.stop.load()) {
            WaitForSingleObject(stream.wake, 200);
            if (stream.stop.load()) {
                break;
            }
            if (!(stream.record ? drain(stream) : fill(stream))) {
                // The device went away: move to the (new) default device, retrying while none exists.
                NT_LOG_INFO("Platform", "Audio device lost; reopening the default device");
                while (!stream.stop.load() && !openStream(stream)) {
                    Sleep(500);
                }
            }
        }
    }
    closeStream(stream);
    release(stream.enumerator);
    if (task) {
        AvRevertMmThreadCharacteristics(task);
    }
    CoUninitialize();
}

Stream* start(const AudioDesc& desc, AudioInputCallback record) {
    Stream* stream = newObject<Stream>(heapAllocator());
    stream->desc = desc;
    stream->record = record;
    if (desc.device) stream->deviceId = desc.device;
    stream->ready = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    stream->wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    ThreadDesc threadDesc;
    threadDesc.name = record ? "Audio input" : "Audio";
    threadDesc.priority = ThreadPriority::TimeCritical;
    if (stream->thread.start(&audioThread, stream, threadDesc)) WaitForSingleObject(stream->ready, INFINITE);
    return stream;
}

void stop(void*& state) {
    Stream* stream = static_cast<Stream*>(state);
    if (!stream) return;
    stream->stop.store(true);
    SetEvent(stream->wake);
    if (stream->thread.joinable()) stream->thread.join();
    CloseHandle(stream->ready);
    CloseHandle(stream->wake);
    deleteObject(heapAllocator(), stream);
    state = nullptr;
}

void listDevices(EDataFlow direction, Array<AudioDeviceInfo>& devices) {
    devices.clear();
    const bool initialized = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDeviceCollection* found = nullptr;
    IMMDevice* preferred = nullptr;
    LPWSTR preferredId = nullptr;
    if (SUCCEEDED(CoCreateInstance(kMMDeviceEnumerator, nullptr, CLSCTX_ALL, kIMMDeviceEnumerator, reinterpret_cast<void**>(&enumerator)))) {
        if (SUCCEEDED(enumerator->GetDefaultAudioEndpoint(direction, eConsole, &preferred))) preferred->GetId(&preferredId);
        UINT count = 0;
        if (SUCCEEDED(enumerator->EnumAudioEndpoints(direction, DEVICE_STATE_ACTIVE, &found))) found->GetCount(&count);
        for (UINT i = 0; i < count; ++i) {
            IMMDevice* device = nullptr;
            LPWSTR id = nullptr;
            IPropertyStore* properties = nullptr;
            if (SUCCEEDED(found->Item(i, &device)) && SUCCEEDED(device->GetId(&id))) {
                AudioDeviceInfo info;
                win32::appendWide(info.id, id);
                info.isDefault = preferredId && lstrcmpW(id, preferredId) == 0;
                PROPVARIANT name{};
                if (SUCCEEDED(device->OpenPropertyStore(STGM_READ, &properties)) && SUCCEEDED(properties->GetValue(kFriendlyName, &name)) && name.vt == VT_LPWSTR) {
                    win32::appendWide(info.name, name.pwszVal);
                }
                PropVariantClear(&name);
                devices.push(nt::move(info));
            }
            release(properties);
            if (id) CoTaskMemFree(id);
            release(device);
        }
    }
    if (preferredId) CoTaskMemFree(preferredId);
    release(preferred);
    release(found);
    release(enumerator);
    if (initialized) CoUninitialize();
}

} // namespace

void audioOutputs(Array<AudioDeviceInfo>& devices) { listDevices(eRender, devices); }
void audioInputs(Array<AudioDeviceInfo>& devices) { listDevices(eCapture, devices); }

bool AudioDevice::open(const AudioDesc& desc) {
    close();
    if (!desc.callback) return false;
    Stream* stream = start(desc, nullptr);
    m_state = stream;
    if (!stream->opened) close();
    return isOpen();
}
void AudioDevice::close() { stop(m_state); }
AudioFormat AudioDevice::format() const { return m_state ? static_cast<const Stream*>(m_state)->format : AudioFormat{}; }
u64 AudioDevice::framesRendered() const { return m_state ? static_cast<const Stream*>(m_state)->rendered.load() : 0; }

bool AudioInput::open(const AudioInputDesc& desc) {
    close();
    if (!desc.callback) return false;
    AudioDesc stream;
    stream.sampleRate = desc.sampleRate;
    stream.channels = desc.channels ? desc.channels : 1;
    stream.device = desc.device;
    stream.user = desc.user;
    Stream* started = start(stream, desc.callback);
    m_state = started;
    if (!started->opened) close();
    return isOpen();
}
void AudioInput::close() { stop(m_state); }
bool AudioInput::refused() const { return false; }
AudioFormat AudioInput::format() const { return m_state ? static_cast<const Stream*>(m_state)->format : AudioFormat{}; }
u64 AudioInput::framesRecorded() const { return m_state ? static_cast<const Stream*>(m_state)->rendered.load() : 0; }

} // namespace nt::platform
