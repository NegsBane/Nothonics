#pragma once

// UDP and TCP sockets that never block. Browsers have none: there open() and connect() fail; see WebSocket.h and the
// transports of the Network module.
//
//   UdpSocket socket;
//   socket.open(NetAddress::any(7777));
//   NetAddress from;
//   for (i32 size; (size = socket.receive(buffer, from)) >= 0;) ...;

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Platform/AsyncIo.h>

namespace nt::platform {

// IPv4 or IPv6, with a port
struct NetAddress {
    u8 ip[16] = {}; // IPv4: the first four
    u32 scope = 0;  // of link-local IPv6 addresses: the network card
    u16 port = 0;
    bool six = false;

    static NetAddress v4(u8 a, u8 b, u8 c, u8 d, u16 port);
    // All network cards. With `six`, IPv4 is included.
    static NetAddress any(u16 port, bool six = false);
    static NetAddress loopback(u16 port, bool six = false);
    // "10.0.0.7", "10.0.0.7:80", "::1", "[::1]:80". Names are for NameLookup.
    static bool parse(StringView text, NetAddress& out, u16 defaultPort = 0);
    String text(bool withPort = true) const;

    bool isLoopback() const;
    bool isAny() const;
    // Of a home or company network, not reachable from outside
    bool isPrivate() const;
    bool sameHost(const NetAddress& other) const;
    bool operator==(const NetAddress& other) const { return port == other.port && sameHost(other); }
};

inline u64 hashValue(const NetAddress& a) { return hashCombine(hash64(a.ip, a.six ? 16 : 4), static_cast<u64>(a.port) << 33 | static_cast<u64>(a.scope) << 1 | (a.six ? 1 : 0)); }

// Whether this platform has sockets at all
bool socketsSupported();

class UdpSocket {
public:
    UdpSocket() = default;
    ~UdpSocket() { close(); }
    UdpSocket(UdpSocket&& other) noexcept;
    UdpSocket& operator=(UdpSocket&& other) noexcept;

    struct Desc {
        u32 receiveBuffer = 1 << 20, sendBuffer = 1 << 20; // in the system, for bursts
        bool broadcast = false;                            // for games in the same network
        bool reuse = false;                                // several programs on one port, for broadcasts
    };
    // Port 0: any free one, see address().
    bool open(const NetAddress& address, const Desc& desc);
    bool open(const NetAddress& address) { return open(address, Desc{}); }
    void close();
    bool isOpen() const { return m_handle != kNone; }
    const NetAddress& address() const { return m_address; }

    // False: it did not get out. True does not mean that it arrives.
    bool send(const NetAddress& to, Span<const u8> data);
    // The size of the next packet, which is cut off if the buffer is smaller; -1 if there is none.
    i32 receive(Span<u8> buffer, NetAddress& from);
    // Until there is something to receive. False: the time is up.
    bool wait(f64 seconds) const;

private:
    static constexpr u64 kNone = ~0ull;
    u64 m_handle = kNone;
    NetAddress m_address;
};

enum class TcpState : u8 { Closed, Connecting, Connected, Failed };

class TcpSocket {
public:
    TcpSocket() = default;
    ~TcpSocket() { close(); }
    TcpSocket(TcpSocket&& other) noexcept;
    TcpSocket& operator=(TcpSocket&& other) noexcept;

    bool connect(const NetAddress& to);
    // Also moves it on: ask again while it is Connecting. Closed: the other side has closed it, and everything is received.
    TcpState state();
    // How much of it the system has taken, which can be nothing
    u32 send(Span<const u8> data);
    // 0: nothing now
    u32 receive(Span<u8> buffer);
    // The other side gets what is sent already.
    void close();
    const NetAddress& peer() const { return m_peer; }
    NetAddress local() const;     // which of our addresses it uses
    bool wait(f64 seconds) const; // for something to receive

private:
    friend class TcpListener;
    static constexpr u64 kNone = ~0ull;
    void fail();
    u64 m_handle = kNone;
    TcpState m_state = TcpState::Closed;
    NetAddress m_peer;
};

class TcpListener {
public:
    TcpListener() = default;
    ~TcpListener() { close(); }
    TcpListener(const TcpListener&) = delete;
    TcpListener& operator=(const TcpListener&) = delete;

    bool open(const NetAddress& address);
    void close();
    bool isOpen() const { return m_handle != kNone; }
    const NetAddress& address() const { return m_address; }
    // The next one that wants to connect. False: nobody
    bool accept(TcpSocket& socket);
    bool wait(f64 seconds) const;

private:
    static constexpr u64 kNone = ~0ull;
    u64 m_handle = kNone;
    NetAddress m_address;
};

// The addresses of a name, in the background
class NameLookup {
public:
    NameLookup() = default;
    ~NameLookup() { cancel(); }
    NameLookup(const NameLookup&) = delete;
    NameLookup& operator=(const NameLookup&) = delete;

    // "example.com", "example.com:80", or an address, which needs no lookup
    bool begin(StringView host, u16 defaultPort);
    void cancel();
    AsyncStatus status();
    const Array<NetAddress>& addresses() const { return m_addresses; }

private:
    struct Shared;
    [[maybe_unused]] Shared* m_shared = nullptr;
    AsyncStatus m_status = AsyncStatus::Idle;
    Array<NetAddress> m_addresses;
    [[maybe_unused]] u16 m_port = 0;
};

// Of this computer, without loopback: what others in the same network can connect to
void localAddresses(Array<NetAddress>& out);

} // namespace nt::platform

template <>
struct nt::Hasher<nt::platform::NetAddress> {
    u64 operator()(const nt::platform::NetAddress& value) const { return hashValue(value); }
};
