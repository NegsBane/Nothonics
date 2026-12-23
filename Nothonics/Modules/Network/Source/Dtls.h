#pragma once

// DTLS 1.2 (RFC 6347) as WebRTC uses it: both sides show certificates that they have made themselves, whose hashes they have
// told each other before. One cipher, one curve. Not in browsers

#include "Tls.h"

namespace nt::network {

class Dtls {
public:
    // `theirs`: the hash of their certificate
    void start(const Identity& identity, const u8 (&theirs)[32], bool client);
    void receive(Span<u8> packet, f64 now); // one UDP packet
    void update(f64 now);                   // says things again
    bool send(Span<const u8> data);
    void close();
    bool open() const { return m_open && !m_over; }
    bool over() const { return m_over; }

    Array<Array<u8>> out;      // UDP packets to send: take them
    Array<Array<u8>> received; // what the other side has said

private:
    struct Direction {
        platform::Aes128 key;
        u8 iv[4] = {};
        u64 number = 0; // of the next record
        bool on = false;
    };
    struct Flight { // a record that may have to be said again
        u32 kind;
        bool secret;
        Array<u8> body;
    };
    void record(u32 kind, Span<const u8> body, bool secret, Array<u8>& packet);
    void message(u32 type, Span<const u8> body);
    void say(f64 now);
    void addMessage(u32 type, Span<const u8> body, bool secret = false);
    void change(); // to the keys
    void hello();
    void answerHello(ByteReader in);
    void makeKeys();
    Hash32 finished(StringView label) const; // the first 12 bytes
    void fail();

    const Identity* m_identity = nullptr;
    bool m_client = false, m_open = false, m_over = false;
    u8 m_expected[32] = {};
    KeyPair m_keys;
    Key m_theirKey;
    u8 m_random[2][32] = {}; // of the client and the server
    Hash32 m_main[2];        // the main secret has 48 bytes
    Direction m_in, m_out;
    u64 m_plainNumber = 0;
    u32 m_nextIn = 0, m_nextOut = 0, m_next = 1;
    Array<u8> m_said, m_certificate;
    Array<u8> m_message; // that arrives in pieces
    Array<bool> m_there;
    Array<Flight> m_flight;
    f64 m_saidAt = -1.0, m_patience = 0.15;
    u32 m_tries = 0;
};

} // namespace nt::network
