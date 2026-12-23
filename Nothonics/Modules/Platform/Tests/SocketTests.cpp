#include <Nothonics/Core/Log.h>
#include <Nothonics/Platform/Http.h>
#include <Nothonics/Platform/Time.h>
#include <Nothonics/Platform/BrowserLink.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::platform;

namespace {

Span<const u8> bytesOf(StringView text) { return {reinterpret_cast<const u8*>(text.data()), text.size()}; }
[[maybe_unused]] StringView textOf(const Array<u8>& data) { return {reinterpret_cast<const char*>(data.data()), data.size()}; }

bool reads(const char* text, const char* back, u16 port = 0) {
    NetAddress a;
    if (!NetAddress::parse(text, a, 9)) return false;
    if (a.text(false) != back) NT_LOG_INFO("PlatformTests", "%s: %s", text, a.text(false).cStr());
    NetAddress again;
    return a.text(false) == back && (port == 0 || a.port == port) && NetAddress::parse(a.text().view(), again) && again == a;
}

template <typename F>
bool until(const F& done, f64 seconds = 5.0) {
    const f64 end = secondsNow() + seconds;
    while (!done()) {
        if (secondsNow() > end) return false;
        sleepSeconds(0.001);
    }
    return true;
}

} // namespace

NT_TEST(Socket, Addresses) {
    NT_EXPECT(reads("10.0.0.7", "10.0.0.7", 9) && reads(" 192.168.1.255:80 ", "192.168.1.255", 80) && reads("[::1]:443", "::1", 443) && reads("::", "::", 9));
    NT_EXPECT(reads("2001:DB8:0:0:1:0:0:1", "2001:db8::1:0:0:1") && reads("fe80::1%12", "fe80::1%12") && reads("1:2:3:4:5:6:7:8", "1:2:3:4:5:6:7:8") && reads("1::", "1::"));
    NT_EXPECT(reads("::ffff:1.2.3.4", "::ffff:102:304") && reads("1:0:3:4:5:6:7:8", "1:0:3:4:5:6:7:8") && reads("0:0:1::", "0:0:1::"));
    NetAddress a;
    const char* const mistakes[] = {"", "1.2.3", "1.2.3.4.5", "256.1.1.1", "1.2.3.4:", "1.2.3.4:65536", "01.2.3.4", "a.b.c.d", "1:2:3", ":1", "1:", "1::2::3", "12345::", "[::1", "[::1]80", "1:2:3:4:5:6:7:8:9", "::1.2.3", "localhost"};
    for (const char* wrong : mistakes) {
        if (NetAddress::parse(wrong, a)) NT_LOG_ERROR("PlatformTests", "%s", wrong);
        NT_EXPECT(!NetAddress::parse(wrong, a));
    }
    NT_EXPECT(NetAddress::loopback(5).isLoopback() && NetAddress::loopback(5, true).isLoopback() && NetAddress::any(5).isAny() && !NetAddress::loopback(5).isAny());
    NT_EXPECT(NetAddress::v4(172, 20, 1, 1, 0).isPrivate() && !NetAddress::v4(172, 32, 1, 1, 0).isPrivate() && !NetAddress::v4(8, 8, 8, 8, 0).isPrivate());
    NT_EXPECT(!(NetAddress::loopback(5) == NetAddress::loopback(6)) && NetAddress::loopback(5).sameHost(NetAddress::loopback(6)) && !NetAddress::loopback(5).sameHost(NetAddress::loopback(5, true)));
}

NT_TEST(Socket, AddressFuzz) {
    const StringView seeds[] = {"[2001:db8::1%3]:80", "192.168.1.1:7777", "::ffff:1.2.3.4"};
    u32 wrong = 0;
    for (const StringView seed : seeds) {
        test::fuzz(bytesOf(seed), [&](Span<const u8> data) {
            NetAddress a, b;
            if (NetAddress::parse({reinterpret_cast<const char*>(data.data()), data.size()}, a)) wrong += !NetAddress::parse(a.text().view(), b) || !(a == b);
        });
    }
    NT_EXPECT_EQ(wrong, 0u);
}

#if !NT_PLATFORM_WEB

// Only on the loopback address: others make the firewall ask.
NT_TEST(Socket, Udp) {
    for (u32 version = 0; version < 2; ++version) {
        const bool six = version == 1;
        UdpSocket a, b;
        NT_REQUIRE(a.open(NetAddress::loopback(0, six)) && b.open(NetAddress::loopback(0, six)));
        NT_EXPECT(a.address().port != 0 && !(a.address() == b.address()));
        u8 buffer[64];
        NetAddress from;
        NT_EXPECT(b.receive(buffer, from) == -1 && !b.wait(0.0));
        NT_EXPECT(a.send(b.address(), bytesOf("ping")) && a.send(b.address(), {}));
        NT_REQUIRE(b.wait(5.0));
        NT_EXPECT(b.receive(buffer, from) == 4 && buffer[3] == 'g' && from == a.address());
        NT_REQUIRE(b.wait(5.0));
        NT_EXPECT(b.receive(buffer, from) == 0);
        // Nobody is there: the socket goes on.
        UdpSocket gone;
        NT_REQUIRE(gone.open(NetAddress::loopback(0, six)));
        const NetAddress nobody = gone.address();
        gone.close();
        a.send(nobody, bytesOf("hello?"));
        NT_EXPECT(b.send(a.address(), bytesOf("pong")) && a.wait(5.0) && a.receive(buffer, from) == 4 && from == b.address());
        u8 small[2];
        NT_EXPECT(a.send(b.address(), bytesOf("too long")) && b.wait(5.0) && b.receive(small, from) == 2);
        UdpSocket second;
        NT_EXPECT(!second.open(a.address())); // taken
        UdpSocket moved = move(a);
        NT_EXPECT(!a.isOpen() && moved.isOpen() && moved.send(b.address(), bytesOf("x")));
    }
}

NT_TEST(Socket, Tcp) {
    TcpListener listener;
    NT_REQUIRE(listener.open(NetAddress::loopback(0)));
    TcpSocket client, server;
    NT_EXPECT(!listener.accept(server) && client.connect(listener.address()));
    NT_REQUIRE(until([&] { return client.state() != TcpState::Connecting; }) && client.state() == TcpState::Connected);
    NT_REQUIRE(listener.wait(5.0) && listener.accept(server));
    NT_EXPECT(server.peer().isLoopback());
    Array<u8> sent, received;
    for (u32 i = 0; i < 3'000'000; ++i) sent.push(static_cast<u8>(i * 7 >> 3));
    u32 out = 0;
    NT_REQUIRE(until([&] {
        out += client.send({sent.data() + out, sent.size() - out});
        u8 buffer[65536];
        for (u32 size; (size = server.receive(buffer)) > 0;) {
            for (u32 i = 0; i < size; ++i) received.push(buffer[i]);
        }
        return received.size() == sent.size();
    }));
    bool same = true;
    for (u32 i = 0; i < sent.size(); ++i) same = same && sent[i] == received[i];
    NT_EXPECT(same);
    // What was sent before the end arrives.
    NT_EXPECT(client.send(bytesOf("bye")) == 3);
    client.close();
    u8 buffer[16];
    u32 last = 0;
    NT_EXPECT(until([&] { return last += server.receive(buffer), server.state() == TcpState::Closed; }) && last == 3);
    const NetAddress nobody = listener.address();
    listener.close();
    NT_EXPECT(!client.connect(nobody) || until([&] { return client.state() == TcpState::Failed; }));
}

NT_TEST(Socket, Names) {
    NameLookup lookup;
    NT_EXPECT(lookup.begin("127.0.0.1:99", 1) && lookup.status() == AsyncStatus::Completed && lookup.addresses()[0].port == 99);
    NT_REQUIRE(lookup.begin("localhost:81", 1));
    NT_REQUIRE(until([&] { return lookup.status() != AsyncStatus::Pending; }));
    NT_REQUIRE(lookup.status() == AsyncStatus::Completed);
    for (const NetAddress& a : lookup.addresses()) NT_EXPECT(a.isLoopback() && a.port == 81);
    NT_EXPECT(!lookup.begin("", 1) && !lookup.begin("a:b", 1));
    NT_EXPECT(lookup.begin("localhost", 1)); // and goes before the answer is there
}

NT_TEST(Socket, WebSockets) {
    WebSocketServer server;
    NT_REQUIRE(server.open(NetAddress::loopback(0), {.origin = {}, .maxMessage = 1 << 20, .maxWaiting = 4}));
    WebSocket client, other;
    NT_REQUIRE(client.connect(String::format("ws://%s/game?x=1", server.address().text().cStr()).view(), "nothonics"));
    NT_REQUIRE(until([&] { return client.state(), server.accept(other); }));
    NT_REQUIRE(until([&] { return client.state() == WebSocketState::Open; }));
    // All three forms of a length, both ways
    Array<u8> message;
    const u32 sizes[] = {0, 1, 125, 126, 65535, 65536, 900'000};
    for (const u32 size : sizes) {
        Array<u8> data;
        for (u32 i = 0; i < size; ++i) data.push(static_cast<u8>(i ^ i >> 8));
        for (u32 way = 0; way < 2; ++way) {
            const bool up = way == 0;
            WebSocket &from = up ? client : other, &to = up ? other : client;
            NT_EXPECT(from.send(data));
            NT_REQUIRE(until([&] { return from.state(), to.receive(message); }));
            bool same = message.size() == size;
            for (u32 i = 0; i < size && same; ++i) same = message[i] == data[i];
            NT_EXPECT(same && from.queued() == 0);
        }
    }
    client.send(bytesOf("last words"));
    client.close();
    NT_EXPECT(client.state() == WebSocketState::Closed && !client.send(bytesOf("x")));
    NT_REQUIRE(until([&] { return other.receive(message); }));
    NT_EXPECT(textOf(message) == "last words" && until([&] { return other.state() == WebSocketState::Closed; }));
    // Too large
    NT_REQUIRE(client.connect(String::format("ws://%s", server.address().text().cStr()).view()));
    NT_REQUIRE(until([&] { return client.state(), server.accept(other); }));
    Array<u8> large;
    large.resize((1 << 20) + 1);
    NT_REQUIRE(until([&] { return client.state() == WebSocketState::Open; }));
    client.send(large);
    NT_EXPECT(until([&] { return client.state(), other.state() == WebSocketState::Failed; }) && !other.receive(message));
    NT_EXPECT(!client.connect("http://127.0.0.1") && !client.connect("ws://a b"));

    // What is no WebSocket gets an answer, and does not disturb the others.
    const auto ask = [&](const char* request) {
        TcpSocket raw;
        raw.connect(server.address());
        until([&] { return raw.state() != TcpState::Connecting; });
        raw.send(bytesOf(request));
        String answer;
        until([&] {
            u8 buffer[512];
            const bool accepted = server.accept(other);
            const u32 size = raw.receive(buffer);
            answer += StringView(reinterpret_cast<const char*>(buffer), size);
            return accepted || raw.state() != TcpState::Connected || answer.view().contains("\r\n\r\n");
        });
        return answer;
    };
    NT_EXPECT(ask("GET / HTTP/1.1\r\nHost: x\r\n\r\n").view().startsWith("HTTP/1.1 400"));
    NT_EXPECT(ask("nonsense\r\n\r\n").view().startsWith("HTTP/1.1 400"));
    // The example in RFC 6455
    const String answer = ask("GET /chat HTTP/1.1\r\nHost: server.example.com\r\nUpgrade: websocket\r\nConnection: keep-alive, Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n");
    NT_EXPECT(answer.view().contains("s3pPLMBiTxaQ9kYGzzhZRbK+xOo="));
    server.close();
    NT_REQUIRE(server.open(NetAddress::loopback(0), {.origin = "https://game.example", .maxMessage = 100, .maxWaiting = 4}));
    NT_EXPECT(ask("GET / HTTP/1.1\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nOrigin: https://evil.example\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n").view().startsWith("HTTP/1.1 403"));
}

// Damaged frames end the connection and nothing else.
NT_TEST(Socket, WebSocketFuzz) {
    WebSocketServer server;
    NT_REQUIRE(server.open(NetAddress::loopback(0), {.origin = {}, .maxMessage = 4096, .maxWaiting = 4}));
    const auto all = [](const auto& text) { return StringView(text, sizeof(text) - 1); };
    static constexpr char kLong[] = {'\x82', '\xFE', 0, '\x80', 'z', 'z', 'z', 'z'}; // 128 bytes, of which none come
    const StringView seeds[] = {all("\x82\x85\x01\x02\x03\x04hello\x89\x80\x01\x02\x03\x04\x02\x81zzzz1\x80\x81zzzz2\x88\x80zzzz"), StringView(kLong, sizeof(kLong))};
    u32 tooLong = 0;
    const auto send = [&](Span<const u8> data) {
        TcpSocket raw;
        WebSocket socket;
        raw.connect(server.address());
        until([&] { return raw.state() != TcpState::Connecting; });
        raw.send(bytesOf("GET / HTTP/1.1\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n"));
        raw.send(data);
        if (!until([&] { return server.accept(socket); }, 2.0)) return;
        Array<u8> message;
        for (u32 i = 0; i < 4; ++i) {
            while (socket.receive(message)) tooLong += message.size() > 4096;
        }
    };
    Pcg32 random(7);
    for (u32 i = 0; i < 400; ++i) { // each one is a connection: not as many as for files
        const Span<const u8> seed = bytesOf(seeds[i & 1]);
        Array<u8> data;
        for (const u8 byte : seed) data.push(byte);
        test::damage(data, random);
        send(data);
    }
    NT_EXPECT_EQ(tooLong, 0u);
}

NT_TEST(Http, Requests) {
    // A small server on the same thread
    TcpListener listener;
    NT_REQUIRE(listener.open(NetAddress::loopback(0)));
    const auto ask = [&](const HttpRequestDesc& given, StringView path, StringView answer, HttpRequest& request) {
        const String url = String::format("http://%s", listener.address().text().cStr()) + path;
        HttpRequestDesc desc = given;
        desc.url = url.view();
        String got;
        if (!request.begin(desc)) return String("not begun");
        TcpSocket socket;
        bool answered = false;
        until([&] {
            if (socket.state() == TcpState::Closed && !answered) listener.accept(socket);
            u8 buffer[1024];
            const u32 size = socket.receive(buffer);
            got += StringView(reinterpret_cast<const char*>(buffer), size);
            const usize end = got.view().find("\r\n\r\n");
            if (!answered && end != StringView::kNotFound && got.size() >= end + 4 + desc.body.size()) {
                socket.send(bytesOf(answer));
                socket.close();
                answered = true;
            }
            return request.status() != AsyncStatus::Pending;
        }, 20.0);
        return got;
    };
    HttpRequest request;
    const HttpHeader headers[] = {{"X-Token", "abc"}};
    const String got = ask({.method = "POST", .headers = headers, .body = "score=7"}, "/scores?a=b#part", "HTTP/1.1 201 Created\r\nContent-Length: 5\r\nX-Answer: Yes\r\nConnection: close\r\n\r\nsaved", request);
    NT_EXPECT(got.view().startsWith("POST /scores?a=b HTTP/1.1\r\n") && got.view().contains("X-Token: abc\r\n") && got.view().endsWith("\r\n\r\nscore=7"));
    NT_EXPECT(request.status() == AsyncStatus::Completed && request.httpStatus() == 201 && request.text() == "saved" && request.header("x-answer") == "Yes" && request.header("none").empty());
    ask({}, "/none", "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", request);
    NT_EXPECT(request.status() == AsyncStatus::Completed && request.httpStatus() == 404 && request.data().empty());
    ask({.maxSize = 10}, "/large", "HTTP/1.1 200 OK\r\nContent-Length: 12\r\nConnection: close\r\n\r\n123456789012", request);
    NT_EXPECT(request.status() == AsyncStatus::Failed && request.data().empty());
    const HttpHeader evil[] = {{"X", "a\r\nHost: other"}};
    NT_EXPECT(!request.begin({.url = "http://127.0.0.1/", .headers = evil}) && !request.begin({.url = "file:///C:/x"}) && !request.begin({.url = "nonsense"}));
    NT_EXPECT(request.begin({.url = "http://127.0.0.1:1/"}));
    request.cancel();
    NT_EXPECT(request.status() == AsyncStatus::Cancelled);
}

#else

NT_TEST(Socket, NoneInBrowsers) {
    UdpSocket udp;
    TcpSocket tcp;
    WebSocketServer server;
    NT_EXPECT(!socketsSupported() && !udp.open(NetAddress::loopback(0)) && !tcp.connect(NetAddress::loopback(80)) && !server.open(NetAddress::loopback(0)));
}

NT_ASYNC_TEST(Socket, WebSocketFails) {
    static WebSocket socket, wrong;
    if (step == 0) {
        NT_EXPECT(!wrong.connect("nonsense://"));
        NT_EXPECT(socket.connect("ws://127.0.0.1:9") && socket.state() == WebSocketState::Connecting && !socket.send({})); // nobody is there
        return false;
    }
    if (socket.state() == WebSocketState::Connecting) return false;
    NT_EXPECT(socket.state() == WebSocketState::Failed && socket.queued() == 0);
    socket.close();
    return true;
}

NT_ASYNC_TEST(Socket, BrowserLinkFails) {
    static BrowserLink link;
    if (step == 0) {
        BrowserLink wrong;
        NT_EXPECT(!wrong.connect(BrowserLink::Kind::WebTransport, "nonsense://") && !wrong.send({}));
#if NT_PLATFORM_WEB
        NT_EXPECT(BrowserLink::supported(BrowserLink::Kind::Rtc));
        NT_EXPECT(link.connect(BrowserLink::Kind::Rtc, "ws://127.0.0.1:9") && link.state() == WebSocketState::Connecting && !link.send({})); // nobody is there
#else
        NT_EXPECT(!BrowserLink::supported(BrowserLink::Kind::Rtc) && !link.connect(BrowserLink::Kind::Rtc, "ws://127.0.0.1:9"));
#endif
        return false;
    }
    if (link.state() == WebSocketState::Connecting) return false;
    NT_EXPECT(link.state() == WebSocketState::Failed);
    link.close();
    return true;
}

NT_ASYNC_TEST(Http, Requests) {
    static HttpRequest good, bad, large;
    if (step == 0) {
        NT_EXPECT(good.begin({.url = "data:text/plain,hello"}) && bad.begin({.url = "http://127.0.0.1:9/"}) && large.begin({.url = "data:text/plain,0123456789", .maxSize = 5}));
        HttpRequest gone;
        NT_EXPECT(gone.begin({.url = "data:text/plain,x"}));
        return false;
    }
    if (good.status() == AsyncStatus::Pending || bad.status() == AsyncStatus::Pending || large.status() == AsyncStatus::Pending) return false;
    NT_EXPECT(good.status() == AsyncStatus::Completed && good.httpStatus() == 200 && good.text() == "hello" && good.header("Content-Type").startsWith("text/plain"));
    NT_EXPECT(bad.status() == AsyncStatus::Failed && large.status() == AsyncStatus::Failed);
    return true;
}

#endif
