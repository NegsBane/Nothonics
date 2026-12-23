#pragma once

// Packets for browsers that can be lost, by the data channels of WebRTC. Every browser has them; WebTransport is faster to
// connect, where it is there.
//
//   RtcTransport web;  web.listen({.address = NetAddress::any(7780)});     // UDP, and TCP with the same port
//   host.connect(web.connect("ws://203.0.113.5:7780"));                    // in a browser, or in a program
//
// The two sides find out about each other by one question and one answer over a WebSocket, which is closed then. Pages from
// https can only use wss://, for which a proxy that does TLS goes before the TCP port; the packets do not pass it.

#include <Nothonics/Network/Transport.h>

namespace nt::network {

struct RtcDesc {
    platform::NetAddress address; // of the UDP and the TCP port
    // As others see it, if that is not an address of this computer: behind a router, in a data center. The port may be 0.
    platform::NetAddress outside = {};
    StringView origin = {}; // only pages from there
};

class RtcTransport final : public Transport {
public:
    RtcTransport();
    ~RtcTransport() override;

    bool listen(const RtcDesc& desc);
    platform::NetAddress address() const;
    u32 links() const; // that are open, or being opened
    // The endpoint is good at once: packets are lost until the way is open.
    Endpoint connect(StringView url);

    bool send(const Endpoint& to, Span<const u8> packet) override;
    i32 receive(Span<u8> buffer, Endpoint& from) override;
    void update(f64 now) override;
    bool isGone(const Endpoint& endpoint) override;
    void forget(const Endpoint& endpoint) override;
    u32 overhead() const override { return 93; }

    struct Impl;

private:
    UniquePtr<Impl> m;
};

} // namespace nt::network
