#include "Connection.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Network/Token.h>
#include <Nothonics/Platform/Time.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::network;

namespace {

Array<u8> bytesOf(StringView text) {
    Array<u8> out;
    for (const char c : text) out.push(static_cast<u8>(c));
    return out;
}
StringView textOf(Span<const u8> data) { return {reinterpret_cast<const char*>(data.data()), data.size()}; }

HostDesc allChannels() {
    HostDesc desc;
    desc.protocol = 7;
    desc.channels.push(Delivery::Reliable);
    desc.channels.push(Delivery::Unreliable);
    desc.channels.push(Delivery::Latest);
    desc.channels.push(Delivery::Unordered);
    return desc;
}

// A server and a client, with a network of any quality between them, and time that passes as fast as it can
struct Pair {
    LocalNetwork network;
    LocalNetwork::Port &a = network.add(), &b = network.add();
    SimulatedTransport serverSide, clientSide;
    Host server, client;
    f64 time = 100.0;
    String serverSaid, clientSaid; // what happened there
    PeerId atServer, atClient;

    explicit Pair(const SimulatedTransport::Desc& quality = {}, const HostDesc& desc = allChannels()) : serverSide(a, quality), clientSide(b, quality), server(serverSide, desc), client(clientSide, desc) {
        SimulatedTransport::Desc other = quality;
        other.seed += 77;
        clientSide.set(other);
        server.listen();
    }
    void step(f64 dt = 1.0 / 60.0) {
        time += dt;
        server.update(time);
        client.update(time);
    }
    static void write(String& to, const NetEvent& e) {
        if (e.kind == NetEvent::Kind::Connected) to += "connected ", to += textOf(e.data);
        if (e.kind == NetEvent::Kind::Disconnected) to.appendFormat("%s %u", name(e.reason), e.code);
        if (e.kind == NetEvent::Kind::Message) to.appendFormat("%u:", e.channel), to += textOf(e.data);
        to += ";";
    }
    void run(f64 seconds) {
        for (const f64 end = time + seconds; time < end;) {
            step();
            for (NetEvent e; server.next(e);) {
                if (e.kind == NetEvent::Kind::Connected) atServer = e.peer;
                write(serverSaid, e);
            }
            for (NetEvent e; client.next(e);) write(clientSaid, e);
            server.flush();
            client.flush();
        }
    }
    bool join(StringView data = {}, const Key* key = nullptr) {
        atClient = client.connect(a.endpoint(), bytesOf(data), key);
        run(1.0);
        return client.connected(atClient) && server.connected(atServer);
    }
};

} // namespace

NT_TEST(Host, Conversation) {
    Pair p;
    p.server.onJoin = [](JoinRequest& r) {
        r.answer = bytesOf("welcome");
        r.user = r.data.size();
        return textOf(r.data) == "ada";
    };
    NT_REQUIRE(p.join("ada"));
    NT_EXPECT(p.serverSaid == "connected ;" && p.clientSaid == "connected welcome;" && p.server.user(p.atServer) == 3 && p.server.peerCount() == 1);
    p.serverSaid = {};
    for (u32 channel = 0; channel < 4; ++channel) NT_EXPECT(p.client.send(p.atClient, channel, bytesOf("hi")));
    NT_EXPECT(p.client.send(p.atClient, 0, {}) && !p.client.send(p.atClient, 4, {}) && !p.client.send({}, 0, {}));
    p.server.sendToAll(0, bytesOf("all"));
    p.server.sendToAll(0, bytesOf("others"), p.atServer);
    p.clientSaid = {};
    p.run(0.2);
    NT_EXPECT(p.serverSaid == "0:hi;0:;1:hi;2:hi;3:hi;" && p.clientSaid == "0:all;");
    p.clientSaid = {};
    p.server.disconnect(p.atServer, 42);
    p.run(0.1);
    NT_EXPECT(p.clientSaid == "left 42;" && !p.client.connected(p.atClient) && p.server.peerCount() == 0 && !p.server.send(p.atServer, 0, {}));

    p.clientSaid = {};
    NT_EXPECT(!p.join("eve") && p.clientSaid == "refused 0;");
    p.server.onJoin = [](JoinRequest& r) { return r.code = 9, false; };
    p.clientSaid = {};
    NT_EXPECT(!p.join("ada") && p.clientSaid == "refused 9;");
}

NT_TEST(Host, Refusals) {
    {
        Pair p({}, [] {
            HostDesc d = allChannels();
            d.maxPeers = 0;
            return d;
        }());
        NT_EXPECT(!p.join() && p.clientSaid == "full 0;" && p.serverSaid.empty());
    }
    Pair p;
    HostDesc newer = allChannels();
    newer.protocol = 8;
    Host other(p.clientSide, newer);
    other.connect(p.a.endpoint());
    NetEvent e;
    for (u32 i = 0; i < 10; ++i) {
        p.time += 0.1;
        other.update(p.time);
        p.server.update(p.time);
    }
    NT_EXPECT(other.next(e) && e.kind == NetEvent::Kind::Disconnected && e.reason == DisconnectReason::WrongVersion);
    // Nobody is there, or listens
    p.server.listen(false);
    p.client.connect(p.a.endpoint());
    p.run(9.0);
    NT_EXPECT(p.clientSaid.empty());
    p.run(2.0);
    NT_EXPECT(p.clientSaid == "no answer 0;");
    p.server.listen();
    p.clientSaid = {};
    NT_REQUIRE(p.join());
    NT_EXPECT(p.client.connect(p.a.endpoint()).isNull()); // there is one already
    SimulatedTransport::Desc dead;
    dead.loss = 1.0f;
    p.serverSide.set(dead);
    p.clientSide.set(dead);
    p.clientSaid = p.serverSaid = {};
    p.run(9.0);
    NT_EXPECT(p.clientSaid.empty());
    p.run(3.0);
    NT_EXPECT(p.clientSaid == "timed out 0;" && p.serverSaid == "timed out 0;");
}

NT_TEST(Host, KnowsTheServer) {
    HostDesc desc = allChannels();
    desc.secret = Key::random();
    const Key right = KeyPair::of(desc.secret).open, wrong = KeyPair::random().open;
    {
        Pair p({}, desc);
        NT_EXPECT(p.join("secret", &right) && p.clientSaid == "connected ;");
    }
    {
        Pair p({}, desc);
        NT_EXPECT(!p.join("secret", &wrong) && p.serverSaid.empty() && p.clientSaid == "refused 0;");
    }
    // Tokens
    const Key shared = Key::random();
    Token token;
    token.player = 17;
    token.expires = 1000;
    token.name = "Ada";
    token.data = bytesOf("knight");
    const Array<u8> bytes = sealToken(shared, token);
    Token back;
    NT_EXPECT(openToken(shared, bytes, 1000, back) && back.player == 17 && back.name == "Ada" && textOf(back.data) == "knight");
    NT_EXPECT(!openToken(shared, bytes, 1001, back) && !openToken(Key::random(), bytes, 0, back) && !openToken(shared, {}, 0, back));
    token.data.resize(600);
    token.name.resize(100, 'x');
    NT_EXPECT(sealToken(shared, token).size() <= 900);
}

NT_TEST(Host, BadNetwork) {
    SimulatedTransport::Desc bad;
    bad.latency = 0.05f, bad.jitter = 0.03f, bad.loss = 0.2f, bad.burst = 2.0f, bad.twice = 0.1f;
    Pair p(bad);
    p.atClient = p.client.connect(p.a.endpoint());
    p.run(8.0);
    NT_REQUIRE(p.client.connected(p.atClient) && p.server.connected(p.atServer));
    // Numbered messages of all sizes, both ways
    u32 sent[4] = {}, got[4] = {}, wrong = 0;
    i64 last[4] = {-1, -1, -1, -1};
    Array<bool> unordered;
    Pcg32 random(5);
    const auto read = [&](Host& host) {
        for (NetEvent e; host.next(e);) {
            if (e.kind != NetEvent::Kind::Message) {
                ++wrong;
                continue;
            }
            BinaryReader r(e.data);
            const u32 number = r.read<u32>();
            for (usize i = 4; i < e.data.size(); ++i) wrong += e.data[i] != static_cast<u8>(number + i);
            ++got[e.channel];
            if (e.channel == 0) wrong += number != static_cast<u32>(last[0] + 1);
            if (e.channel == 2) wrong += number <= last[2];
            if (e.channel == 3) {
                while (unordered.size() <= number) unordered.push(false);
                wrong += unordered[number];
                unordered[number] = true;
            }
            last[e.channel] = number;
        }
    };
    for (u32 frame = 0; frame < 3000; ++frame) {
        p.step();
        read(p.server);
        for (NetEvent e; p.client.next(e);) wrong += e.kind == NetEvent::Kind::Disconnected;
        for (u32 channel = 0; channel < 4 && frame < 1200; ++channel) {
            const u32 size = frame % 97 == 0 ? 20000 : random.nextU32() % 200;
            BinaryWriter w;
            w.write(sent[channel]);
            for (u32 i = 4; i < size; ++i) w.write(static_cast<u8>(sent[channel] + i));
            if (p.client.send(p.atClient, channel, w.bytes())) ++sent[channel];
        }
        if (frame == 1000) p.server.send(p.atServer, 0, bytesOf("back"));
        p.client.flush();
        p.server.flush();
    }
    NT_EXPECT_EQ(wrong, 0u);
    NT_EXPECT(sent[0] == 1200 && got[0] == sent[0] && got[3] == sent[3]);
    NT_EXPECT(got[1] > 850 && got[1] < 1060 && got[2] > 500);
    const PeerStats s = p.client.stats(p.atClient);
    NT_LOG_INFO("NetworkTests", "round trip %.0f ms, loss %.0f%%, %u of %u packets lost, window %u KB, %u dropped", s.roundTrip * 1000.0, static_cast<f64>(s.loss * 100.0f), s.lostPackets, s.sentPackets, s.window / 1024, s.dropped);
    NT_EXPECT(s.roundTrip > 0.1 && s.roundTrip < 0.2 && s.queued == 0 && s.lostPackets > 100);
}

NT_TEST(Host, FillsTheLine) {
    SimulatedTransport::Desc slow;
    slow.latency = 0.03f;
    slow.bandwidth = 250'000;
    Pair p(slow);
    NT_REQUIRE(p.join());
    Array<u8> file;
    for (u32 i = 0; i < 1'000'000; ++i) file.push(static_cast<u8>(i * i >> 5));
    NT_EXPECT(p.server.send(p.atServer, 3, file));
    f64 start = p.time, chat = 0.0, longest = 0.0;
    bool whole = false;
    while (!whole && p.time - start < 20.0) {
        p.step();
        if (p.time - chat >= 0.25) { // a small message does not wait for the large one
            BinaryWriter w;
            w.write(p.time);
            p.server.send(p.atServer, 0, w.bytes());
            chat = p.time;
        }
        for (NetEvent e; p.client.next(e);) {
            if (e.channel == 3) {
                whole = e.data.size() == file.size();
                for (u32 i = 0; i < file.size() && whole; ++i) whole = e.data[i] == file[i];
            } else {
                longest = max(longest, p.time - BinaryReader(e.data).read<f64>());
            }
        }
        for (NetEvent e; p.server.next(e);) {}
        p.server.flush();
        p.client.flush();
    }
    NT_LOG_INFO("NetworkTests", "1 MB in %.1f s, small messages within %.0f ms", p.time - start, longest * 1000.0);
    NT_EXPECT(whole && p.time - start < 6.0 && longest < 0.8);
    // Too much
    Array<u8> large;
    large.resize((1 << 20) + 1);
    NT_EXPECT(!p.server.send(p.atServer, 0, large));
    large.resize(1 << 20);
    u32 taken = 0;
    while (p.server.send(p.atServer, 0, large)) ++taken;
    NT_EXPECT(taken == 7 || taken == 8); // 8 MB, and perhaps a small message is still on its way
    large.resize(65537);
    NT_EXPECT(!p.server.send(p.atServer, 1, large));
}

namespace {

// Somebody between two hosts, who changes packets, or sends them again
class Meddler final : public Transport {
public:
    explicit Meddler(Transport& inner) : m_inner(inner) {}
    bool send(const Endpoint& to, Span<const u8> packet) override {
        Array<u8> copy;
        for (const u8 b : packet) copy.push(b);
        m_old.push({to, copy});
        if (mode == 1 && m_random.nextU32() % 2) test::damage(copy, m_random);
        const bool ok = m_inner.send(to, copy);
        if (mode == 2) {
            for (u32 i = 0; i < 3; ++i) {
                const Old& again = m_old[m_random.nextU32() % m_old.size()];
                m_inner.send(again.to, again.data);
            }
        }
        return ok;
    }
    i32 receive(Span<u8> buffer, Endpoint& from) override { return m_inner.receive(buffer, from); }
    void update(f64 now) override { m_inner.update(now); }
    u32 mode = 0;

private:
    struct Old {
        Endpoint to;
        Array<u8> data;
    };
    Transport& m_inner;
    Array<Old> m_old;
    Pcg32 m_random{3};
};

} // namespace

NT_TEST(Host, SomebodyInBetween) {
    for (u32 mode = 1; mode <= 2; ++mode) {
        LocalNetwork network;
        LocalNetwork::Port &a = network.add(), &b = network.add();
        Meddler left(a), right(b);
        HostDesc desc = allChannels();
        Host server(left, desc), client(right, desc);
        server.listen();
        const PeerId peer = client.connect(a.endpoint());
        u32 next = 0, wrong = 0, sent = 0;
        f64 time = 0.0;
        for (u32 frame = 0; frame < 3000; ++frame) {
            server.update(time += 0.02);
            client.update(time);
            for (NetEvent e; server.next(e);) {
                if (e.kind == NetEvent::Kind::Disconnected) ++wrong, NT_LOG_INFO("NetworkTests", "mode %u, frame %u: the server lost it: %s", mode, frame, name(e.reason));
                if (e.kind == NetEvent::Kind::Message) wrong += e.data.size() != 100 || BinaryReader(e.data).read<u32>() != next++;
            }
            for (NetEvent e; client.next(e);) {
                if (e.kind == NetEvent::Kind::Disconnected) ++wrong, NT_LOG_INFO("NetworkTests", "mode %u, frame %u: the client lost it: %s", mode, frame, name(e.reason));
            }
            if (client.connected(peer) && server.peerCount() == 1) left.mode = right.mode = mode;
            if (client.connected(peer) && sent < 500) {
                Array<u8> data;
                data.resize(100);
                for (u8& byte : data) byte = 0;
                copyMemory(data.data(), &sent, 4);
                sent += client.send(peer, 0, data);
            }
            server.flush();
            client.flush();
        }
        NT_EXPECT_EQ(sent, 500u);
        NT_EXPECT_EQ(next, 500u);
        NT_EXPECT_EQ(wrong, 0u);
    }
    // One that starts again at the same address takes the place of the one before.
    Pair p;
    NT_REQUIRE(p.join());
    const PeerId first = p.atServer;
    {
        Host again(p.clientSide, allChannels());
        const PeerId peer = again.connect(p.a.endpoint());
        for (u32 i = 0; i < 10; ++i) {
            p.server.update(p.time += 0.05);
            again.update(p.time);
        }
        NT_EXPECT(again.connected(peer) && !p.server.connected(first) && p.server.peerCount() == 1);
    }
}

// Whoever is connected can send what they want: it is checked, though it comes from the right one.
NT_TEST(Host, WrongMessages) {
    const HostDesc desc = allChannels();
    Array<Array<u8>> good;
    Connection a(desc, 0.0), b(desc, 0.0);
    const auto ignore = [](u32, Array<u8>&&) {};
    const FunctionRef<void(u32, Array<u8>&&)> out = ignore;
    f64 time = 0.0;
    for (u32 i = 0; i < 40; ++i) {
        time += 0.02;
        Array<u8> data;
        data.resize(i % 7 == 0 ? 3000 : 20);
        for (u32 channel = 0; channel < 4; ++channel) a.send(channel, data);
        BinaryWriter w;
        u64 number = 0;
        while (a.build(w, number, time, true)) {
            a.sent(static_cast<u32>(w.size()), time);
            Array<u8> copy;
            for (const u8 byte : w.bytes()) copy.push(byte);
            NT_EXPECT(b.receive(number, w.bytes(), time, out));
            good.push(move(copy));
        }
        while (b.build(w, number, time, true)) {
            b.sent(static_cast<u32>(w.size()), time);
            NT_EXPECT(a.receive(number, w.bytes(), time, out));
        }
        a.update(time);
        b.update(time);
    }
    PeerStats s;
    a.fill(s);
    NT_EXPECT(s.queued == 0);
    u32 bytes = 0;
    for (u32 i = 0; i < good.size(); i += 3) {
        Connection fresh(desc, 0.0);
        for (u32 k = 0; k < 3; ++k) { // so that it has sent some, and acknowledgements can be right
            BinaryWriter w;
            u64 number = 0;
            fresh.send(0, good[0]);
            if (fresh.build(w, number, 0.0, false)) fresh.sent(100, 0.0);
        }
        u64 number = 1;
        const auto count = [&](u32, Array<u8>&& data) { bytes += data.size(); };
        test::fuzz(good[i], [&](Span<const u8> data) { fresh.receive(number++, data, 0.0, FunctionRef<void(u32, Array<u8>&&)>(count)); }, 1000);
        fresh.update(1.0);
    }
    NT_EXPECT(bytes > 0);
    // Garbage from strangers
    Pair p;
    NT_REQUIRE(p.join());
    Pcg32 random(9);
    LocalNetwork::Port& stranger = p.network.add();
    for (u32 i = 0; i < 5000; ++i) {
        u8 packet[200];
        for (u8& byte : packet) byte = static_cast<u8>(random.nextU32());
        packet[0] = static_cast<u8>(random.nextU32() % 9);
        Transport& from = i & 1 ? static_cast<Transport&>(stranger) : p.b;
        from.send(p.a.endpoint(), {packet, random.nextU32() % 200});
        if (i % 100 == 0) p.run(0.02);
    }
    NT_EXPECT(p.client.connected(p.atClient) && p.server.connected(p.atServer) && p.server.peerCount() == 1);
}

#if !NT_PLATFORM_WEB

NT_TEST(Host, RealSockets) {
    UdpTransport udp, udpClient;
    WebSocketTransport web, webClient;
    NT_REQUIRE(udp.open(platform::NetAddress::loopback(0)) && web.listen(platform::NetAddress::loopback(0)) && udpClient.open(platform::NetAddress::loopback(0)));
    TransportGroup both;
    both.add(udp);
    both.add(web);
    Host server(both, allChannels()), one(udpClient, allChannels()), two(webClient, allChannels());
    server.listen();
    const PeerId a = one.connect(UdpTransport::to(udp.socket().address()));
    const PeerId b = two.connect(webClient.connect(String::format("ws://%s", web.address().text().cStr()).view()));
    Array<u8> large;
    for (u32 i = 0; i < 300'000; ++i) large.push(static_cast<u8>(i >> 3));
    u32 answers = 0, gone = 0;
    bool sent = false;
    Host* const all[] = {&server, &one, &two};
    for (const f64 end = platform::secondsNow() + 20.0; platform::secondsNow() < end && answers < 2;) {
        for (Host* h : all) h->update(platform::secondsNow());
        for (NetEvent e; server.next(e);) {
            if (e.kind == NetEvent::Kind::Message) server.send(e.peer, 0, e.data);
        }
        for (Host* h : all) {
            for (NetEvent e; h != &server && h->next(e);) {
                if (e.kind != NetEvent::Kind::Message) continue;
                bool same = e.data.size() == large.size();
                for (u32 i = 0; i < large.size() && same; ++i) same = e.data[i] == large[i];
                answers += same;
            }
        }
        if (!sent && one.connected(a) && two.connected(b)) sent = one.send(a, 0, large) && two.send(b, 0, large);
        for (Host* h : all) h->flush();
        platform::sleepSeconds(0.001);
    }
    NT_EXPECT(answers == 2 && server.peerCount() == 2);
    // The server notices at once when a browser closes its page.
    webClient.forget(two.endpointOf(b));
    for (const f64 end = platform::secondsNow() + 3.0; platform::secondsNow() < end && gone == 0;) {
        server.update(platform::secondsNow());
        for (NetEvent e; server.next(e);) gone += e.kind == NetEvent::Kind::Disconnected && e.reason == DisconnectReason::Gone;
        platform::sleepSeconds(0.001);
    }
    NT_EXPECT(gone == 1 && server.peerCount() == 1);
    // A stranger that says something and leaves is not kept.
    {
        WebSocketTransport stranger;
        const Endpoint to = stranger.connect(String::format("ws://%s", web.address().text().cStr()).view());
        bool said = false;
        u32 most = 0;
        for (const f64 end = platform::secondsNow() + 5.0; platform::secondsNow() < end && !(said && most > 0 && web.links() == 0);) {
            stranger.update(platform::secondsNow());
            server.update(platform::secondsNow());
            most = max(most, web.links());
            if (!said) said = stranger.send(to, bytesOf("hello"));
            else if (most > 0) stranger.forget(to);
            platform::sleepSeconds(0.001);
        }
        NT_EXPECT(said && most == 1 && web.links() == 0);
    }
}

#endif
