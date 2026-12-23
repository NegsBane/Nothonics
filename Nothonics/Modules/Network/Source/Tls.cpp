#include "Tls.h"

#include <Nothonics/Core/Calendar.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::network {

Hash32 sha256Of(Span<const u8> data) {
    Hash32 h;
    platform::sha256(data, h.bytes);
    return h;
}
Hash32 hmacOf(Span<const u8> key, Span<const u8> data) {
    Hash32 h;
    platform::hmacSha256(key, data, h.bytes);
    return h;
}
Hash32 hkdfExtract(Span<const u8> salt, Span<const u8> secret) { return hmacOf(salt, secret); }

void hkdfExpand(const Hash32& secret, StringView label, Span<const u8> context, Span<u8> out) {
    Array<u8> info;
    ByteWriter w(info);
    w.u16_(static_cast<u32>(out.size()));
    const u32 name = w.begin(1);
    w.text("tls13 ");
    w.text(label);
    w.end(name);
    const u32 inside = w.begin(1);
    w.bytes(context);
    w.end(inside);
    Hash32 last;
    for (u32 i = 0; i * 32 < out.size(); ++i) {
        Array<u8> data;
        ByteWriter d(data);
        if (i > 0) d.bytes(last.bytes);
        d.bytes(info);
        d.u8_(i + 1);
        last = hmacOf(secret.bytes, data);
        copyMemory(out.data() + static_cast<usize>(i) * 32, last.bytes, min(out.size() - static_cast<usize>(i) * 32, static_cast<usize>(32)));
    }
}

// --- Certificates ---------------------------------------------------------------------------------------------------------------

namespace {

// ASN.1: a kind, a length, and what is in it
class Der {
public:
    explicit Der(Array<u8>& out) : m_w(out) {}
    template <typename F>
    void in(u32 kind, F&& write) {
        Array<u8> body;
        Der inside(body);
        write(inside);
        raw(kind, body);
    }
    void raw(u32 kind, Span<const u8> body) {
        m_w.u8_(kind);
        if (body.size() < 128) m_w.u8_(static_cast<u32>(body.size()));
        else if (body.size() < 256) m_w.u8_(0x81), m_w.u8_(static_cast<u32>(body.size()));
        else m_w.u8_(0x82), m_w.u16_(static_cast<u32>(body.size()));
        m_w.bytes(body);
    }
    void text(u32 kind, StringView t) { raw(kind, bytesOf(t)); }
    void unsignedNumber(Span<const u8> digits) {
        while (digits.size() > 1 && digits[0] == 0) digits = digits.subspan(1);
        Array<u8> body;
        if (digits[0] & 0x80) body.push(0); // or it would be negative
        ByteWriter(body).bytes(digits);
        raw(2, body);
    }
    void bytes(Span<const u8> data) { m_w.bytes(data); }

private:
    ByteWriter m_w;
};

constexpr u8 kEcdsaSha256[] = {0x06, 0x08, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x04, 0x03, 0x02};
// Before the two numbers of a public key of P-256, in every certificate that has one
constexpr u8 kP256[] = {0x30, 0x59, 0x30, 0x13, 0x06, 0x07, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x02, 0x01, 0x06, 0x08, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x03, 0x01, 0x07, 0x03, 0x42, 0x00, 0x04};

} // namespace

void writeSignature(const u8 (&signature)[64], Array<u8>& out) {
    Der(out).in(0x30, [&](Der& d) {
        d.unsignedNumber({signature, 32});
        d.unsignedNumber({signature + 32, 32});
    });
}

bool readSignature(Span<const u8> data, u8 (&signature)[64]) {
    ByteReader in(data);
    if (in.u8_() != 0x30) return false;
    ByteReader both = in.part(1); // shorter than 128 bytes
    for (u32 i = 0; i < 2; ++i) {
        if (both.u8_() != 2) return false;
        ByteReader number = both.part(1);
        Span<const u8> digits = number.rest();
        while (!digits.empty() && digits[0] == 0) digits = digits.subspan(1);
        if (digits.size() > 32) return false;
        setMemory(signature + static_cast<usize>(i) * 32, 0, 32);
        if (!digits.empty()) copyMemory(signature + static_cast<usize>(i) * 32 + 32 - digits.size(), digits.data(), digits.size());
    }
    return both.ok() && both.atEnd();
}

bool sign(const Identity& identity, Span<const u8> data, Array<u8>& out) {
    u8 signature[64];
    if (!identity.key.sign(sha256Of(data).bytes, signature)) return false;
    writeSignature(signature, out);
    return true;
}

bool verify(Span<const u8> certificate, Span<const u8> data, Span<const u8> signature) {
    u8 numbers[64], open[64];
    if (!readSignature(signature, numbers)) return false;
    for (usize at = 0; at + sizeof(kP256) + 64 <= certificate.size(); ++at) {
        if (!sameBytes(certificate.subspan(at, sizeof(kP256)), kP256)) continue;
        copyMemory(open, certificate.data() + at + sizeof(kP256), 64);
        return platform::verifySignature(open, sha256Of(data).bytes, numbers);
    }
    return false;
}

bool Identity::create(f64 days) {
    if (!key.create()) return false;
    const Timestamp now = Timestamp::now();
    const f64 start = static_cast<f64>(now.nanoseconds) * 1e-9 - 3600.0; // clocks differ
    until = start + days * 86400.0;
    const auto date = [](Der& d, f64 seconds) {
        const DateTime t = DateTime::utc(Timestamp{static_cast<i64>(seconds) * 1000000000});
        d.text(0x17, String::format("%02d%02u%02u%02u%02u%02uZ", t.year % 100, t.month, t.day, t.hour, t.minute, t.second));
    };
    const auto name = [](Der& d) {
        d.in(0x30, [](Der& all) {
            all.in(0x31, [](Der& set) {
                set.in(0x30, [](Der& one) {
                    constexpr u8 kCommonName[] = {0x06, 0x03, 0x55, 0x04, 0x03};
                    one.bytes(kCommonName);
                    one.text(0x0C, "Nothonics");
                });
            });
        });
    };
    const auto method = [](Der& d) { d.in(0x30, [](Der& m) { m.bytes(kEcdsaSha256); }); };
    Array<u8> body;
    Der(body).in(0x30, [&](Der& d) {
        d.in(0xA0, [](Der& v) { v.raw(2, {reinterpret_cast<const u8*>("\2"), 1}); }); // version 3
        const Key serial = Key::random();
        d.unsignedNumber({serial.bytes, 16});
        method(d);
        name(d);
        d.in(0x30, [&](Der& v) {
            date(v, start);
            date(v, until);
        });
        name(d);
        d.bytes(kP256);
        d.bytes(key.open());
        // It is for signatures, and not for other certificates. Chrome refuses those that say nothing about that.
        constexpr u8 kUses[] = {0x30, 0x1E, 0x30, 0x0C, 0x06, 0x03, 0x55, 0x1D, 0x13, 0x01, 0x01, 0xFF, 0x04, 0x02, 0x30, 0x00,
                                0x30, 0x0E, 0x06, 0x03, 0x55, 0x1D, 0x0F, 0x01, 0x01, 0xFF, 0x04, 0x04, 0x03, 0x02, 0x07, 0x80};
        d.raw(0xA3, kUses);
    });
    Array<u8> signature;
    if (!sign(*this, body, signature)) return false;
    certificate.clear();
    Der(certificate).in(0x30, [&](Der& d) {
        d.bytes(body);
        method(d);
        Array<u8> bits;
        bits.push(0); // all bits of the last byte count
        ByteWriter(bits).bytes(signature);
        d.raw(3, bits);
    });
    return platform::sha256(certificate, hash);
}

String Identity::hashText() const {
    String text;
    for (const u8 b : hash) text.appendFormat("%02x", b);
    return text;
}

bool parseHash(StringView text, u8 (&hash)[32]) {
    Key key; // is written the same way
    if (!Key::parse(text, key)) return false;
    copyMemory(hash, key.bytes, 32);
    return true;
}

// --- The handshake --------------------------------------------------------------------------------------------------------------

namespace {
enum Message : u32 { kClientHello = 1, kServerHello = 2, kExtensions = 8, kCertificate = 11, kVerify = 15, kFinished = 20 };
enum Extension : u32 { kServerName = 0, kGroups = 10, kSignatures = 13, kProtocols = 16, kVersions = 43, kKeyShare = 51, kParameters = 57 };
constexpr u32 kX25519 = 0x001D, kEcdsa = 0x0403, kAesGcm = 0x1301;

void extension(ByteWriter& w, u32 kind, FunctionRef<void(ByteWriter&)> write) {
    w.u16_(kind);
    const u32 mark = w.begin(2);
    write(w);
    w.end(mark);
}
void protocolList(ByteWriter& w, StringView protocol) {
    const u32 list = w.begin(2), one = w.begin(1);
    w.text(protocol);
    w.end(one);
    w.end(list);
}
// What a server signs
Array<u8> toSign(Span<const u8> said) {
    Array<u8> data;
    ByteWriter w(data);
    for (u32 i = 0; i < 64; ++i) w.u8_(0x20);
    w.text("TLS 1.3, server CertificateVerify");
    w.u8_(0);
    w.bytes(sha256Of(said).bytes);
    return data;
}
} // namespace

void Tls13::startServer(const Identity& identity, StringView protocol, Array<u8> parameters) {
    m_identity = &identity;
    m_protocol = protocol;
    m_parameters = move(parameters);
    m_next = kClientHello;
}

bool Tls13::startClient(const u8 (&hash)[32], StringView host, StringView protocol, Array<u8> parameters) {
    copyMemory(m_expected, hash, 32);
    m_protocol = protocol;
    m_parameters = move(parameters);
    m_keys = KeyPair::random();
    m_next = kServerHello;
    Array<u8> body;
    ByteWriter w(body);
    w.u16_(0x0303);
    w.bytes(Key::random().bytes);
    w.u8_(0); // no session
    w.u16_(2);
    w.u16_(kAesGcm);
    w.u16_(0x0100); // no compression
    const u32 all = w.begin(2);
    if (!host.empty()) {
        extension(w, kServerName, [&](ByteWriter& e) {
            const u32 list = e.begin(2);
            e.u8_(0);
            const u32 name = e.begin(2);
            e.text(host);
            e.end(name);
            e.end(list);
        });
    }
    extension(w, kGroups, [](ByteWriter& e) { e.u16_(2), e.u16_(kX25519); });
    extension(w, kSignatures, [](ByteWriter& e) { e.u16_(2), e.u16_(kEcdsa); });
    extension(w, kProtocols, [&](ByteWriter& e) { protocolList(e, m_protocol); });
    extension(w, kVersions, [](ByteWriter& e) { e.u8_(2), e.u16_(0x0304); });
    extension(w, kKeyShare, [&](ByteWriter& e) { e.u16_(36), e.u16_(kX25519), e.u16_(32), e.bytes(m_keys.open.bytes); });
    extension(w, kParameters, [&](ByteWriter& e) { e.bytes(m_parameters); });
    w.end(all);
    send(Initial, kClientHello, body);
    return true;
}

void Tls13::send(Level level, u32 type, Span<const u8> body) {
    const u32 from = m_said.size();
    ByteWriter w(m_said);
    w.u8_(type);
    w.u24_(static_cast<u32>(body.size()));
    w.bytes(body);
    ByteWriter(out[level]).bytes(m_said.span().subspan(from));
}

void Tls13::feed(Level level, Span<const u8> data) {
    Array<u8>& in = m_in[level];
    ByteWriter(in).bytes(data);
    u32 at = 0;
    while (m_state == State::Running && in.size() - at >= 4) {
        const u32 size = static_cast<u32>(in[at + 1]) << 16 | static_cast<u32>(in[at + 2]) << 8 | in[at + 3];
        if (size > 65536) return fail();
        if (in.size() - at - 4 < size) break;
        const Span<const u8> whole = Span<const u8>(in).subspan(at, size + 4);
        message(level, in[at], whole.subspan(4), whole);
        at += size + 4;
    }
    Array<u8> rest;
    ByteWriter(rest).bytes(Span<const u8>(in).subspan(at));
    in = move(rest);
}

Hash32 Tls13::finished(const Hash32& secret) const {
    Hash32 key;
    hkdfExpand(secret, "finished", {}, key.bytes);
    return hmacOf(key.bytes, sha256Of(m_said).bytes);
}

void Tls13::agreeOn(const Key& theirs) {
    Key shared;
    if (!agree(m_keys.secret, theirs, shared)) return fail();
    const Hash32 zero, nothing = sha256Of({}), early = hkdfExtract(zero.bytes, zero.bytes);
    Hash32 salt;
    hkdfExpand(early, "derived", nothing.bytes, salt.bytes);
    m_handshake = hkdfExtract(salt.bytes, shared.bytes);
    const Hash32 said = sha256Of(m_said);
    hkdfExpand(m_handshake, "c hs traffic", said.bytes, clientHandshake.bytes);
    hkdfExpand(m_handshake, "s hs traffic", said.bytes, serverHandshake.bytes);
    hasHandshakeSecrets = true;
}

// After the server's last message
void Tls13::makeSecrets() {
    const Hash32 zero, nothing = sha256Of({});
    Hash32 salt;
    hkdfExpand(m_handshake, "derived", nothing.bytes, salt.bytes);
    const Hash32 main = hkdfExtract(salt.bytes, zero.bytes), said = sha256Of(m_said);
    hkdfExpand(main, "c ap traffic", said.bytes, client.bytes);
    hkdfExpand(main, "s ap traffic", said.bytes, server.bytes);
    hasSecrets = true;
}

void Tls13::readClientHello(ByteReader in) {
    in.bytes(2 + 32);
    ByteReader session = in.part(1), ciphers = in.part(2);
    in.part(1);
    bool cipher = false, version = false, protocol = false, signature = false, key = false;
    while (!ciphers.atEnd()) cipher = ciphers.u16_() == kAesGcm || cipher;
    Key theirs;
    ByteReader all = in.part(2);
    while (!all.atEnd()) {
        const u32 kind = all.u16_();
        ByteReader e = all.part(2);
        if (kind == kVersions) {
            for (ByteReader list = e.part(1); !list.atEnd();) version = list.u16_() == 0x0304 || version;
        } else if (kind == kSignatures) {
            for (ByteReader list = e.part(2); !list.atEnd();) signature = list.u16_() == kEcdsa || signature;
        } else if (kind == kProtocols) {
            for (ByteReader list = e.part(2); !list.atEnd();) protocol = textOf(list.part(1).rest()) == m_protocol || protocol;
        } else if (kind == kKeyShare) {
            for (ByteReader list = e.part(2); !list.atEnd();) {
                const u32 group = list.u16_();
                const Span<const u8> share = list.part(2).rest();
                if (group != kX25519 || share.size() != 32) continue;
                copyMemory(theirs.bytes, share.data(), 32);
                key = true;
            }
        } else if (kind == kParameters) {
            theirParameters.clear();
            ByteWriter(theirParameters).bytes(e.rest());
        }
    }
    if (!in.ok() || !all.ok() || !cipher || !version || !protocol || !signature || !key) return fail();

    m_keys = KeyPair::random();
    Array<u8> body;
    ByteWriter hello(body);
    hello.u16_(0x0303);
    hello.bytes(Key::random().bytes);
    const u32 same = hello.begin(1);
    hello.bytes(session.rest());
    hello.end(same);
    hello.u16_(kAesGcm);
    hello.u8_(0);
    const u32 extensions = hello.begin(2);
    extension(hello, kVersions, [](ByteWriter& e) { e.u16_(0x0304); });
    extension(hello, kKeyShare, [&](ByteWriter& e) { e.u16_(kX25519), e.u16_(32), e.bytes(m_keys.open.bytes); });
    hello.end(extensions);
    send(Initial, kServerHello, body);
    agreeOn(theirs);
    if (m_state == State::Failed) return;

    body.clear();
    ByteWriter w(body);
    const u32 more = w.begin(2);
    extension(w, kProtocols, [&](ByteWriter& e) { protocolList(e, m_protocol); });
    extension(w, kParameters, [&](ByteWriter& e) { e.bytes(m_parameters); });
    w.end(more);
    send(Handshake, kExtensions, body);

    body.clear();
    w.u8_(0);
    const u32 list = w.begin(3), one = w.begin(3);
    w.bytes(m_identity->certificate);
    w.end(one);
    w.u16_(0);
    w.end(list);
    send(Handshake, kCertificate, body);

    Array<u8> proof;
    if (!sign(*m_identity, toSign(m_said), proof)) return fail();
    body.clear();
    w.u16_(kEcdsa);
    w.u16_(proof.size());
    w.bytes(proof);
    send(Handshake, kVerify, body);
    send(Handshake, kFinished, finished(serverHandshake).bytes);
    makeSecrets();
    m_next = kFinished;
}

void Tls13::readServerHello(ByteReader in) {
    in.bytes(2 + 32);
    in.part(1);
    const u32 cipher = in.u16_();
    in.u8_();
    Key theirs;
    bool version = false, key = false;
    ByteReader all = in.part(2);
    while (!all.atEnd()) {
        const u32 kind = all.u16_();
        ByteReader e = all.part(2);
        if (kind == kVersions) version = e.u16_() == 0x0304;
        if (kind != kKeyShare) continue;
        const u32 group = e.u16_();
        const Span<const u8> share = e.part(2).rest();
        key = group == kX25519 && share.size() == 32;
        if (key) copyMemory(theirs.bytes, share.data(), 32);
    }
    if (!in.ok() || !all.ok() || cipher != kAesGcm || !version || !key) return fail();
    agreeOn(theirs);
    if (m_state != State::Failed) m_next = kExtensions;
}

void Tls13::message(Level level, u32 type, Span<const u8> body, Span<const u8> whole) {
    if (type != m_next || level != (type == kClientHello || type == kServerHello ? Initial : Handshake)) return fail();
    const auto heard = [&] { ByteWriter(m_said).bytes(whole); };
    ByteReader in(body);
    switch (type) {
    case kClientHello: heard(); return readClientHello(in);
    case kServerHello: heard(); return readServerHello(in);
    case kExtensions: {
        heard();
        bool protocol = false;
        for (ByteReader all = in.part(2); !all.atEnd();) {
            const u32 kind = all.u16_();
            ByteReader e = all.part(2);
            if (kind == kProtocols) protocol = textOf(e.part(2).part(1).rest()) == m_protocol;
            if (kind == kParameters) ByteWriter(theirParameters).bytes(e.rest());
        }
        if (!protocol) return fail();
        m_next = kCertificate;
        return;
    }
    case kCertificate: {
        heard();
        in.part(1);
        ByteReader list = in.part(3);
        ByteWriter(m_certificate).bytes(list.part(3).rest());
        if (!list.ok() || !sameBytes(sha256Of(m_certificate).bytes, m_expected)) return fail();
        m_next = kVerify;
        return;
    }
    case kVerify: {
        const u32 method = in.u16_();
        if (method != kEcdsa || !verify(m_certificate, toSign(m_said), in.part(2).rest())) return fail();
        heard();
        m_next = kFinished;
        return;
    }
    case kFinished:
        if (!sameBytes(finished(m_identity ? clientHandshake : serverHandshake).bytes, body)) return fail();
        heard();
        if (!m_identity) {
            makeSecrets();
            send(Handshake, kFinished, finished(clientHandshake).bytes);
        }
        m_state = State::Done;
        return;
    default: fail();
    }
}

} // namespace nt::network
