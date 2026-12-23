#pragma once

// How packets get from one computer to another. Host makes connections of them.
//
//   UdpTransport udp;            udp.open(NetAddress::any(7777));          // a server for programs
//   WebSocketTransport sockets;  sockets.listen(NetAddress::any(7778));    // and for browsers. Rtc.h and WebTransport.h are faster
//   TransportGroup both;         both.add(udp); both.add(sockets);
//   Host server(both, desc);

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Platform/WebSocket.h>

namespace nt::network {

inline constexpr u32 kMaxPacket = 1200; // bytes: goes through every network in one piece

// Somebody that a transport can send to
struct Endpoint {
    platform::NetAddress address;
    u32 link = 0; // for transports with connections of their own
    u32 way = 0;  // which one of a TransportGroup
    bool operator==(const Endpoint& other) const { return link == other.link && way == other.way && address == other.address; }
};
inline u64 hashValue(const Endpoint& e) { return hashCombine(platform::hashValue(e.address), static_cast<u64>(e.way) << 32 | e.link); }

class Transport {
public:
    virtual ~Transport() = default;
    // Packets can be lost, come twice, and in another order. False: this one is lost already.
    virtual bool send(const Endpoint& to, Span<const u8> packet) = 0;
    // The size of the next one, or -1
    virtual i32 receive(Span<u8> buffer, Endpoint& from) = 0;
    // Before receiving. The time is in seconds, from any start.
    virtual void update(f64 now) { NT_UNUSED(now); }
    // There will be nothing more from there, for example because the browser has closed it.
    virtual bool isGone(const Endpoint& endpoint) { return NT_UNUSED(endpoint), false; }
    // The connection to it is over.
    virtual void forget(const Endpoint& endpoint) { NT_UNUSED(endpoint); }
    // What the network adds to each packet, for statistics
    virtual u32 overhead() const { return 28; }
};

class UdpTransport final : public Transport {
public:
    // Port 0 for clients
    bool open(const platform::NetAddress& address = platform::NetAddress::any(0)) { return m_socket.open(address); }
    void close() { m_socket.close(); }
    platform::UdpSocket& socket() { return m_socket; }
    static Endpoint to(const platform::NetAddress& address) { return {address, 0, 0}; }

    bool send(const Endpoint& to, Span<const u8> packet) override { return m_socket.send(to.address, packet); }
    i32 receive(Span<u8> buffer, Endpoint& from) override {
        from = {};
        return m_socket.receive(buffer, from.address);
    }

private:
    platform::UdpSocket m_socket;
};

// For browsers. Nothing is lost here, but one packet that is late holds up all that follow.
class WebSocketTransport final : public Transport {
public:
    bool listen(const platform::NetAddress& address, StringView origin = {});
    platform::NetAddress address() const { return m_server.address(); }
    u32 links() const { return m_links.size(); } // sockets, with those that are not connected to a host
    // The endpoint is good at once: packets wait until the socket is open.
    Endpoint connect(StringView url);

    bool send(const Endpoint& to, Span<const u8> packet) override;
    i32 receive(Span<u8> buffer, Endpoint& from) override;
    void update(f64 now) override;
    bool isGone(const Endpoint& endpoint) override;
    void forget(const Endpoint& endpoint) override;
    u32 overhead() const override { return 46; }

private:
    struct Link {
        u32 id = 0;
        platform::WebSocket socket;
        platform::NetAddress peer;
        f64 heard = -1.0;   // when it last sent something
        bool over = false;  // seen closed: what it sent before can still be read until the next update
    };
    Link* find(u32 id);
    Endpoint add(platform::WebSocket&& socket);
    platform::WebSocketServer m_server;
    Array<UniquePtr<Link>> m_links;
    u32 m_nextId = 1, m_turn = 0;
    f64 m_now = 0.0;
};

// Several beside each other. Their endpoints have `way` set: see endpoint().
class TransportGroup final : public Transport {
public:
    u32 add(Transport& transport) { return m_all.push(&transport), m_all.size() - 1; } // its way
    static Endpoint endpoint(u32 way, Endpoint e) { return e.way = way, e; }

    bool send(const Endpoint& to, Span<const u8> packet) override;
    i32 receive(Span<u8> buffer, Endpoint& from) override;
    void update(f64 now) override;
    bool isGone(const Endpoint& endpoint) override;
    void forget(const Endpoint& endpoint) override;

private:
    Array<Transport*> m_all;
    u32 m_turn = 0;
};

// Inside of one program: for a player on the same computer as the server, and for tests
class LocalNetwork {
public:
    class Port final : public Transport {
    public:
        // Addresses as those of UDP: 10.0.0.1, 10.0.0.2...
        Endpoint endpoint() const { return {platform::NetAddress::v4(10, 0, static_cast<u8>((m_index + 1) >> 8), static_cast<u8>(m_index + 1), 1), 0, 0}; }
        bool send(const Endpoint& to, Span<const u8> packet) override;
        i32 receive(Span<u8> buffer, Endpoint& from) override;
        u32 overhead() const override { return 0; }

    private:
        friend class LocalNetwork;
        struct Packet {
            Endpoint from;
            Array<u8> data;
        };
        LocalNetwork* m_network = nullptr;
        u32 m_index = 0, m_next = 0;
        Array<Packet> m_packets;
    };
    Port& add();

private:
    Array<UniquePtr<Port>> m_ports;
};

// A bad network around a good one. What it does depends only on the seed and the times given to update().
class SimulatedTransport final : public Transport {
public:
    struct Desc {
        f32 latency = 0.0f; // seconds, one way. For both directions, both sides need one of these
        f32 jitter = 0.0f;  // up to so much more, at random: packets overtake each other
        f32 loss = 0.0f;    // the part that never arrives, 0 to 1
        f32 burst = 1.0f;   // how many are lost in a row, on average
        f32 twice = 0.0f;   // the part that arrives two times
        u32 bandwidth = 0;  // bytes per second; what is too much waits, up to a quarter of a second. 0: no limit
        u64 seed = 1;
    };
    explicit SimulatedTransport(Transport& inner) : m_inner(inner) {}
    SimulatedTransport(Transport& inner, const Desc& desc) : m_inner(inner) { set(desc); }
    void set(const Desc& desc) {
        m_desc = desc;
        m_random = Pcg32(desc.seed);
    }
    const Desc& desc() const { return m_desc; }

    bool send(const Endpoint& to, Span<const u8> packet) override;
    i32 receive(Span<u8> buffer, Endpoint& from) override { return m_inner.receive(buffer, from); }
    void update(f64 now) override;
    bool isGone(const Endpoint& endpoint) override { return m_inner.isGone(endpoint); }
    void forget(const Endpoint& endpoint) override { m_inner.forget(endpoint); }
    u32 overhead() const override { return m_inner.overhead(); }

private:
    struct Packet {
        f64 time;
        u64 order;
        Endpoint to;
        Array<u8> data;
    };
    f32 chance() { return static_cast<f32>(m_random.nextU32() >> 8) * (1.0f / 16777216.0f); }
    Transport& m_inner;
    Desc m_desc;
    Pcg32 m_random{1};
    Array<Packet> m_waiting;
    u64 m_order = 0;
    f64 m_now = 0.0, m_free = 0.0; // when the line has sent all before
    bool m_losing = false;
};

} // namespace nt::network

template <>
struct nt::Hasher<nt::network::Endpoint> {
    u64 operator()(const nt::network::Endpoint& value) const { return hashValue(value); }
};
