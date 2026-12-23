#pragma once

#include <Nothonics/Core/BinaryStream.h>
#include <Nothonics/Core/Deque.h>
#include <Nothonics/Network/Host.h>

namespace nt::network {

// Messages in packets, and what became of them: channels, large messages in parts, acknowledgements, sending again, and how
// much the network can take. Knows nothing of addresses and encryption.
class Connection {
public:
    static constexpr u32 kPart = 1024;           // bytes of a large message in one packet
    static constexpr u32 kMaxUnreliable = 65536;
    static constexpr u32 kMaxPayload = kMaxPacket - 3 - 16;

    Connection(const HostDesc& desc, f64 now);
    void begin(f64 now) { m_lastHeard = m_allowedAt = m_lastAsked = now; }

    bool send(u32 channel, Span<const u8> data);
    // The next packet; its number is the nonce. False: there is nothing to send now.
    bool build(BinaryWriter& out, u64& number, f64 now, bool acknowledge);
    void sent(u32 bytes, f64 now); // the one from build(), with everything around it

    // The whole number of a packet from its lowest bits, and whether it is new
    u64 numberOf(u16 low) const;
    bool isNew(u64 number) const;
    // False: what is in there makes no sense.
    template <typename OnMessage>
    bool receive(u64 number, Span<const u8> payload, f64 now, const OnMessage& onMessage);
    // Looks for losses
    void update(f64 now);

    bool waitsForAcknowledgement() const { return m_toAcknowledge > 0; }
    bool acknowledgementIsUrgent(f64 now) const { return m_toAcknowledge >= 100 || (m_toAcknowledge > 0 && now - m_acknowledgeSince >= 0.025); }
    u32 room() const { return m_inFlight < static_cast<u32>(m_window) ? static_cast<u32>(m_window) - m_inFlight : 0; }
    void fill(PeerStats& stats) const;
    f64 lastHeard() const { return m_lastHeard; }

private:
    static constexpr u32 kRecords = 1024;      // packets that are remembered, both ways
    static constexpr u32 kMessageWindow = 256; // messages of a channel on the way at once

    enum class PartState : u8 { Waiting, OnTheWay, Arrived };
    struct Outgoing {
        u64 id = 0;
        Array<u8> data;
        Array<PartState> parts;
        u32 next = 0, arrived = 0;
    };
    struct Incoming {
        u64 id = 0;
        bool used = false, done = false; // done: given out already, or waiting for those before it
        Array<u8> data;
        Array<bool> parts;
        u32 have = 0;
    };
    struct Channel {
        Delivery delivery = Delivery::Reliable;
        Deque<Outgoing> out;
        u64 nextOut = 0;
        struct Lost {
            u64 id;
            u32 part;
        };
        Array<Lost> lost;
        // Reliable
        Array<Incoming> in; // by id, kMessageWindow of them
        u64 nextIn = 0;
        u64 inBytes = 0;
        // Unreliable
        bool any = false;
        u16 newest = 0;
    };
    struct Item {
        u32 channel, part;
        u64 id;
    };
    struct Record {
        u64 number = 0;
        f64 time = 0.0;
        u32 bytes = 0;
        bool open = false;   // nobody knows yet
        bool counts = false; // the other side answers it
        u64 heardThen = 0;   // our newest one from there: when this arrives, the other side knows about all before
        Array<Item> items;
    };

    static bool reliable(Delivery d) { return d == Delivery::Reliable || d == Delivery::Unordered; }
    u64 windowBytes() const { return static_cast<u64>(m_desc.maxMessage) * 2 + 65536; }
    void writePart(BinaryWriter& out, Record& record, u32 channel, const Outgoing& message, u32 part);
    static u32 sizeOf(const Outgoing& message, u32 part);
    void arrived(Record& record, f64 now);
    void lost(Record& record, f64 now);
    Outgoing* find(Channel& channel, u64 id);
    bool acknowledgements(BinaryReader& in, f64 now);
    f64 patience() const { return m_roundTrip * 1.25 + m_variation * 4.0 + 0.03; }

    const HostDesc& m_desc;
    Array<Channel> m_channels;
    // Sent
    Array<Record> m_records;
    u64 m_next = 1, m_oldest = 1; // records before are settled
    u64 m_newestArrived = 0;
    u32 m_inFlight = 0;
    f64 m_window = 16.0 * kMaxPacket, m_threshold = 1e12;
    f64 m_lossSince = -1.0; // losses of packets sent before count as one
    f64 m_lastAsked = 0.0;
    f64 m_allowed = 0.0, m_allowedAt = 0.0; // bytes, by maxRate
    u64 m_queued = 0;
    // Received
    u64 m_newest = 0, m_knownBefore = 0;
    u64 m_seen[kRecords / 64] = {};
    u32 m_toAcknowledge = 0;
    f64 m_acknowledgeSince = 0.0, m_newestAt = 0.0, m_lastHeard = 0.0;
    // Measured
    f64 m_roundTrip = 0.1, m_variation = 0.05;
    bool m_measured = false;
    f32 m_loss = 0.0f;
    PeerStats m_stats;
};

} // namespace nt::network
