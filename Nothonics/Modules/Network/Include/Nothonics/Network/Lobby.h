#pragma once

// Where players find each other before a game, on a server that all of them know. It keeps lists only: the game itself runs
// at one of the players or on a server of its own.
//
//   LobbyClient lobbies(host, lobbyServerPeer);        // after it is connected
//   lobbies.enter({.name = "Ada"});
//   lobbies.create({.name = "Fast game", .most = 4});  // or join(id), joinCode("K7QX2"), or match({.mode = "duel", .players = 2})
//   each event of the host: lobbies.handle(e);
//   for (LobbyEvent e; lobbies.next(e);) ...;
//   the owner: lobbies.start();
//
// Everybody then gets Started, with the members to connect to, and a way to each: hand it to LobbyClient::reach(), and after
// the host's event Met call Host::connect(e.where). If they never meet, because of their routers, or for browsers, which
// cannot be reached at all, the lobby server passes the packets on: see RelayTransport.
//
// LobbyService is what a game needs of it, so that the service of a shop can take its place.

#include <Nothonics/Core/String.h>
#include <Nothonics/Network/Host.h>

namespace nt::network {

struct LobbyMember {
    u32 id = 0; // while it is connected to the lobby server
    String name;
    String data; // what the game wants the others to know: color, ready...
};

struct LobbyDesc {
    String name;
    String data;        // for the list: map, mode...
    u32 most = 8;       // members
    bool hidden = false; // not in the list: only for those with the code
    bool mesh = false;  // start() makes all connect to each other, not only to the owner
};

struct Lobby {
    u32 id = 0; // 0: none
    String code; // to tell to friends
    LobbyDesc desc;
    u32 owner = 0;
    bool started = false;
    Array<LobbyMember> members;
};

struct LobbyInfo { // in a list
    u32 id = 0, members = 0, most = 0;
    String name, data;
};

struct MatchDesc {
    String mode;     // only those with the same one
    u32 players = 2;
    f32 skill = 0.0f; // those near each other first; the longer one waits, the less it matters
    bool mesh = false;
};

enum class LobbyProblem : u8 { None, NotFound, Full, Started, NotOwner, Busy };

struct LobbyWay { // to another member, after the start
    u32 member = 0;
    u64 token = 0;
    bool call = false; // this side connects; the other one waits for it
    Array<Endpoint> places;
};

struct LobbyEvent {
    enum class Kind : u8 {
        Joined,  // current() is there: created, joined or matched
        Refused, // see `problem`
        Changed, // members or data
        Said,    // `member` says `text`
        Listed,  // found() is new
        Left,    // no longer in one: by leave(), or the owner has closed it
        Started, // see `ways`
    };
    Kind kind = Kind::Changed;
    LobbyProblem problem = LobbyProblem::None;
    u32 member = 0;
    String text;
    Array<LobbyWay> ways;
};

class LobbyService {
public:
    virtual ~LobbyService() = default;
    virtual void enter(StringView name, StringView data = {}) = 0; // who I am: first, and again for changes
    virtual void create(const LobbyDesc& desc) = 0;
    virtual void join(u32 id) = 0;
    virtual void joinCode(StringView code) = 0;
    virtual void leave() = 0; // also the waiting for a match
    virtual void list(StringView search = {}) = 0; // those with it in their name or data
    virtual void match(const MatchDesc& desc) = 0;
    virtual void setData(StringView data) = 0; // of the lobby, by its owner
    virtual void say(StringView text) = 0;
    virtual void start() = 0; // by its owner
    virtual bool next(LobbyEvent& event) = 0;
    virtual const Lobby& current() const = 0;
    virtual Span<const LobbyInfo> found() const = 0;
    virtual u32 me() const = 0;
};

struct LobbyChannels { // of the host, the same on both sides
    u32 reliable = 0, relay = 1;
};

class LobbyClient final : public LobbyService {
public:
    LobbyClient(Host& host, PeerId server, const LobbyChannels& channels = {}) : m_host(host), m_server(server), m_channels(channels) {}
    // This computer's own addresses, with the port of the UDP socket, for players in the same house. Before enter().
    void setPlaces(Span<const platform::NetAddress> addresses);
    void setPlaces(u16 udpPort); // all that the system knows

    bool handle(const NetEvent& event); // true: it was for the lobby
    void reach(const LobbyWay& way) { m_host.meet(way.token, way.places.span()); }

    void enter(StringView name, StringView data = {}) override;
    void create(const LobbyDesc& desc) override;
    void join(u32 id) override;
    void joinCode(StringView code) override;
    void leave() override;
    void list(StringView search = {}) override;
    void match(const MatchDesc& desc) override;
    void setData(StringView data) override;
    void say(StringView text) override;
    void start() override;
    bool next(LobbyEvent& event) override;
    const Lobby& current() const override { return m_current; }
    Span<const LobbyInfo> found() const override { return m_found.span(); }
    u32 me() const override { return m_me; }

private:
    friend class RelayTransport;
    void receive(Span<const u8> data);
    Host& m_host;
    PeerId m_server;
    LobbyChannels m_channels;
    Array<platform::NetAddress> m_places;
    Lobby m_current;
    Array<LobbyInfo> m_found;
    Array<LobbyEvent> m_events;
    u32 m_me = 0;
};

// Packets to other members of a lobby that has started, over the lobby server. For a host of its own:
//
//   RelayTransport relay(lobbyHost, lobbies);   Host game(relay, desc);
//   game.connect(RelayTransport::to(member));
//   each event of lobbyHost: relay.handle(e);
class RelayTransport final : public Transport {
public:
    RelayTransport(Host& host, const LobbyClient& lobbies) : m_host(host), m_lobbies(lobbies) {}
    static Endpoint to(u32 member) { return {{}, member, 0}; }
    bool handle(const NetEvent& event);
    bool send(const Endpoint& to, Span<const u8> packet) override;
    i32 receive(Span<u8> buffer, Endpoint& from) override;
    u32 overhead() const override { return 60; }

private:
    struct Packet {
        u32 from;
        Array<u8> data;
    };
    Host& m_host;
    const LobbyClient& m_lobbies;
    Array<Packet> m_packets;
    u32 m_next = 0;
};

class LobbyServer {
public:
    struct Desc {
        LobbyChannels channels;
        u32 mostListed = 50;
        bool relay = true;
        f32 skillPerSecond = 25.0f; // what difference is accepted, by the time that somebody waits
    };
    explicit LobbyServer(Host& host) : LobbyServer(host, Desc{}) {}
    LobbyServer(Host& host, const Desc& desc);
    ~LobbyServer();

    bool handle(const NetEvent& event); // also Connected and Disconnected, for which it returns false
    void update(); // once per frame: matches those who wait
    u32 lobbyCount() const { return m_lobbies.size(); }
    u64 relayedBytes() const { return m_relayed; }

private:
    struct Player;
    Player* playerOf(PeerId peer) const;
    Player* playerOf(u32 id) const;
    Lobby* lobbyOf(const Player& player);
    void receive(Player& player, Span<const u8> data);
    void refuse(const Player& player, LobbyProblem problem);
    Lobby& create(const LobbyDesc& desc, Player& owner);
    void join(Player& player, Lobby* lobby);
    void leave(Player& player, bool tell);
    void changed(const Lobby& lobby);
    void start(Lobby& lobby);

    Host& m_host;
    Desc m_desc;
    Array<UniquePtr<Player>> m_players;
    Array<UniquePtr<Lobby>> m_lobbies;
    u32 m_nextPlayer = 1, m_nextLobby = 1;
    u64 m_relayed = 0;
};

} // namespace nt::network
