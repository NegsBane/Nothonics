#include "Sctp.h"

#include <Nothonics/Core/Hash.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Network/Crypto.h>

namespace nt::network {

namespace {
enum Chunk : u32 { kData = 0, kInit = 1, kInitAnswer = 2, kAck = 3, kHeartbeat = 4, kHeartbeatAnswer = 5, kAbort = 6, kShutdown = 7, kShutdownAnswer = 8, kCookie = 10, kCookieAnswer = 11, kSkip = 192 };
constexpr u32 kRoom = 1024 * 1024;
constexpr u32 kBinary = 53, kEmpty = 57;
constexpr u32 kMostPieces = 512;

bool isAfter(u32 a, u32 b) { return static_cast<i32>(a - b) > 0; }

struct CrcTable {
    u32 entries[256];
    constexpr CrcTable() : entries{} {
        for (u32 i = 0; i < 256; ++i) {
            u32 c = i;
            for (u32 k = 0; k < 8; ++k) c = c & 1 ? c >> 1 ^ 0x82F63B78u : c >> 1;
            entries[i] = c;
        }
    }
};
constexpr CrcTable kCrc;

void chunk(ByteWriter& w, u32 kind, u32 flags, Span<const u8> body) {
    w.u8_(kind);
    w.u8_(flags);
    w.u16_(static_cast<u32>(body.size()) + 4);
    w.bytes(body);
    for (usize i = body.size(); i % 4; ++i) w.u8_(0);
}
} // namespace

u32 crc32c(Span<const u8> data) {
    u32 c = 0xFFFFFFFFu;
    for (const u8 b : data) c = kCrc.entries[(c ^ b) & 255] ^ c >> 8;
    return ~c;
}

ByteWriter Sctp::begin(Array<u8>& packet, u32 tag) const {
    ByteWriter w(packet);
    w.u16_(kPort);
    w.u16_(kPort);
    w.u32_(tag);
    w.u32_(0); // the sum
    return w;
}
void Sctp::finish(Array<u8>& packet) {
    const u32 sum = crc32c(packet);
    for (u32 i = 0; i < 4; ++i) packet[8 + i] = static_cast<u8>(sum >> (i * 8)); // this one the other way round
}

void Sctp::start(bool client, f64 now) {
    m_client = client;
    const Key random = Key::random();
    ByteReader in(random.bytes);
    m_ourTag = in.u32_() | 1u;
    m_next = in.u32_();
    m_acked = m_skipped = m_next - 1;
    if (client) sendInit(now);
}

void Sctp::addSelf(ByteWriter& w) const {
    w.u32_(m_ourTag);
    w.u32_(kRoom);
    w.u16_(1024); // streams, although we use one
    w.u16_(1024);
    w.u32_(m_next);
    w.u16_(0xC000), w.u16_(4);                      // things can be skipped
    w.u16_(0x8008), w.u16_(5), w.u8_(kSkip), w.u24_(0); // by this
}

void Sctp::sendInit(f64 now) {
    Array<u8> packet, body;
    ByteWriter inside(body);
    addSelf(inside);
    ByteWriter w = begin(packet, 0);
    chunk(w, kInit, 0, body);
    finish(packet);
    out.push(move(packet));
    m_saidAt = now;
}

void Sctp::readInit(ByteReader in, bool answer) {
    const u32 tag = in.u32_();
    in.u32_();
    in.u32_();
    const u32 first = in.u32_();
    if (!in.ok() || tag == 0) return;
    if (!m_open) m_theirTag = tag, m_heard = first - 1;
    Array<u8> packet;
    if (!answer) {
        Array<u8> body;
        ByteWriter inside(body);
        addSelf(inside);
        inside.u16_(7), inside.u16_(8), inside.u32_(m_ourTag); // a cookie. DTLS has shown already who it is
        ByteWriter w = begin(packet, tag);
        chunk(w, kInitAnswer, 0, body);
    } else {
        while (!in.atEnd()) {
            const u32 kind = in.u16_(), size = in.u16_();
            if (size < 4) return;
            const Span<const u8> value = in.bytes(size - 4);
            in.bytes(min(in.left(), static_cast<usize>((4 - size % 4) % 4)));
            if (kind == 7) m_cookie.clear(), ByteWriter(m_cookie).bytes(value);
        }
        ByteWriter w = begin(packet, m_theirTag);
        chunk(w, kCookie, 0, m_cookie);
    }
    finish(packet);
    out.push(move(packet));
}

void Sctp::receive(Span<const u8> packet, f64 now) {
    if (packet.size() < 16 || m_over) return;
    Array<u8> copy;
    ByteWriter(copy).bytes(packet);
    for (u32 i = 0; i < 4; ++i) copy[8 + i] = 0;
    const u32 sum = crc32c(copy);
    for (u32 i = 0; i < 4; ++i) {
        if (packet[8 + i] != static_cast<u8>(sum >> (i * 8))) return;
    }
    ByteReader in(packet);
    in.u32_();
    const u32 tag = in.u32_();
    in.u32_();
    const u32 acked = m_acked;
    while (in.left() >= 4 && !m_over) {
        const u32 kind = in.u8_(), flags = in.u8_(), size = in.u16_();
        if (size < 4) break;
        const Span<const u8> body = in.bytes(size - 4);
        if (!in.ok()) break;
        in.bytes(min(in.left(), static_cast<usize>((4 - size % 4) % 4)));
        if (kind != kInit && tag != m_ourTag) break;
        const ByteReader inside(body);
        const auto reply = [&](u32 with, Span<const u8> what) {
            Array<u8> answer;
            ByteWriter w = begin(answer, m_theirTag);
            chunk(w, with, 0, what);
            finish(answer);
            out.push(move(answer));
        };
        switch (kind) {
        case kInit: readInit(inside, false); break;
        case kInitAnswer:
            if (m_client && !m_open) readInit(inside, true);
            break;
        case kCookie:
            if (m_client) break;
            m_open = true;
            reply(kCookieAnswer, {});
            break;
        case kCookieAnswer: m_open = m_client || m_open; break;
        case kData: readData(flags, inside); break;
        case kAck: readAck(inside); break;
        case kHeartbeat: reply(kHeartbeatAnswer, body); break;
        case kSkip: {
            ByteReader skip = inside;
            const u32 to = skip.u32_();
            if (skip.ok() && isAfter(to, m_heard)) advance(to);
            m_shouldAck = true;
            break;
        }
        case kShutdown:
        case kAbort: m_over = true; break;
        default: break; // everything else can wait
        }
    }
    if (m_acked != acked) m_since = now;
    if (m_shouldAck) acknowledge();
}

// --- What comes -------------------------------------------------------------------------------------------------------------------

void Sctp::put(u32 number) {
    u32 at = 0;
    while (at < m_later.size() && isAfter(number, m_later[at])) ++at;
    m_later.push(number);
    for (u32 i = m_later.size() - 1; i > at; --i) swap(m_later[i], m_later[i - 1]);
}

void Sctp::readData(u32 flags, ByteReader in) {
    const u32 number = in.u32_();
    in.u32_(); // which stream, and which of its messages
    const u32 kind = in.u32_();
    if (!in.ok()) return;
    m_shouldAck = true;
    if (!isAfter(number, m_heard) || number - m_heard > 4096) return;
    for (const u32 n : m_later) {
        if (n == number) return;
    }
    put(number);
    if (flags == 0 || (flags & 3) != 3) {
        if (m_pieces.size() >= kMostPieces) m_pieces.removeAt(0);
        Piece& p = m_pieces.emplace();
        p.number = number;
        p.flags = static_cast<u8>(flags & 3);
        ByteWriter(p.data).bytes(in.rest());
        assemble();
    } else if (received.size() < 4096) {
        Array<u8>& message = received.emplace();
        if (kind != kEmpty) ByteWriter(message).bytes(in.rest());
    }
    advance(m_heard);
}

// Messages whose pieces have all come: from one with the flag 2 to one with the flag 1
void Sctp::assemble() {
    for (u32 i = 0; i < m_pieces.size(); ++i) {
        if (!(m_pieces[i].flags & 2)) continue;
        Array<u8> message;
        const u32 first = m_pieces[i].number;
        for (u32 number = first;; ++number) {
            const Piece* found = nullptr;
            for (const Piece& p : m_pieces) found = p.number == number ? &p : found;
            if (!found || (number != first && found->flags & 2)) break;
            ByteWriter(message).bytes(found->data);
            if (!(found->flags & 1)) continue;
            m_pieces.removeIf([&](const Piece& p) { return !isAfter(first, p.number) && !isAfter(p.number, number); });
            if (received.size() < 4096) received.push(move(message));
            return assemble();
        }
    }
}

void Sctp::advance(u32 number) {
    m_heard = number;
    while (!m_later.empty() && !isAfter(m_later[0], m_heard + 1)) {
        if (m_later[0] == m_heard + 1) ++m_heard;
        m_later.removeAt(0);
    }
    // What was given up is never whole.
    if (!m_later.empty() || !m_pieces.empty()) m_pieces.removeIf([&](const Piece& p) { return m_heard - p.number < 0x80000000u && m_heard - p.number > 64; });
}

void Sctp::acknowledge() {
    m_shouldAck = false;
    Array<u8> packet, body;
    ByteWriter b(body);
    b.u32_(m_heard);
    b.u32_(kRoom);
    const u32 countAt = body.size();
    b.u16_(0);
    b.u16_(0);
    u32 count = 0;
    for (u32 i = 0; i < m_later.size() && count < 64; ++count) {
        const u32 from = m_later[i];
        u32 to = from;
        for (++i; i < m_later.size() && m_later[i] == to + 1; ++i) ++to;
        b.u16_(from - m_heard);
        b.u16_(to - m_heard);
    }
    body[countAt] = static_cast<u8>(count >> 8), body[countAt + 1] = static_cast<u8>(count);
    ByteWriter w = begin(packet, m_theirTag);
    chunk(w, kAck, 0, body);
    finish(packet);
    out.push(move(packet));
}

// --- What goes --------------------------------------------------------------------------------------------------------------------

void Sctp::readAck(ByteReader in) {
    const u32 all = in.u32_();
    in.u32_();
    const u32 parts = in.u16_();
    in.u16_();
    if (!in.ok() || isAfter(all, m_next - 1)) return;
    if (isAfter(all, m_acked)) m_acked = all;
    // Later ones have come: what is missing before them is given up, as it would be by UDP.
    for (u32 i = 0; i < parts; ++i) {
        in.u16_();
        const u32 to = all + in.u16_();
        if (in.ok() && isAfter(to, m_acked + 2) && !isAfter(to, m_next - 1) && isAfter(to, m_skipped)) m_skipped = to;
    }
}

bool Sctp::send(Span<const u8> message, f64 now) {
    if (!open()) return false;
    if (m_next - 1 == m_acked) m_since = now;
    if (m_next - m_acked > 4096) return false; // nobody answers
    Array<u8> packet, body;
    ByteWriter b(body);
    b.u32_(m_next++);
    b.u32_(0);
    b.u32_(message.empty() ? kEmpty : kBinary);
    if (message.empty()) b.u8_(0);
    b.bytes(message);
    ByteWriter w = begin(packet, m_theirTag);
    chunk(w, kData, 7, body); // all of it, in any order
    finish(packet);
    out.push(move(packet));
    return true;
}

void Sctp::update(f64 now) {
    if (m_over) return;
    if (m_client && !m_open && now - m_saidAt > 0.3) {
        if (++m_tries > 30) m_over = true;
        else sendInit(now);
    }
    if (!m_open || m_acked == m_next - 1) return;
    if (now - m_since > 0.5) {
        m_skipped = m_next - 1; // the last ones, after which nothing has come
        m_since = now;
    }
    if (!isAfter(m_skipped, m_acked)) return;
    // Say so, until they have understood
    if (now - m_saidAt < 0.05) return;
    m_saidAt = now;
    Array<u8> packet, body;
    ByteWriter(body).u32_(m_skipped);
    ByteWriter w = begin(packet, m_theirTag);
    chunk(w, kSkip, 0, body);
    finish(packet);
    out.push(move(packet));
}

void Sctp::close() {
    if (m_over) return;
    if (m_theirTag) {
        Array<u8> packet;
        ByteWriter w = begin(packet, m_theirTag);
        chunk(w, kAbort, 0, {});
        finish(packet);
        out.push(move(packet));
    }
    m_over = true;
}

} // namespace nt::network
