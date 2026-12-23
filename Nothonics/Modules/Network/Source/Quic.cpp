#include "Quic.h"

#include <Nothonics/Math/Scalar.h>

namespace nt::network {

namespace {
constexpr f64 kSilence = 30.0;               // seconds without a packet until the connection is over
constexpr u64 kStreamRoom = 256 * 1024, kRoom = 1024 * 1024; // that streams may send before we say more
constexpr u32 kMostStreams = 16, kMostWaiting = 256, kMostRanges = 32;

enum Frame : u32 {
    kPadding = 0x00, kPing = 0x01, kAck = 0x02, kAckCounts = 0x03, kReset = 0x04, kStop = 0x05, kCrypto = 0x06, kToken = 0x07, kStream = 0x08, kMaxData = 0x10,
    kMaxStreamData = 0x11, kMaxStreams = 0x12, kMaxStreamsOneWay = 0x13, kBlocked = 0x14, kStreamBlocked = 0x15, kStreamsBlocked = 0x16, kStreamsBlockedOneWay = 0x17,
    kNewId = 0x18, kRetireId = 0x19, kChallenge = 0x1A, kResponse = 0x1B, kClose = 0x1C, kCloseApp = 0x1D, kDone = 0x1E, kDatagram = 0x30, kDatagramSized = 0x31
};
} // namespace

QuicId QuicId::random() { return of(Span<const u8>(Key::random().bytes).first(8)); }
QuicId QuicId::of(Span<const u8> data) {
    QuicId id;
    id.size = static_cast<u8>(min(data.size(), sizeof(id.bytes)));
    if (id.size) copyMemory(id.bytes, data.data(), id.size);
    return id;
}

void QuicKeys::set(const Hash32& from) {
    secret = from;
    u8 key[16];
    hkdfExpand(secret, "quic key", {}, key);
    packet.set(key);
    hkdfExpand(secret, "quic iv", {}, iv);
    hkdfExpand(secret, "quic hp", {}, key);
    header.set(key);
}
void QuicKeys::next() {
    Hash32 following;
    hkdfExpand(secret, "quic ku", {}, following.bytes);
    secret = following;
    u8 key[16];
    hkdfExpand(secret, "quic key", {}, key);
    packet.set(key);
    hkdfExpand(secret, "quic iv", {}, iv);
}
void QuicKeys::nonce(u64 number, u8 (&out)[12]) const {
    copyMemory(out, iv, 12);
    for (u32 i = 0; i < 8; ++i) out[11 - i] = static_cast<u8>(out[11 - i] ^ static_cast<u8>(number >> (i * 8)));
}

void quicInitialKeys(const QuicId& id, QuicKeys& client, QuicKeys& server) {
    constexpr u8 kSalt[] = {0x38, 0x76, 0x2C, 0xF7, 0xF5, 0x59, 0x34, 0xB3, 0x4D, 0x17, 0x9A, 0xE6, 0xA4, 0xC8, 0x0C, 0xAD, 0xCC, 0xBB, 0x7F, 0x0A};
    const Hash32 initial = hkdfExtract(kSalt, id.span());
    Hash32 secret;
    hkdfExpand(initial, "client in", {}, secret.bytes);
    client.set(secret);
    hkdfExpand(initial, "server in", {}, secret.bytes);
    server.set(secret);
}

bool readQuicHead(Span<const u8> packet, QuicHead& head) {
    head = {};
    ByteReader in(packet);
    const u32 first = in.u8_();
    head.longer = (first & 0x80) != 0;
    if (!head.longer) {
        head.kind = 4;
        head.to = QuicId::of(in.bytes(8));
        return in.ok() && (first & 0x40);
    }
    head.version = in.u32_();
    head.kind = (first >> 4) & 3;
    const Span<const u8> to = in.part(1).rest(), from = in.part(1).rest();
    if (!in.ok() || to.size() > 20 || from.size() > 20) return false;
    head.to = QuicId::of(to);
    head.from = QuicId::of(from);
    return true;
}

// --- Starting -------------------------------------------------------------------------------------------------------------------

void QuicConnection::Space::drop() {
    canReceive = canSend = shouldAck = false;
    waiting.clear();
    sent.clear();
}

Array<u8> QuicConnection::parameters() const {
    Array<u8> out;
    ByteWriter w(out);
    const auto number = [&](u32 id, u64 value) {
        w.varint(id);
        const u32 mark = w.begin(1);
        w.varint(value);
        w.end(mark);
    };
    const auto bytes = [&](u32 id, Span<const u8> data) {
        w.varint(id);
        w.varint(data.size());
        w.bytes(data);
    };
    if (m_server) bytes(0x00, m_first.span());
    number(0x01, static_cast<u64>(kSilence * 1000.0));
    number(0x03, 1472);
    number(0x04, kRoom);
    number(0x05, kStreamRoom);
    number(0x06, kStreamRoom);
    number(0x07, kStreamRoom);
    number(0x08, kMostStreams);
    number(0x09, kMostStreams);
    bytes(0x0C, {}); // stay where you are
    bytes(0x0F, m_ours.span());
    number(0x20, 65535); // datagrams
    return out;
}

void QuicConnection::readParameters() {
    for (ByteReader in(m_tls.theirParameters); !in.atEnd();) {
        const u64 id = in.varint();
        ByteReader value = in.varpart();
        if (id == 0x20) m_theirDatagram = value.varint();
    }
}

void QuicConnection::startServer(const Identity& identity, StringView protocol, const QuicId& first, const QuicId& theirs, f64 now) {
    m_server = true;
    m_first = first;
    m_theirs = theirs;
    m_ours = QuicId::random();
    m_nextStream[0] = 1, m_nextStream[1] = 3;
    m_allowed = kRoom;
    m_heard = now;
    quicInitialKeys(first, m_initial.in, m_initial.out);
    m_initial.canReceive = m_initial.canSend = true;
    m_tls.startServer(identity, protocol, parameters());
}

void QuicConnection::startClient(const u8 (&hash)[32], StringView host, StringView protocol, f64 now) {
    m_first = m_theirs = QuicId::random();
    m_ours = QuicId::random();
    m_nextStream[0] = 0, m_nextStream[1] = 2;
    m_allowed = kRoom;
    m_heard = now;
    m_validated = true;
    quicInitialKeys(m_first, m_initial.out, m_initial.in);
    m_initial.canReceive = m_initial.canSend = true;
    m_tls.startClient(hash, host, protocol, parameters());
    pump();
}

// What the handshake has made: messages and keys
void QuicConnection::pump() {
    if (m_tls.hasHandshakeSecrets && !m_handshake.canSend && !m_confirmed) {
        m_handshake.in.set(m_server ? m_tls.clientHandshake : m_tls.serverHandshake);
        m_handshake.out.set(m_server ? m_tls.serverHandshake : m_tls.clientHandshake);
        m_handshake.canReceive = m_handshake.canSend = true;
    }
    if (m_tls.hasSecrets && !m_app.canSend) {
        m_app.in.set(m_server ? m_tls.client : m_tls.server);
        m_app.out.set(m_server ? m_tls.server : m_tls.client);
        m_app.canSend = true;
    }
    for (u32 level = 0; level < 2; ++level) {
        Array<u8> all = move(m_tls.out[level]);
        m_tls.out[level] = {};
        Space& s = level == 0 ? m_initial : m_handshake;
        for (u32 at = 0; at < all.size();) {
            const u32 size = min(all.size() - at, 1000u);
            Array<u8>& frame = s.waiting.emplace();
            ByteWriter w(frame);
            w.varint(kCrypto);
            w.varint(s.said);
            w.varint(size);
            w.bytes(Span<const u8>(all).subspan(at, size));
            s.said += size;
            at += size;
        }
    }
    if (m_tls.state() == Tls13::State::Failed) return close(0x128); // the handshake has failed
    if (m_tls.state() == Tls13::State::Done && !m_app.canReceive) {
        m_app.canReceive = true;
        readParameters();
        if (m_server) {
            m_confirmed = true;
            m_handshake.drop();
            control([](ByteWriter& w) { w.varint(kDone); });
        }
    }
}

void QuicConnection::control(FunctionRef<void(ByteWriter&)> write) {
    ByteWriter w(m_app.waiting.emplace());
    write(w);
}

void QuicConnection::close(u64 code) {
    if (m_over || m_closing) return;
    m_closing = true;
    m_code = code;
}

// --- Receiving ------------------------------------------------------------------------------------------------------------------

bool QuicConnection::receive(Span<u8> packet, f64 now) {
    bool any = false;
    m_bytesIn += packet.size();
    while (!packet.empty() && !m_over) {
        const usize size = receiveOne(packet, now, any);
        if (size == 0) break;
        packet = packet.subspan(size);
    }
    if (any) m_heard = now;
    return any;
}

usize QuicConnection::receiveOne(Span<u8> packet, f64 now, bool& any) {
    QuicHead head;
    if (!readQuicHead(packet, head)) return 0;
    usize numberAt = 9, end = packet.size();
    if (head.longer) {
        if (head.version != kVersion || head.kind == 3) return 0;
        ByteReader in(packet);
        in.bytes(5);
        in.part(1);
        in.part(1);
        if (head.kind == 0) in.varpart(); // a token
        const u64 size = in.varint();
        if (!in.ok() || size > in.left()) return 0;
        numberAt = in.at();
        end = numberAt + static_cast<usize>(size);
        if (head.kind == 1) return end;
    }
    if (!(head.to == m_ours) && !(head.kind == 0 && m_server && head.to == m_first)) return head.longer ? end : 0;
    Space& s = space(head.kind);
    if (!s.canReceive || end < numberAt + 20) return end;
    u8 mask[16];
    if (!s.in.header.block(packet.data() + numberAt + 4, mask)) return end;
    packet[0] = static_cast<u8>(packet[0] ^ (mask[0] & (head.longer ? 0x0F : 0x1F)));
    const u32 size = (packet[0] & 3u) + 1;
    u64 number = 0;
    for (u32 i = 0; i < size; ++i) {
        packet[numberAt + i] = static_cast<u8>(packet[numberAt + i] ^ mask[1 + i]);
        number = number << 8 | packet[numberAt + i];
    }
    // The whole number, of which these are the last bytes
    const u64 expected = static_cast<u64>(s.heard + 1), window = 1ull << (size * 8);
    number |= expected & ~(window - 1);
    if (number + window / 2 <= expected && number < (1ull << 62) - window) number += window;
    else if (number > expected + window / 2 && number >= window) number -= window;

    const usize bodyAt = numberAt + size;
    if (end < bodyAt + 16) return end;
    const Span<u8> body = packet.subspan(bodyAt, end - bodyAt - 16);
    const Span<const u8> also = packet.subspan(0, bodyAt);
    u8 nonce[12];
    const bool phase = !head.longer && (packet[0] & 4) != 0;
    if (!head.longer && phase != m_phase) {
        // The other side has gone on to new keys: so do we.
        QuicKeys following;
        following.secret = s.in.secret;
        following.next();
        following.nonce(number, nonce);
        if (!following.packet.open(nonce, also, body, packet.data() + end - 16)) return end;
        following.header = move(s.in.header);
        s.in = move(following);
        s.out.next();
        m_phase = phase;
    } else {
        s.in.nonce(number, nonce);
        if (!s.in.packet.open(nonce, also, body, packet.data() + end - 16)) return end;
    }
    any = true;
    for (const Range& r : s.ranges) {
        if (number >= r.low && number <= r.high) return end; // came twice
    }
    if (head.kind == 0 && !m_server) m_theirs = head.from; // the server's own choice
    if (head.kind == 2) {
        m_validated = true;
        if (m_server) m_initial.drop();
    }
    // Remember it
    u32 at = 0;
    while (at < s.ranges.size() && s.ranges[at].low > number) ++at;
    if (at < s.ranges.size() && s.ranges[at].high + 1 == number) {
        s.ranges[at].high = number;
        if (at > 0 && s.ranges[at - 1].low == number + 1) s.ranges[at - 1].low = s.ranges[at].low, s.ranges.removeAt(at);
    } else if (at > 0 && s.ranges[at - 1].low == number + 1) {
        s.ranges[at - 1].low = number;
    } else {
        s.ranges.push({number, number});
        for (u32 i = s.ranges.size() - 1; i > at; --i) swap(s.ranges[i], s.ranges[i - 1]);
        if (s.ranges.size() > kMostRanges) s.ranges.pop();
    }
    s.heard = max(s.heard, static_cast<i64>(number));
    bool answer = false;
    if (!readFrames(s, body, answer, now)) close(0x07); // something is wrong with its frames
    s.shouldAck = s.shouldAck || answer;
    return end;
}

bool QuicConnection::store(Stream& s, u64 at, Span<const u8> data) {
    if (at <= s.received) {
        if (at + data.size() > s.received) {
            const usize known = static_cast<usize>(s.received - at);
            ByteWriter(s.data).bytes(data.subspan(known));
            s.received = at + data.size();
        }
        for (u32 i = 0; i < s.pieces.size();) { // that wait for this
            if (s.pieces[i].at > s.received) {
                ++i;
                continue;
            }
            const Stream::Piece piece = move(s.pieces[i]);
            s.pieces.removeAt(i);
            if (piece.at + piece.data.size() > s.received) {
                ByteWriter(s.data).bytes(Span<const u8>(piece.data).subspan(static_cast<usize>(s.received - piece.at)));
                s.received = piece.at + piece.data.size();
            }
            i = 0;
        }
    } else {
        if (at + data.size() > s.received + kStreamRoom || s.pieces.size() >= kMostWaiting) return false;
        Stream::Piece& piece = s.pieces.emplace();
        piece.at = at;
        ByteWriter(piece.data).bytes(data);
    }
    s.ended = s.ended || s.received >= s.end;
    return true;
}

QuicConnection::Stream* QuicConnection::stream(u64 id) {
    for (Stream& s : m_streams) {
        if (s.id == id) return &s;
    }
    if (m_streams.size() >= 4 * kMostStreams) return nullptr;
    Stream& s = m_streams.emplace();
    s.id = id;
    s.allowed = kStreamRoom;
    return &s;
}

void QuicConnection::acknowledge(Space& s, ByteReader& in, bool counts) {
    const u64 largest = in.varint();
    in.varint(); // how long it has waited
    u64 more = in.varint();
    const u64 first = in.varint();
    if (!in.ok() || first > largest || largest >= s.next) return;
    const auto gone = [&](u64 low, u64 high) { s.sent.removeIf([&](const Sent& p) { return p.number >= low && p.number <= high; }); };
    gone(largest - first, largest);
    u64 low = largest - first;
    for (; more > 0 && in.ok(); --more) {
        const u64 gap = in.varint(), size = in.varint();
        if (gap + 2 > low || size > low - gap - 2) break;
        const u64 high = low - gap - 2;
        low = high - size;
        gone(low, high);
    }
    if (counts) in.varint(), in.varint(), in.varint();
    s.acked = max(s.acked, static_cast<i64>(largest));
    m_patience = 0.2;
    // Later ones have arrived: these are lost.
    for (u32 i = 0; i < s.sent.size();) {
        if (static_cast<i64>(s.sent[i].number) + 3 > s.acked) {
            ++i;
            continue;
        }
        for (Array<u8>& frame : s.sent[i].frames) s.waiting.push(move(frame));
        s.sent.removeAt(i);
    }
}

bool QuicConnection::readFrames(Space& s, Span<const u8> payload, bool& answer, f64) {
    ByteReader in(payload);
    while (!in.atEnd()) {
        const u32 kind = static_cast<u32>(min(in.varint(), static_cast<u64>(0xFFFFFFFFu)));
        if (kind != kPadding && kind != kAck && kind != kAckCounts && kind != kClose && kind != kCloseApp) answer = true;
        const bool early = &s != &m_app;
        if (early && kind != kPadding && kind != kPing && kind != kAck && kind != kAckCounts && kind != kCrypto && kind != kClose) return false;
        switch (kind) {
        case kPadding:
        case kPing: break;
        case kAck:
        case kAckCounts: acknowledge(s, in, kind == kAckCounts); break;
        case kCrypto: {
            const u64 at = in.varint();
            const Span<const u8> data = in.varpart().rest();
            if (!in.ok() || !store(s.handshake, at, data)) return false;
            if (!early) { // tickets for the next time, which we do not use
                s.handshake.data.clear();
                break;
            }
            Array<u8> ready = move(s.handshake.data);
            s.handshake.data = {};
            if (!ready.empty()) m_tls.feed(&s == &m_initial ? Tls13::Initial : Tls13::Handshake, ready);
            pump();
            break;
        }
        case kReset:
        case kStop: {
            const u64 id = in.varint();
            in.varint();
            if (kind == kReset) in.varint();
            if (Stream* const st = kind == kReset ? stream(id) : nullptr) st->ended = true;
            break;
        }
        case kToken: in.varpart(); break;
        case kMaxData:
        case kMaxStreams:
        case kMaxStreamsOneWay:
        case kBlocked:
        case kStreamsBlocked:
        case kStreamsBlockedOneWay:
        case kRetireId: in.varint(); break;
        case kMaxStreamData:
        case kStreamBlocked: in.varint(), in.varint(); break;
        case kNewId: {
            const u64 number = in.varint(), before = in.varint();
            const Span<const u8> id = in.part(1).rest();
            in.bytes(16);
            if (!in.ok() || id.empty() || id.size() > 20) return false;
            if (before > m_theirIds) { // the ones before are not good any more
                for (u64 i = m_theirIds; i < before && i < m_theirIds + 8; ++i) control([&](ByteWriter& w) { w.varint(kRetireId), w.varint(i); });
                m_theirs = QuicId::of(id);
                m_theirIds = number;
            }
            break;
        }
        case kChallenge: {
            const Span<const u8> data = in.bytes(8);
            if (in.ok()) control([&](ByteWriter& w) { w.varint(kResponse), w.bytes(data); });
            break;
        }
        case kResponse: in.bytes(8); break;
        case kClose:
        case kCloseApp: m_over = true; return true;
        case kDone:
            if (m_server) return false;
            m_confirmed = true;
            m_handshake.drop();
            break;
        case kDatagram:
        case kDatagramSized: {
            const Span<const u8> data = kind == kDatagram ? in.rest() : in.varpart().rest();
            if (!in.ok()) return false;
            if (datagrams.size() < 4096) ByteWriter(datagrams.emplace()).bytes(data);
            break;
        }
        default: {
            if (kind < kStream || kind > kStream + 7) return false;
            const u64 id = in.varint(), at = kind & 4 ? in.varint() : 0;
            const Span<const u8> data = kind & 2 ? in.varpart().rest() : in.rest();
            Stream* const st = in.ok() ? stream(id) : nullptr;
            if (!st) return false;
            const u64 before = st->received;
            if (kind & 1) st->end = at + data.size();
            if (!store(*st, at, data)) return false;
            m_received += st->received - before;
            if (st->received + kStreamRoom / 2 > st->allowed) {
                st->allowed = st->received + kStreamRoom;
                control([&](ByteWriter& w) { w.varint(kMaxStreamData), w.varint(id), w.varint(st->allowed); });
            }
            if (m_received + kRoom / 2 > m_allowed) {
                m_allowed = m_received + kRoom;
                control([&](ByteWriter& w) { w.varint(kMaxData), w.varint(m_allowed); });
            }
            break;
        }
        }
        if (!in.ok()) return false;
    }
    return true;
}

// --- Sending --------------------------------------------------------------------------------------------------------------------

u64 QuicConnection::openStream(bool oneWay) {
    const u64 id = m_nextStream[oneWay ? 1 : 0];
    m_nextStream[oneWay ? 1 : 0] += 4;
    if (!oneWay) stream(id);
    return id;
}

void QuicConnection::write(u64 id, Span<const u8> data, bool end) {
    // How much was written on it before is needed also for those that only we write on.
    Stream* const s = stream(id);
    if (!s) return;
    do {
        const Span<const u8> part = data.first(min(data.size(), static_cast<usize>(1000)));
        data = data.subspan(part.size());
        control([&](ByteWriter& w) {
            w.varint(kStream | 4u | 2u | (end && data.empty() ? 1u : 0u));
            w.varint(id);
            w.varint(s->sent);
            w.varint(part.size());
            w.bytes(part);
        });
        s->sent += part.size();
    } while (!data.empty());
}

bool QuicConnection::sendDatagram(Span<const u8> data) {
    if (!ready() || m_over || data.size() + 4 > m_theirDatagram || m_large.size() >= 1024) return false;
    ByteWriter w(m_large.emplace());
    w.varint(kDatagramSized);
    w.varint(data.size());
    w.bytes(data);
    return true;
}

void QuicConnection::writePacket(Space& s, u32 kind, Span<const u8> payload, Array<u8>& out) {
    const u32 start = out.size();
    ByteWriter w(out);
    if (kind == 4) {
        w.u8_(0x40u | (m_phase ? 4u : 0u) | 3u);
        w.bytes(m_theirs.span());
    } else {
        w.u8_(0xC0u | kind << 4 | 3u);
        w.u32_(kVersion);
        w.u8_(m_theirs.size);
        w.bytes(m_theirs.span());
        w.u8_(m_ours.size);
        w.bytes(m_ours.span());
        if (kind == 0) w.u8_(0); // no token
        w.u16_(static_cast<u32>(0x4000 | (payload.size() + 4 + 16)));
    }
    const u32 numberAt = out.size();
    const u64 number = s.next++;
    w.u32_(static_cast<u32>(number));
    const u32 bodyAt = out.size();
    w.bytes(payload);
    u8 tag[16], nonce[12], mask[16];
    s.out.nonce(number, nonce);
    s.out.packet.seal(nonce, Span<const u8>(out).subspan(start, bodyAt - start), out.span().subspan(bodyAt), tag);
    w.bytes(tag);
    s.out.header.block(out.data() + numberAt + 4, mask);
    out[start] = static_cast<u8>(out[start] ^ (mask[0] & (kind == 4 ? 0x1F : 0x0F)));
    for (u32 i = 0; i < 4; ++i) out[numberAt + i] = static_cast<u8>(out[numberAt + i] ^ mask[1 + i]);
}

bool QuicConnection::transmit(Array<u8>& packet, f64 now) {
    packet.clear();
    if (m_over) return false;
    if (now - m_heard > kSilence) return m_over = true, false;
    if (m_closing) {
        Space& s = m_app.canSend ? m_app : m_handshake.canSend ? m_handshake : m_initial;
        Array<u8> payload;
        ByteWriter w(payload);
        const bool app = &s == &m_app;
        w.varint(app ? kCloseApp : kClose);
        w.varint(m_code);
        if (!app) w.varint(0); // because of no special frame
        w.varint(0);
        while (payload.size() < 32) payload.push(0);
        writePacket(s, app ? 4 : &s == &m_handshake ? 2 : 0, payload, packet);
        m_over = true;
        return true;
    }
    if (!m_validated && m_bytesOut + kDatagramSize > m_bytesIn * 3) return false; // it could be somebody else's address
    // Without an answer everything is said again.
    Space* const all[] = {&m_initial, &m_handshake, &m_app};
    bool late = false;
    for (Space* s : all) late = late || (!s->sent.empty() && now - s->sent[0].time > m_patience);
    if (late) {
        m_patience = min(m_patience * 2.0, 3.0);
        for (Space* s : all) {
            for (Sent& p : s->sent) {
                for (Array<u8>& frame : p.frames) s->waiting.push(move(frame));
            }
            s->sent.clear();
        }
    }
    struct Part {
        u32 kind;
        Array<u8> payload;
        Array<Array<u8>> frames;
    };
    Array<Part> parts;
    u32 used = 0;
    for (u32 i = 0; i < 3; ++i) {
        Space& s = *all[i];
        constexpr u32 kKinds[] = {0, 2, 4};
        const u32 around = (i == 2 ? 1u : i == 1 ? 17u : 18u) + m_theirs.size + 4u + 16u;
        if (!s.canSend || (i == 2 && !m_app.canReceive && m_server) || (!s.shouldAck && s.waiting.empty() && (i != 2 || m_large.empty()))) continue;
        if (used + around + 64 > kDatagramSize) break;
        Part& part = parts.emplace();
        part.kind = kKinds[i];
        ByteWriter w(part.payload);
        if (!s.ranges.empty() && (s.shouldAck || !s.waiting.empty())) {
            w.varint(kAck);
            w.varint(s.ranges[0].high);
            w.varint(0);
            const u32 ranges = min(s.ranges.size(), 16u);
            w.varint(ranges - 1);
            w.varint(s.ranges[0].high - s.ranges[0].low);
            for (u32 r = 1; r < ranges; ++r) {
                w.varint(s.ranges[r - 1].low - s.ranges[r].high - 2);
                w.varint(s.ranges[r].high - s.ranges[r].low);
            }
            s.shouldAck = false;
        }
        const auto room = [&](usize size) { return used + around + part.payload.size() + size <= kDatagramSize; };
        u32 taken = 0;
        while (taken < s.waiting.size() && room(s.waiting[taken].size())) {
            w.bytes(s.waiting[taken]);
            part.frames.push(move(s.waiting[taken++]));
        }
        if (taken > 0) {
            Array<Array<u8>> rest;
            for (u32 k = taken; k < s.waiting.size(); ++k) rest.push(move(s.waiting[k]));
            s.waiting = move(rest);
        }
        if (i == 2) {
            u32 sent = 0;
            // One of them may make the packet larger than others, when it is alone.
            while (sent < m_large.size() && (room(m_large[sent].size()) || (sent == 0 && part.frames.empty() && parts.size() == 1))) w.bytes(m_large[sent++]);
            Array<Array<u8>> rest;
            for (u32 k = sent; k < m_large.size(); ++k) rest.push(move(m_large[k]));
            m_large = move(rest);
        }
        used += around + part.payload.size();
    }
    if (parts.empty()) return false;
    // The first ones have to be large, which shows that the way has the room for them.
    if (parts[0].kind == 0) {
        while (used < kDatagramSize) parts.back().payload.push(0), ++used;
    }
    for (Part& part : parts) {
        while (part.payload.size() < 4) part.payload.push(0);
        Space& s = space(part.kind);
        if (!part.frames.empty()) {
            Sent& sent = s.sent.emplace();
            sent.number = s.next;
            sent.time = now;
            sent.frames = move(part.frames);
        }
        writePacket(s, part.kind, part.payload, packet);
        if (part.kind == 2 && !m_server) m_initial.drop();
    }
    m_bytesOut += packet.size();
    return true;
}

} // namespace nt::network
