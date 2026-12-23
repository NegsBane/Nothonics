#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Runtime/VoiceChat.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::runtime;
using namespace nt::network;

NT_TEST(VoiceChat, ThreePlayers) {
    LocalNetwork network;
    LocalNetwork::Port& port = network.add();
    Host server(port, {});
    server.listen();
    VoiceServer voices(server, 1);
    struct Player {
        audio::AudioSystem audio;
        SimulatedTransport line;
        Host host;
        PeerId server;
        VoiceChat chat;
        f32 loudest = 0.0f;
        Player(Transport& t, const Endpoint& to) : line(t, {.latency = 0.03f, .jitter = 0.02f, .loss = 0.05f}), host(line, {}), server(host.connect(to)), chat(audio, host, server, 1) { audio.initialize({.device = false}); }
    };
    Array<UniquePtr<Player>> players;
    for (u32 i = 0; i < 3; ++i) {
        players.push(makeUnique<Player>(network.add(), port.endpoint()));
        NT_REQUIRE(players[i]->chat.capture().openWithoutDevice());
    }
    f64 time = 0.0;
    f32 phase = 0.0f;
    bool talks = false;
    const auto run = [&](f64 seconds) {
        for (const UniquePtr<Player>& p : players) p->loudest = 0.0f;
        for (const f64 end = time + seconds; time < end;) {
            time += 0.02;
            server.update(time);
            for (NetEvent e; server.next(e);) {
                if (e.kind == NetEvent::Kind::Connected) server.setUser(e.peer, e.peer.index + 10);
                voices.handle(e);
            }
            server.flush();
            f32 tone[320];
            for (f32& s : tone) s = talks ? sin(phase += 0.2f) * 0.3f : 0.0f;
            players[0]->chat.capture().feed(tone);
            for (const UniquePtr<Player>& p : players) {
                p->host.update(time);
                for (NetEvent e; p->host.next(e);) p->chat.handle(e);
                p->chat.update();
                p->host.flush();
                f32 heard[960 * 2] = {};
                p->audio.render(heard, 960);
                for (const f32 s : heard) p->loudest = max(p->loudest, abs(s));
            }
        }
    };
    voices.number = [&](PeerId p) { return static_cast<u32>(server.user(p)); };
    run(0.5);
    talks = true;
    run(1.0);
    NT_EXPECT(players[0]->loudest == 0.0f && players[1]->loudest > 0.1f && players[2]->loudest > 0.1f);
    NT_EXPECT(players[1]->chat.speaking(10) && !players[1]->chat.speaking(11) && players[1]->audio.isPlaying(players[1]->chat.voiceOf(10)));
    // Only one of them hears it now, and that one does not want to.
    voices.hears = [](PeerId, PeerId to) { return to.index == 1; };
    run(0.5);
    run(0.3);
    NT_EXPECT(players[1]->loudest > 0.1f && players[2]->loudest < 0.001f);
    players[1]->chat.setMuted(10, true);
    run(0.3);
    run(0.3);
    NT_EXPECT(players[1]->loudest < 0.001f && players[1]->chat.speaking(10));
    players[1]->chat.setMuted(10, false);
    run(0.5);
    NT_EXPECT(players[1]->loudest > 0.1f);
    players[0]->chat.talking = false;
    run(0.5);
    run(0.3);
    NT_EXPECT(players[1]->loudest < 0.001f && !players[1]->chat.speaking(10));
}
