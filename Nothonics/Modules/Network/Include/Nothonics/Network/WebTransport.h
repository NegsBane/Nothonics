#pragma once

// Packets for browsers that can be lost, so that a late one holds up nothing: WebTransport, over QUIC and HTTP/3.
//
//   WebTransport web;  web.listen(NetAddress::any(7779));     // UDP; beside others in a TransportGroup
//   web.invite("203.0.113.5")                                 // "https://203.0.113.5:7779/#5f3c...": the page has to get this
//   host.connect(web.connect(invitation));                    // in a browser, or in a program
//
// The part after the # is the hash of the server's certificate, which it makes itself: no domain and no authority are
// needed. A certificate lasts for less than two weeks, then there is another one: ask for the invitation when somebody wants
// to play, for example through the lobby. With a certificate of an authority on a proxy, leave the hash out.

#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Network/Identity.h>
#include <Nothonics/Network/Transport.h>

namespace nt::network {

class WebTransport final : public Transport {
public:
    WebTransport();
    ~WebTransport() override;

    bool listen(const platform::NetAddress& address, StringView origin = {}); // `origin`: only pages from there
    platform::NetAddress address() const;
    String invite(StringView host) const;
    u32 links() const; // that are open, or being opened
    // The endpoint is good at once: packets are lost until the way is open.
    Endpoint connect(StringView invitation);

    bool send(const Endpoint& to, Span<const u8> packet) override;
    i32 receive(Span<u8> buffer, Endpoint& from) override;
    void update(f64 now) override;
    bool isGone(const Endpoint& endpoint) override;
    void forget(const Endpoint& endpoint) override;
    u32 overhead() const override { return 62; }

    struct Impl;

private:
    UniquePtr<Impl> m;
};

} // namespace nt::network
