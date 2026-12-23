#include <Nothonics/Core/Guid.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/Time.h>
#include <Nothonics/Platform/BrowserLink.h>

// RFC 6455: a request of HTTP, then frames in both directions. Those of the client are masked, which is for old proxies and
// keeps nothing secret.

namespace nt::platform {
namespace {

// Only for the answer in the handshake, where it protects nothing
void sha1(StringView text, u8 (&out)[20]) {
    u32 h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
    Array<u8> data;
    for (const char c : text) data.push(static_cast<u8>(c));
    data.push(0x80);
    while (data.size() % 64 != 56) data.push(0);
    for (u32 i = 0; i < 8; ++i) data.push(static_cast<u8>(static_cast<u64>(text.size()) * 8 >> (56 - i * 8)));
    const auto turn = [](u32 v, u32 by) { return v << by | v >> (32 - by); };
    for (u32 at = 0; at < data.size(); at += 64) {
        u32 w[80];
        for (u32 i = 0; i < 16; ++i) w[i] = static_cast<u32>(data[at + i * 4]) << 24 | static_cast<u32>(data[at + i * 4 + 1]) << 16 | static_cast<u32>(data[at + i * 4 + 2]) << 8 | data[at + i * 4 + 3];
        for (u32 i = 16; i < 80; ++i) w[i] = turn(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        u32 a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (u32 i = 0; i < 80; ++i) {
            const u32 f = i < 20 ? (b & c) | (~b & d) : i < 40 ? b ^ c ^ d : i < 60 ? (b & c) | (b & d) | (c & d) : b ^ c ^ d;
            const u32 k = i < 20 ? 0x5A827999 : i < 40 ? 0x6ED9EBA1 : i < 60 ? 0x8F1BBCDC : 0xCA62C1D6;
            const u32 next = turn(a, 5) + f + e + k + w[i];
            e = d, d = c, c = turn(b, 30), b = a, a = next;
        }
        h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e;
    }
    for (u32 i = 0; i < 20; ++i) out[i] = static_cast<u8>(h[i / 4] >> (24 - i % 4 * 8));
}

String base64(Span<const u8> data) {
    constexpr const char* kLetters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    String out;
    for (usize i = 0; i < data.size(); i += 3) {
        const u32 have = static_cast<u32>(min(data.size() - i, usize{3}));
        u32 bits = static_cast<u32>(data[i]) << 16;
        if (have > 1) bits |= static_cast<u32>(data[i + 1]) << 8;
        if (have > 2) bits |= data[i + 2];
        for (u32 k = 0; k < 4; ++k) out += k <= have ? kLetters[bits >> (18 - k * 6) & 63] : '=';
    }
    return out;
}

String answerTo(StringView key) {
    u8 hash[20];
    sha1((String(key) + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").view(), hash);
    return base64(hash);
}

StringView headerOf(StringView head, StringView name) {
    while (!head.empty()) {
        const usize end = head.find("\r\n");
        const StringView line = head.substr(0, end);
        head = end == StringView::kNotFound ? StringView() : head.substr(end + 2);
        const usize colon = line.find(":");
        if (colon != StringView::kNotFound && line.substr(0, colon).equalsIgnoreCase(name)) return line.substr(colon + 1).trimmed();
    }
    return {};
}

// "keep-alive, Upgrade" has "upgrade".
bool hasWord(StringView list, StringView word) {
    while (!list.empty()) {
        const usize comma = list.find(",");
        if (list.substr(0, comma).trimmed().equalsIgnoreCase(word)) return true;
        list = comma == StringView::kNotFound ? StringView() : list.substr(comma + 1);
    }
    return false;
}

constexpr u32 kLongestHead = 16 * 1024;
constexpr f64 kHandshakeTime = 10.0; // seconds
constexpr u8 kText = 1, kBinary = 2, kClose = 8, kPing = 9, kPong = 10;

} // namespace

struct WebSocket::Impl {
    TcpSocket tcp;
    NameLookup lookup;
    WebSocketState state = WebSocketState::Connecting;
    bool client = true, headSent = false, ending = false;
    String host, path, protocol, key;
    f64 since = secondsNow();
    u32 maxMessage = 16u << 20;
    Array<u8> in, out;
    u32 inAt = 0, outAt = 0;
    Array<u8> message; // of the frames so far
    bool inMessage = false;
    Array<Array<u8>> received;
    u32 next = 0;

    void end(WebSocketState how) {
        if (state == WebSocketState::Failed || state == WebSocketState::Closed) return;
        state = how;
        flush();
        tcp.close();
    }
    void text(StringView t) {
        for (const char c : t) out.push(static_cast<u8>(c));
    }
    void flush() {
        while (outAt < out.size()) {
            const u32 sent = tcp.send({out.data() + outAt, out.size() - outAt});
            if (sent == 0) break;
            outAt += sent;
        }
        if (outAt == out.size()) {
            out.clear();
            outAt = 0;
        } else if (outAt > 1u << 16) { // moves the rest to the front, now and then
            const u32 rest = out.size() - outAt;
            moveMemory(out.data(), out.data() + outAt, rest);
            out.resize(rest);
            outAt = 0;
        }
    }
    void frame(u8 kind, Span<const u8> data) {
        const usize size = data.size();
        const u8 masked = client ? 0x80 : 0;
        out.push(static_cast<u8>(0x80 | kind));
        if (size < 126) {
            out.push(static_cast<u8>(masked | size));
        } else if (size < 65536) {
            out.push(masked | 126);
            out.push(static_cast<u8>(size >> 8));
            out.push(static_cast<u8>(size));
        } else {
            out.push(masked | 127);
            for (u32 i = 0; i < 8; ++i) out.push(static_cast<u8>(static_cast<u64>(size) >> (56 - i * 8)));
        }
        u8 mask[4] = {};
        if (client) {
            secureRandomBytes(mask, 4);
            for (const u8 byte : mask) out.push(byte);
        }
        const u32 at = out.size();
        out.resize(at + static_cast<u32>(size));
        for (usize i = 0; i < size; ++i) out[at + static_cast<u32>(i)] = data[i] ^ mask[i & 3];
    }

    // The first lines of HTTP, when they are all there. False: not yet.
    bool head(StringView& lines, u32& size) {
        const StringView all(reinterpret_cast<const char*>(in.data()), in.size());
        const usize end = all.find("\r\n\r\n");
        if (end == StringView::kNotFound) {
            if (in.size() > kLongestHead) broken();
            return false;
        }
        lines = all.substr(0, end);
        size = static_cast<u32>(end) + 4;
        return true;
    }
    void broken() { end(WebSocketState::Failed); }

    void connecting(StringView origin) {
        if (secondsNow() - since > kHandshakeTime) return broken();
        if (client) {
            if (tcp.state() == TcpState::Closed) {
                const AsyncStatus found = lookup.status();
                if (found == AsyncStatus::Failed) return broken();
                if (found != AsyncStatus::Completed) return;
                NetAddress to = lookup.addresses()[0];
                for (const NetAddress& a : lookup.addresses()) { // IPv4 is what more servers listen to
                    if (!a.six) {
                        to = a;
                        break;
                    }
                }
                if (!tcp.connect(to)) return broken();
            }
            if (tcp.state() == TcpState::Failed) return broken();
            if (tcp.state() != TcpState::Connected) return;
            if (!headSent) {
                headSent = true;
                u8 random[16];
                secureRandomBytes(random, sizeof(random));
                key = base64(random);
                text(String::format("GET %s HTTP/1.1\r\nHost: %s\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: %s\r\nSec-WebSocket-Version: 13\r\n", path.cStr(), host.cStr(), key.cStr()).view());
                if (!protocol.empty()) text(String::format("Sec-WebSocket-Protocol: %s\r\n", protocol.cStr()).view());
                text("\r\n");
            }
        }
        flush();
        read();
        StringView lines;
        u32 size = 0;
        if (!head(lines, size)) {
            if (tcp.state() != TcpState::Connected && state == WebSocketState::Connecting) broken();
            return;
        }
        const StringView first = lines.substr(0, lines.find("\r\n"));
        const bool upgrade = headerOf(lines, "Upgrade").equalsIgnoreCase("websocket") && hasWord(headerOf(lines, "Connection"), "Upgrade");
        if (client) {
            if (!first.startsWith("HTTP/1.1 101") || !upgrade || headerOf(lines, "Sec-WebSocket-Accept") != answerTo(key.view())) return broken();
        } else {
            const StringView wanted = headerOf(lines, "Sec-WebSocket-Key");
            const char* refused = nullptr;
            if (!first.startsWith("GET ") || !upgrade || wanted.size() != 24) refused = "400 Bad Request";
            else if (headerOf(lines, "Sec-WebSocket-Version") != "13") refused = "426 Upgrade Required\r\nSec-WebSocket-Version: 13";
            else if (!origin.empty() && headerOf(lines, "Origin") != origin) refused = "403 Forbidden";
            if (refused) {
                text(String::format("HTTP/1.1 %s\r\nConnection: close\r\nContent-Length: 0\r\n\r\n", refused).view());
                return broken();
            }
            text(String::format("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n", answerTo(wanted).cStr()).view());
            const StringView offered = headerOf(lines, "Sec-WebSocket-Protocol"); // the first one: browsers want one of theirs
            if (!offered.empty()) text(String::format("Sec-WebSocket-Protocol: %s\r\n", String(offered.substr(0, offered.find(",")).trimmed()).cStr()).view());
            text("\r\n");
            flush();
        }
        inAt = size;
        state = WebSocketState::Open;
    }

    void read() {
        // Not without end: one that sends faster than the game takes it has to wait.
        while (in.size() - inAt < maxMessage + 64) {
            const u32 at = in.size();
            in.resize(at + 16 * 1024);
            const u32 count = tcp.receive({in.data() + at, 16 * 1024});
            in.resize(at + count);
            if (count == 0) break;
        }
    }

    void frames() {
        while (state == WebSocketState::Open) {
            const u8* const p = in.data() + inAt;
            const u32 have = in.size() - inAt;
            if (have < 2) break;
            const u8 kind = p[0] & 15;
            const bool last = p[0] & 0x80, masked = p[1] & 0x80;
            u64 size = p[1] & 127;
            u32 start = 2;
            if (size == 126) {
                if (have < 4) break;
                size = static_cast<u64>(p[2] << 8 | p[3]);
                start = 4;
            } else if (size == 127) {
                if (have < 10) break;
                size = 0;
                for (u32 i = 0; i < 8; ++i) size = size << 8 | p[2 + i];
                start = 10;
            }
            if ((p[0] & 0x70) || masked == client || size > maxMessage || message.size() + size > maxMessage || (kind >= 8 && (size > 125 || !last))) return broken();
            u8 mask[4] = {};
            if (masked) {
                if (have < start + 4) break;
                copyMemory(mask, p + start, 4);
                start += 4;
            }
            if (have < start + size) break;
            const u32 count = static_cast<u32>(size);
            const u8* const data = p + start;
            inAt += start + count;
            if (kind == kPing) {
                u8 copy[125];
                for (u32 i = 0; i < count; ++i) copy[i] = data[i] ^ mask[i & 3];
                frame(kPong, {copy, count});
            } else if (kind == kClose) {
                if (!ending) frame(kClose, {});
                return end(WebSocketState::Closed);
            } else if (kind == kText || kind == kBinary || kind == 0) {
                if ((kind == 0) != inMessage) return broken();
                const u32 at = message.size();
                message.resize(at + count);
                for (u32 i = 0; i < count; ++i) message[at + i] = data[i] ^ mask[i & 3];
                inMessage = !last;
                if (last) {
                    received.push(move(message));
                    message = {};
                }
            } else if (kind != kPong) {
                return broken();
            }
        }
        if (inAt == in.size()) {
            in.clear();
            inAt = 0;
        } else if (inAt > 1u << 16) {
            const u32 rest = in.size() - inAt;
            moveMemory(in.data(), in.data() + inAt, rest);
            in.resize(rest);
            inAt = 0;
        }
    }

    void update(StringView origin = {}) {
        if (state == WebSocketState::Connecting) connecting(origin);
        if (state != WebSocketState::Open) return;
        flush();
        read();
        frames();
        if (state != WebSocketState::Open) return;
        flush();
        if (tcp.state() != TcpState::Connected) state = WebSocketState::Closed;
    }
};

WebSocket::WebSocket() = default;
WebSocket::~WebSocket() { close(); }
WebSocket::WebSocket(WebSocket&&) noexcept = default;
WebSocket& WebSocket::operator=(WebSocket&&) noexcept = default;

bool WebSocket::connect(StringView url, StringView protocol) {
    close();
    if (!url.startsWith("ws://") || url.contains("\r") || url.contains("\n") || url.contains(" ") || protocol.contains("\n")) return false;
    url = url.removePrefix(5);
    const usize slash = url.find("/");
    m = makeUnique<Impl>();
    m->host = url.substr(0, slash);
    m->path = slash == StringView::kNotFound ? StringView("/") : url.substr(slash);
    m->protocol = protocol;
    if (!m->lookup.begin(m->host.view(), 80)) m->state = WebSocketState::Failed;
    return m->state != WebSocketState::Failed;
}

WebSocketState WebSocket::state() {
    if (!m) return WebSocketState::Closed;
    m->update();
    // What came before the end can still be read.
    return m->state != WebSocketState::Open && m->next < m->received.size() ? WebSocketState::Open : m->state;
}

bool WebSocket::send(Span<const u8> message) {
    if (!m || m->state != WebSocketState::Open) return false;
    m->frame(kBinary, message);
    m->flush();
    return true;
}

bool WebSocket::receive(Array<u8>& message) {
    if (!m) return false;
    if (m->next == m->received.size()) {
        m->received.clear();
        m->next = 0;
        m->update();
        if (m->received.empty()) return false;
    }
    message = move(m->received[m->next++]);
    return true;
}

u32 WebSocket::queued() const { return m ? m->out.size() - m->outAt : 0; }

void WebSocket::close() {
    if (m && m->state == WebSocketState::Open) {
        m->ending = true;
        m->frame(kClose, {});
        m->end(WebSocketState::Closed);
    }
    m.reset();
}

NetAddress WebSocket::peer() const { return m ? m->tcp.peer() : NetAddress{}; }
NetAddress WebSocket::local() const { return m ? m->tcp.local() : NetAddress{}; }

// Programs have sockets instead.
BrowserLink::BrowserLink() = default;
BrowserLink::~BrowserLink() = default;
BrowserLink::BrowserLink(BrowserLink&&) noexcept = default;
BrowserLink& BrowserLink::operator=(BrowserLink&&) noexcept = default;
bool BrowserLink::supported(Kind) { return false; }
bool BrowserLink::connect(Kind, StringView) { return false; }
WebSocketState BrowserLink::state() const { return WebSocketState::Failed; }
bool BrowserLink::send(Span<const u8>) { return false; }
bool BrowserLink::receive(Array<u8>&) { return false; }
void BrowserLink::close() { m.reset(); }

// --- Server -------------------------------------------------------------------------------------------------------------------

struct WebSocketServer::Impl {
    TcpListener listener;
    String origin;
    Desc desc;
    Array<WebSocket> waiting;
};

WebSocketServer::WebSocketServer() = default;
WebSocketServer::~WebSocketServer() = default;

bool WebSocketServer::open(const NetAddress& address, const Desc& desc) {
    m = makeUnique<Impl>();
    m->origin = desc.origin;
    m->desc = desc;
    if (!m->listener.open(address)) m.reset();
    return m.get() != nullptr;
}
void WebSocketServer::close() { m.reset(); }
bool WebSocketServer::isOpen() const { return m.get() != nullptr; }
NetAddress WebSocketServer::address() const { return m ? m->listener.address() : NetAddress{}; }

bool WebSocketServer::accept(WebSocket& socket) {
    if (!m) return false;
    TcpSocket tcp;
    while (m->waiting.size() < m->desc.maxWaiting && m->listener.accept(tcp)) {
        WebSocket s;
        s.m = makeUnique<WebSocket::Impl>();
        s.m->client = false;
        s.m->maxMessage = m->desc.maxMessage;
        s.m->tcp = move(tcp);
        m->waiting.push(move(s));
    }
    for (u32 i = 0; i < m->waiting.size();) {
        WebSocket::Impl& s = *m->waiting[i].m;
        if (s.state == WebSocketState::Connecting) s.connecting(m->origin.view());
        if (s.state == WebSocketState::Connecting) {
            ++i;
            continue;
        }
        const bool open = s.state == WebSocketState::Open;
        if (open) socket = move(m->waiting[i]);
        m->waiting.removeAt(i);
        if (open) return true;
    }
    return false;
}

} // namespace nt::platform
