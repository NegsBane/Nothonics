#include "Connection.h"

#include <Nothonics/Core/Guid.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Network/Token.h>

// How a connection begins. The server remembers nothing, and answers with less than it gets, until the client has shown that
// it is where it says: so nobody can fill the server with, or send its answers to, addresses of others.
//
//   client: Hello      protocol, the client's key for this connection
//   server: Cookie     time, proof
//   client: Request    all of that again, whether it knows the server's key, and the sealed data for onJoin
//   server: Accept     the server's key for this connection, and its sealed answer
//   both:   Data       sealed packets, with their number as the nonce
//
// The keys of the packets come from both keys of this connection, so that nobody can read old connections later, and from the
// server's lasting key, if the client knows it, so that no other server can answer.

namespace nt::network {
namespace {

enum Kind : u8 { kHello = 1, kCookie, kRequest, kAccept, kRefuse, kData, kEnd, kMeet };

constexpr u32 kVersion = 1; // of all this
constexpr f64 kTryAgain = 0.25, kCookieTime = 10.0;
constexpr u32 kMaxJoinData = 900;
constexpr u32 kDataHead = 3;

struct Join { // what both sides know after the request
    Key transcript, server; // the second: from the server's lasting key, or zero
};
Join joinOf(u64 protocol, const Key& client, const Key* serverOpen, const Key& serverShared) {
    KeyedHash h;
    h.add("Nothonics connection").add(protocol).add(client).add(serverOpen ? *serverOpen : Key{}).add(static_cast<u64>(serverOpen != nullptr));
    return {h.finish(), serverShared};
}
Key requestKey(const Join& j) { return KeyedHash(j.server.bytes).add("request").add(j.transcript).finish(); }
void packetKeys(const Join& j, const Key& serverNow, const Key& shared, Key& up, Key& down) {
    const auto of = [&](const char* way) { return KeyedHash(shared.bytes).add(way).add(j.server).add(j.transcript).add(serverNow).finish(); };
    up = of("to the server");
    down = of("to the client");
}

} // namespace

const char* name(DisconnectReason reason) {
    constexpr const char* kNames[] = {"none", "left", "timed out", "no answer", "refused", "full", "wrong version", "broken", "gone"};
    return kNames[static_cast<u32>(reason)];
}

struct Host::Peer {
    enum class State : u8 { Asking, Requesting, Connected };
    PeerId id;
    Endpoint endpoint;
    State state = State::Asking;
    bool client = false; // on this side
    Connection connection;
    KeyPair keys;     // the client's for this connection
    Key serverKey;    // lasting
    bool knowsServer = false;
    Array<u8> joinData;
    u64 cookieTime = 0;
    u8 cookie[16] = {};
    Key out, in;      // of packets
    Array<u8> accept; // the server's answer, in case it gets lost
    f64 since = -1.0, tried = -1e9; // since: when it was first tried (the last update may be long ago then)
    u64 user = 0;
    PeerStats stats;
    f64 rateSince = 0.0;
    u64 rateSent = 0, rateReceived = 0;

    Peer(const HostDesc& desc, f64 now) : connection(desc, now), rateSince(now) {}
};

Host::Host(Transport& transport, HostDesc desc) : m_transport(transport), m_desc(move(desc)) {
    if (m_desc.channels.empty()) {
        m_desc.channels.push(Delivery::Reliable);
        m_desc.channels.push(Delivery::Unreliable);
    }
    NT_VERIFY(m_desc.channels.size() <= 32, "a host has at most 32 channels");
    m_keys = KeyPair::of(m_desc.secret.isZero() ? Key::random() : m_desc.secret);
    m_cookieKey = Key::random();
}

Host::~Host() {
    for (const UniquePtr<Peer>& p : m_peers) {
        if (p) disconnect(p->id);
    }
}

// --- Peers --------------------------------------------------------------------------------------------------------------------

Host::Peer* Host::get(PeerId id) const { return id.index < m_peers.size() && m_peers[id.index] && m_peers[id.index]->id == id ? m_peers[id.index].get() : nullptr; }

Host::Peer& Host::create(const Endpoint& endpoint) {
    u32 index = 0;
    while (index < m_peers.size() && m_peers[index]) ++index;
    if (index == m_peers.size()) {
        m_peers.push(UniquePtr<Peer>());
        m_generations.push(0);
    }
    m_peers[index] = makeUnique<Peer>(m_desc, m_now);
    Peer& peer = *m_peers[index];
    peer.id = {index, ++m_generations[index]};
    peer.endpoint = endpoint;
    m_byEndpoint.insert(endpoint, index);
    return peer;
}

void Host::remove(Peer& peer) {
    m_connected -= peer.state == Peer::State::Connected;
    m_byEndpoint.remove(peer.endpoint);
    m_transport.forget(peer.endpoint);
    m_peers[peer.id.index].reset();
}

void Host::event(NetEvent::Kind kind, const Peer& peer, Array<u8>&& data) {
    Kept kept;
    kept.event.kind = kind;
    kept.event.peer = peer.id;
    kept.data = move(data);
    m_events.push(move(kept));
}

void Host::end(Peer& peer, DisconnectReason reason, u32 code, bool tell) {
    if (tell) {
        event(NetEvent::Kind::Disconnected, peer);
        m_events.back().event.reason = reason;
        m_events.back().event.code = code;
    }
    remove(peer);
}

bool Host::next(NetEvent& e) {
    if (m_nextEvent >= m_events.size()) return false;
    const Kept& kept = m_events[m_nextEvent++];
    e = kept.event;
    e.data = kept.data.span();
    return true;
}

PeerId Host::connect(const Endpoint& to, Span<const u8> data, const Key* serverKey) {
    if (data.size() > kMaxJoinData || m_byEndpoint.find(to)) return {};
    Peer& peer = create(to);
    peer.client = true;
    peer.keys = KeyPair::random();
    peer.knowsServer = serverKey != nullptr;
    if (serverKey) peer.serverKey = *serverKey;
    peer.joinData.resize(static_cast<u32>(data.size()));
    copyMemory(peer.joinData.data(), data.data(), data.size());
    return peer.id;
}

void Host::disconnect(PeerId id, u32 code) {
    Peer* const peer = get(id);
    if (!peer) return;
    if (peer->state == Peer::State::Connected) {
        send(*peer, false);
        // Its own key and nonce: numbers of packets never come to there.
        u8 packet[1 + 4 + kSealSize] = {kEnd};
        for (u32 i = 0; i < 4; ++i) packet[1 + i] = static_cast<u8>(code >> (i * 8));
        seal(peer->out, ~0ull, {packet, 1}, {packet + 1, 4}, packet + 5);
        for (u32 i = 0; i < 3; ++i) transmit(*peer, packet); // nobody would answer
    }
    remove(*peer);
}

bool Host::connected(PeerId id) const {
    const Peer* const p = get(id);
    return p && p->state == Peer::State::Connected;
}
void Host::peers(Array<PeerId>& out) const {
    out.clear();
    for (const UniquePtr<Peer>& p : m_peers) {
        if (p && p->state == Peer::State::Connected) out.push(p->id);
    }
}
Endpoint Host::endpointOf(PeerId id) const {
    const Peer* const p = get(id);
    return p ? p->endpoint : Endpoint{};
}
u64 Host::user(PeerId id) const {
    const Peer* const p = get(id);
    return p ? p->user : 0;
}
void Host::setUser(PeerId id, u64 value) {
    if (Peer* const p = get(id)) p->user = value;
}
u32 Host::room(PeerId id) const {
    const Peer* const p = get(id);
    return p && p->state == Peer::State::Connected ? p->connection.room() : 0;
}
PeerStats Host::stats(PeerId id) const {
    const Peer* const p = get(id);
    if (!p) return {};
    PeerStats s = p->stats;
    p->connection.fill(s);
    s.silence = m_now - p->connection.lastHeard();
    return s;
}

// --- Beginning ----------------------------------------------------------------------------------------------------------------

u64 Host::protocol() const {
    u64 hash = hashCombine(m_desc.protocol, kVersion);
    for (const Delivery d : m_desc.channels) hash = hashCombine(hash, static_cast<u64>(d) + 1);
    return hash;
}

Key Host::cookie(const Endpoint& from, Span<const u8> clientKey, u64 time) const {
    KeyedHash h(m_cookieKey.bytes);
    h.add(from.address.ip).add(static_cast<u64>(from.address.port) << 1 | from.address.six).add(static_cast<u64>(from.way) << 32 | from.link).add(clientKey).add(time);
    return h.finish();
}

void Host::ask(Peer& peer) { // again and again, until there is an answer
    peer.tried = m_now;
    BinaryWriter w;
    w.write(static_cast<u8>(peer.state == Peer::State::Asking ? kHello : kRequest));
    w.write(protocol());
    w.write(peer.keys.open);
    if (peer.state == Peer::State::Requesting) {
        w.write(peer.cookieTime);
        w.writeBytes(peer.cookie, 16);
        w.write(static_cast<u8>(peer.knowsServer));
        Key shared;
        if (peer.knowsServer && !agree(peer.keys.secret, peer.serverKey, shared)) return;
        const Join join = joinOf(protocol(), peer.keys.open, peer.knowsServer ? &peer.serverKey : nullptr, shared);
        Array<u8> data = peer.joinData;
        u8 tag[kSealSize];
        seal(requestKey(join), 0, {}, data.span(), tag); // the same bytes each time
        w.writeBytes(data.data(), data.size());
        w.writeBytes(tag, sizeof(tag));
    }
    transmit(peer, w.bytes());
}

void Host::refuse(const Endpoint& to, Span<const u8> clientKey, DisconnectReason reason, u32 code) {
    BinaryWriter w;
    w.write(static_cast<u8>(kRefuse));
    w.writeBytes(clientKey.data(), 8); // so that others cannot refuse in the server's name
    w.write(static_cast<u8>(reason));
    w.write(code);
    m_transport.send(to, w.bytes());
}

void Host::hello(const Endpoint& from, Span<const u8> data) {
    BinaryReader r(data);
    r.read<u8>();
    const u64 theirs = r.read<u64>();
    const Key client = r.read<Key>();
    if (r.failed() || !m_listens) return;
    if (theirs != protocol()) return refuse(from, client.bytes, DisconnectReason::WrongVersion, 0);
    const u64 time = static_cast<u64>(m_now * 1000.0);
    BinaryWriter w;
    w.write(static_cast<u8>(kCookie));
    w.writeBytes(client.bytes, 8);
    w.write(time);
    w.writeBytes(cookie(from, client.bytes, time).bytes, 16);
    m_transport.send(from, w.bytes());
}

void Host::request(const Endpoint& from, Span<u8> data) {
    BinaryReader r(data);
    r.read<u8>();
    const u64 theirs = r.read<u64>();
    const Key client = r.read<Key>();
    const u64 time = r.read<u64>();
    u8 proof[16];
    r.readBytes(proof, 16);
    const bool knows = r.read<u8>() != 0;
    if (r.failed() || !m_listens || r.remaining() < kSealSize || r.remaining() > kMaxJoinData + kSealSize) return;
    if (theirs != protocol()) return; // the hello was right, so this one is damaged
    const u64 now = static_cast<u64>(m_now * 1000.0);
    const Key expected = cookie(from, client.bytes, time);
    u32 different = 0;
    for (u32 i = 0; i < 16; ++i) different |= expected.bytes[i] ^ proof[i];
    if (different || time > now || now - time > static_cast<u64>(kCookieTime * 1000.0)) return;
    if (const u32* const known = m_byEndpoint.find(from)) {
        Peer& peer = *m_peers[*known];
        if (peer.keys.open == client) { // our answer was lost
            if (!peer.accept.empty()) transmit(peer, peer.accept);
            return;
        }
        if (peer.client) return;
        end(peer, DisconnectReason::TimedOut, 0, true); // it has started again
    }
    if (m_peers.size() - [&] {
            u32 free = 0;
            for (const UniquePtr<Peer>& p : m_peers) free += !p;
            return free;
        }() >= m_desc.maxPeers) {
        return refuse(from, client.bytes, DisconnectReason::Full, 0);
    }
    Key lasting;
    if (knows && !agree(m_keys.secret, client, lasting)) return;
    const Join join = joinOf(protocol(), client, knows ? &m_keys.open : nullptr, lasting);
    const Span<u8> body = data.subspan(r.position());
    const Span<u8> joinData = body.subspan(0, body.size() - kSealSize);
    // It fails if the client thinks of another server.
    if (!open(requestKey(join), 0, {}, joinData, joinData.data() + joinData.size())) return refuse(from, client.bytes, DisconnectReason::Refused, 0);
    JoinRequest wish;
    wish.from = from;
    wish.data = joinData;
    if (onJoin && !onJoin(wish)) return refuse(from, client.bytes, DisconnectReason::Refused, wish.code);
    NT_VERIFY(wish.answer.size() <= kMaxJoinData, "the answer to a player is too long");
    const KeyPair mine = KeyPair::random();
    Key shared;
    if (!agree(mine.secret, client, shared)) return;
    Peer& peer = create(from);
    peer.state = Peer::State::Connected;
    ++m_connected;
    peer.user = wish.user;
    peer.keys.open = client;
    packetKeys(join, mine.open, shared, peer.in, peer.out);
    BinaryWriter w;
    w.write(static_cast<u8>(kAccept));
    w.write(mine.open);
    u8 tag[kSealSize];
    seal(peer.out, 0, w.bytes(), wish.answer.span(), tag);
    w.writeBytes(wish.answer.data(), wish.answer.size());
    w.writeBytes(tag, sizeof(tag));
    for (const u8 b : w.bytes()) peer.accept.push(b);
    transmit(peer, peer.accept);
    event(NetEvent::Kind::Connected, peer);
}

// For a client: what the server says before there is a connection
void Host::answer(Peer& peer, Span<u8> data) {
    BinaryReader r(data);
    const u8 kind = r.read<u8>();
    if (kind == kCookie || kind == kRefuse) {
        u8 mine[8];
        r.readBytes(mine, 8);
        u32 different = 0;
        for (u32 i = 0; i < 8; ++i) different |= mine[i] ^ peer.keys.open.bytes[i];
        if (r.failed() || different) return;
    }
    if (kind == kCookie) {
        const u64 time = r.read<u64>();
        u8 proof[16];
        if (!r.readBytes(proof, 16)) return;
        peer.cookieTime = time;
        copyMemory(peer.cookie, proof, 16);
        peer.state = Peer::State::Requesting;
        ask(peer);
    } else if (kind == kRefuse) {
        const u8 reason = r.read<u8>();
        const u32 code = r.read<u32>();
        if (r.failed()) return;
        const bool known = reason == static_cast<u8>(DisconnectReason::Full) || reason == static_cast<u8>(DisconnectReason::WrongVersion);
        end(peer, known ? static_cast<DisconnectReason>(reason) : DisconnectReason::Refused, code, true);
    } else if (kind == kAccept && peer.state == Peer::State::Requesting) {
        const Key server = r.read<Key>();
        Key shared, lasting;
        if (r.failed() || r.remaining() < kSealSize || !agree(peer.keys.secret, server, shared)) return;
        if (peer.knowsServer && !agree(peer.keys.secret, peer.serverKey, lasting)) return;
        const Join join = joinOf(protocol(), peer.keys.open, peer.knowsServer ? &peer.serverKey : nullptr, lasting);
        Key up, down;
        packetKeys(join, server, shared, up, down);
        const Span<u8> head = data.subspan(0, r.position()), body = data.subspan(r.position(), r.remaining() - kSealSize);
        if (!open(down, 0, head, body, body.data() + body.size())) return; // somebody else
        peer.out = up;
        peer.in = down;
        peer.state = Peer::State::Connected;
        peer.connection.begin(m_now);
        peer.rateSince = m_now;
        ++m_connected;
        Array<u8> message;
        for (const u8 b : body) message.push(b);
        event(NetEvent::Kind::Connected, peer, move(message));
        send(peer, false); // the server learns from it that its answer has arrived
    }
}

// --- Finding each other -------------------------------------------------------------------------------------------------------

void Host::meet(u64 token, Span<const Endpoint> places, f64 seconds) {
    Meeting m{token, {}, -1.0, -1.0, seconds, false};
    for (const Endpoint& e : places) m.places.push(e);
    for (Meeting& old : m_meetings) {
        if (old.token != token) continue;
        old = move(m);
        return;
    }
    m_meetings.push(move(m));
}

void Host::greet(const Endpoint& to, u64 token, bool heard) {
    BinaryWriter w;
    w.write(static_cast<u8>(kMeet));
    w.write(token);
    w.write(static_cast<u8>(heard));
    m_transport.send(to, w.bytes());
}

void Host::greeting(const Endpoint& from, Span<const u8> data) {
    BinaryReader r(data);
    r.read<u8>();
    const u64 token = r.read<u64>();
    const bool heard = r.read<u8>() != 0;
    if (r.failed()) return;
    for (Meeting& m : m_meetings) {
        if (m.token != token) continue;
        if (!heard) return greet(from, token, true); // from wherever it came: a router may have given it another address
        if (m.met) return;
        m.met = true;
        Kept kept;
        kept.event.kind = NetEvent::Kind::Met;
        kept.event.token = token;
        kept.event.where = from;
        m_events.push(move(kept));
        return;
    }
}

void Host::updateMeetings() {
    for (u32 i = 0; i < m_meetings.size();) {
        Meeting& m = m_meetings[i];
        if (m.since < 0.0) m.since = m_now;
        if (m_now - m.since > m.seconds) {
            if (!m.met) {
                Kept kept;
                kept.event.kind = NetEvent::Kind::NotMet;
                kept.event.token = m.token;
                m_events.push(move(kept));
            }
            m_meetings.removeAtSwap(i);
            continue;
        }
        if (m_now - m.tried >= 0.1) { // also after it has met: the other side may still wait for an answer
            m.tried = m_now;
            for (const Endpoint& e : m.places) greet(e, m.token, false);
        }
        ++i;
    }
}

// --- Each frame ---------------------------------------------------------------------------------------------------------------

void Host::packet(const Endpoint& from, Span<u8> data) {
    if (data.empty()) return;
    const u8 kind = data[0];
    if (kind == kHello) return hello(from, data);
    if (kind == kRequest) return request(from, data);
    if (kind == kMeet) return greeting(from, data);
    const u32* const index = m_byEndpoint.find(from);
    if (!index) return;
    Peer& peer = *m_peers[*index];
    peer.stats.receivedBytes += data.size() + m_transport.overhead();
    ++peer.stats.receivedPackets;
    if (peer.state != Peer::State::Connected) return answer(peer, data);
    if (kind == kEnd && data.size() == 1 + 4 + kSealSize) {
        const Span<u8> code = data.subspan(1, 4);
        if (!open(peer.in, ~0ull, data.subspan(0, 1), code, data.data() + 5)) return;
        return end(peer, DisconnectReason::Left, static_cast<u32>(code[0]) | static_cast<u32>(code[1]) << 8 | static_cast<u32>(code[2]) << 16 | static_cast<u32>(code[3]) << 24, true);
    }
    if (kind != kData || data.size() < kDataHead + 1 + kSealSize) return;
    const u64 number = peer.connection.numberOf(static_cast<u16>(data[1] | data[2] << 8));
    if (!peer.connection.isNew(number)) return;
    const Span<u8> body = data.subspan(kDataHead, data.size() - kDataHead - kSealSize);
    if (!open(peer.in, number, data.subspan(0, kDataHead), body, body.data() + body.size())) return;
    if (!peer.accept.empty()) peer.accept = {}; // it has arrived
    const auto keep = [&](u32 channel, Array<u8>&& message) {
        event(NetEvent::Kind::Message, peer, move(message));
        m_events.back().event.channel = channel;
    };
    if (!peer.connection.receive(number, body, m_now, FunctionRef<void(u32, Array<u8>&&)>(keep))) {
        NT_LOG_WARNING("Network", "%s has sent what makes no sense", from.address.text().cStr());
        return end(peer, DisconnectReason::Broken, 0, true);
    }
    if (peer.connection.acknowledgementIsUrgent(m_now)) send(peer, true);
}

void Host::update(f64 now) {
    m_now = max(now, m_now);
    if (m_nextEvent == m_events.size()) {
        m_events.clear();
    } else if (m_nextEvent > 0) {
        for (u32 i = m_nextEvent; i < m_events.size(); ++i) m_events[i - m_nextEvent] = move(m_events[i]);
        m_events.resize(m_events.size() - m_nextEvent);
    }
    m_nextEvent = 0;
    m_transport.update(m_now);
    u8 buffer[kMaxPacket + 1];
    Endpoint from;
    for (i32 size; (size = m_transport.receive(buffer, from)) >= 0;) {
        if (size <= static_cast<i32>(kMaxPacket)) packet(from, {buffer, static_cast<usize>(size)});
    }
    updateMeetings();
    for (u32 i = 0; i < m_peers.size(); ++i) {
        if (!m_peers[i]) continue;
        Peer& peer = *m_peers[i];
        const bool isConnected = peer.state == Peer::State::Connected;
        if (peer.since < 0.0) peer.since = m_now;
        if (isConnected ? m_now - peer.connection.lastHeard() > m_desc.timeout : m_now - peer.since > m_desc.connectTime) {
            end(peer, isConnected ? DisconnectReason::TimedOut : DisconnectReason::NoAnswer, 0, true);
            continue;
        }
        if (m_transport.isGone(peer.endpoint)) {
            end(peer, DisconnectReason::Gone, 0, true);
            continue;
        }
        if (!isConnected) {
            if (m_now - peer.tried >= kTryAgain) ask(peer);
            continue;
        }
        peer.connection.update(m_now);
        if (const f64 passed = m_now - peer.rateSince; passed >= 0.5) {
            const auto rate = [&](f32& value, u64 bytes, u64& before) {
                const f32 current = static_cast<f32>(static_cast<f64>(bytes - before) / passed);
                value = before == 0 ? current : value + (current - value) * 0.5f;
                before = bytes;
            };
            rate(peer.stats.sentRate, peer.stats.sentBytes, peer.rateSent);
            rate(peer.stats.receivedRate, peer.stats.receivedBytes, peer.rateReceived);
            peer.rateSince = m_now;
        }
    }
}

void Host::transmit(Peer& peer, Span<const u8> packet) {
    m_transport.send(peer.endpoint, packet);
    peer.stats.sentBytes += packet.size() + m_transport.overhead();
    ++peer.stats.sentPackets;
}

void Host::send(Peer& peer, bool acknowledge) {
    BinaryWriter payload;
    u8 packet[kMaxPacket];
    for (u64 number; peer.connection.build(payload, number, m_now, acknowledge);) {
        const u32 size = static_cast<u32>(payload.size());
        packet[0] = kData;
        packet[1] = static_cast<u8>(number);
        packet[2] = static_cast<u8>(number >> 8);
        copyMemory(packet + kDataHead, payload.bytes().data(), size);
        seal(peer.out, number, {packet, kDataHead}, {packet + kDataHead, size}, packet + kDataHead + size);
        const u32 whole = kDataHead + size + kSealSize;
        transmit(peer, {packet, whole});
        peer.connection.sent(whole + m_transport.overhead(), m_now);
    }
}

bool Host::send(PeerId id, u32 channel, Span<const u8> data) {
    Peer* const peer = get(id);
    if (!peer || channel >= m_desc.channels.size()) return false;
    const Delivery d = m_desc.channels[channel];
    if (peer->state != Peer::State::Connected && d != Delivery::Reliable && d != Delivery::Unordered) return false;
    return peer->connection.send(channel, data);
}

void Host::sendToAll(u32 channel, Span<const u8> data, PeerId except) {
    for (const UniquePtr<Peer>& p : m_peers) {
        if (p && p->state == Peer::State::Connected && !(p->id == except)) send(p->id, channel, data);
    }
}

void Host::flush() {
    for (const UniquePtr<Peer>& p : m_peers) {
        if (p && p->state == Peer::State::Connected) send(*p, p->connection.acknowledgementIsUrgent(m_now));
    }
}

// --- Tokens -------------------------------------------------------------------------------------------------------------------

Array<u8> sealToken(const Key& key, const Token& token) {
    NT_VERIFY(token.name.size() <= 100 && token.data.size() <= 600, "this token is too large to send");
    BinaryWriter w;
    w.write(u8{1});
    w.write(token.player);
    w.write(token.expires);
    w.writeString(token.name.view());
    w.writeVarU64(token.data.size());
    w.writeBytes(token.data.data(), token.data.size());
    return sealBox(key, w.bytes());
}

bool openToken(const Key& key, Span<const u8> bytes, i64 now, Token& token) {
    Array<u8> data;
    if (!openBox(key, bytes, data)) return false;
    BinaryReader r(data.span());
    if (r.read<u8>() != 1) return false;
    Token t;
    t.player = r.read<u64>();
    t.expires = r.read<i64>();
    t.name = r.readString();
    const u64 size = r.readVarU64();
    if (r.failed() || size > r.remaining() || t.expires < now) return false;
    t.data.resize(static_cast<u32>(size));
    r.readBytes(t.data.data(), size);
    token = move(t);
    return true;
}

} // namespace nt::network
