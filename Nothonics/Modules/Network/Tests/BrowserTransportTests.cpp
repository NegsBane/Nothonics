// WebTransport and WebRTC, and the protocols that they are made of
#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Network/Host.h>
#include <Nothonics/Network/Rtc.h>
#include <Nothonics/Network/WebTransport.h>
#include <Nothonics/Platform/Time.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

#include "../Source/Wire.h"
#include "../Source/Dtls.h"
#include "../Source/Http3.h"
#include "../Source/Sctp.h"
#include "../Source/Stun.h"

using namespace nt;
using namespace nt::network;

namespace {
HostDesc oneChannel() {
    HostDesc desc;
    desc.protocol = 7;
    desc.channels.push(Delivery::Reliable);
    return desc;
}
} // namespace

#if NT_PLATFORM_WEB

// A browser with a server that is a program. Start this one's Windows version with --filter=Host.ServesBrowsers
// --argument=<seconds>, and this page with --argument=<one of the addresses that it prints>.
NT_ASYNC_TEST(Host, FromABrowser) {
    static WebTransport quic;
    static RtcTransport rtc;
    static Transport* way = nullptr;
    static UniquePtr<Host> host;
    static PeerId id;
    static Array<u8> large;
    static bool sent = false;
    if (test::argument().empty()) return true;
    if (step == 0) {
        const bool isQuic = test::argument().startsWith("https:");
        way = isQuic ? static_cast<Transport*>(&quic) : &rtc;
        const Endpoint to = isQuic ? quic.connect(test::argument()) : rtc.connect(test::argument());
        host = makeUnique<Host>(*way, oneChannel());
        id = host->connect(to);
        for (u32 i = 0; i < 200'000; ++i) large.push(static_cast<u8>(i >> 3));
        return false;
    }
    host->update(platform::secondsNow());
    bool answered = false;
    for (NetEvent e; host->next(e);) {
        NT_REQUIRE_ASYNC(e.kind != NetEvent::Kind::Disconnected);
        if (e.kind == NetEvent::Kind::Message) answered = sameBytes(e.data, large);
    }
    if (!sent && host->connected(id)) sent = host->send(id, 0, large);
    host->flush();
    if (!answered) return false;
    way->forget(host->endpointOf(id));
    host.reset();
    return true;
}

#else

namespace {

Array<u8> hex(StringView text) {
    Array<u8> out;
    u32 value = 0, digits = 0;
    for (usize i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c == ' ') continue;
        value = value << 4 | static_cast<u32>(c <= '9' ? c - '0' : c - 'a' + 10);
        if (++digits % 2 == 0) out.push(static_cast<u8>(value));
    }
    return out;
}
bool same(Span<const u8> a, StringView b) { return sameBytes(a, hex(b)); }

} // namespace

NT_TEST(BrowserProtocols, QuicKeysOfTheStandard) { // RFC 9001, A.1
    QuicKeys client, server;
    quicInitialKeys(QuicId::of(hex("8394c8f03e515708")), client, server);
    NT_EXPECT(same(client.secret.bytes, "c00cf151ca5be075ed0ebfb5c80323c42d6b7db67881289af4008f1f6c357aea"));
    NT_EXPECT(same(server.secret.bytes, "3c199828fd139efd216c155ad844cc81fb82fa8d7446fa7d78be803acdda951b"));
    NT_EXPECT(same(client.iv, "fa044b2f42a3fd3b46fb255c"));
    NT_EXPECT(same(server.iv, "0ac1493ca1905853b0bba03e"));
    // The mask for the head of the client's first packet, and that packet's nonce
    u8 mask[16];
    NT_REQUIRE(client.header.block(hex("d1b1c98dd7689fb8ec11d242b123dc9b").data(), mask));
    NT_EXPECT(same({mask, 5}, "437b9aec36"));
}

NT_TEST(BrowserProtocols, HuffmanOfTheStandard) { // RFC 7541, C.4 and C.6
    String text;
    NT_EXPECT(readHuffman(hex("f1e3c2e5f23a6ba0ab90f4ff"), text) && text == "www.example.com");
    text = {};
    NT_EXPECT(readHuffman(hex("a8eb10649cbf"), text) && text == "no-cache");
    text = {};
    NT_EXPECT(readHuffman(hex("d07abe941054d444a8200595040b8166e082a62d1bff"), text) && text == "Mon, 21 Oct 2013 20:13:21 GMT");
    Array<u8> block;
    ByteWriter w(block);
    w.u8_(0);
    w.u8_(0);
    writeHeader(w, ":method", "CONNECT");
    writeHeader(w, "origin", "https://example.com");
    Array<Header> headers;
    NT_REQUIRE(readHeaders(block, headers) && headers.size() == 2);
    NT_EXPECT(headers[0].name == ":method" && headers[0].value == "CONNECT" && headers[1].name == "origin" && headers[1].value == "https://example.com");
}

NT_TEST(BrowserProtocols, StunOfTheStandard) { // RFC 5769, 2.1 and 2.2
    const Array<u8> request = hex("000100582112a442b7e7a701bc34d686fa87dfae802200105354554e207465737420636c69656e74002400046e0001ff80290008932ff9b151263b36"
                                  "000600096576746a3a68367659202020000800149aeaa70cbfd8cb56781ef2b5b2d3f249c1b571a280280004e57a3bcf");
    Stun stun;
    NT_REQUIRE(Stun::read(request, stun));
    NT_EXPECT(stun.kind == Stun::Request && stun.user == "evtj:h6vY" && stun.provenBy("VOkJxbRl1RmTxUk/WvJxBt") && !stun.provenBy("VOkJxbRl1RmTxUk/WvJxBu"));
    const Array<u8> answer = hex("0101003c2112a442b7e7a701bc34d686fa87dfae8022000b7465737420766563746f7220002000080001a147e112a643"
                                 "000800142b91f599fd9e90c38c7489f92af9ba53f06be7d780280004c07d4c96");
    Stun reply;
    NT_REQUIRE(Stun::read(answer, reply));
    NT_EXPECT(reply.kind == Stun::Success && reply.address == platform::NetAddress::v4(192, 0, 2, 1, 32853) && reply.provenBy("VOkJxbRl1RmTxUk/WvJxBt"));
    // What is written can be read.
    Array<u8> packet;
    const u8 id[12] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
    writeStunRequest(id, "abc:de", "secret", 5, packet);
    Stun mine;
    NT_EXPECT(Stun::read(packet, mine) && mine.user == "abc:de" && mine.chosen && mine.provenBy("secret"));
    platform::NetAddress six = platform::NetAddress::loopback(4711, true);
    packet.clear();
    writeStunSuccess(id, six, "secret", packet);
    Stun other;
    NT_EXPECT(Stun::read(packet, other) && other.address == six && other.provenBy("secret"));
    packet[30] ^= 1;
    Stun damaged;
    NT_EXPECT(!Stun::read(packet, damaged));
}

NT_TEST(BrowserProtocols, SumsOfSctp) { // RFC 3720, B.4
    u8 data[32] = {};
    NT_EXPECT_EQ(crc32c(data), 0x8A9136AAu);
    for (u8& b : data) b = 0xFF;
    NT_EXPECT_EQ(crc32c(data), 0x62A8AB43u);
    for (u32 i = 0; i < 32; ++i) data[i] = static_cast<u8>(i);
    NT_EXPECT_EQ(crc32c(data), 0x46DD794Eu);
}

NT_TEST(BrowserProtocols, IdentityIsOneThatCanBeChecked) {
    Identity identity;
    NT_REQUIRE(identity.create());
    u8 hash[32];
    NT_EXPECT(parseHash(identity.hashText(), hash) && sameBytes(hash, identity.hash));
    NT_EXPECT(!parseHash("12", hash) && !parseHash("", hash));
    Array<u8> proof;
    const u8 data[] = {1, 2, 3};
    NT_REQUIRE(sign(identity, data, proof));
    NT_EXPECT(verify(identity.certificate, data, proof));
    proof[proof.size() - 1] ^= 1;
    NT_EXPECT(!verify(identity.certificate, data, proof));
}

// Two sessions with a net between them that loses packets, says them twice, and in another order
NT_TEST(BrowserProtocols, WebSessionOverABadNet) {
    Identity identity;
    NT_REQUIRE(identity.create());
    for (u32 seed = 0; seed < 12; ++seed) {
        Pcg32 random(seed + 1);
        const f32 loss = seed == 0 ? 0.0f : 0.2f;
        WebSession client, server;
        bool begun = false;
        f64 now = 1.0;
        client.startClient(identity.hash, "localhost", "localhost:1", "/", now);
        struct Flying {
            bool toServer;
            f64 at;
            Array<u8> data;
        };
        Array<Flying> net;
        u32 sent = 0, came = 0, wrong = 0;
        for (u32 step = 0; step < 8000 && came < 200; ++step, now += 0.005) {
            for (u32 side = 0; side < 2; ++side) {
                WebSession& s = side ? server : client;
                if (side && !begun) continue;
                Array<u8> packet;
                while (s.transmit(packet, now)) {
                    if (random.nextFloat() < loss) continue;
                    for (u32 copies = random.nextFloat() < loss * 0.3f ? 2u : 1u; copies > 0; --copies) {
                        Flying& f = net.emplace();
                        f.toServer = side == 0;
                        f.at = now + 0.02 + static_cast<f64>(random.nextFloat()) * 0.02;
                        ByteWriter(f.data).bytes(packet);
                    }
                }
            }
            for (u32 i = 0; i < net.size();) {
                if (net[i].at > now) {
                    ++i;
                    continue;
                }
                Array<u8> data = move(net[i].data);
                const bool toServer = net[i].toServer;
                net.removeAt(i);
                if (toServer && !begun) {
                    QuicHead head;
                    if (!readQuicHead(data, head) || !head.longer || head.kind != 0) continue;
                    begun = true;
                    server.startServer(identity, {}, head.to, head.from, now);
                }
                (toServer ? server : client).receive(data, now);
            }
            if (client.open() && server.open()) {
                u8 message[1200];
                for (u32 i = 0; i < 1200; ++i) message[i] = static_cast<u8>(sent + i);
                if (client.send(message)) ++sent;
                for (Array<u8> data; server.take(data);) server.send(data);
                for (Array<u8> data; client.take(data); ++came) {
                    bool right = data.size() == 1200;
                    for (u32 i = 1; i < 1200 && right; ++i) right = data[i] == static_cast<u8>(data[0] + i);
                    wrong += !right;
                }
            }
        }
        NT_EXPECT(came >= 200 && wrong == 0 && !client.over() && !server.over());
        client.close();
        Array<u8> packet;
        while (client.transmit(packet, now)) server.receive(packet, now);
        NT_EXPECT(server.over());
    }
}

NT_TEST(BrowserProtocols, DataChannelOverABadNet) {
    Identity identities[2];
    NT_REQUIRE(identities[0].create() && identities[1].create());
    for (u32 seed = 0; seed < 12; ++seed) {
        Pcg32 random(seed + 1);
        const f32 loss = seed == 0 ? 0.0f : 0.2f;
        struct Side {
            Dtls dtls;
            Sctp sctp;
            bool begun = false;
        } sides[2]; // the client, the server
        sides[0].dtls.start(identities[0], identities[1].hash, true);
        sides[1].dtls.start(identities[1], identities[0].hash, false);
        struct Flying {
            u32 to;
            f64 at;
            Array<u8> data;
        };
        Array<Flying> net;
        f64 now = 1.0;
        u32 sent = 0, came = 0, wrong = 0;
        for (u32 step = 0; step < 12000 && came < 200; ++step, now += 0.005) {
            for (u32 i = 0; i < net.size();) {
                if (net[i].at > now) {
                    ++i;
                    continue;
                }
                Array<u8> data = move(net[i].data);
                Side& s = sides[net[i].to];
                net.removeAt(i);
                s.dtls.receive(data, now);
                for (const Array<u8>& message : s.dtls.received) {
                    if (!s.begun) s.begun = true, s.sctp.start(&s == &sides[0], now);
                    s.sctp.receive(message, now);
                }
                s.dtls.received.clear();
            }
            if (sides[0].sctp.open() && sides[1].sctp.open()) {
                u8 message[1200];
                for (u32 i = 0; i < 1200; ++i) message[i] = static_cast<u8>(sent + i);
                if (sides[0].sctp.send(message, now)) ++sent;
                for (const Array<u8>& data : sides[1].sctp.received) sides[1].sctp.send(data, now);
                sides[1].sctp.received.clear();
                for (const Array<u8>& data : sides[0].sctp.received) {
                    bool right = data.size() == 1200;
                    for (u32 i = 1; i < 1200 && right; ++i) right = data[i] == static_cast<u8>(data[0] + i);
                    wrong += !right;
                    ++came;
                }
                sides[0].sctp.received.clear();
            }
            for (u32 i = 0; i < 2; ++i) {
                Side& s = sides[i];
                s.dtls.update(now);
                if (i == 0 && s.dtls.open() && !s.begun) s.begun = true, s.sctp.start(true, now);
                if (s.begun) s.sctp.update(now);
                for (const Array<u8>& packet : s.sctp.out) s.dtls.send(packet);
                s.sctp.out.clear();
                for (const Array<u8>& packet : s.dtls.out) {
                    if (random.nextFloat() < loss) continue;
                    Flying& f = net.emplace();
                    f.to = 1 - i;
                    f.at = now + 0.02 + static_cast<f64>(random.nextFloat()) * 0.02;
                    ByteWriter(f.data).bytes(packet);
                }
                s.dtls.out.clear();
            }
        }
        NT_EXPECT(came >= 200 && wrong == 0 && !sides[0].sctp.over() && !sides[1].sctp.over());
    }
}

// Those who are not who they say
NT_TEST(BrowserProtocols, OthersAreNotLetIn) {
    Identity right, wrong;
    NT_REQUIRE(right.create() && wrong.create());
    WebSession client, server;
    client.startClient(right.hash, "localhost", "localhost:1", "/", 1.0);
    bool begun = false;
    Array<u8> packet;
    for (f64 now = 1.0; now < 3.0; now += 0.01) {
        while (client.transmit(packet, now)) {
            QuicHead head;
            if (!begun && readQuicHead(packet, head)) begun = true, server.startServer(wrong, {}, head.to, head.from, now);
            server.receive(packet, now);
        }
        while (begun && server.transmit(packet, now)) client.receive(packet, now);
    }
    NT_EXPECT(!client.open() && !server.open() && client.over());

    Dtls a, b;
    a.start(wrong, right.hash, true);
    b.start(right, right.hash, false); // expects another client
    for (f64 now = 1.0; now < 3.0; now += 0.01) {
        a.update(now), b.update(now);
        for (Array<u8>& p : a.out) b.receive(p, now);
        a.out.clear();
        for (Array<u8>& p : b.out) a.receive(p, now);
        b.out.clear();
    }
    NT_EXPECT(!b.open() && b.over() && !a.open());
}

// What strangers send: all of this is read before anybody has shown who they are, or by those who have only said hello
namespace nt::network {
struct Inside {
    static void frames(WebSession& s, u32 kind, Span<const u8> payload) {
        bool answer = false;
        s.m_quic.readFrames(s.m_quic.space(kind), payload, answer, 2.0);
        s.step();
    }
};
} // namespace nt::network

NT_TEST(BrowserProtocols, DamagedPackets) {
    test::fuzz(hex("000100582112a442b7e7a701bc34d686fa87dfae802200105354554e207465737420636c69656e74002400046e0001ff80290008932ff9b151263b36"
                   "000600096576746a3a68367659202020000800149aeaa70cbfd8cb56781ef2b5b2d3f249c1b571a280280004e57a3bcf"),
               [](Span<const u8> data) {
                   Stun stun;
                   if (Stun::read(data, stun)) stun.provenBy("x");
               });
    Array<u8> block;
    ByteWriter w(block);
    w.u8_(0), w.u8_(0);
    writeHeader(w, ":method", "CONNECT");
    writeHeader(w, "origin", "https://example.com");
    w.bytes(hex("508cf1e3c2e5f23a6ba0ab90f4ff")); // a name of the table, and a value by Huffman
    test::fuzz(block, [](Span<const u8> data) {
        Array<Header> headers;
        readHeaders(data, headers);
    });
    QuicHead head;
    test::fuzz(hex("c300000001088394c8f03e5157080000449e00000002"), [&](Span<const u8> data) { readQuicHead(data, head); });

    // First packets of QUIC, whose key everybody knows
    Identity identity;
    NT_REQUIRE(identity.create());
    WebSession client;
    client.startClient(identity.hash, "localhost", "localhost:1", "/", 1.0);
    Array<u8> first;
    NT_REQUIRE(client.transmit(first, 1.0) && readQuicHead(first, head));
    test::fuzz(first, [&](Span<const u8> data) {
        WebSession server;
        server.startServer(identity, {}, head.to, head.from, 1.0);
        Array<u8> copy;
        ByteWriter(copy).bytes(data);
        server.receive(copy, 1.0);
    }, 60);
    QuicKeys keys, others;
    quicInitialKeys(head.to, keys, others);
    const u32 bodyAt = 1 + 4 + 1 + head.to.size + 1 + head.from.size + 1 + 2 + 4;
    u8 nonce[12];
    keys.nonce(0, nonce);
    u8 mask[16];
    NT_REQUIRE(keys.header.block(first.data() + bodyAt, mask));
    Array<u8> plain;
    ByteWriter(plain).bytes(first);
    plain[0] = static_cast<u8>(plain[0] ^ (mask[0] & 15));
    for (u32 i = 0; i < 4; ++i) plain[bodyAt - 4 + i] = static_cast<u8>(plain[bodyAt - 4 + i] ^ mask[1 + i]);
    Span<u8> body = plain.span().subspan(bodyAt, plain.size() - bodyAt - 16);
    NT_REQUIRE(keys.packet.open(nonce, Span<const u8>(plain).first(bodyAt), body, plain.data() + plain.size() - 16));
    test::fuzz(body, [&](Span<const u8> data) { // the hello of TLS, and frames
        WebSession server;
        server.startServer(identity, {}, head.to, head.from, 1.0);
        Inside::frames(server, 0, data);
    }, 400);

    // Those who have connected
    const auto connect = [&](WebSession& a, WebSession& b) {
        a.startClient(identity.hash, "localhost", "localhost:1", "/", 1.0);
        bool begun = false;
        Array<u8> packet;
        for (u32 i = 0; i < 20; ++i) {
            while (a.transmit(packet, 1.0 + i * 0.01)) {
                QuicHead h;
                if (!begun && readQuicHead(packet, h)) begun = true, b.startServer(identity, {}, h.to, h.from, 1.0);
                b.receive(packet, 1.0 + i * 0.01);
            }
            while (b.transmit(packet, 1.0 + i * 0.01)) a.receive(packet, 1.0 + i * 0.01);
        }
        return a.open() && b.open();
    };
    // Acknowledgements, numbers for flow, a new id, a stream of requests with headers, one of settings, and datagrams
    Array<u8> frames = hex("0205000105" "1040ff" "11004100" "1210" "18010008010203040506070800112233445566778899aabbccddeeff" "0e1000" "09" "310400aabbcc" "0404010a" "0504 01" "01" "1b0102030405060708");
    ByteWriter f(frames);
    f.u8_(0x0E), f.varint(4), f.varint(0), f.varint(block.size() + 2), f.varint(1), f.varint(block.size()), f.bytes(block);
    f.bytes(hex("0e0e000a000408330108012a2801" "31050011223344"));
    for (u32 round = 0; round < 12; ++round) {
        WebSession a, b;
        NT_REQUIRE(connect(a, b));
        Pcg32 random(round + 1);
        for (u32 i = 0; i < 200; ++i) {
            Array<u8> work;
            ByteWriter(work).bytes(frames.span().subspan(random.nextBelow(frames.size())));
            test::damage(work, random);
            Inside::frames(round % 2 ? a : b, 4, work);
        }
        Array<u8> packet;
        for (u32 i = 0; i < 20; ++i) (round % 2 ? a : b).transmit(packet, 3.0 + i);
    }

    // DTLS, whose first messages are open
    Dtls hello;
    hello.start(identity, identity.hash, true);
    hello.update(1.0);
    NT_REQUIRE(hello.out.size() == 1);
    test::fuzz(hello.out[0], [&](Span<const u8> data) {
        Dtls server;
        server.start(identity, identity.hash, false);
        Array<u8> copy;
        ByteWriter(copy).bytes(data);
        server.receive(copy, 1.0);
        server.update(1.1);
    }, 200);

    // SCTP, with sums that are right
    Array<u8> chunks = hex("1388138800000001" "00000000" "01000024" "11111111" "00100000" "00010001" "00000005" "c0000004" "8008000582000000" "00070008aabbccdd"
                           "00020014" "00000005" "00000000" "00000035" "aabbccdd" "00010014" "00000006" "00000000" "00000035" "aabbccdd" "03000014" "00000004" "00100000" "00010000" "00020003"
                           "04000008" "01020304" "c0000008" "00000009" "0b000004");
    test::fuzz(chunks, [&](Span<const u8> data) {
        if (data.size() < 12) return;
        for (u32 side = 0; side < 2; ++side) {
            Sctp sctp;
            sctp.start(side == 0, 1.0);
            // The tag that they have to use is in what it says first.
            Array<u8> packet;
            ByteWriter(packet).bytes(hex("1388138800000000000000000100001811111111001000000001000100000005"));
            for (u32 step = 0; step < 2; ++step) {
                for (u32 i = 0; i < 4; ++i) packet[8 + i] = 0;
                const u32 sum = crc32c(packet);
                for (u32 i = 0; i < 4; ++i) packet[8 + i] = static_cast<u8>(sum >> (i * 8));
                sctp.receive(packet, 1.0);
                if (sctp.out.empty() || sctp.out.back().size() < 20) break;
                u8 tag[4];
                copyMemory(tag, sctp.out.back().data() + 16, 4);
                packet.clear();
                ByteWriter(packet).bytes(data);
                copyMemory(packet.data() + 4, tag, 4);
            }
            sctp.update(2.0);
        }
    }, 4000);
}

namespace {
// A large message there and back, then the client leaves
void echo(test::Context& ntTestContext, Transport& serverSide, Transport& clientSide, const Endpoint& to) {
    Host server(serverSide, oneChannel()), client(clientSide, oneChannel());
    server.listen();
    const PeerId id = client.connect(to);
    Array<u8> large;
    for (u32 i = 0; i < 200'000; ++i) large.push(static_cast<u8>(i >> 3));
    bool sent = false, answered = false;
    for (const f64 end = platform::secondsNow() + 20.0; platform::secondsNow() < end && !answered;) {
        server.update(platform::secondsNow());
        client.update(platform::secondsNow());
        for (NetEvent e; server.next(e);) {
            if (e.kind == NetEvent::Kind::Message) server.send(e.peer, 0, e.data);
        }
        for (NetEvent e; client.next(e);) {
            if (e.kind == NetEvent::Kind::Message) answered = sameBytes(e.data, large);
        }
        if (!sent && client.connected(id)) sent = client.send(id, 0, large);
        server.flush();
        client.flush();
        platform::sleepSeconds(0.001);
    }
    NT_EXPECT(sent && answered && server.peerCount() == 1);
    clientSide.forget(client.endpointOf(id));
    u32 gone = 0;
    for (const f64 end = platform::secondsNow() + 3.0; platform::secondsNow() < end && gone == 0;) {
        server.update(platform::secondsNow());
        for (NetEvent e; server.next(e);) gone += e.kind == NetEvent::Kind::Disconnected && e.reason == DisconnectReason::Gone;
        platform::sleepSeconds(0.001);
    }
    NT_EXPECT(gone == 1 && server.peerCount() == 0);
}
} // namespace

NT_TEST(Host, OverWebTransport) {
    WebTransport server, client;
    NT_REQUIRE(server.listen(platform::NetAddress::loopback(0)));
    const String invitation = server.invite("127.0.0.1");
    echo(ntTestContext, server, client, client.connect(invitation));
    // Without the right hash there is no way in.
    const Endpoint wrong = client.connect("https://127.0.0.1:1/#12");
    client.update(platform::secondsNow());
    NT_EXPECT(client.isGone(wrong));
}

NT_TEST(Host, OverWebRtc) {
    RtcTransport server, client;
    NT_REQUIRE(server.listen({.address = platform::NetAddress::loopback(0)}));
    echo(ntTestContext, server, client, client.connect(String::format("ws://%s", server.address().text().cStr())));
}

NT_TEST(Host, ServesBrowsers) {
    f64 seconds = 0.0;
    for (usize i = 0; i < test::argument().size(); ++i) seconds = seconds * 10.0 + (test::argument()[i] - '0');
    if (seconds <= 0.0) return;
    WebTransport quic;
    RtcTransport rtc;
    NT_REQUIRE(quic.listen(platform::NetAddress::loopback(0)) && rtc.listen({.address = platform::NetAddress::loopback(0)}));
    consolePrint(ConsoleStream::Output, "%s\nws://%s\n", quic.invite("127.0.0.1").cStr(), rtc.address().text().cStr());
    TransportGroup both;
    both.add(quic);
    both.add(rtc);
    Host server(both, oneChannel());
    server.listen();
    for (const f64 end = platform::secondsNow() + seconds; platform::secondsNow() < end;) {
        server.update(platform::secondsNow());
        for (NetEvent e; server.next(e);) {
            consolePrint(ConsoleStream::Output, "event %u, %u bytes\n", static_cast<u32>(e.kind), static_cast<u32>(e.data.size()));
            if (e.kind == NetEvent::Kind::Message) server.send(e.peer, 0, e.data);
        }
        server.flush();
        platform::sleepSeconds(0.001);
    }
}

#endif
