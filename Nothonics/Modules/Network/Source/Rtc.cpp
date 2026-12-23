#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Network/Rtc.h>

#include "BrowserLinks.h"
#include "Dtls.h"
#include "Sctp.h"
#include "Stun.h"

namespace nt::network {

using platform::NetAddress;
using platform::WebSocketState;

#if NT_PLATFORM_WEB

struct RtcTransport::Impl {
    BrowserLinks links;
};
RtcTransport::RtcTransport() : m(makeUnique<Impl>()) {}
RtcTransport::~RtcTransport() = default;
bool RtcTransport::listen(const RtcDesc&) { return false; }
NetAddress RtcTransport::address() const { return {}; }
u32 RtcTransport::links() const { return m->links.count(); }
Endpoint RtcTransport::connect(StringView url) { return m->links.connect(platform::BrowserLink::Kind::Rtc, url); }
bool RtcTransport::send(const Endpoint& to, Span<const u8> packet) { return m->links.send(to, packet); }
i32 RtcTransport::receive(Span<u8> buffer, Endpoint& from) { return m->links.receive(buffer, from); }
void RtcTransport::update(f64) {}
bool RtcTransport::isGone(const Endpoint& endpoint) { return m->links.isGone(endpoint); }
void RtcTransport::forget(const Endpoint& endpoint) { m->links.forget(endpoint); }

#else

namespace {
constexpr u32 kMostLinks = 4096, kMostAsking = 256;
constexpr f64 kOpening = 15.0; // seconds until the first message can be sent
constexpr f64 kSilence = 30.0; // seconds after which nobody is there any more

String randomText(u32 size) { // at most 64
    const Key random = Key::random();
    String text;
    for (u32 i = 0; i < size; ++i) text += "0123456789abcdef"[random.bytes[i / 2] >> (i % 2 * 4) & 15];
    return text;
}

// The description of one side (SDP), as far as it matters here
struct Description {
    String name, password, mid = "0";
    u8 hash[32] = {};
    NetAddress address; // the first one that can be used
};

bool isPlain(StringView text) {
    for (usize i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '+' || c == '/' || c == '-' || c == '_')) return false;
    }
    return !text.empty() && text.size() <= 256;
}

bool readDescription(StringView text, Description& out) {
    bool hashed = false, addressed = false;
    while (!text.empty()) {
        usize end = 0;
        while (end < text.size() && text[end] != '\n') ++end;
        StringView line = text.substr(0, end);
        text = text.substr(min(end + 1, text.size()));
        if (!line.empty() && line[line.size() - 1] == '\r') line = line.substr(0, line.size() - 1);
        const auto after = [&](StringView start, String& to) {
            if (line.startsWith(start)) to = line.removePrefix(start.size());
        };
        after("a=ice-ufrag:", out.name);
        after("a=ice-pwd:", out.password);
        after("a=mid:", out.mid);
        if (line.startsWith("a=fingerprint:sha-256 ")) {
            String digits;
            const StringView hash = line.removePrefix(22);
            for (usize i = 0; i < hash.size(); ++i) {
                if (hash[i] != ':') digits += hash[i];
            }
            hashed = parseHash(digits, out.hash);
        }
        if (line.startsWith("a=candidate:") && !addressed) {
            // candidate:1 1 udp 2130706431 192.0.2.1 7780 typ host
            StringView parts[6];
            StringView rest = line;
            for (StringView& part : parts) {
                usize size = 0;
                while (size < rest.size() && rest[size] != ' ') ++size;
                part = rest.substr(0, size);
                rest = rest.substr(min(size + 1, rest.size()));
            }
            u32 port = 0;
            for (usize i = 0; i < parts[5].size() && i < 5; ++i) port = port * 10 + static_cast<u32>(parts[5][i] - '0');
            addressed = parts[1] == "1" && (parts[2] == "udp" || parts[2] == "UDP") && port > 0 && port < 65536 && NetAddress::parse(parts[4], out.address);
            out.address.port = static_cast<u16>(port);
        }
    }
    return hashed && isPlain(out.name) && isPlain(out.password) && isPlain(out.mid);
}

String describe(const Description& d, bool answer) {
    String hash;
    for (u32 i = 0; i < 32; ++i) hash += String::format(i ? ":%02X" : "%02X", static_cast<u32>(d.hash[i]));
    const String ip = d.address.text(false);
    const char* const kind = d.address.six ? "IP6" : "IP4";
    String text = String::format("v=0\r\no=- 1 1 IN IP4 127.0.0.1\r\ns=-\r\nt=0 0\r\n%sa=group:BUNDLE %s\r\n", answer ? "a=ice-lite\r\n" : "", d.mid.cStr());
    text += String::format("m=application %u UDP/DTLS/SCTP webrtc-datachannel\r\nc=IN %s %s\r\n", answer ? static_cast<u32>(d.address.port) : 9u, kind, ip.cStr());
    text += String::format("a=mid:%s\r\na=ice-ufrag:%s\r\na=ice-pwd:%s\r\na=fingerprint:sha-256 %s\r\na=setup:%s\r\n", d.mid.cStr(), d.name.cStr(), d.password.cStr(), hash.cStr(), answer ? "passive" : "active");
    text += "a=sctp-port:5000\r\na=max-message-size:65536\r\n";
    if (answer) text += String::format("a=candidate:1 1 udp 2130706431 %s %u typ host\r\na=end-of-candidates\r\n", ip.cStr(), static_cast<u32>(d.address.port));
    return text;
}
} // namespace

struct RtcTransport::Impl {
    struct Link {
        u32 id = 0;
        bool client = false, over = false, there = false; // `there`: the address is known
        Description ours, theirs;
        NetAddress peer;
        Dtls dtls;
        Sctp sctp;
        bool dtlsBegun = false, sctpBegun = false;
        platform::WebSocket signal; // of a client, until the answer is there
        bool asked = false, answered = false;
        u64 tieBreak = 0;
        f64 since = 0.0, heard = 0.0, questioned = -1.0;
    };
    struct Asking {
        platform::WebSocket socket;
        f64 since = 0.0;
        bool answered = false;
    };
    platform::UdpSocket socket;
    platform::WebSocketServer server;
    NetAddress outside;
    bool hasOutside = false;
    Identity identity; // both sides tell each other its hash at every connection
    Array<Asking> asking;
    Array<UniquePtr<Link>> links;
    HashMap<NetAddress, Link*> byAddress;
    HashMap<u64, Link*> byName;
    u32 next = 1, turn = 0;
    f64 now = 0.0;

    Link* find(u32 id) {
        for (const UniquePtr<Link>& l : links) {
            if (l->id == id) return l.get();
        }
        return nullptr;
    }
    static u64 nameKey(StringView name) { return hash64(name.data(), name.size()); }
    bool prepare() { return !identity.certificate.empty() || identity.create(30.0); }
    Link& add() {
        links.push(makeUnique<Link>());
        Link& l = *links.back();
        l.id = next++;
        l.since = l.heard = now;
        l.ours.name = randomText(8);
        l.ours.password = randomText(32);
        copyMemory(l.ours.hash, identity.hash, 32);
        byName.set(nameKey(l.ours.name), &l);
        return l;
    }
    void setPeer(Link& l, const NetAddress& address) {
        if (l.there && l.peer == address) return;
        if (l.there) {
            if (Link** const old = byAddress.find(l.peer); old && *old == &l) byAddress.remove(l.peer);
        }
        l.peer = address;
        l.there = true;
        byAddress.set(address, &l);
    }
    void remove(u32 index) {
        Link& l = *links[index];
        byName.remove(nameKey(l.ours.name));
        if (Link** const old = byAddress.find(l.peer); old && *old == &l) byAddress.remove(l.peer);
        links.removeAt(index);
    }

    // What one layer wants to say goes down through the next.
    void flush(Link& l) {
        for (const Array<u8>& packet : l.sctp.out) l.dtls.send(packet);
        l.sctp.out.clear();
        for (const Array<u8>& packet : l.dtls.out) {
            if (l.there) socket.send(l.peer, packet);
        }
        l.dtls.out.clear();
    }
    void read() {
        u8 buffer[2048];
        NetAddress from;
        for (i32 size = 0; (size = socket.receive(buffer, from)) >= 0;) {
            const Span<u8> packet(buffer, static_cast<usize>(size));
            if (Stun::looksLikeIt(packet)) {
                readStun(packet, from);
                continue;
            }
            Link** const known = byAddress.find(from);
            if (!known || size == 0 || packet[0] < 20 || packet[0] > 63) continue; // DTLS begins so
            Link& l = **known;
            if (!l.dtlsBegun) continue;
            l.dtls.receive(packet, now);
            for (const Array<u8>& message : l.dtls.received) {
                beginSctp(l);
                l.sctp.receive(message, now);
            }
            l.dtls.received.clear();
        }
    }
    void readStun(Span<const u8> packet, const NetAddress& from) {
        Stun stun;
        if (!Stun::read(packet, stun)) return;
        if (stun.kind == Stun::Request) {
            const StringView user = stun.user;
            usize end = 0;
            while (end < user.size() && user[end] != ':') ++end;
            Link** const known = byName.find(nameKey(user.substr(0, end)));
            if (!known || !stun.provenBy((*known)->ours.password)) return;
            Link& l = **known;
            l.heard = now;
            if (!l.client && (stun.chosen || !l.there)) setPeer(l, from);
            Array<u8> answer;
            writeStunSuccess(stun.id, from, l.ours.password, answer);
            socket.send(from, answer);
        } else if (stun.kind == Stun::Success) {
            Link** const known = byAddress.find(from);
            if (!known || !(*known)->client || !stun.provenBy((*known)->theirs.password)) return;
            Link& l = **known;
            l.heard = now;
            if (l.dtlsBegun) return;
            l.dtlsBegun = true;
            l.dtls.start(identity, l.theirs.hash, true);
        }
    }
    void beginSctp(Link& l) {
        if (l.sctpBegun) return;
        l.sctpBegun = true;
        l.sctp.start(l.client, now);
    }

    // --- How they find out about each other

    void answerThoseWhoAsk() {
        for (platform::WebSocket s; server.accept(s);) {
            if (asking.size() >= kMostAsking) continue;
            Asking& a = asking.emplace();
            a.socket = move(s);
            a.since = now;
        }
        for (Asking& a : asking) {
            Array<u8> message;
            if (a.answered || a.socket.state() != WebSocketState::Open || !a.socket.receive(message)) continue;
            a.answered = true;
            Description theirs;
            if (links.size() >= kMostLinks || !readDescription(textOf(message), theirs)) {
                a.since = -kOpening;
                continue;
            }
            Link& l = add();
            l.theirs = move(theirs);
            l.ours.mid = l.theirs.mid;
            l.ours.address = hasOutside ? outside : a.socket.local();
            if (!hasOutside || outside.port == 0) l.ours.address.port = socket.address().port;
            l.dtlsBegun = true;
            l.dtls.start(identity, l.theirs.hash, false);
            a.socket.send(bytesOf(describe(l.ours, true)));
        }
        // They close it when they have the answer.
        asking.removeIf([&](Asking& a) { return now - a.since > kOpening || a.socket.state() == WebSocketState::Closed || a.socket.state() == WebSocketState::Failed; });
    }
    void ask(Link& l) {
        if (l.answered || l.over) return;
        Array<u8> message;
        if (l.signal.state() == WebSocketState::Open && !l.asked) {
            l.asked = true;
            l.ours.address = NetAddress::any(9);
            l.signal.send(bytesOf(describe(l.ours, false)));
        }
        if (l.signal.receive(message)) {
            l.answered = true;
            l.signal.close();
            if (!readDescription(textOf(message), l.theirs) || l.theirs.address.port == 0 || (!socket.isOpen() && !socket.open(NetAddress::any(0, l.theirs.address.six)))) {
                l.over = true;
                return;
            }
            setPeer(l, l.theirs.address);
            return;
        }
        l.over = l.signal.state() == WebSocketState::Closed || l.signal.state() == WebSocketState::Failed;
    }
    void question(Link& l) {
        if (!l.client || !l.there || l.over || now - l.questioned < (l.dtlsBegun ? 2.5 : 0.05)) return;
        l.questioned = now;
        const Key random = Key::random();
        u8 id[12];
        copyMemory(id, random.bytes, 12);
        Array<u8> packet;
        writeStunRequest(id, String::format("%s:%s", l.theirs.name.cStr(), l.ours.name.cStr()), l.theirs.password, l.tieBreak, packet);
        socket.send(l.peer, packet);
    }
};

RtcTransport::RtcTransport() : m(makeUnique<Impl>()) {}
RtcTransport::~RtcTransport() {
    for (const UniquePtr<Impl::Link>& l : m->links) {
        l->sctp.close();
        l->dtls.close();
        m->flush(*l);
    }
}

bool RtcTransport::listen(const RtcDesc& desc) {
    if (!m->prepare() || !m->server.open(desc.address, {.origin = desc.origin, .maxMessage = 16384, .maxWaiting = 64})) return false;
    // The same port, although that of TCP may have been any free one
    NetAddress address = desc.address;
    address.port = m->server.address().port;
    m->hasOutside = !desc.outside.isAny();
    m->outside = desc.outside;
    if (m->socket.open(address)) return true;
    m->server.close();
    return false;
}
NetAddress RtcTransport::address() const { return m->socket.address(); }
u32 RtcTransport::links() const { return m->links.size(); }

Endpoint RtcTransport::connect(StringView url) {
    const bool prepared = m->prepare();
    Impl::Link& l = m->add();
    l.client = true;
    l.since = -1.0; // the time is not known before update()
    const Key random = Key::random();
    l.tieBreak = hash64(random.bytes, 32);
    l.over = !prepared || !l.signal.connect(url);
    return {{}, l.id, 0};
}

bool RtcTransport::send(const Endpoint& to, Span<const u8> packet) {
    Impl::Link* const l = m->find(to.link);
    if (!l || l->over || !l->sctp.send(packet, m->now)) return false;
    m->flush(*l);
    return true;
}

i32 RtcTransport::receive(Span<u8> buffer, Endpoint& from) {
    for (u32 i = 0; i < m->links.size(); ++i) {
        Impl::Link& l = *m->links[m->turn++ % m->links.size()];
        if (l.sctp.received.empty()) continue;
        const Array<u8> data = move(l.sctp.received[0]);
        l.sctp.received.removeAt(0);
        from = {{}, l.id, 0};
        return giveTo(data, buffer);
    }
    return -1;
}

void RtcTransport::update(f64 now) {
    m->now = now;
    m->answerThoseWhoAsk();
    m->read();
    for (u32 i = 0; i < m->links.size();) {
        Impl::Link& l = *m->links[i];
        if (l.since < 0.0) l.since = l.heard = now;
        if (l.over && !l.client) { // seen by isGone() for one round
            m->remove(i);
            continue;
        }
        if (l.client) m->ask(l);
        m->question(l);
        if (l.dtlsBegun) l.dtls.update(now);
        if (l.client && l.dtls.open()) m->beginSctp(l);
        if (l.sctpBegun) l.sctp.update(now);
        m->flush(l);
        l.over = l.over || l.dtls.over() || l.sctp.over() || now - l.heard > kSilence || (!l.sctp.open() && now - l.since > kOpening);
        ++i;
    }
}

bool RtcTransport::isGone(const Endpoint& endpoint) {
    const Impl::Link* const l = m->find(endpoint.link);
    return !l || l->over;
}

void RtcTransport::forget(const Endpoint& endpoint) {
    for (u32 i = 0; i < m->links.size(); ++i) {
        Impl::Link& l = *m->links[i];
        if (l.id != endpoint.link) continue;
        l.sctp.close();
        m->flush(l);
        l.dtls.close();
        m->flush(l);
        m->remove(i);
        return;
    }
}

#endif

} // namespace nt::network
