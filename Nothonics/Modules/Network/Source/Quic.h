#pragma once

// QUIC version 1 (RFC 9000, 9001, 9221): one connection, for either side. It has what WebTransport needs: streams for a few
// messages that must arrive, and datagrams. How fast those are sent is up to whoever sends them. Not in browsers

#include <Nothonics/Core/UniquePtr.h>

#include "Tls.h"

namespace nt::network {

struct QuicId {
    u8 size = 0;
    u8 bytes[20] = {};
    static QuicId random(); // 8 bytes, as all of ours
    static QuicId of(Span<const u8> data);
    Span<const u8> span() const { return {bytes, size}; }
    bool operator==(const QuicId& other) const { return sameBytes(span(), other.span()); }
};

// The keys of one direction
struct QuicKeys {
    platform::Aes128 packet, header;
    u8 iv[12] = {};
    Hash32 secret;
    void set(const Hash32& from);
    void next(); // the ones that follow; that for headers stays
    void nonce(u64 number, u8 (&out)[12]) const;
};
// Those for the first packets, which are made from the first id that the client used
void quicInitialKeys(const QuicId& id, QuicKeys& client, QuicKeys& server);

struct QuicHead { // that is readable without a key
    bool longer = false;
    u32 version = 0;
    u32 kind = 0; // of long ones: 0 initial, 1 early data, 2 handshake, 3 retry
    QuicId to, from;
};
bool readQuicHead(Span<const u8> packet, QuicHead& head);

class QuicConnection {
public:
    static constexpr u32 kVersion = 1;
    static constexpr u32 kDatagramSize = 1200; // for all that is not a large datagram of its user

    struct Stream {
        u64 id = 0;
        Array<u8> data; // received, in order: take it
        bool ended = false; // nothing will follow
        // Inside
        struct Piece {
            u64 at = 0;
            Array<u8> data;
        };
        Array<Piece> pieces;
        u64 received = 0, allowed = 0, sent = 0, end = ~0ull;
    };

    void startServer(const Identity& identity, StringView protocol, const QuicId& first, const QuicId& theirs, f64 now);
    void startClient(const u8 (&hash)[32], StringView host, StringView protocol, f64 now);
    const QuicId& id() const { return m_ours; }

    // One UDP packet, which is decrypted in place. False: nothing in it was for this connection
    bool receive(Span<u8> packet, f64 now);
    // The next one to send. False: nothing now
    bool transmit(Array<u8>& packet, f64 now);

    bool ready() const { return m_app.canSend && m_tls.state() == Tls13::State::Done; }
    bool over() const { return m_over; }
    void close(u64 code);

    u64 openStream(bool oneWay);
    void write(u64 stream, Span<const u8> data, bool end = false);
    Array<Stream>& streams() { return m_streams; } // that the other side has written on
    bool sendDatagram(Span<const u8> data);
    u64 largestDatagram() const { return m_theirDatagram; }
    Array<Array<u8>> datagrams; // received: take them

private:
    friend struct Inside; // of the tests
    struct Range {
        u64 low, high;
    };
    struct Sent {
        u64 number = 0;
        f64 time = 0.0;
        Array<Array<u8>> frames;
    };
    struct Space { // of numbers for packets
        QuicKeys in, out;
        bool canReceive = false, canSend = false;
        u64 next = 0;
        i64 heard = -1, acked = -1;
        Array<Range> ranges; // received, the latest first
        bool shouldAck = false;
        Array<Array<u8>> waiting; // frames that must arrive
        Array<Sent> sent;         // that were not acknowledged
        u64 said = 0;             // bytes of the handshake
        Stream handshake;
        void drop();
    };
    Space& space(u32 kind) { return kind == 0 ? m_initial : kind == 2 ? m_handshake : m_app; }
    Array<u8> parameters() const;
    void readParameters();
    usize receiveOne(Span<u8> packet, f64 now, bool& any); // returns its size
    bool readFrames(Space& s, Span<const u8> payload, bool& answer, f64 now);
    void acknowledge(Space& s, ByteReader& in, bool counts);
    static bool store(Stream& stream, u64 at, Span<const u8> data);
    Stream* stream(u64 id);
    void afterHandshake();
    void pump();
    void writePacket(Space& s, u32 kind, Span<const u8> payload, Array<u8>& out);
    void control(FunctionRef<void(ByteWriter&)> write); // a frame that must arrive

    Tls13 m_tls;
    bool m_server = false, m_over = false, m_closing = false, m_confirmed = false, m_validated = false, m_phase = false;
    u64 m_code = 0;
    QuicId m_ours, m_theirs, m_first;
    Space m_initial, m_handshake, m_app;
    Array<Stream> m_streams;
    Array<Array<u8>> m_large; // datagrams to send, as frames
    u64 m_nextStream[2] = {}, m_received = 0, m_allowed = 0, m_theirDatagram = 0, m_theirIds = 0;
    u64 m_bytesIn = 0, m_bytesOut = 0; // until the address of a client is proven
    f64 m_heard = 0.0, m_patience = 0.2;
};

} // namespace nt::network
