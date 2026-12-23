#pragma once

// Connections between programs: encrypted, with messages that arrive for sure and others that are fast. Servers and clients
// are both a Host.
//
//   Host server(transport, {.protocol = kMyGameVersion});             Host client(transport, {.protocol = kMyGameVersion});
//   server.listen();                                                  PeerId peer = client.connect(UdpTransport::to(address), token);
//
//   each frame, both:
//     host.update(secondsNow());
//     for (NetEvent e; host.next(e);) {
//         if (e.kind == NetEvent::Kind::Message) read(e.peer, e.channel, e.data);
//     }
//     host.send(peer, channel, data);
//     host.flush();
//
// A client that has the server's public key (HostDesc::secret, KeyPair::of) knows that it talks to that server, and nobody
// between them can read or change anything. Without it, everything is encrypted too, but somebody on the way could pretend
// to be the server. What the client sends to connect() can prove who the player is: see Token.h.

#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Network/Crypto.h>
#include <Nothonics/Network/Transport.h>

namespace nt::network {

enum class Delivery : u8 {
    Reliable,   // all arrive, in order: chat, events, files
    Unordered,  // all arrive, each as soon as it can
    Unreliable, // at once or never: effects
    Latest,     // like Unreliable, but never after a newer one: states
};

struct HostDesc {
    u64 protocol = 0; // of the game and its version: hosts with different ones do not connect
    // Both sides need the same ones. The first go first when not everything fits.
    Array<Delivery> channels;     // empty: 0 is Reliable, 1 Unreliable
    u32 maxPeers = 32;            // that can connect while it listens
    u32 maxMessage = 1 << 20;     // of reliable channels. Unreliable ones: 64 KB, but each packet more makes a loss more likely
    u32 maxQueued = 8 << 20;      // bytes per peer that wait to be sent
    u32 maxRate = 4 << 20;        // bytes per second and peer; slower networks are noticed
    f64 timeout = 10.0;           // seconds without a sign of life
    f64 connectTime = 10.0;       // seconds to try
    Key secret;                   // of a server, always the same one, so that clients can recognize it
};

struct PeerId {
    u32 index = 0, generation = 0;
    bool isNull() const { return generation == 0; }
    bool operator==(const PeerId&) const = default;
};
inline u64 hashValue(const PeerId& id) { return hashCombine(id.index, id.generation); }

enum class DisconnectReason : u8 {
    None,
    Left,         // the other side has called disconnect(), with `code`
    TimedOut,     // nothing came any more
    NoAnswer,     // of a connect()
    Refused,      // by the server's onJoin, with `code`
    Full,
    WrongVersion, // another protocol or other channels
    Broken,       // it sent what makes no sense
    Gone,         // the transport has lost it, such as a closed WebSocket
};
const char* name(DisconnectReason reason);

struct NetEvent {
    enum class Kind : u8 { Connected, Disconnected, Message, Met, NotMet };
    Kind kind = Kind::Message;
    PeerId peer;
    u32 channel = 0;
    Span<const u8> data; // until the next call of next() or update(). Connected, for clients: the server's answer
    DisconnectReason reason = DisconnectReason::None;
    u32 code = 0;
    u64 token = 0; // of meet()
    Endpoint where; // Met: packets get there and back
};

struct JoinRequest {
    Endpoint from;
    Span<const u8> data;   // what the client gave to connect()
    u32 code = 0;          // for a refusal: what the client gets to know
    Array<u8> answer;      // for the client, up to 900 bytes
    u64 user = 0;          // for the server's own use: see Host::user
};

struct PeerStats {
    f64 roundTrip = 0.0;   // seconds, without the time that the other side took
    f64 jitter = 0.0;      // how much that changes
    f32 loss = 0.0f;       // part of our packets that did not arrive lately
    f32 sentRate = 0.0f, receivedRate = 0.0f; // bytes per second, with what the network adds
    u64 sentBytes = 0, receivedBytes = 0;
    u32 sentPackets = 0, receivedPackets = 0, lostPackets = 0;
    u32 dropped = 0;       // unreliable messages that the network was too slow for
    u32 queued = 0;        // reliable bytes that have not arrived yet
    u32 window = 0;        // bytes that may be on the way at once
    f64 silence = 0.0;     // seconds since it was heard
};

class Host {
public:
    Host(Transport& transport, HostDesc desc);
    ~Host(); // disconnects everybody
    Host(const Host&) = delete;
    Host& operator=(const Host&) = delete;

    // Whether others can connect
    void listen(bool on = true) { m_listens = on; }
    // Decides who may, after there are places left. False refuses.
    Delegate<bool(JoinRequest& request)> onJoin;

    // `data` (up to 900 bytes) goes to the server's onJoin. Only a server whose key is known can be the only one to read it.
    PeerId connect(const Endpoint& to, Span<const u8> data = {}, const Key* serverKey = nullptr);
    void disconnect(PeerId peer, u32 code = 0);
    // Finds a way to another player, both perhaps behind routers that let nothing in that nobody has asked for. Both sides do
    // this at the same time, with the same token and the places where the other one may be; somebody that both know tells them:
    // see Lobby.h. Met comes with the place that works, for connect() on one of the sides; NotMet after `seconds`.
    void meet(u64 token, Span<const Endpoint> places, f64 seconds = 5.0);

    // Seconds from any start, always forward
    void update(f64 now);
    bool next(NetEvent& event);
    // False: the peer is not connected (messages can wait for that only with Reliable and Unordered channels), or too much
    // waits already, or it is too large.
    bool send(PeerId peer, u32 channel, Span<const u8> data);
    void sendToAll(u32 channel, Span<const u8> data, PeerId except = {});
    // Sends what waits. Once per frame, after everything
    void flush();

    bool connected(PeerId peer) const;
    void peers(Array<PeerId>& out) const; // that are connected
    u32 peerCount() const { return m_connected; }
    Endpoint endpointOf(PeerId peer) const;
    PeerStats stats(PeerId peer) const;
    // How many bytes the network takes now, for those who can choose how much to send
    u32 room(PeerId peer) const;
    u64 user(PeerId peer) const;
    void setUser(PeerId peer, u64 value);
    f64 now() const { return m_now; }

private:
    struct Peer;
    struct Kept {
        NetEvent event;
        Array<u8> data;
    };
    struct Meeting {
        u64 token;
        Array<Endpoint> places;
        f64 since, tried, seconds;
        bool met;
    };
    void greet(const Endpoint& to, u64 token, bool heard);
    void greeting(const Endpoint& from, Span<const u8> data);
    void updateMeetings();
    Peer* get(PeerId id) const;
    Peer& create(const Endpoint& endpoint);
    void remove(Peer& peer);
    void end(Peer& peer, DisconnectReason reason, u32 code, bool tell);
    void event(NetEvent::Kind kind, const Peer& peer, Array<u8>&& data = {});
    void packet(const Endpoint& from, Span<u8> data);
    void hello(const Endpoint& from, Span<const u8> data);
    void request(const Endpoint& from, Span<u8> data);
    void refuse(const Endpoint& to, Span<const u8> clientKey, DisconnectReason reason, u32 code);
    void answer(Peer& peer, Span<u8> data);
    void ask(Peer& peer);
    void send(Peer& peer, bool acknowledge);
    void transmit(Peer& peer, Span<const u8> packet);
    Key cookie(const Endpoint& from, Span<const u8> clientKey, u64 time) const;
    u64 protocol() const;

    Transport& m_transport;
    HostDesc m_desc;
    KeyPair m_keys;
    Key m_cookieKey;
    Array<UniquePtr<Peer>> m_peers;
    Array<u32> m_generations;
    HashMap<Endpoint, u32> m_byEndpoint;
    Array<Meeting> m_meetings;
    Array<Kept> m_events;
    u32 m_nextEvent = 0;
    f64 m_now = 0.0;
    u32 m_connected = 0;
    bool m_listens = false;
};

} // namespace nt::network

template <>
struct nt::Hasher<nt::network::PeerId> {
    u64 operator()(const nt::network::PeerId& value) const { return hashValue(value); }
};
