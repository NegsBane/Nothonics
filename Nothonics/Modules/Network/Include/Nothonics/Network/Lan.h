#pragma once

// Games in the same house: found by asking everybody. Not for browsers, which cannot.
//
//   the one who has a game:  LanBeacon beacon;  beacon.open(kPort, kMyGameVersion);
//                            beacon.show(host's port, "Ada's game");  each frame: beacon.update();
//   the others:              LanSearch search;  search.open(kPort, kMyGameVersion);
//                            each frame: search.update(now);  for (const LanGame& g : search.games()) ...
//                            host.connect(UdpTransport::to(g.address));

#include <Nothonics/Core/String.h>
#include <Nothonics/Platform/Socket.h>

namespace nt::network {

struct LanGame {
    platform::NetAddress address; // of the game's host
    String name, data;
    f64 ping = 0.0; // seconds
    f64 heard = 0.0;
};

class LanBeacon {
public:
    bool open(const platform::NetAddress& address, u64 protocol);
    bool open(u16 port, u64 protocol) { return open(platform::NetAddress::any(port), protocol); }
    void close() { m_socket.close(); }
    void show(u16 gamePort, StringView name, StringView data = {}); // up to 64 and 512 bytes; again for changes
    void update();
    const platform::NetAddress& address() const { return m_socket.address(); }

private:
    platform::UdpSocket m_socket;
    u64 m_protocol = 0;
    u16 m_gamePort = 0;
    String m_name, m_data;
};

class LanSearch {
public:
    // Asks all computers of the network at this port, or only `at`.
    bool open(u16 port, u64 protocol) { return start(platform::NetAddress::any(0), platform::NetAddress::v4(255, 255, 255, 255, port), protocol); }
    bool openAt(const platform::NetAddress& at, u64 protocol) { return start(at.isLoopback() ? platform::NetAddress::loopback(0) : platform::NetAddress::any(0), at, protocol); }
    void close() { m_socket.close(); }
    void update(f64 now); // asks every second
    Span<const LanGame> games() const { return m_games.span(); } // those who answered in the last 4 seconds

private:
    bool start(const platform::NetAddress& own, const platform::NetAddress& to, u64 protocol);
    platform::UdpSocket m_socket;
    platform::NetAddress m_to;
    Array<LanGame> m_games;
    u64 m_protocol = 0;
    f64 m_asked = -1.0;
    u32 m_question = 0;
};

} // namespace nt::network
