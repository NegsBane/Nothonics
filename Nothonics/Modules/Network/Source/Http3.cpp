#include "Http3.h"

#include <Nothonics/Math/Scalar.h>

namespace nt::network {

// --- Names and values -----------------------------------------------------------------------------------------------------------

namespace {

// How many bits each byte has (RFC 7541, appendix B). The codes follow from that: they are counted up from the shortest.
constexpr u8 kBits[257] = {
    13, 23, 28, 28, 28, 28, 28, 28, 28, 24, 30, 28, 28, 30, 28, 28, 28, 28, 28, 28, 28, 28, 30, 28, 28, 28, 28, 28, 28, 28, 28, 28, // 0
    6,  10, 10, 12, 13, 6,  8,  11, 10, 10, 8,  11, 8,  6,  6,  6,  5,  5,  5,  6,  6,  6,  6,  6,  6,  6,  7,  8,  15, 6,  12, 10, // 32
    13, 6,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  8,  7,  8,  13, 19, 13, 14, 6,  // 64
    15, 5,  6,  5,  6,  5,  6,  6,  6,  5,  7,  7,  6,  6,  6,  5,  6,  7,  6,  5,  5,  6,  7,  7,  7,  7,  7,  15, 11, 14, 13, 28, // 96
    20, 22, 20, 20, 22, 22, 22, 23, 22, 23, 23, 23, 23, 23, 24, 23, 24, 24, 22, 23, 24, 23, 23, 23, 23, 21, 22, 23, 22, 23, 23, 24, // 128
    22, 21, 20, 22, 22, 23, 23, 21, 23, 22, 22, 24, 21, 22, 23, 23, 21, 21, 22, 21, 23, 22, 23, 23, 20, 22, 22, 22, 23, 22, 22, 23, // 160
    26, 26, 20, 19, 22, 23, 22, 25, 26, 26, 26, 27, 27, 26, 24, 25, 19, 21, 26, 27, 27, 26, 27, 24, 21, 21, 26, 26, 28, 27, 27, 27, // 192
    20, 24, 20, 21, 22, 21, 21, 23, 22, 22, 25, 25, 24, 24, 26, 23, 26, 27, 26, 26, 27, 27, 27, 27, 27, 28, 27, 27, 27, 27, 27, 26, // 224
    30};

struct Codes {
    u32 first[31] = {}, count[31] = {}, at[31] = {}; // by the number of bits: the first code, how many, and where in `bytes`
    u16 bytes[257] = {};
    constexpr Codes() {
        for (const u8 b : kBits) ++count[b];
        u32 code = 0, place = 0;
        for (u32 bits = 1; bits < 31; ++bits) {
            code <<= 1;
            first[bits] = code;
            at[bits] = place;
            for (u32 i = 0; i < 257; ++i) {
                if (kBits[i] == bits) bytes[place++] = static_cast<u16>(i);
            }
            code += count[bits];
        }
    }
};
constexpr Codes kCodes;
static_assert(kCodes.first[30] + kCodes.count[30] == 1u << 30, "every code has to have a meaning");

// The names of the fixed table that are of use here; others are there, but mean nothing to us
struct Known {
    u32 index;
    const char *name, *value;
};
constexpr Known kKnown[] = {{0, ":authority", ""},    {1, ":path", "/"},        {15, ":method", "CONNECT"}, {16, ":method", "DELETE"}, {17, ":method", "GET"},
                            {18, ":method", "HEAD"},  {19, ":method", "OPTIONS"}, {20, ":method", "POST"},  {21, ":method", "PUT"},    {22, ":scheme", "http"},
                            {23, ":scheme", "https"}, {24, ":status", "103"},   {25, ":status", "200"},     {26, ":status", "304"},    {27, ":status", "404"},
                            {28, ":status", "503"},   {90, "origin", ""}};

bool readNumber(ByteReader& in, u32 first, u32 bits, u64& value) {
    const u32 most = (1u << bits) - 1;
    value = first & most;
    if (value < most) return in.ok();
    for (u32 shift = 0; shift < 56; shift += 7) {
        const u32 b = in.u8_();
        value += static_cast<u64>(b & 127) << shift;
        if (!(b & 128)) return in.ok();
    }
    return false;
}
void writeNumber(ByteWriter& w, u32 first, u32 bits, u64 value) {
    const u32 most = (1u << bits) - 1;
    if (value < most) return w.u8_(first | static_cast<u32>(value));
    w.u8_(first | most);
    for (value -= most; value >= 128; value >>= 7) w.u8_(static_cast<u32>(value & 127) | 128u);
    w.u8_(static_cast<u32>(value));
}
bool readText(ByteReader& in, u32 first, u32 bits, bool packed, String& out) {
    u64 size = 0;
    if (!readNumber(in, first, bits, size)) return false;
    const Span<const u8> data = in.bytes(size);
    if (!in.ok()) return false;
    if (packed) return readHuffman(data, out);
    out = textOf(data);
    return true;
}
} // namespace

bool readHuffman(Span<const u8> data, String& out) {
    out.clear();
    u32 code = 0, bits = 0;
    for (const u8 b : data) {
        for (u32 i = 8; i-- > 0;) {
            code = code << 1 | (b >> i & 1u);
            if (++bits > 30) return false;
            if (code < kCodes.first[bits] || code - kCodes.first[bits] >= kCodes.count[bits]) continue;
            const u32 byte = kCodes.bytes[kCodes.at[bits] + code - kCodes.first[bits]];
            if (byte == 256) return false;
            out += static_cast<char>(byte);
            code = bits = 0;
        }
    }
    return bits < 8 && code == (1u << bits) - 1; // the rest is filled up with ones
}

bool readHeaders(Span<const u8> data, Array<Header>& headers) {
    ByteReader in(data);
    u64 number = 0;
    if (!readNumber(in, in.u8_(), 8, number) || number != 0 || !readNumber(in, in.u8_(), 7, number)) return false;
    while (!in.atEnd()) {
        const u32 first = in.u8_();
        Header& h = headers.emplace();
        const auto named = [&](u64 index, bool withValue) {
            for (const Known& k : kKnown) {
                if (k.index != index) continue;
                h.name = k.name;
                if (withValue) h.value = k.value;
            }
        };
        if (first & 0x80) {
            if (!(first & 0x40) || !readNumber(in, first, 6, number)) return false;
            named(number, true);
            continue;
        }
        if (first & 0x40) {
            if (!(first & 0x10) || !readNumber(in, first, 4, number)) return false;
            named(number, false);
        } else if (!(first & 0x20) || !readText(in, first, 3, (first & 8) != 0, h.name)) {
            return false;
        }
        const u32 next = in.u8_();
        if (!readText(in, next, 7, (next & 0x80) != 0, h.value)) return false;
    }
    return in.ok();
}

void writeHeader(ByteWriter& w, StringView name, StringView value) {
    for (const Known& k : kKnown) {
        if (name != k.name) continue;
        const bool same = value == k.value;
        for (const Known& exact : kKnown) {
            if (name == exact.name && value == exact.value && !value.empty()) return writeNumber(w, 0xC0, 6, exact.index);
        }
        NT_UNUSED(same);
        writeNumber(w, 0x50, 4, k.index);
        writeNumber(w, 0, 7, value.size());
        return w.text(value);
    }
    writeNumber(w, 0x20, 3, name.size());
    w.text(name);
    writeNumber(w, 0, 7, value.size());
    w.text(value);
}

// --- A session ------------------------------------------------------------------------------------------------------------------

namespace {
enum FrameKind : u32 { kData = 0, kHeaders = 1, kSettings = 4 };
constexpr u32 kControl = 0, kPushed = 1; // kinds of streams that go one way
constexpr u32 kCloseSession = 0x2843;

void frame(ByteWriter& w, u32 kind, Span<const u8> body) {
    w.varint(kind);
    w.varint(body.size());
    w.bytes(body);
}
} // namespace

void WebSession::startServer(const Identity& identity, StringView origin, const QuicId& first, const QuicId& theirs, f64 now) {
    m_server = true;
    m_origin = origin;
    m_quic.startServer(identity, "h3", first, theirs, now);
}

void WebSession::startClient(const u8 (&hash)[32], StringView host, StringView authority, StringView path, f64 now) {
    m_authority = authority;
    m_path = path;
    m_quic.startClient(hash, host, "h3", now);
}

void WebSession::receive(Span<u8> packet, f64 now) {
    m_quic.receive(packet, now);
    step();
}

// What each side says first
void WebSession::begin() {
    m_begun = true;
    Array<u8> body, all;
    ByteWriter settings(body);
    struct Setting {
        u32 id, value;
    };
    // The last ones say that WebTransport is there, as browsers have asked for it over the years.
    constexpr Setting kOurs[] = {{0x01, 0}, {0x07, 0}, {0x08, 1}, {0x33, 1}, {0xFFD277, 1}, {0x2B603742, 1}, {0xC671706A, 1}};
    for (const Setting& s : kOurs) settings.varint(s.id), settings.varint(s.value);
    ByteWriter w(all);
    w.varint(kControl);
    frame(w, kSettings, body);
    m_quic.write(m_quic.openStream(true), all);
    if (m_server) return;
    body.clear();
    settings.u16_(0); // no table that changes
    writeHeader(settings, ":method", "CONNECT");
    writeHeader(settings, ":protocol", "webtransport");
    writeHeader(settings, ":scheme", "https");
    writeHeader(settings, ":authority", m_authority);
    writeHeader(settings, ":path", m_path);
    all.clear();
    frame(w, kHeaders, body);
    m_session = m_quic.openStream(false);
    m_quic.write(m_session, all);
}

void WebSession::step() {
    if (!m_begun && m_quic.ready()) begin();
    for (QuicConnection::Stream& s : m_quic.streams()) {
        Channel* channel = nullptr;
        for (Channel& c : m_channels) channel = c.id == s.id ? &c : channel;
        if (!channel) {
            channel = &m_channels.emplace();
            channel->id = s.id;
        }
        const bool more = !s.data.empty();
        ByteWriter(channel->data).bytes(s.data);
        s.data.clear();
        if (more || s.ended) read(*channel, s.ended);
        if (channel->data.size() > 65536) m_quic.close(0x107); // nothing of ours is so long
    }
}

void WebSession::read(Channel& channel, bool ended) {
    const bool oneWay = (channel.id & 2) != 0;
    ByteReader in(channel.data);
    usize done = 0;
    if (oneWay && channel.kind == ~0ull) {
        const u64 kind = in.varint();
        if (!in.ok()) return;
        channel.kind = kind;
        done = in.at();
    }
    if (oneWay && channel.kind != kControl) { // tables that do not change, and what is there to confuse us
        if (channel.kind == kPushed) m_quic.close(0x103);
        channel.data.clear();
        return;
    }
    while (!in.atEnd() && !m_over) {
        const u64 kind = in.varint(), size = in.varint();
        const Span<const u8> body = in.bytes(size);
        if (!in.ok()) break;
        done = in.at();
        if (oneWay && kind == kSettings) {
            if (!theirSettings.empty()) return m_quic.close(0x105); // they come once
            for (ByteReader settings(body); !settings.atEnd();) theirSettings.push(settings.varint()), theirSettings.push(settings.varint());
        } else if (!oneWay && kind == kHeaders && !(m_open && channel.id == m_session)) {
            request(channel, body);
        } else if (!oneWay && kind == kData && channel.id == m_session) {
            ByteReader capsule(body);
            if (capsule.varint() == kCloseSession) m_over = true;
        }
    }
    Array<u8> rest;
    ByteWriter(rest).bytes(Span<const u8>(channel.data).subspan(done));
    channel.data = move(rest);
    if (ended && channel.id == m_session) m_over = true;
}

void WebSession::request(Channel& channel, Span<const u8> block) {
    Array<Header> headers;
    if (!readHeaders(block, headers)) return m_quic.close(0x200);
    const auto value = [&](StringView name) {
        for (const Header& h : headers) {
            if (h.name == name) return h.value.view();
        }
        return StringView();
    };
    if (!m_server) {
        if (channel.id != m_session) return;
        if (value(":status") == "200") m_open = true;
        else m_over = true;
        return;
    }
    const bool session = value(":method") == "CONNECT" && value(":protocol").startsWith("webtransport");
    const bool welcome = session && !m_open && (m_origin.empty() || value("origin") == m_origin);
    Array<u8> body, all;
    ByteWriter w(body);
    w.u16_(0);
    writeHeader(w, ":status", welcome ? "200" : session ? "403" : "404");
    if (welcome) writeHeader(w, "sec-webtransport-http3-draft", "draft02");
    ByteWriter out(all);
    frame(out, kHeaders, body);
    if (welcome) {
        m_open = true;
        m_session = channel.id;
    }
    m_quic.write(channel.id, all, !welcome);
}

bool WebSession::send(Span<const u8> data) {
    if (!open()) return false;
    Array<u8> all;
    ByteWriter w(all);
    w.varint(m_session / 4);
    w.bytes(data);
    return m_quic.sendDatagram(all);
}

bool WebSession::take(Array<u8>& data) {
    if (!open()) return false;
    while (!m_quic.datagrams.empty()) {
        const Array<u8> all = move(m_quic.datagrams[0]);
        m_quic.datagrams.removeAt(0);
        ByteReader in(all);
        if (in.varint() != m_session / 4 || !in.ok()) continue;
        data.clear();
        ByteWriter(data).bytes(in.rest());
        return true;
    }
    return false;
}

} // namespace nt::network
