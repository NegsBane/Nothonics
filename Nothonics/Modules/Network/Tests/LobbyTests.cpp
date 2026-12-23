#include <Nothonics/Core/Log.h>
#include <Nothonics/Network/Lan.h>
#include <Nothonics/Network/Lobby.h>
#include <Nothonics/Platform/Time.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::network;

namespace {

// A router: nothing comes in from where nothing went out to. A strict one gives the player another port for each destination,
// so that nobody can know where to send to.
class Router final : public Transport {
public:
    Router(Transport& inner, bool strict) : m_inner(inner), m_strict(strict) {}
    bool send(const Endpoint& to, Span<const u8> packet) override {
        bool known = false;
        for (const Endpoint& e : m_open) known |= e == to;
        if (!known) m_open.push(to);
        return (m_strict && m_open.size() > 1 && !(to == m_open[0])) || m_inner.send(to, packet); // to a port that nobody expects
    }
    i32 receive(Span<u8> buffer, Endpoint& from) override {
        for (i32 size; (size = m_inner.receive(buffer, from)) >= 0;) {
            for (const Endpoint& e : m_open) {
                if (e == from) return size;
            }
        }
        return -1;
    }
    void update(f64 now) override { m_inner.update(now); }

private:
    Transport& m_inner;
    bool m_strict;
    Array<Endpoint> m_open;
};

struct Friend {
    Router router;
    Host host;
    PeerId server;
    LobbyClient lobbies;
    RelayTransport relay;
    Host far; // over the relay
    String said; // events
    Array<LobbyWay> ways;
    PeerId other;
    u32 met = 0, notMet = 0, connected = 0, messages = 0;
    Friend(Transport& t, bool strict, const Endpoint& to) : router(t, strict), host(router, {}), server(host.connect(to)), lobbies(host, server), relay(host, lobbies), far(relay, {}) {}
};

struct Hall {
    LocalNetwork network;
    LocalNetwork::Port& port = network.add();
    Host host{port, {}};
    LobbyServer server{host};
    Array<UniquePtr<Friend>> friends;
    f64 time = 0.0;
    Hall() { host.listen(); }
    Friend& come(StringView name, bool strict = false) {
        friends.push(makeUnique<Friend>(network.add(), strict, port.endpoint()));
        Friend& f = *friends.back();
        f.host.listen();
        f.far.listen();
        f.lobbies.enter(name);
        run(0.3);
        return f;
    }
    void run(f64 seconds) {
        for (const f64 end = time + seconds; time < end;) {
            time += 0.02;
            host.update(time);
            for (NetEvent e; host.next(e);) server.handle(e);
            server.update();
            host.flush();
            for (const UniquePtr<Friend>& f : friends) {
                f->host.update(time);
                for (NetEvent e; f->host.next(e);) {
                    if (f->lobbies.handle(e) || f->relay.handle(e)) continue;
                    if (e.kind == NetEvent::Kind::Met) {
                        ++f->met;
                        for (const LobbyWay& w : f->ways) {
                            if (w.token == e.token && w.call) f->other = f->host.connect(e.where);
                        }
                    }
                    if (e.kind == NetEvent::Kind::NotMet) {
                        ++f->notMet;
                        for (const LobbyWay& w : f->ways) {
                            if (w.token == e.token && w.call) f->other = f->far.connect(RelayTransport::to(w.member));
                        }
                    }
                    if (e.kind == NetEvent::Kind::Connected && !(e.peer == f->server)) ++f->connected;
                }
                f->far.update(time);
                for (NetEvent e; f->far.next(e);) {
                    if (e.kind == NetEvent::Kind::Connected) ++f->connected;
                    if (e.kind == NetEvent::Kind::Message) f->messages += e.data.size() == 1100;
                }
                f->far.flush();
                for (LobbyEvent e; f->lobbies.next(e);) {
                    constexpr const char* kNames[] = {"joined", "refused", "changed", "said", "listed", "left", "started"};
                    f->said += kNames[static_cast<u32>(e.kind)];
                    if (e.kind == LobbyEvent::Kind::Refused) f->said.appendFormat(" %u", static_cast<u32>(e.problem));
                    if (e.kind == LobbyEvent::Kind::Said) f->said.appendFormat(" %u %s", e.member, e.text.cStr());
                    f->said += ";";
                    if (e.kind == LobbyEvent::Kind::Started) {
                        f->ways = move(e.ways);
                        for (const LobbyWay& w : f->ways) f->lobbies.reach(w);
                    }
                }
                f->host.flush();
            }
        }
    }
};

} // namespace

NT_TEST(Lobby, FindAndTalk) {
    Hall h;
    Friend &ada = h.come("Ada"), &bob = h.come("Bob"), &eve = h.come("Eve");
    LobbyDesc desc;
    desc.name = "Fast game";
    desc.data = "map=Harbor";
    desc.most = 2;
    ada.lobbies.create(desc);
    h.run(0.2);
    const Lobby& a = ada.lobbies.current();
    NT_REQUIRE(ada.said == "joined;" && a.members.size() == 1 && a.owner == ada.lobbies.me() && a.code.size() == 6);
    bob.lobbies.list("harb");
    eve.lobbies.list("desert");
    h.run(0.2);
    NT_REQUIRE(bob.lobbies.found().size() == 1 && eve.lobbies.found().size() == 0 && bob.lobbies.found()[0].name == "Fast game" && bob.lobbies.found()[0].members == 1);
    bob.lobbies.join(bob.lobbies.found()[0].id);
    h.run(0.2);
    eve.lobbies.joinCode(a.code.view());
    bob.lobbies.say("hello");
    bob.lobbies.start(); // not the owner
    bob.lobbies.create(desc);
    h.run(0.2);
    NT_EXPECT(bob.said == "listed;joined;said 2 hello;refused 4;refused 5;" && ada.said == "joined;changed;said 2 hello;" && eve.said == "listed;refused 2;");
    NT_EXPECT(a.members.size() == 2 && a.members[1].name == "Bob");
    ada.lobbies.setData("map=Forest");
    bob.lobbies.enter("Bobby", "ready");
    h.run(0.2);
    NT_EXPECT(bob.lobbies.current().desc.data == "map=Forest" && a.members[1].name == "Bobby" && a.members[1].data == "ready");
    ada.lobbies.leave(); // Bob has it now
    h.run(0.2);
    NT_EXPECT(a.id == 0 && bob.lobbies.current().owner == bob.lobbies.me());
    bob.host.disconnect(bob.server);
    h.run(0.2);
    NT_EXPECT(h.server.lobbyCount() == 0);
    eve.said = {};
    eve.lobbies.joinCode("ABCDEF");
    h.run(0.2);
    NT_EXPECT(eve.said == "refused 1;");
}

NT_TEST(Lobby, MeetThroughRouters) {
    for (u32 strict = 0; strict < 2; ++strict) {
        Hall h;
        Friend &ada = h.come("Ada", strict), &bob = h.come("Bob", strict), &eve = h.come("Eve");
        ada.lobbies.create({});
        h.run(0.2);
        bob.lobbies.joinCode(ada.lobbies.current().code.view());
        h.run(0.2);
        ada.lobbies.start();
        h.run(1.5);
        NT_REQUIRE(ada.ways.size() == 1 && bob.ways.size() == 1 && bob.ways[0].call && !ada.ways[0].call && ada.ways[0].member == bob.lobbies.me());
        if (!strict) {
            NT_EXPECT(ada.met == 1 && bob.met == 1 && ada.connected == 1 && bob.connected == 1);
            continue;
        }
        h.run(6.0);
        NT_EXPECT(ada.met == 0 && bob.notMet == 1 && ada.connected == 1 && bob.connected == 1 && h.server.relayedBytes() > 0);
        const u8 data[1100] = {};
        for (u32 i = 0; i < 20; ++i) NT_EXPECT(bob.far.send(bob.other, 0, data));
        // Somebody else cannot send there.
        eve.far.connect(RelayTransport::to(ada.lobbies.me()));
        h.run(2.0);
        NT_EXPECT(ada.messages == 20 && ada.connected == 1 && eve.connected == 0);
    }
}

NT_TEST(Lobby, Matches) {
    Hall h;
    const f32 skills[] = {1000.0f, 2000.0f, 1030.0f, 1980.0f, 1400.0f};
    for (u32 i = 0; i < 5; ++i) h.come("P");
    for (u32 i = 0; i < 5; ++i) {
        MatchDesc wish;
        wish.mode = "duel";
        wish.skill = skills[i];
        h.friends[i]->lobbies.match(wish);
    }
    h.run(1.0);
    const auto with = [&](u32 a, u32 b) { return h.friends[a]->lobbies.current().id && h.friends[a]->lobbies.current().id == h.friends[b]->lobbies.current().id; };
    NT_EXPECT(with(0, 2) && with(1, 3) && !h.friends[4]->lobbies.current().id);
    NT_EXPECT(h.friends[0]->connected == 1 && h.friends[3]->connected == 1);
    // One who is 400 away has to wait for it, together.
    h.come("P");
    MatchDesc wish;
    wish.mode = "duel";
    wish.skill = 1800.0f;
    h.friends[5]->lobbies.match(wish);
    h.run(10.0);
    NT_EXPECT(!with(4, 5));
    h.run(6.0);
    NT_EXPECT(with(4, 5));
}

NT_TEST(Lobby, Garbage) {
    Hall h;
    Friend& ada = h.come("Ada");
    ada.lobbies.create({});
    h.run(0.2);
    Pcg32 random(3);
    for (u32 i = 0; i < 4000; ++i) {
        u8 bytes[120];
        for (u8& b : bytes) b = static_cast<u8>(random.nextU32() >> (random.nextU32() % 9));
        bytes[0] = static_cast<u8>(random.nextU32() % 12);
        NetEvent e;
        e.data = {bytes, random.nextU32() % 120};
        e.channel = i & 1;
        e.peer = ada.server;
        if (!ada.lobbies.handle(e)) ada.relay.handle(e);
        ada.host.send(ada.server, e.channel, e.data);
        if (i % 50 == 0) h.run(0.02);
    }
    h.run(1.0);
    NT_EXPECT(ada.host.connected(ada.server));
}

#if !NT_PLATFORM_WEB

NT_TEST(Lobby, LocalNetworkSearch) {
    LanBeacon beacon, other;
    LanSearch search;
    NT_REQUIRE(beacon.open(platform::NetAddress::loopback(0), 5) && other.open(platform::NetAddress::loopback(0), 6));
    beacon.show(7777, "Ada's game", "map=Harbor");
    NT_REQUIRE(search.openAt(beacon.address(), 5));
    const auto look = [&](f64 seconds, bool answers) {
        for (const f64 end = platform::secondsNow() + seconds; platform::secondsNow() < end && search.games().empty() == answers;) {
            search.update(platform::secondsNow());
            if (answers) beacon.update();
            platform::sleepSeconds(0.005);
        }
    };
    look(3.0, true);
    NT_REQUIRE(search.games().size() == 1);
    const LanGame& g = search.games()[0];
    NT_EXPECT(g.name == "Ada's game" && g.data == "map=Harbor" && g.address == platform::NetAddress::loopback(7777) && g.ping < 1.0);
    search.update(platform::secondsNow() + 5.0); // it has gone
    NT_EXPECT(search.games().empty());
    // Of another game
    LanSearch wrong;
    NT_REQUIRE(wrong.openAt(beacon.address(), 6));
    for (u32 i = 0; i < 20; ++i) {
        wrong.update(platform::secondsNow());
        beacon.update();
        platform::sleepSeconds(0.005);
    }
    NT_EXPECT(wrong.games().empty());
}

#endif
