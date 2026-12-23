#include "Dtls.h"

#include <Nothonics/Math/Scalar.h>

namespace nt::network {

namespace {
enum Kind : u32 { kChange = 20, kAlert = 21, kHandshake = 22, kData = 23 };
enum Message : u32 { kClientHello = 1, kServerHello = 2, kCertificate = 11, kServerKeys = 12, kRequest = 13, kHelloDone = 14, kVerify = 15, kClientKeys = 16, kFinished = 20 };
constexpr u32 kCipher = 0xC02B, kX25519 = 0x001D, kEcdsa = 0x0403;
constexpr u32 kMostTries = 12;

// The function that makes secrets longer (RFC 5246)
void stretch(Span<const u8> secret, StringView label, Span<const u8> seed, Span<u8> out) {
    Array<u8> start;
    ByteWriter s(start);
    s.text(label);
    s.bytes(seed);
    Hash32 a = hmacOf(secret, start);
    for (usize at = 0; at < out.size(); at += 32) {
        Array<u8> data;
        ByteWriter w(data);
        w.bytes(a.bytes);
        w.bytes(start);
        const Hash32 part = hmacOf(secret, data);
        copyMemory(out.data() + at, part.bytes, min(out.size() - at, static_cast<usize>(32)));
        a = hmacOf(secret, a.bytes);
    }
}
} // namespace

void Dtls::start(const Identity& identity, const u8 (&theirs)[32], bool client) {
    m_identity = &identity;
    m_client = client;
    copyMemory(m_expected, theirs, 32);
    m_keys = KeyPair::random();
    copyMemory(m_random[client ? 0 : 1], Key::random().bytes, 32);
    if (client) hello();
}

void Dtls::fail() {
    if (!m_over) {
        Array<u8> packet;
        constexpr u8 kFailed[] = {2, 40};
        record(kAlert, kFailed, m_out.on, packet);
        out.push(move(packet));
    }
    m_over = true;
}
void Dtls::close() {
    if (m_over) return;
    Array<u8> packet;
    constexpr u8 kBye[] = {1, 0};
    record(kAlert, kBye, m_out.on, packet);
    out.push(move(packet));
    m_over = true;
}

void Dtls::record(u32 kind, Span<const u8> body, bool secret, Array<u8>& packet) {
    ByteWriter w(packet);
    const u64 number = secret ? 1ull << 48 | m_out.number++ : m_plainNumber++;
    w.u8_(kind);
    w.u16_(0xFEFD);
    w.number(number, 8);
    w.u16_(static_cast<u32>(body.size()) + (secret ? 24u : 0u));
    if (!secret) return w.bytes(body);
    u8 nonce[12], tag[16];
    Array<u8> also;
    ByteWriter a(also);
    a.number(number, 8);
    a.u8_(kind);
    a.u16_(0xFEFD);
    a.u16_(static_cast<u32>(body.size()));
    copyMemory(nonce, m_out.iv, 4);
    copyMemory(nonce + 4, also.data(), 8);
    w.number(number, 8);
    const u32 at = packet.size();
    w.bytes(body);
    m_out.key.seal(nonce, also, packet.span().subspan(at), tag);
    w.bytes(tag);
}

// --- Messages of the handshake ----------------------------------------------------------------------------------------------------

void Dtls::addMessage(u32 type, Span<const u8> body, bool secret) {
    Flight& f = m_flight.emplace();
    f.kind = kHandshake;
    f.secret = secret;
    ByteWriter w(f.body);
    w.u8_(type);
    w.u24_(static_cast<u32>(body.size()));
    w.u16_(m_nextOut++);
    w.u24_(0);
    w.u24_(static_cast<u32>(body.size()));
    w.bytes(body);
    ByteWriter(m_said).bytes(f.body);
}
void Dtls::change() {
    Flight& f = m_flight.emplace();
    f.kind = kChange;
    f.secret = false;
    f.body.push(1);
}

void Dtls::say(f64 now) {
    Array<u8> packet;
    for (const Flight& f : m_flight) {
        if (!packet.empty() && packet.size() + f.body.size() + 40 > 1200) {
            out.push(move(packet));
            packet = {};
        }
        record(f.kind, f.body, f.secret, packet);
    }
    if (!packet.empty()) out.push(move(packet));
    m_saidAt = now;
}

void Dtls::update(f64 now) {
    if (m_over || m_flight.empty()) return;
    if (m_saidAt < 0.0) return say(now);
    if (m_open || now - m_saidAt < m_patience) return; // what is lost at the end, the other side asks for
    m_patience = min(m_patience * 1.7, 2.0);
    if (++m_tries > kMostTries) m_over = true;
    else say(now);
}

void Dtls::hello() {
    Array<u8> body;
    ByteWriter w(body);
    w.u16_(0xFEFD);
    w.bytes(m_random[0]);
    w.u8_(0); // no session
    w.u8_(0); // no cookie: that our address is right, ICE has shown
    w.u16_(2);
    w.u16_(kCipher);
    w.u16_(0x0100);
    const u32 all = w.begin(2);
    w.u16_(23), w.u16_(0);                                 // the main secret depends on the whole handshake
    w.u16_(0xFF01), w.u16_(1), w.u8_(0);                   // no second handshake
    w.u16_(11), w.u16_(2), w.u8_(1), w.u8_(0);             // points as they are
    w.u16_(10), w.u16_(4), w.u16_(2), w.u16_(kX25519);
    w.u16_(13), w.u16_(4), w.u16_(2), w.u16_(kEcdsa);
    w.end(all);
    addMessage(kClientHello, body);
    m_next = kServerHello;
}

void Dtls::answerHello(ByteReader in) {
    in.u16_();
    const Span<const u8> random = in.bytes(32);
    in.part(1);
    in.part(1);
    ByteReader ciphers = in.part(2);
    in.part(1);
    bool cipher = false, whole = false, curve = false, signature = false;
    while (!ciphers.atEnd()) cipher = ciphers.u16_() == kCipher || cipher;
    ByteReader all = in.part(2);
    while (!all.atEnd()) {
        const u32 kind = all.u16_();
        ByteReader e = all.part(2);
        if (kind == 23) whole = true;
        if (kind != 10 && kind != 13) continue;
        for (ByteReader list = e.part(2); !list.atEnd();) {
            const u32 value = list.u16_();
            if (kind == 10) curve = curve || value == kX25519;
            else signature = signature || value == kEcdsa;
        }
    }
    if (!in.ok() || !all.ok() || !cipher || !whole || !curve || !signature) return fail();
    copyMemory(m_random[0], random.data(), 32);

    Array<u8> body;
    ByteWriter w(body);
    w.u16_(0xFEFD);
    w.bytes(m_random[1]);
    w.u8_(0);
    w.u16_(kCipher);
    w.u8_(0);
    const u32 extensions = w.begin(2);
    w.u16_(23), w.u16_(0);
    w.u16_(0xFF01), w.u16_(1), w.u8_(0);
    w.u16_(11), w.u16_(2), w.u8_(1), w.u8_(0);
    w.end(extensions);
    addMessage(kServerHello, body);

    const auto certificate = [&] {
        body.clear();
        const u32 list = w.begin(3), one = w.begin(3);
        w.bytes(m_identity->certificate);
        w.end(one);
        w.end(list);
        addMessage(kCertificate, body);
    };
    certificate();
    body.clear();
    w.u8_(3); // a curve with a name
    w.u16_(kX25519);
    w.u8_(32);
    w.bytes(m_keys.open.bytes);
    Array<u8> toSign, proof;
    ByteWriter s(toSign);
    s.bytes(m_random[0]);
    s.bytes(m_random[1]);
    s.bytes(body);
    if (!sign(*m_identity, toSign, proof)) return fail();
    w.u16_(kEcdsa);
    w.u16_(proof.size());
    w.bytes(proof);
    addMessage(kServerKeys, body);
    body.clear();
    w.u8_(1), w.u8_(64);       // a certificate for ECDSA
    w.u16_(2), w.u16_(kEcdsa);
    w.u16_(0);                 // from anybody
    addMessage(kRequest, body);
    addMessage(kHelloDone, {});
    m_next = kCertificate;
}

// When the client has sent its key: the transcript ends with that message
void Dtls::makeKeys() {
    Key shared;
    if (!agree(m_keys.secret, m_theirKey, shared)) return fail();
    u8 main[48], keys[40];
    stretch(shared.bytes, "extended master secret", sha256Of(m_said).bytes, main);
    copyMemory(m_main[0].bytes, main, 32);
    copyMemory(m_main[1].bytes, main + 32, 16);
    Array<u8> seed;
    ByteWriter w(seed);
    w.bytes(m_random[1]);
    w.bytes(m_random[0]);
    stretch(main, "key expansion", seed, keys);
    Direction &client = m_client ? m_out : m_in, &server = m_client ? m_in : m_out;
    client.key.set({keys, 16});
    server.key.set({keys + 16, 16});
    copyMemory(client.iv, keys + 32, 4);
    copyMemory(server.iv, keys + 36, 4);
}

Hash32 Dtls::finished(StringView label) const {
    u8 main[48];
    copyMemory(main, m_main[0].bytes, 32);
    copyMemory(main + 32, m_main[1].bytes, 16);
    Hash32 h;
    stretch(main, label, sha256Of(m_said).bytes, {h.bytes, 12});
    return h;
}

void Dtls::message(u32 type, Span<const u8> body) {
    if (type != m_next) return fail();
    // Said by the other side, as if it had come in one piece
    const auto heard = [&] {
        ByteWriter w(m_said);
        w.u8_(type);
        w.u24_(static_cast<u32>(body.size()));
        w.u16_(m_nextIn - 1);
        w.u24_(0);
        w.u24_(static_cast<u32>(body.size()));
        w.bytes(body);
    };
    const auto newFlight = [&] {
        m_flight.clear();
        m_saidAt = -1.0;
        m_patience = 0.15;
        m_tries = 0;
    };
    ByteReader in(body);
    switch (type) {
    case kClientHello:
        newFlight();
        heard();
        return answerHello(in);
    case kServerHello: {
        heard();
        in.u16_();
        const Span<const u8> random = in.bytes(32);
        in.part(1);
        const u32 cipher = in.u16_();
        in.u8_();
        bool whole = false;
        for (ByteReader all = in.part(2); !all.atEnd();) {
            whole = all.u16_() == 23 || whole;
            all.part(2);
        }
        if (!in.ok() || cipher != kCipher || !whole) return fail();
        copyMemory(m_random[1], random.data(), 32);
        m_next = kCertificate;
        return;
    }
    case kCertificate: {
        heard();
        ByteReader list = in.part(3);
        m_certificate.clear();
        ByteWriter(m_certificate).bytes(list.part(3).rest());
        if (!list.ok() || !sameBytes(sha256Of(m_certificate).bytes, m_expected)) return fail();
        m_next = m_client ? kServerKeys : kClientKeys;
        return;
    }
    case kServerKeys: {
        heard();
        const u32 curve = in.u8_(), name = in.u16_();
        const Span<const u8> key = in.part(1).rest();
        if (!in.ok() || curve != 3 || name != kX25519 || key.size() != 32) return fail();
        copyMemory(m_theirKey.bytes, key.data(), 32);
        Array<u8> data;
        ByteWriter w(data);
        w.bytes(m_random[0]);
        w.bytes(m_random[1]);
        w.bytes(body.first(in.at()));
        const u32 method = in.u16_();
        if (method != kEcdsa || !verify(m_certificate, data, in.part(2).rest())) return fail();
        m_next = kRequest;
        return;
    }
    case kRequest:
        heard();
        m_next = kHelloDone;
        return;
    case kHelloDone: {
        heard();
        newFlight();
        Array<u8> answer;
        ByteWriter w(answer);
        const u32 list = w.begin(3), one = w.begin(3);
        w.bytes(m_identity->certificate);
        w.end(one);
        w.end(list);
        addMessage(kCertificate, answer);
        answer.clear();
        w.u8_(32);
        w.bytes(m_keys.open.bytes);
        addMessage(kClientKeys, answer);
        makeKeys();
        Array<u8> proof;
        if (m_over || !sign(*m_identity, m_said, proof)) return fail();
        answer.clear();
        w.u16_(kEcdsa);
        w.u16_(proof.size());
        w.bytes(proof);
        addMessage(kVerify, answer);
        change();
        m_out.on = true;
        addMessage(kFinished, {finished("client finished").bytes, 12}, true);
        m_next = kFinished;
        return;
    }
    case kClientKeys: {
        heard();
        const Span<const u8> key = in.part(1).rest();
        if (!in.ok() || key.size() != 32) return fail();
        copyMemory(m_theirKey.bytes, key.data(), 32);
        makeKeys();
        m_next = kVerify;
        return;
    }
    case kVerify: {
        const u32 method = in.u16_();
        if (method != kEcdsa || !verify(m_certificate, m_said, in.part(2).rest())) return fail();
        heard();
        m_next = kFinished;
        return;
    }
    case kFinished:
        if (!m_in.on || !sameBytes({finished(m_client ? "server finished" : "client finished").bytes, 12}, body)) return fail();
        heard();
        if (!m_client) {
            newFlight();
            change();
            m_out.on = true;
            addMessage(kFinished, {finished("server finished").bytes, 12}, true);
        }
        m_open = true;
        m_next = 0;
        return;
    default: fail();
    }
}

void Dtls::receive(Span<u8> packet, f64 now) {
    while (packet.size() >= 13 && !m_over) {
        const u32 kind = packet[0], epoch = static_cast<u32>(packet[3]) << 8 | packet[4];
        const usize size = static_cast<usize>(packet[11]) << 8 | packet[12];
        if (size + 13 > packet.size()) return;
        Span<u8> body = packet.subspan(13, size);
        u8 head[13];
        copyMemory(head, packet.data(), 13);
        packet = packet.subspan(13 + size);
        if (kind == kChange) continue;
        if (epoch == 1) {
            // The keys are there when the message before has been read.
            if (!m_in.key.isSet() || size < 24) continue;
            u8 nonce[12], also[13];
            copyMemory(nonce, m_in.iv, 4);
            copyMemory(nonce + 4, body.data(), 8);
            const Span<u8> inside = body.subspan(8, size - 24);
            copyMemory(also, head + 3, 8);
            also[8] = head[0], also[9] = head[1], also[10] = head[2];
            also[11] = static_cast<u8>(inside.size() >> 8), also[12] = static_cast<u8>(inside.size());
            if (!m_in.key.open(nonce, also, inside, body.data() + size - 16)) continue;
            m_in.on = true;
            body = inside;
        } else if (epoch != 0 || m_open || kind != kHandshake) {
            // Nothing that anybody could have written counts, but a flight that comes again asks for ours.
            if (epoch == 0 && kind == kHandshake && !m_client && !m_flight.empty() && now - m_saidAt > 0.05) say(now);
            continue;
        }
        if (kind == kAlert) {
            if (epoch == 1) m_over = true;
            continue;
        }
        if (kind == kData) {
            if (m_open && received.size() < 4096) ByteWriter(received.emplace()).bytes(body);
            continue;
        }
        if (kind != kHandshake) continue;
        for (ByteReader in(body); !in.atEnd() && !m_over;) {
            const u32 type = in.u8_(), length = in.u24_(), number = in.u16_(), at = in.u24_(), part = in.u24_();
            const Span<const u8> data = in.bytes(part);
            if (!in.ok() || length > 32768 || at + part > length) break;
            if (number < m_nextIn) { // they did not get what we said last
                if (!m_flight.empty() && now - m_saidAt > 0.05 && m_saidAt >= 0.0) say(now);
                continue;
            }
            if (number > m_nextIn) continue; // comes again
            if (m_there.size() != length || m_message.size() != length) {
                m_message.clear(), m_there.clear();
                m_message.resize(length), m_there.resize(length);
            }
            if (part > 0) copyMemory(m_message.data() + at, data.data(), part);
            for (u32 i = 0; i < part; ++i) m_there[at + i] = true;
            bool whole = true;
            for (const bool b : m_there) whole = whole && b;
            if (!whole) continue;
            const Array<u8> complete = move(m_message);
            m_message = {};
            m_there.clear();
            ++m_nextIn;
            message(type, complete);
        }
    }
}

bool Dtls::send(Span<const u8> data) {
    if (!open()) return false;
    Array<u8> packet;
    record(kData, data, true, packet);
    out.push(move(packet));
    return true;
}

} // namespace nt::network
