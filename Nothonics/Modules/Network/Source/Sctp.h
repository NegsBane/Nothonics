#pragma once

// SCTP (RFC 9260) inside of DTLS, as WebRTC's data channels use it (RFC 8831). One channel, whose messages are never sent
// again and come in any order. Not in browsers

#include "Wire.h"

namespace nt::network {

u32 crc32c(Span<const u8> data);

class Sctp {
public:
    void start(bool client, f64 now);
    void receive(Span<const u8> packet, f64 now);
    void update(f64 now);
    bool send(Span<const u8> message, f64 now);
    void close();
    bool open() const { return m_open && !m_over; }
    bool over() const { return m_over; }

    Array<Array<u8>> out;      // packets to send: take them
    Array<Array<u8>> received; // messages

private:
    struct Piece {
        u32 number = 0; // TSN
        u8 flags = 0;
        Array<u8> data;
    };
    static constexpr u16 kPort = 5000;
    ByteWriter begin(Array<u8>& packet, u32 tag) const;
    static void finish(Array<u8>& packet);
    void sendInit(f64 now);
    void addSelf(ByteWriter& w) const; // what INIT and its answer have in common
    void readInit(ByteReader in, bool answer);
    void readData(u32 flags, ByteReader in);
    void readAck(ByteReader in);
    void put(u32 number);
    void assemble();
    void advance(u32 number); // all up to there has come, or never will
    void acknowledge();

    bool m_client = false, m_open = false, m_over = false, m_shouldAck = false;
    u32 m_ourTag = 0, m_theirTag = 0;
    u32 m_next = 0;    // of what we send
    u32 m_acked = 0;   // all of ours up to there has arrived, or was given up
    u32 m_skipped = 0; // up to there we have given up
    f64 m_since = 0.0; // when what is not acknowledged was sent
    u32 m_heard = 0;   // all of theirs up to there has come
    Array<u32> m_later;    // that have come after that, in order
    Array<Piece> m_pieces; // of messages that are not whole
    Array<u8> m_cookie;
    f64 m_saidAt = 0.0;
    u32 m_tries = 0;
};

} // namespace nt::network
