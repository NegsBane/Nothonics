#pragma once

// Players talk to each other: over the server, which decides who hears whom.
//
//   server: VoiceServer voices(host, kVoiceChannel);           client: VoiceChat voices(engine.audio(), host, server, kVoiceChannel);
//           voices.hears = [&](PeerId from, PeerId to) {...};          voices.open();                  // the microphone
//           each event: voices.handle(e);                              voices.talking = key.held();    // or always
//                                                                      each event: voices.handle(e);
//                                                                      each frame: voices.update();
//
// The channel is an Unreliable one for nothing else. About 60 kbit/s for each one who speaks.

#include <Nothonics/Audio/AudioSystem.h>
#include <Nothonics/Audio/VoiceCapture.h>
#include <Nothonics/Core/Function.h>
#include <Nothonics/Network/Host.h>

namespace nt::runtime {

class VoiceServer {
public:
    VoiceServer(network::Host& host, u32 channel) : m_host(host), m_channel(channel) {}
    // Missing: everybody. Such as only those of the same team, or nearby.
    Delegate<bool(network::PeerId from, network::PeerId to)> hears;
    // What number the others know a player by. Missing: PeerId::index
    Delegate<u32(network::PeerId player)> number;
    bool handle(const network::NetEvent& event); // true: it was a voice

private:
    network::Host& m_host;
    u32 m_channel;
    Array<network::PeerId> m_peers;
};

class VoiceChat {
public:
    VoiceChat(audio::AudioSystem& audio, network::Host& host, network::PeerId server, u32 channel) : m_audio(audio), m_host(host), m_server(server), m_channel(channel) {}
    ~VoiceChat();
    VoiceChat(const VoiceChat&) = delete;
    VoiceChat& operator=(const VoiceChat&) = delete;

    // The microphone; without it the player can only listen. See audio::VoiceCapture for a player who refuses.
    bool open(const audio::VoiceCaptureDesc& desc = {});
    void close() { m_capture.close(); }
    audio::VoiceCapture& capture() { return m_capture; }
    bool talking = true; // false: nothing is sent, for push to talk
    // How a voice is played, by the number of the player: for its bus, or 3D sound. Asked when it is heard first.
    Delegate<audio::VoiceDesc(u32 player)> how;

    bool handle(const network::NetEvent& event);
    void update();

    bool speaking(u32 player) const; // heard in the last moments: for a sign at the name
    audio::VoiceId voiceOf(u32 player) const; // for its position
    void setMuted(u32 player, bool muted);
    void setVolume(u32 player, f32 volume);

private:
    struct Speaker {
        u32 player = 0;
        audio::LiveSound sound;
        audio::VoiceId voice;
        f32 volume = 1.0f;
        bool muted = false, any = false;
        u16 newest = 0;
        f64 heard = -1e9;
    };
    Speaker* find(u32 player);
    const Speaker* find(u32 player) const { return const_cast<VoiceChat*>(this)->find(player); }
    Speaker& speaker(u32 player);

    audio::AudioSystem& m_audio;
    network::Host& m_host;
    network::PeerId m_server;
    u32 m_channel;
    audio::VoiceCapture m_capture;
    Array<UniquePtr<Speaker>> m_speakers;
    Array<u8> m_packet;
    u16 m_next = 0;
};

} // namespace nt::runtime
