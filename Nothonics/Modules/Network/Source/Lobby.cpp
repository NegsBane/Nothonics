#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/BinaryStream.h>
#include <Nothonics/Core/Guid.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Network/Lobby.h>

namespace nt::network {
namespace {

enum Ask : u8 { kEnter, kCreate, kJoin, kJoinCode, kLeave, kList, kMatch, kSetData, kSay, kStart };
enum Tell : u8 { kWelcome, kLobby, kNoLobby, kNo, kFound, kSaid, kStarted };

constexpr u32 kMostText = 512, kMostName = 64, kMostMembers = 64, kMostPlaces = 6;

bool text(BinaryReader& r, String& out, u32 most) {
    out = r.readString();
    return !r.failed() && out.size() <= most;
}
void write(BinaryWriter& w, const platform::NetAddress& a) {
    w.write(static_cast<u8>(a.six));
    w.writeBytes(a.ip, a.six ? 16 : 4);
    w.write(a.port);
}
platform::NetAddress readAddress(BinaryReader& r) {
    platform::NetAddress a;
    a.six = r.read<u8>() != 0;
    r.readBytes(a.ip, a.six ? 16 : 4);
    a.port = r.read<u16>();
    return a;
}
void write(BinaryWriter& w, const LobbyDesc& d) {
    w.writeString(d.name.view());
    w.writeString(d.data.view());
    w.write(static_cast<u8>(d.most));
    w.write(static_cast<u8>(d.hidden | d.mesh << 1));
}
bool read(BinaryReader& r, LobbyDesc& d) {
    if (!text(r, d.name, kMostName) || !text(r, d.data, kMostText)) return false;
    d.most = r.read<u8>();
    const u8 flags = r.read<u8>();
    d.hidden = flags & 1;
    d.mesh = flags & 2;
    return !r.failed() && d.most >= 1 && d.most <= kMostMembers;
}
bool contains(StringView text, StringView part) { // capitals do not matter
    const auto small = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
    for (usize at = 0; at + part.size() <= text.size(); ++at) {
        usize i = 0;
        while (i < part.size() && small(text[at + i]) == small(part[i])) ++i;
        if (i == part.size()) return true;
    }
    return false;
}

} // namespace

// --- Client -------------------------------------------------------------------------------------------------------------------

void LobbyClient::setPlaces(Span<const platform::NetAddress> addresses) {
    m_places.clear();
    for (const platform::NetAddress& a : addresses) {
        if (m_places.size() < kMostPlaces - 1) m_places.push(a);
    }
}
void LobbyClient::setPlaces(u16 udpPort) {
    Array<platform::NetAddress> all, own;
    platform::localAddresses(all);
    for (platform::NetAddress& a : all) {
        a.port = udpPort;
        if (a.isPrivate() && !a.isLoopback() && a.scope == 0) own.push(a);
    }
    setPlaces(own.span());
}

void LobbyClient::enter(StringView name, StringView data) {
    BinaryWriter w;
    w.write(static_cast<u8>(kEnter));
    w.writeString(name);
    w.writeString(data);
    w.write(static_cast<u8>(m_places.size()));
    for (const platform::NetAddress& a : m_places) write(w, a);
    m_host.send(m_server, m_channels.reliable, w.bytes());
}
void LobbyClient::create(const LobbyDesc& desc) {
    BinaryWriter w;
    w.write(static_cast<u8>(kCreate));
    write(w, desc);
    m_host.send(m_server, m_channels.reliable, w.bytes());
}
void LobbyClient::join(u32 id) {
    BinaryWriter w;
    w.write(static_cast<u8>(kJoin));
    w.write(id);
    m_host.send(m_server, m_channels.reliable, w.bytes());
}

namespace {
void ask(Host& host, PeerId server, u32 channel, Ask what, StringView text) {
    BinaryWriter w;
    w.write(static_cast<u8>(what));
    w.writeString(text);
    host.send(server, channel, w.bytes());
}
} // namespace

void LobbyClient::joinCode(StringView code) { ask(m_host, m_server, m_channels.reliable, kJoinCode, code); }
void LobbyClient::leave() { ask(m_host, m_server, m_channels.reliable, kLeave, {}); }
void LobbyClient::list(StringView search) { ask(m_host, m_server, m_channels.reliable, kList, search); }
void LobbyClient::setData(StringView data) { ask(m_host, m_server, m_channels.reliable, kSetData, data); }
void LobbyClient::say(StringView text) { ask(m_host, m_server, m_channels.reliable, kSay, text); }
void LobbyClient::start() { ask(m_host, m_server, m_channels.reliable, kStart, {}); }
void LobbyClient::match(const MatchDesc& desc) {
    BinaryWriter w;
    w.write(static_cast<u8>(kMatch));
    w.writeString(desc.mode.view());
    w.write(static_cast<u8>(desc.players));
    w.write(desc.skill);
    w.write(static_cast<u8>(desc.mesh));
    m_host.send(m_server, m_channels.reliable, w.bytes());
}

bool LobbyClient::next(LobbyEvent& event) {
    if (m_events.empty()) return false;
    event = move(m_events[0]);
    m_events.removeAt(0);
    return true;
}

bool LobbyClient::handle(const NetEvent& event) {
    if (!(event.peer == m_server)) return false;
    if (event.kind == NetEvent::Kind::Disconnected && m_current.id) {
        m_current = {};
        m_events.push({.kind = LobbyEvent::Kind::Left, .text = {}, .ways = {}});
    }
    if (event.kind != NetEvent::Kind::Message || event.channel != m_channels.reliable) return false;
    receive(event.data);
    return true;
}

void LobbyClient::receive(Span<const u8> data) {
    BinaryReader r(data);
    LobbyEvent e;
    switch (r.read<u8>()) {
    case kWelcome: m_me = r.read<u32>(); return;
    case kLobby: {
        Lobby l;
        l.id = r.read<u32>();
        l.owner = r.read<u32>();
        l.started = r.read<u8>() != 0;
        l.code = r.readString();
        const u32 count = r.read<u8>();
        if (!read(r, l.desc)) return;
        for (u32 i = 0; i < count && !r.failed(); ++i) {
            LobbyMember m;
            m.id = r.read<u32>();
            m.name = r.readString();
            m.data = r.readString();
            l.members.push(move(m));
        }
        if (r.failed()) return;
        e.kind = l.id == m_current.id ? LobbyEvent::Kind::Changed : LobbyEvent::Kind::Joined;
        m_current = move(l);
        break;
    }
    case kNoLobby:
        e.kind = LobbyEvent::Kind::Left;
        m_current = {};
        break;
    case kNo:
        e.kind = LobbyEvent::Kind::Refused;
        e.problem = static_cast<LobbyProblem>(min<u32>(r.read<u8>(), static_cast<u32>(LobbyProblem::Busy)));
        break;
    case kFound: {
        const u32 count = r.read<u8>();
        m_found.clear();
        for (u32 i = 0; i < count && !r.failed(); ++i) {
            LobbyInfo l;
            l.id = r.read<u32>();
            l.members = r.read<u8>();
            l.most = r.read<u8>();
            l.name = r.readString();
            l.data = r.readString();
            if (!r.failed()) m_found.push(move(l));
        }
        e.kind = LobbyEvent::Kind::Listed;
        break;
    }
    case kSaid:
        e.kind = LobbyEvent::Kind::Said;
        e.member = r.read<u32>();
        e.text = r.readString();
        break;
    case kStarted: {
        const u32 count = r.read<u8>();
        const u32 way = m_host.endpointOf(m_server).way;
        for (u32 i = 0; i < count && !r.failed(); ++i) {
            LobbyWay w;
            w.member = r.read<u32>();
            w.token = r.read<u64>();
            w.call = r.read<u8>() != 0;
            const u32 places = r.read<u8>();
            for (u32 k = 0; k < places && !r.failed(); ++k) w.places.push({readAddress(r), 0, way});
            e.ways.push(move(w));
        }
        e.kind = LobbyEvent::Kind::Started;
        m_current.started = true;
        break;
    }
    default: return;
    }
    if (!r.failed()) m_events.push(move(e));
}

// --- Relay --------------------------------------------------------------------------------------------------------------------

bool RelayTransport::handle(const NetEvent& event) {
    if (event.kind != NetEvent::Kind::Message || !(event.peer == m_lobbies.m_server) || event.channel != m_lobbies.m_channels.relay) return false;
    BinaryReader r(event.data);
    Packet p;
    p.from = r.read<u32>();
    if (r.failed() || r.remaining() > kMaxPacket) return true;
    p.data.resize(static_cast<u32>(r.remaining()));
    r.readBytes(p.data.data(), p.data.size());
    if (m_packets.size() - m_next < 1024) m_packets.push(move(p));
    return true;
}

bool RelayTransport::send(const Endpoint& to, Span<const u8> packet) {
    BinaryWriter w;
    w.write(to.link);
    w.writeBytes(packet.data(), packet.size());
    return m_host.send(m_lobbies.m_server, m_lobbies.m_channels.relay, w.bytes());
}

i32 RelayTransport::receive(Span<u8> buffer, Endpoint& from) {
    if (m_next == m_packets.size()) {
        m_packets.clear();
        m_next = 0;
        return -1;
    }
    const Packet& p = m_packets[m_next++];
    from = to(p.from);
    const usize size = min<usize>(p.data.size(), buffer.size());
    copyMemory(buffer.data(), p.data.data(), size);
    return static_cast<i32>(size);
}

// --- Server -------------------------------------------------------------------------------------------------------------------

struct LobbyServer::Player {
    PeerId peer;
    u32 lobby = 0;
    LobbyMember what;
    Array<platform::NetAddress> places;
    bool waits = false; // for a match
    MatchDesc wish;
    f64 since = 0.0;
};

LobbyServer::LobbyServer(Host& host, const Desc& desc) : m_host(host), m_desc(desc) {}
LobbyServer::~LobbyServer() = default;

LobbyServer::Player* LobbyServer::playerOf(PeerId peer) const {
    for (const UniquePtr<Player>& p : m_players) {
        if (p->peer == peer) return p.get();
    }
    return nullptr;
}
LobbyServer::Player* LobbyServer::playerOf(u32 id) const {
    for (const UniquePtr<Player>& p : m_players) {
        if (p->what.id == id) return p.get();
    }
    return nullptr;
}
Lobby* LobbyServer::lobbyOf(const Player& player) {
    for (const UniquePtr<Lobby>& l : m_lobbies) {
        if (l->id == player.lobby) return l.get();
    }
    return nullptr;
}

bool LobbyServer::handle(const NetEvent& event) {
    if (event.kind == NetEvent::Kind::Connected) {
        UniquePtr<Player> p = makeUnique<Player>();
        p->peer = event.peer;
        p->what.id = m_nextPlayer++;
        BinaryWriter w;
        w.write(static_cast<u8>(kWelcome));
        w.write(p->what.id);
        m_host.send(event.peer, m_desc.channels.reliable, w.bytes());
        m_players.push(move(p));
        return false;
    }
    Player* const player = playerOf(event.peer);
    if (!player) return false;
    if (event.kind == NetEvent::Kind::Disconnected) {
        leave(*player, false);
        for (u32 i = 0; i < m_players.size(); ++i) {
            if (m_players[i].get() == player) {
                m_players.removeAt(i);
                break;
            }
        }
        return false;
    }
    if (event.kind != NetEvent::Kind::Message) return false;
    if (event.channel == m_desc.channels.reliable) return receive(*player, event.data), true;
    if (event.channel != m_desc.channels.relay) return false;
    BinaryReader r(event.data);
    const u32 to = r.read<u32>();
    const Lobby* const lobby = lobbyOf(*player);
    const Player* const other = playerOf(to);
    // Only between those who play together
    if (r.failed() || !m_desc.relay || !lobby || !lobby->started || !other || other->lobby != lobby->id || r.remaining() > kMaxPacket) return true;
    BinaryWriter w;
    w.write(player->what.id);
    w.writeBytes(event.data.data() + 4, event.data.size() - 4);
    m_relayed += event.data.size();
    m_host.send(other->peer, m_desc.channels.relay, w.bytes());
    return true;
}

void LobbyServer::refuse(const Player& player, LobbyProblem problem) {
    BinaryWriter w;
    w.write(static_cast<u8>(kNo));
    w.write(static_cast<u8>(problem));
    m_host.send(player.peer, m_desc.channels.reliable, w.bytes());
}

void LobbyServer::changed(const Lobby& lobby) {
    BinaryWriter w;
    w.write(static_cast<u8>(kLobby));
    w.write(lobby.id);
    w.write(lobby.owner);
    w.write(static_cast<u8>(lobby.started));
    w.writeString(lobby.code.view());
    w.write(static_cast<u8>(lobby.members.size()));
    write(w, lobby.desc);
    for (const LobbyMember& m : lobby.members) {
        w.write(m.id);
        w.writeString(m.name.view());
        w.writeString(m.data.view());
    }
    for (const LobbyMember& m : lobby.members) {
        if (const Player* const p = playerOf(m.id)) m_host.send(p->peer, m_desc.channels.reliable, w.bytes());
    }
}

Lobby& LobbyServer::create(const LobbyDesc& desc, Player& owner) {
    m_lobbies.push(makeUnique<Lobby>());
    Lobby& l = *m_lobbies.back();
    l.id = m_nextLobby++;
    l.desc = desc;
    l.owner = owner.what.id;
    constexpr char kLetters[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"; // 32 that nobody mixes up
    for (bool taken = true; taken;) {
        u8 random[6];
        secureRandomBytes(random, sizeof(random)); // nobody shall guess the way into a hidden one
        l.code = {};
        for (const u8 b : random) l.code += kLetters[b % 32];
        taken = false;
        for (const UniquePtr<Lobby>& other : m_lobbies) taken |= other.get() != &l && other->code == l.code;
    }
    return l;
}

void LobbyServer::join(Player& player, Lobby* lobby) {
    if (!lobby) return refuse(player, LobbyProblem::NotFound);
    if (lobby->started) return refuse(player, LobbyProblem::Started);
    if (lobby->members.size() >= lobby->desc.most) return refuse(player, LobbyProblem::Full);
    player.waits = false;
    player.lobby = lobby->id;
    LobbyMember m = player.what;
    lobby->members.push(move(m));
    changed(*lobby);
}

void LobbyServer::leave(Player& player, bool tell) {
    player.waits = false;
    Lobby* const lobby = lobbyOf(player);
    player.lobby = 0;
    const auto out = [&](const Player& p) {
        const u8 message[] = {kNoLobby};
        m_host.send(p.peer, m_desc.channels.reliable, message);
    };
    if (tell) out(player);
    if (!lobby) return;
    for (u32 i = 0; i < lobby->members.size(); ++i) {
        if (lobby->members[i].id != player.what.id) continue;
        lobby->members.removeAt(i);
        break;
    }
    // While they play, the owner has the game.
    if (!lobby->members.empty() && lobby->owner == player.what.id) {
        if (lobby->started && !lobby->desc.mesh) {
            for (const LobbyMember& m : lobby->members) {
                if (Player* const p = playerOf(m.id)) p->lobby = 0, out(*p);
            }
            lobby->members.clear();
        } else {
            lobby->owner = lobby->members[0].id;
        }
    }
    if (!lobby->members.empty()) return changed(*lobby);
    for (u32 i = 0; i < m_lobbies.size(); ++i) {
        if (m_lobbies[i].get() != lobby) continue;
        m_lobbies.removeAt(i);
        break;
    }
}

void LobbyServer::start(Lobby& lobby) {
    lobby.started = true;
    struct Pair {
        const Player *a, *b;
        u64 token;
    };
    Array<Pair> pairs;
    for (u32 i = 0; i < lobby.members.size(); ++i) {
        for (u32 k = i + 1; k < lobby.members.size(); ++k) {
            const Player *a = playerOf(lobby.members[i].id), *b = playerOf(lobby.members[k].id);
            if (!lobby.desc.mesh && a->what.id != lobby.owner && b->what.id != lobby.owner) continue;
            if (b->what.id == lobby.owner) swap(a, b); // the owner waits for the calls
            u64 token = 0;
            secureRandomBytes(&token, sizeof(token));
            pairs.push({a, b, token});
        }
    }
    for (const LobbyMember& m : lobby.members) {
        BinaryWriter w;
        w.write(static_cast<u8>(kStarted));
        u32 count = 0;
        for (const Pair& p : pairs) count += p.a->what.id == m.id || p.b->what.id == m.id;
        w.write(static_cast<u8>(count));
        for (const Pair& p : pairs) {
            if (p.a->what.id != m.id && p.b->what.id != m.id) continue;
            const Player& other = p.a->what.id == m.id ? *p.b : *p.a;
            w.write(other.what.id);
            w.write(p.token);
            w.write(static_cast<u8>(p.b->what.id == m.id));
            // As we see it, if that is by UDP, and as it sees itself
            const Endpoint seen = m_host.endpointOf(other.peer);
            const bool udp = seen.link == 0;
            w.write(static_cast<u8>(other.places.size() + udp));
            if (udp) write(w, seen.address);
            for (const platform::NetAddress& a : other.places) write(w, a);
        }
        if (const Player* const p = playerOf(m.id)) m_host.send(p->peer, m_desc.channels.reliable, w.bytes());
    }
}

void LobbyServer::receive(Player& player, Span<const u8> data) {
    BinaryReader r(data);
    const u8 what = r.read<u8>();
    Lobby* const lobby = lobbyOf(player);
    switch (what) {
    case kEnter: {
        LobbyMember m;
        if (!text(r, m.name, kMostName) || !text(r, m.data, kMostText)) return;
        const u32 count = r.read<u8>();
        Array<platform::NetAddress> places;
        for (u32 i = 0; i < count && i < kMostPlaces - 1; ++i) {
            const platform::NetAddress a = readAddress(r);
            // Only at home: nobody shall make others send packets to strangers.
            if (!r.failed() && (a.isPrivate() || a.isLoopback())) places.push(a);
        }
        if (r.failed()) return;
        m.id = player.what.id;
        player.what = m;
        player.places = move(places);
        if (!lobby) return;
        for (LobbyMember& other : lobby->members) {
            if (other.id == m.id) other = move(m);
        }
        return changed(*lobby);
    }
    case kCreate: {
        LobbyDesc desc;
        if (!read(r, desc)) return;
        if (lobby) return refuse(player, LobbyProblem::Busy);
        return join(player, &create(desc, player));
    }
    case kJoin: {
        const u32 id = r.read<u32>();
        if (r.failed()) return;
        if (lobby) return refuse(player, LobbyProblem::Busy);
        for (const UniquePtr<Lobby>& l : m_lobbies) {
            if (l->id == id && !l->desc.hidden) return join(player, l.get());
        }
        return refuse(player, LobbyProblem::NotFound);
    }
    case kJoinCode: {
        String code;
        if (!text(r, code, 16)) return;
        if (lobby) return refuse(player, LobbyProblem::Busy);
        for (const UniquePtr<Lobby>& l : m_lobbies) {
            if (code.size() == l->code.size() && contains(l->code.view(), code.view())) return join(player, l.get());
        }
        return refuse(player, LobbyProblem::NotFound);
    }
    case kLeave: return leave(player, true);
    case kList: {
        String search;
        if (!text(r, search, kMostName)) return;
        BinaryWriter list, w;
        u32 count = 0;
        for (const UniquePtr<Lobby>& l : m_lobbies) {
            if (l->desc.hidden || l->started || count >= min(m_desc.mostListed, 255u)) continue;
            if (!contains(l->desc.name.view(), search.view()) && !contains(l->desc.data.view(), search.view())) continue;
            ++count;
            list.write(l->id);
            list.write(static_cast<u8>(l->members.size()));
            list.write(static_cast<u8>(l->desc.most));
            list.writeString(l->desc.name.view());
            list.writeString(l->desc.data.view());
        }
        w.write(static_cast<u8>(kFound));
        w.write(static_cast<u8>(count));
        w.writeBytes(list.bytes().data(), list.size());
        m_host.send(player.peer, m_desc.channels.reliable, w.bytes());
        return;
    }
    case kMatch: {
        MatchDesc wish;
        if (!text(r, wish.mode, kMostName)) return;
        wish.players = r.read<u8>();
        wish.skill = r.read<f32>();
        wish.mesh = r.read<u8>() != 0;
        if (r.failed() || wish.players < 2 || wish.players > kMostMembers || !(abs(wish.skill) < 1e9f)) return;
        if (lobby) return refuse(player, LobbyProblem::Busy);
        player.wish = move(wish);
        player.waits = true;
        player.since = m_host.now();
        return;
    }
    case kSetData: {
        String value;
        if (!text(r, value, kMostText) || !lobby) return;
        if (lobby->owner != player.what.id) return refuse(player, LobbyProblem::NotOwner);
        lobby->desc.data = move(value);
        return changed(*lobby);
    }
    case kSay: {
        String said;
        if (!text(r, said, kMostText) || !lobby) return;
        BinaryWriter w;
        w.write(static_cast<u8>(kSaid));
        w.write(player.what.id);
        w.writeString(said.view());
        for (const LobbyMember& m : lobby->members) {
            if (const Player* const p = playerOf(m.id)) m_host.send(p->peer, m_desc.channels.reliable, w.bytes());
        }
        return;
    }
    case kStart:
        if (!lobby || lobby->started) return;
        if (lobby->owner != player.what.id) return refuse(player, LobbyProblem::NotOwner);
        return start(*lobby);
    default: return;
    }
}

void LobbyServer::update() {
    // Those who wait longest choose first.
    Array<Player*> waiting;
    for (const UniquePtr<Player>& p : m_players) {
        if (p->waits) waiting.push(p.get());
    }
    sort(waiting.span(), [](const Player* a, const Player* b) { return a->since != b->since ? a->since < b->since : a->what.id < b->what.id; });
    const f64 now = m_host.now();
    for (Player* const first : waiting) {
        if (!first->waits) continue;
        const auto away = [&](const Player* p) { return abs(p->wish.skill - first->wish.skill); };
        Array<Player*> group;
        for (Player* const p : waiting) {
            if (p == first || !p->waits || p->wish.mode != first->wish.mode || p->wish.players != first->wish.players || p->wish.mesh != first->wish.mesh) continue;
            // Both must have waited long enough for the difference.
            if (away(p) <= 50.0f + m_desc.skillPerSecond * static_cast<f32>(now - max(p->since, first->since))) group.push(p);
        }
        if (group.size() + 1 < first->wish.players) continue;
        sort(group.span(), [&](const Player* a, const Player* b) { return away(a) != away(b) ? away(a) < away(b) : a->what.id < b->what.id; });
        LobbyDesc desc;
        desc.name = first->wish.mode;
        desc.most = first->wish.players;
        desc.hidden = true;
        desc.mesh = first->wish.mesh;
        Lobby& lobby = create(desc, *first);
        join(*first, &lobby);
        for (u32 i = 0; i + 1 < desc.most; ++i) join(*group[i], &lobby);
        start(lobby);
    }
}

} // namespace nt::network
