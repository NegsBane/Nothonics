#pragma once

// TLS 1.3 as QUIC needs it: a handshake whose messages are carried by somebody else. One cipher, one curve, and one kind
// of signature: those that every browser has. Not in browsers

#include <Nothonics/Network/Crypto.h>
#include <Nothonics/Network/Identity.h>

#include "Wire.h"

namespace nt::network {

struct Hash32 {
    u8 bytes[32] = {};
};
Hash32 sha256Of(Span<const u8> data);
Hash32 hmacOf(Span<const u8> key, Span<const u8> data);
// HKDF with SHA-256
Hash32 hkdfExtract(Span<const u8> salt, Span<const u8> secret);
void hkdfExpand(const Hash32& secret, StringView label, Span<const u8> context, Span<u8> out);

// Signatures as these protocols write them
void writeSignature(const u8 (&signature)[64], Array<u8>& out);
bool readSignature(Span<const u8> data, u8 (&signature)[64]);
bool sign(const Identity& identity, Span<const u8> data, Array<u8>& out);
// By the key in a certificate; false also if that is of another kind
bool verify(Span<const u8> certificate, Span<const u8> data, Span<const u8> signature);

class Tls13 {
public:
    enum Level : u8 { Initial, Handshake };
    enum class State : u8 { Running, Done, Failed };

    void startServer(const Identity& identity, StringView protocol, Array<u8> parameters);
    // `hash`: of the certificate that the server has to have
    bool startClient(const u8 (&hash)[32], StringView host, StringView protocol, Array<u8> parameters);
    // What came, in order. All that is complete is read.
    void feed(Level level, Span<const u8> data);
    State state() const { return m_state; }

    Array<u8> out[2];          // to send, by level: take it
    Array<u8> theirParameters; // of QUIC
    bool hasHandshakeSecrets = false, hasSecrets = false; // the ones below are there
    Hash32 clientHandshake, serverHandshake, client, server;

private:
    void message(Level level, u32 type, Span<const u8> body, Span<const u8> whole);
    void readClientHello(ByteReader in);
    void readServerHello(ByteReader in);
    void agreeOn(const Key& theirs);
    void makeSecrets();
    void send(Level level, u32 type, Span<const u8> body);
    Hash32 finished(const Hash32& secret) const; // for the messages so far
    void fail() { m_state = State::Failed; }

    const Identity* m_identity = nullptr; // of a server
    State m_state = State::Running;
    KeyPair m_keys;
    u8 m_expected[32] = {};
    String m_protocol;
    Array<u8> m_parameters, m_in[2], m_said, m_certificate;
    Hash32 m_handshake; // secret
    u32 m_next = 0;     // the message that has to come
};

} // namespace nt::network
