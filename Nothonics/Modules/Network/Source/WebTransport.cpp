#include <Nothonics/Core/Calendar.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Network/WebTransport.h>

#include "BrowserLinks.h"
#include "Http3.h"

namespace nt::network {

using platform::NetAddress;

#if NT_PLATFORM_WEB

struct WebTransport::Impl {
    BrowserLinks links;
};
WebTransport::WebTransport() : m(makeUnique<Impl>()) {}
WebTransport::~WebTransport() = default;
bool WebTransport::listen(const NetAddress&, StringView) { return false; }
NetAddress WebTransport::address() const { return {}; }
String WebTransport::invite(StringView) const { return {}; }
u32 WebTransport::links() const { return m->links.count(); }
Endpoint WebTransport::connect(StringView invitation) { return m->links.connect(platform::BrowserLink::Kind::WebTransport, invitation); }
bool WebTransport::send(const Endpoint& to, Span<const u8> packet) { return m->links.send(to, packet); }
i32 WebTransport::receive(Span<u8> buffer, Endpoint& from) { return m->links.receive(buffer, from); }
void WebTransport::update(f64) {}
bool WebTransport::isGone(const Endpoint& endpoint) { return m->links.isGone(endpoint); }
void WebTransport::forget(const Endpoint& endpoint) { m->links.forget(endpoint); }

#else

namespace {
constexpr u32 kMostLinks = 4096;
constexpr f64 kOpening = 10.0; // seconds for a handshake
constexpr f64 kRenew = 86400.0; // a certificate that ends within a day is not given out any more
f64 clock() { return static_cast<f64>(Timestamp::now().nanoseconds) * 1e-9; }
u64 keyOf(const QuicId& id) { return hash64(id.bytes, id.size); }
} // namespace

struct WebTransport::Impl {
    struct Link {
        u32 id = 0;
        NetAddress peer;
        WebSession session;
        QuicId first; // that the client has chosen
        platform::NameLookup lookup;
        u8 hash[32] = {};
        String host, authority, path;
        f64 since = 0.0;
        bool client = false, started = false, was = false, over = false;
    };
    platform::UdpSocket socket;
    String origin;
    Array<UniquePtr<Identity>> identities; // the last one is that of now; handshakes may still use one before
    Array<UniquePtr<Link>> links;
    HashMap<u64, Link*> byId;
    bool server = false;
    u32 next = 1, turn = 0;
    f64 now = 0.0, looked = 0.0;

    Link* find(u32 id) {
        for (const UniquePtr<Link>& l : links) {
            if (l->id == id) return l.get();
        }
        return nullptr;
    }
    bool renew() {
        UniquePtr<Identity> identity = makeUnique<Identity>();
        if (!identity->create()) return false;
        identities.push(move(identity));
        if (identities.size() > 2) identities.removeAt(0);
        return true;
    }
    void remove(u32 index) {
        Link& l = *links[index];
        byId.remove(keyOf(l.first));
        byId.remove(keyOf(l.session.quic().id()));
        links.removeAt(index);
    }
    void flush(Link& l) {
        if (!l.started) return;
        Array<u8> packet;
        for (u32 i = 0; i < 256 && l.session.transmit(packet, now); ++i) socket.send(l.peer, packet);
    }
    void read() {
        u8 buffer[2048];
        NetAddress from;
        for (i32 size = 0; (size = socket.receive(buffer, from)) >= 0;) {
            const Span<u8> packet(buffer, static_cast<usize>(size));
            QuicHead head;
            if (!readQuicHead(packet, head)) continue;
            Link* link = nullptr;
            if (Link** const known = byId.find(keyOf(head.to))) link = *known;
            if (!link && server && head.longer && head.kind == 0 && size >= 1200) link = welcome(head, from);
            if (!link) continue;
            link->session.receive(packet, now);
            // After a router has given it another port. Those who only repeat packets get answers that they cannot read.
            if (!link->client) link->peer = from;
        }
    }
    Link* welcome(const QuicHead& head, const NetAddress& from) {
        if (head.version != QuicConnection::kVersion) {
            // That is all we have. The list goes back with the ids the other way round.
            Array<u8> answer;
            ByteWriter w(answer);
            w.u8_(0xC0);
            w.u32_(0);
            w.u8_(head.from.size);
            w.bytes(head.from.span());
            w.u8_(head.to.size);
            w.bytes(head.to.span());
            w.u32_(QuicConnection::kVersion);
            socket.send(from, answer);
            return nullptr;
        }
        if (links.size() >= kMostLinks || head.to.size < 8) return nullptr;
        links.push(makeUnique<Link>());
        Link& l = *links.back();
        l.id = next++;
        l.peer = from;
        l.first = head.to;
        l.since = now;
        l.started = true;
        l.session.startServer(*identities.back(), origin, head.to, head.from, now);
        byId.set(keyOf(head.to), &l);
        byId.set(keyOf(l.session.quic().id()), &l);
        return &l;
    }
};

WebTransport::WebTransport() : m(makeUnique<Impl>()) {}
WebTransport::~WebTransport() {
    for (const UniquePtr<Impl::Link>& l : m->links) {
        l->session.close();
        m->flush(*l);
    }
}

bool WebTransport::listen(const NetAddress& address, StringView origin) {
    m->origin = origin;
    m->server = m->renew() && m->socket.open(address);
    return m->server;
}
NetAddress WebTransport::address() const { return m->socket.address(); }
String WebTransport::invite(StringView host) const {
    if (!m->server) return {};
    return String::format("https://%.*s:%u/#%s", static_cast<int>(host.size()), host.data(), static_cast<u32>(address().port), m->identities.back()->hashText().cStr());
}
u32 WebTransport::links() const { return m->links.size(); }

Endpoint WebTransport::connect(StringView invitation) {
    m->links.push(makeUnique<Impl::Link>());
    Impl::Link& l = *m->links.back();
    l.id = m->next++;
    l.client = true;
    l.since = -1.0; // the time is not known before update()
    // https://host:port/path#hash
    StringView rest = invitation.startsWith("https://") ? invitation.removePrefix(8) : invitation;
    usize end = 0, hash = 0;
    while (hash < rest.size() && rest[hash] != '#') ++hash;
    if (hash == rest.size() || !parseHash(rest.substr(hash + 1), l.hash)) {
        NT_LOG_WARNING("Network", "An invitation needs the hash of the certificate after a #: only browsers know authorities");
        l.over = true;
    }
    rest = rest.substr(0, hash);
    while (end < rest.size() && rest[end] != '/') ++end;
    l.authority = rest.substr(0, end);
    l.path = end < rest.size() ? String(rest.substr(end)) : String("/");
    usize colon = l.authority.size();
    for (usize i = 0; i < l.authority.size(); ++i) {
        if (l.authority[static_cast<u32>(i)] == ':') colon = i;
    }
    l.host = l.authority.view().substr(0, colon);
    if (!l.over && !l.lookup.begin(l.authority, 443)) l.over = true;
    return {{}, l.id, 0};
}

bool WebTransport::send(const Endpoint& to, Span<const u8> packet) {
    Impl::Link* const l = m->find(to.link);
    if (!l || !l->session.send(packet)) return false;
    m->flush(*l);
    return true;
}

i32 WebTransport::receive(Span<u8> buffer, Endpoint& from) {
    Array<u8> data;
    for (u32 i = 0; i < m->links.size(); ++i) {
        Impl::Link& l = *m->links[m->turn++ % m->links.size()];
        if (!l.session.take(data)) continue;
        from = {l.client ? NetAddress{} : l.peer, l.id, 0};
        // Packets of a connection come from one endpoint, wherever they come from.
        if (!l.client) from.address = {};
        return giveTo(data, buffer);
    }
    return -1;
}

void WebTransport::update(f64 now) {
    m->now = now;
    if (m->server && now - m->looked > 60.0) {
        m->looked = now;
        if (m->identities.back()->until - clock() < kRenew) m->renew();
    }
    for (const UniquePtr<Impl::Link>& link : m->links) {
        Impl::Link& l = *link;
        if (l.since < 0.0) l.since = now;
        if (!l.client || l.started || l.over) continue;
        const platform::AsyncStatus status = l.lookup.status();
        if (status == platform::AsyncStatus::Pending) continue;
        if (l.lookup.addresses().empty()) {
            l.over = true;
            continue;
        }
        l.peer = l.lookup.addresses()[0];
        if (!m->socket.isOpen() && !m->socket.open(NetAddress::any(0, l.peer.six))) l.over = true;
        l.started = true;
        NetAddress number;
        l.session.startClient(l.hash, NetAddress::parse(l.host, number) ? StringView() : l.host.view(), l.authority, l.path, now);
        l.first = l.session.quic().id();
        m->byId.set(keyOf(l.first), &l);
    }
    m->read();
    for (u32 i = 0; i < m->links.size();) {
        Impl::Link& l = *m->links[i];
        m->flush(l);
        if (l.over && !l.client) { // seen by isGone() for one round
            m->remove(i);
            continue;
        }
        l.over = l.over || l.session.over() || (!l.session.open() && now - l.since > kOpening);
        ++i;
    }
}

bool WebTransport::isGone(const Endpoint& endpoint) {
    const Impl::Link* const l = m->find(endpoint.link);
    return !l || l->over;
}

void WebTransport::forget(const Endpoint& endpoint) {
    for (u32 i = 0; i < m->links.size(); ++i) {
        Impl::Link& l = *m->links[i];
        if (l.id != endpoint.link) continue;
        l.session.close();
        m->flush(l);
        m->remove(i);
        return;
    }
}

#endif

} // namespace nt::network
