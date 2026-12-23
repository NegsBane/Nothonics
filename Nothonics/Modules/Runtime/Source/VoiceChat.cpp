#include <Nothonics/Core/BinaryStream.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Runtime/VoiceChat.h>

namespace nt::runtime {

using namespace network;

namespace {
constexpr u32 kLongest = 2048; // bytes of a packet of 20 ms at 48000 Hz
constexpr u32 kMostSpeakers = 64;
} // namespace

bool VoiceServer::handle(const NetEvent& event) {
    if (event.kind != NetEvent::Kind::Message || event.channel != m_channel) return false;
    if (event.data.size() <= 2 || event.data.size() > kLongest) return true;
    BinaryWriter w;
    w.write(number ? number(event.peer) : event.peer.index);
    w.writeBytes(event.data.data(), event.data.size());
    m_host.peers(m_peers);
    for (const PeerId p : m_peers) {
        if (!(p == event.peer) && (!hears || hears(event.peer, p))) m_host.send(p, m_channel, w.bytes());
    }
    return true;
}

VoiceChat::~VoiceChat() {
    for (const UniquePtr<Speaker>& s : m_speakers) m_audio.stop(s->voice);
}

bool VoiceChat::open(const audio::VoiceCaptureDesc& desc) { return m_capture.open(desc); }

VoiceChat::Speaker* VoiceChat::find(u32 player) {
    for (const UniquePtr<Speaker>& s : m_speakers) {
        if (s->player == player) return s.get();
    }
    return nullptr;
}

VoiceChat::Speaker& VoiceChat::speaker(u32 player) {
    if (Speaker* const known = find(player)) return *known;
    if (m_speakers.size() >= kMostSpeakers) { // the one who was silent for longest
        u32 oldest = 0;
        for (u32 i = 1; i < m_speakers.size(); ++i) {
            if (m_speakers[i]->heard < m_speakers[oldest]->heard) oldest = i;
        }
        m_audio.stop(m_speakers[oldest]->voice);
        m_speakers.removeAtSwap(oldest);
    }
    m_speakers.push(makeUnique<Speaker>());
    m_speakers.back()->player = player;
    return *m_speakers.back();
}

bool VoiceChat::handle(const NetEvent& event) {
    if (event.kind != NetEvent::Kind::Message || !(event.peer == m_server) || event.channel != m_channel) return false;
    BinaryReader r(event.data);
    const u32 player = r.read<u32>();
    const u16 number = r.read<u16>();
    if (r.failed()) return true;
    const Span<const u8> packet = event.data.subspan(6);
    Speaker& s = speaker(player);
    const i16 ahead = static_cast<i16>(static_cast<u16>(number - s.newest));
    const f64 now = m_host.now();
    if (s.any && ahead <= 0 && now - s.heard < 1.0) return true; // too late, or twice
    s.any = true;
    s.newest = number;
    s.heard = now;
    if (s.muted) return true;
    if (!s.sound.valid() || !m_audio.isPlaying(s.voice)) {
        const u32 rate = audio::voicePacketRate(packet);
        if (rate == 0) return true;
        s.sound = audio::LiveSound::create(1, rate);
        audio::VoiceDesc desc = how ? how(player) : audio::VoiceDesc{};
        desc.volume *= s.volume;
        s.voice = m_audio.play(s.sound.sound(), desc);
    }
    audio::playVoicePacket(packet, s.sound);
    return true;
}

void VoiceChat::update() {
    m_capture.update();
    while (m_capture.nextPacket(m_packet)) {
        if (!talking) continue;
        BinaryWriter w;
        w.write(m_next++);
        w.writeBytes(m_packet.data(), m_packet.size());
        m_host.send(m_server, m_channel, w.bytes());
    }
    for (u32 i = 0; i < m_speakers.size(); ++i) { // a voice that plays silence costs a little
        Speaker& s = *m_speakers[i];
        if (!s.sound.valid() || m_host.now() - s.heard < 10.0) continue;
        m_audio.stop(s.voice);
        s.sound = {};
    }
}

bool VoiceChat::speaking(u32 player) const {
    const Speaker* const s = find(player);
    return s && m_host.now() - s->heard < 0.25;
}
audio::VoiceId VoiceChat::voiceOf(u32 player) const {
    const Speaker* const s = find(player);
    return s ? s->voice : audio::VoiceId{};
}
void VoiceChat::setMuted(u32 player, bool muted) {
    Speaker& s = speaker(player);
    s.muted = muted;
    if (!muted || !s.sound.valid()) return;
    m_audio.stop(s.voice);
    s.sound = {};
}
void VoiceChat::setVolume(u32 player, f32 volume) {
    Speaker& s = speaker(player);
    s.volume = max(volume, 0.0f);
    m_audio.setVolume(s.voice, s.volume, 0.05f);
}

} // namespace nt::runtime
