#include "EffectUnits.h"
#include "Mixer.h"
#include "SoundData.h"

#include <Nothonics/Audio/VoiceCapture.h>
#include <Nothonics/Platform/Audio.h>

namespace nt::audio {

struct VoiceCapture::Impl {
    static constexpr u32 kPart = 256;
    struct Part {
        u32 count = 0;
        f32 samples[kPart];
    };

    VoiceCaptureDesc desc;
    platform::AudioInput input;
    bool isOpen = false;
    u32 rate = 0;
    SpscQueue<Part, 256> parts; // from the device's thread: four seconds at 16000 Hz
    Array<f32> block;           // up to 20 ms
    BiquadCoefficients rumble;
    BiquadState rumbleState;
    f32 level = 0.0f, gain = 1.0f, quiet = 1e9f, fade = 0.0f; // quiet: seconds since the last speech
    Array<Array<u8>> packets;
    Array<u8> before; // the packet before the gate opened, so that words keep their beginning

    static void recorded(const f32* samples, u32 frames, u32 channels, void* user) {
        Impl& self = *static_cast<Impl*>(user);
        Part part;
        for (u32 i = 0; i < frames; ++i) {
            f32 sum = 0.0f;
            for (u32 c = 0; c < channels; ++c) sum += samples[i * channels + c];
            part.samples[part.count++] = sum / static_cast<f32>(channels);
            if (part.count == kPart || i + 1 == frames) {
                self.parts.push(part); // when nobody takes them, they are lost
                part.count = 0;
            }
        }
    }

    void start(u32 sampleRate) {
        rate = sampleRate;
        rumble = designFilter({.type = FilterType::HighPass, .frequency = 85.0f}, static_cast<f32>(rate));
        isOpen = true;
    }

    void process() { // a full block
        const f32 seconds = static_cast<f32>(block.size()) / static_cast<f32>(rate);
        f32 peak = 0.0f;
        for (f32& s : block) {
            s = rumbleState.run(rumble, s);
            peak = max(peak, abs(s));
        }
        level = max(peak, level * 0.8f);
        const bool loud = desc.gateDecibels <= -100.0f || peak > fromDecibels(desc.gateDecibels);
        quiet = loud ? 0.0f : quiet + seconds;
        const bool open = quiet <= desc.hold;
        if (desc.automaticGain && loud) {
            const f32 wanted = clamp(0.35f / max(peak, 1e-3f), 0.5f, 8.0f);
            gain += (wanted - gain) * (wanted < gain ? 0.3f : 0.03f);
        }
        const f32 from = fade, to = open ? 1.0f : 0.0f;
        const bool wasOpen = from > 0.0f;
        fade = to;
        Array<i16> samples;
        samples.resize(block.size());
        for (u32 i = 0; i < block.size(); ++i) {
            const f32 t = static_cast<f32>(i) / static_cast<f32>(block.size()), fading = open ? 1.0f : 1.0f - t;
            samples[i] = static_cast<i16>(roundEven(clamp(block[i] * (desc.automaticGain ? gain : 1.0f) * fading, -1.0f, 1.0f) * 32767.0f));
        }
        Array<u8> file, packet;
        encodeQoa(Span<const i16>(samples.data(), samples.size()), 1, rate, file);
        for (u32 i = qoa::kFileHeader; i < file.size(); ++i) packet.push(file[i]);
        if (open && !wasOpen && !before.empty()) packets.push(move(before));
        if (open || wasOpen) {
            packets.push(move(packet));
            before.clear();
        } else {
            before = move(packet);
        }
        while (packets.size() > 100) packets.removeAt(0); // nobody asks for them
        block.clear();
    }

    void feed(const f32* samples, u32 count) {
        const u32 size = rate / 50;
        for (u32 i = 0; i < count; ++i) {
            block.push(samples[i]);
            if (block.size() == size) process();
        }
    }
};

VoiceCapture::VoiceCapture() = default;
VoiceCapture::~VoiceCapture() { close(); }

bool VoiceCapture::open(const VoiceCaptureDesc& desc) {
    close();
    if (desc.sampleRate < 8000 || desc.sampleRate > 48000) return false;
    m = makeUnique<Impl>();
    m->desc = desc;
    platform::AudioInputDesc input;
    input.sampleRate = desc.sampleRate;
    input.device = desc.device;
    input.callback = &Impl::recorded;
    input.user = m.get();
    if (!m->input.open(input)) {
        m.reset();
        return false;
    }
    m->start(m->input.format().sampleRate);
    return true;
}
bool VoiceCapture::openWithoutDevice(const VoiceCaptureDesc& desc) {
    close();
    if (desc.sampleRate < 8000 || desc.sampleRate > 48000) return false;
    m = makeUnique<Impl>();
    m->desc = desc;
    m->start(desc.sampleRate);
    return true;
}
void VoiceCapture::close() {
    if (!m) return;
    m->input.close();
    m.reset();
}
bool VoiceCapture::isOpen() const { return m && m->isOpen; }
bool VoiceCapture::refused() const { return m && m->input.refused(); }
void VoiceCapture::update() {
    if (!m) return;
    Impl::Part part;
    while (m->parts.pop(part)) m->feed(part.samples, part.count);
}
void VoiceCapture::feed(Span<const f32> samples) {
    if (m) m->feed(samples.data(), static_cast<u32>(samples.size()));
}
f32 VoiceCapture::level() const { return m ? m->level : 0.0f; }
bool VoiceCapture::speaking() const { return m && m->fade > 0.0f; }
u32 VoiceCapture::sampleRate() const { return m ? m->rate : 0; }
bool VoiceCapture::nextPacket(Array<u8>& packet) {
    if (!m || m->packets.empty()) return false;
    packet = move(m->packets[0]);
    m->packets.removeAt(0);
    return true;
}

u32 voicePacketRate(Span<const u8> packet) {
    qoa::FrameHeader header;
    const bool good = qoa::readFrameHeader(packet.data(), packet.size(), header) && header.channels == 1 && header.sampleRate >= 8000 && header.sampleRate <= 48000;
    return good ? header.sampleRate : 0;
}

bool playVoicePacket(Span<const u8> packet, LiveSound& to) {
    qoa::FrameHeader header;
    if (!to.valid() || !qoa::readFrameHeader(packet.data(), packet.size(), header)) return false;
    const SoundInfo& info = to.sound().info();
    if (header.channels != info.channels || header.sampleRate != info.sampleRate || header.frames == 0 || header.frames > kBlockFrames) return false;
    Array<i16> samples;
    samples.resize(header.frames * header.channels);
    qoa::decodeFrame(packet.data(), header, samples.data());
    return to.push(Span<const i16>(samples.data(), samples.size()));
}

} // namespace nt::audio
