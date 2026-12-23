#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Network/Replication.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::network;

namespace {

struct Place {
    Vec3 at;
    f32 own = 5.0f; // not sent
};
struct Health {
    i32 points = 100;
};
struct Ammo {
    i32 left = 0;
};
struct Title {
    String text;
};
struct Burning {};
struct Steering {
    i32 x = 0;
    bool jump = false;
};

ReplicatedTypes typesOf() {
    ReplicatedTypes types;
    types.add<Place>([](auto& s, Place& p) { s.position(p.at, 1000.0f, 0.001f); }, [](Place& out, const Place& a, const Place& b, f32 t) { out.at = lerp(a.at, b.at, t); }, {.predicted = true});
    types.add<Health>([](auto& s, Health& h) { s.whole(h.points, 0, 1000); });
    types.add<Ammo>([](auto& s, Ammo& a) { s.whole(a.left, 0, 100); }, {.audience = Audience::Owner});
    types.add<Title>([](auto& s, Title& t) { s.text(t.text); });
    types.add<Burning>();
    types.input<Steering>([](auto& s, Steering& i) {
        s.whole(i.x, -1, 1);
        s.flag(i.jump);
    });
    return types;
}

void move(ecs::World& world, Entity e, const Steering& i) {
    if (Place* p = world.getMut<Place>(e)) p->at += Vec3{static_cast<f32>(i.x) * 0.125f, i.jump ? 0.5f : 0.0f, 0.0f};
}

struct Player {
    ecs::World world;
    SimulatedTransport line;
    Host host;
    PeerId server;
    UniquePtr<ReplicationClient> client;
    PeerId there; // what the server calls it
    Steering keys;
    bool steers = false;
    Player(Transport& t, const SimulatedTransport::Desc& quality) : line(t, quality), host(line, {}) {}
};

// A server and players, with fixed steps of 1/60 s
struct Session {
    LocalNetwork network;
    LocalNetwork::Port& port = network.add();
    SimulatedTransport line;
    Host host;
    ecs::World world;
    ReplicatedTypes types = typesOf();
    ReplicationDesc desc;
    ReplicationServer server;
    Array<UniquePtr<Player>> players;
    Delegate<void()> game, afterClients;
    f64 time = 0.0;
    f64 seen = 0.0; // the view of the last input

    explicit Session(const SimulatedTransport::Desc& quality = {}, const ReplicationDesc& d = {}) : line(port, quality), host(line, {}), desc(d), server(world, &host, types, d) { host.listen(); }

    Player& join(const SimulatedTransport::Desc& quality = {}) {
        players.push(makeUnique<Player>(network.add(), quality));
        Player& p = *players.back();
        p.server = p.host.connect(port.endpoint());
        p.client = makeUnique<ReplicationClient>(p.world, p.host, p.server, types, desc);
        p.client->simulate([&p](const Steering& i) {
            p.world.each<Replicated>([&](Entity e, Replicated& r) {
                if (r.mine) move(p.world, e, i);
            });
        });
        while (!p.host.connected(p.server) && time < 1000.0) run(1);
        Array<PeerId> all;
        host.peers(all);
        p.there = all.back();
        return p;
    }
    void run(u32 steps) {
        for (u32 n = 0; n < steps; ++n) {
            time += 1.0 / 60.0;
            host.update(time);
            for (NetEvent e; host.next(e);) server.handle(e);
            for (const UniquePtr<Player>& p : players) {
                Steering input;
                while (server.nextInput(p->there, input, &seen)) {
                    world.each<Replicated>([&](Entity e, Replicated& r) {
                        if (r.owner == p->there) move(world, e, input);
                    });
                }
            }
            if (game) game();
            server.tick();
            host.flush();
            for (const UniquePtr<Player>& p : players) {
                p->host.update(time);
                for (NetEvent e; p->host.next(e);) p->client->handle(e);
                if (p->steers) p->client->step(p->keys);
                p->client->update(1.0 / 60.0);
                p->host.flush();
            }
            if (afterClients) afterClients();
        }
    }
    bool same(Player& p, Entity e) {
        const Entity other = p.client->replicas.entityOf(world.get<Replicated>(e)->id);
        if (other.isNull()) return false;
        const Place *a = world.get<Place>(e), *b = p.world.get<Place>(other);
        const Health *c = world.get<Health>(e), *d = p.world.get<Health>(other);
        const Title *g = world.get<Title>(e), *h = p.world.get<Title>(other);
        return !a == !b && (!a || length(a->at - b->at) < 0.002f) && !c == !d && (!c || c->points == d->points) && !g == !h && (!g || g->text == h->text) && world.has<Burning>(e) == p.world.has<Burning>(other);
    }
};

} // namespace

NT_TEST(Replication, Entities) {
    Session s;
    Player &p = s.join(), &q = s.join();
    u32 spawned = 0, gone = 0;
    p.client->replicas.onSpawn = [&](Entity e, const Replicated& what) {
        spawned += what.kind;
        NT_EXPECT(p.world.has<Place>(e)); // it is complete
        p.world.add<i32>(e, 3);
    };
    p.client->replicas.onDespawn = [&](Entity e, const Replicated&) { gone += p.world.has<i32>(e); };
    const Entity a = s.world.create(Replicated{.kind = 7, .owner = p.there}, Place{{1, 2, 3}, 9.0f}, Ammo{12});
    const Entity b = s.world.create(Replicated{.kind = 100}, Place{{-4, 0, 0}}, Health{55}, Title{String("Ada")});
    s.run(30);
    NT_REQUIRE(p.client->replicas.count() == 2 && s.same(p, a) && s.same(p, b) && s.same(q, a) && s.same(q, b));
    NT_EXPECT(spawned == 107 && p.world.entityCount() == 2);
    const Entity mine = p.client->replicas.entityOf(s.world.get<Replicated>(a)->id), other = q.client->replicas.entityOf(s.world.get<Replicated>(a)->id);
    NT_EXPECT(p.world.get<Replicated>(mine)->mine && !q.world.get<Replicated>(other)->mine);
    NT_EXPECT(p.world.get<Ammo>(mine)->left == 12 && !q.world.has<Ammo>(other)); // for the owner only
    NT_EXPECT(p.world.get<Place>(mine)->own == 5.0f);

    s.world.getMut<Health>(b)->points = 20;
    s.world.getMut<Title>(b)->text = "Ada the Great";
    s.world.add<Burning>(b);
    s.world.remove<Place>(b);
    s.run(20);
    NT_EXPECT(s.same(p, b) && s.same(q, b));
    s.world.add<Place>(b, {{8, 8, 8}});
    s.world.remove<Burning>(b);
    s.world.getMut<Replicated>(a)->owner = q.there; // from one to the other
    s.run(30);
    NT_EXPECT(s.same(p, b) && s.same(q, b) && s.same(p, a) && !p.world.get<Replicated>(mine)->mine && q.world.get<Replicated>(other)->mine && q.world.get<Ammo>(other)->left == 12);

    s.world.destroy(b);
    s.run(30);
    NT_EXPECT(gone == 1 && p.client->replicas.count() == 1 && p.world.entityCount() == 1 && q.world.entityCount() == 1);
    const Entity c = s.world.create(Replicated{.kind = 1}, Place{});
    s.run(30);
    NT_EXPECT(s.same(p, c) && spawned == 108);
    // Nothing changes: nothing is sent but what keeps the connection.
    const u64 before = s.host.stats(p.there).sentBytes;
    s.run(300);
    NT_EXPECT((s.host.stats(p.there).sentBytes - before) / 5 < 2500);
    // One who comes later
    Player& r = s.join();
    s.run(30);
    NT_EXPECT(s.same(r, a) && s.same(r, c));
}

NT_TEST(Replication, BadNetwork) {
    SimulatedTransport::Desc bad;
    bad.latency = 0.04f, bad.jitter = 0.03f, bad.loss = 0.2f, bad.twice = 0.1f;
    Session s(bad);
    bad.seed = 9;
    Player& p = s.join(bad);
    Pcg32 random(4);
    Array<Entity> all;
    const auto number = [&](u32 n) { return random.nextU32() % n; };
    s.game = [&] {
        for (u32 i = 0; i < 3; ++i) {
            if (all.size() < 60 && number(3) == 0) all.push(s.world.create(Replicated{.kind = number(9)}, Place{{static_cast<f32>(number(100)), 0, 0}}));
            if (all.empty()) continue;
            const u32 k = number(all.size());
            const Entity e = all[k];
            switch (number(9)) {
            case 0: s.world.destroy(e), all.removeAtSwap(k); break;
            case 1: s.world.add<Health>(e, {static_cast<i32>(number(900))}); break;
            case 2: s.world.remove<Health>(e); break;
            case 3: s.world.add<Burning>(e); break;
            case 4: s.world.remove<Burning>(e); break;
            case 5: s.world.add<Title>(e, {String::format("t%u", number(1000))}); break;
            case 6: s.world.remove<Place>(e); break;
            case 7: s.world.getMut<Replicated>(e)->owner = number(2) ? p.there : PeerId{}; break;
            default: s.world.add<Place>(e, {{static_cast<f32>(number(100)), static_cast<f32>(number(100)), 0}}); break;
            }
        }
    };
    for (u32 round = 0; round < 6; ++round) {
        s.run(400);
        Delegate<void()> game = nt::move(s.game);
        s.game = nullptr;
        s.run(150);
        u32 different = 0;
        for (const Entity e : all) different += !s.same(p, e);
        NT_EXPECT_EQ(different, 0u);
        NT_EXPECT_EQ(p.client->replicas.count(), all.size());
        NT_EXPECT_EQ(p.world.entityCount(), all.size());
        s.game = nt::move(game);
    }
}

NT_TEST(Replication, MovesSmoothly) {
    SimulatedTransport::Desc line;
    line.latency = 0.05f, line.jitter = 0.01f;
    Session s(line);
    Player& p = s.join(line);
    const Entity e = s.world.create(Replicated{}, Place{});
    bool moves = true;
    s.game = [&] {
        if (moves) s.world.getMut<Place>(e)->at.x += 0.1f; // 6 m/s
    };
    s.run(120);
    f32 last = -1.0f, least = 1e9f, most = 0.0f;
    const auto shown = [&] { return p.world.get<Place>(p.client->replicas.entityOf(s.world.get<Replicated>(e)->id))->at.x; };
    for (u32 i = 0; i < 300; ++i) {
        s.run(1);
        const f32 x = shown();
        if (last >= 0.0f) least = min(least, x - last), most = max(most, x - last);
        last = x;
    }
    const f32 behind = (s.world.get<Place>(e)->at.x - last) / 6.0f;
    NT_LOG_INFO("NetworkTests", "steps of %.3f to %.3f m, %.0f ms behind", static_cast<f64>(least), static_cast<f64>(most), static_cast<f64>(behind * 1000.0f));
    NT_EXPECT(least > 0.08f && most < 0.12f && behind > 0.1f && behind < 0.25f);
    // It stands still, then goes on: with its full speed at once, not gliding there since it stopped.
    moves = false;
    s.run(120);
    NT_EXPECT(s.same(p, e));
    moves = true;
    last = shown();
    f32 slow = 0.0f;
    for (u32 i = 0; i < 60; ++i) {
        s.run(1);
        const f32 step = shown() - last;
        if (step > 0.002f && step < 0.08f) ++slow;
        last += step;
    }
    NT_EXPECT(slow <= 3.0f && last > 1.0f);
}

NT_TEST(Replication, Prediction) {
    SimulatedTransport::Desc line;
    line.latency = 0.05f, line.jitter = 0.02f, line.loss = 0.1f;
    Session s(line);
    line.seed = 3;
    Player& p = s.join(line);
    p.steers = true;
    const Entity e = s.world.create(Replicated{.owner = p.there}, Place{});
    s.run(60);
    const Entity mine = p.client->replicas.entityOf(s.world.get<Replicated>(e)->id);
    NT_REQUIRE(!mine.isNull());
    const f32 start = p.world.get<Place>(mine)->at.x;
    p.keys.x = 1;
    s.run(1);
    NT_EXPECT(p.world.get<Place>(mine)->at.x == start + 0.125f && s.world.get<Place>(e)->at.x == start); // at once, long before the server knows
    const u32 before = p.client->prediction().corrections;
    Pcg32 random(2);
    for (u32 i = 0; i < 100; ++i) {
        p.keys = {static_cast<i32>(random.nextU32() % 3) - 1, random.nextU32() % 4 == 0};
        s.run(6);
    }
    NT_EXPECT_EQ(p.client->prediction().corrections, before); // always right, though packets get lost
    NT_EXPECT(p.client->prediction().waiting > 3 && p.client->prediction().waiting < 30);
    p.keys = {};
    s.run(60);
    NT_EXPECT(s.same(p, e));
    // The server knows something that the player does not.
    p.keys.x = 1;
    s.run(30);
    s.world.getMut<Place>(e)->at.y = 50.0f;
    s.run(60);
    NT_EXPECT(p.client->prediction().corrections == before + 1 && p.world.get<Place>(mine)->at.y == s.world.get<Place>(e)->at.y);
    NT_EXPECT(p.world.get<Place>(mine)->at.x > s.world.get<Place>(e)->at.x + 0.5f); // still ahead
    p.keys = {};
    s.run(60);
    NT_EXPECT(s.same(p, e));
    // One whose clock is twice as fast is not faster for long.
    const f32 from = s.world.get<Place>(e)->at.x;
    p.keys.x = 1;
    s.game = [&] { p.client->step(p.keys); };
    s.run(600);
    NT_EXPECT(s.world.get<Place>(e)->at.x - from < 0.125f * 630.0f);
}

NT_TEST(Replication, Rewind) {
    SimulatedTransport::Desc line;
    line.latency = 0.06f;
    Session s(line);
    Player& p = s.join(line);
    p.steers = true;
    const Entity target = s.world.create(Replicated{}, Place{}, Health{}), own = s.world.create(Replicated{.owner = p.there}, Place{});
    f32 farthest = 0.0f, without = 0.0f, saw = 0.0f;
    Array<f32> shown; // by what the player saw, when they stepped
    u32 used = 0;
    const auto game = [&] {
        s.world.getMut<Place>(target)->at.x += 0.2f; // 12 m/s
        if (s.server.ticks() < 180) return;
        const f32 now = s.world.get<Place>(target)->at.x, mine = s.world.get<Place>(own)->at.x;
        s.server.rewind(p.there, s.seen, [&] {
            saw = s.world.get<Place>(target)->at.x;
            NT_EXPECT(s.world.get<Place>(own)->at.x == mine);
        });
        NT_EXPECT(s.world.get<Place>(target)->at.x == now);
        f32 nearest = 1e9f;
        for (const f32 x : shown) nearest = min(nearest, abs(x - saw));
        farthest = max(farthest, nearest);
        without = max(without, now - saw);
        ++used;
    };
    s.game = [&] { game(); };
    s.afterClients = [&] {
        if (const Entity e = p.client->replicas.entityOf(s.world.get<Replicated>(target)->id); !e.isNull()) shown.push(p.world.get<Place>(e)->at.x);
    };
    s.run(400);
    NT_LOG_INFO("NetworkTests", "rewound by up to %.2f m, to within %.3f m of what was seen", static_cast<f64>(without), static_cast<f64>(farthest));
    NT_EXPECT(used > 100 && farthest < 0.02f && without > 2.0f);
}

NT_TEST(Replication, EventsWhenTheyAreSeen) {
    SimulatedTransport::Desc line;
    line.latency = 0.05f;
    line.jitter = 0.02f;
    Session s(line);
    Player& p = s.join(line);
    const Entity runner = s.world.create(Replicated{}, Place{});
    struct Mark {
        u32 tick;
        f32 x;
    };
    Array<Mark> sent;
    u32 told = 0, next = 0;
    f32 farthest = 0.0f, early = 0.0f;
    s.game = [&] {
        Place& at = *s.world.getMut<Place>(runner);
        at.at.x += 0.2f; // 12 m/s
        if (s.server.ticks() % 10 == 0) sent.push({s.server.nextTick(), at.at.x});
    };
    s.run(200);
    const auto watch = [&] {
        const Entity e = p.client->replicas.entityOf(s.world.get<Replicated>(runner)->id);
        NT_REQUIRE(!e.isNull());
        for (; next < sent.size(); ++next) {
            const Mark mark = sent[next];
            early = max(early, mark.x - p.world.get<Place>(e)->at.x);
            p.client->whenShown(mark.tick, [&, mark, e] {
                ++told;
                farthest = max(farthest, abs(p.world.get<Place>(e)->at.x - mark.x));
            });
        }
    };
    s.afterClients = [&] { watch(); };
    next = sent.size();
    s.run(300);
    NT_LOG_INFO("NetworkTests", "%u events, up to %.2f m from where they happened, %.2f m without waiting", told, static_cast<f64>(farthest), static_cast<f64>(early));
    NT_EXPECT(told >= 28);
    NT_EXPECT(farthest < 0.25f && early > 1.0f);
}

NT_TEST(Replication, Importance) {
    ReplicationDesc desc;
    desc.maxBytes = 300; // far too little for all
    Session s({}, desc);
    Player& p = s.join();
    Array<Entity> all;
    for (u32 i = 0; i < 400; ++i) all.push(s.world.create(Replicated{}, Place{{static_cast<f32>(i), 0, 0}}));
    f32 center = 0.0f;
    s.server.importance = [&](PeerId, Entity e) {
        const f32 away = abs(s.world.get<Place>(e)->at.x - center);
        return away > 100.0f ? 0.0f : away < 10.0f ? 10.0f : 1.0f;
    };
    s.game = [&] {
        for (const Entity e : all) s.world.getMut<Place>(e)->at.y += 0.01f;
    };
    s.run(300);
    NT_EXPECT(p.client->replicas.count() >= 100 && p.client->replicas.count() <= 102); // the others are not told at all
    const auto age = [&](u32 i) {
        const Entity e = p.client->replicas.entityOf(s.world.get<Replicated>(all[i])->id);
        return e.isNull() ? 1e9f : s.world.get<Place>(all[i])->at.y - p.world.get<Place>(e)->at.y;
    };
    f32 near = 0.0f, far = 0.0f;
    for (u32 round = 0; round < 40; ++round) {
        s.run(7);
        for (u32 i = 0; i < 9; ++i) near += age(i), far += age(60 + i);
    }
    NT_LOG_INFO("NetworkTests", "near ones are %.0f ms old, far ones %.0f ms", static_cast<f64>(near / 360.0f / 0.6f * 1000.0f), static_cast<f64>(far / 360.0f / 0.6f * 1000.0f));
    // All are shown 100 ms late, to have two states to show something between.
    NT_EXPECT(near / 360.0f / 0.6f < 0.105f && far / 360.0f / 0.6f > 0.13f);
    const PeerStats stats = s.host.stats(p.there);
    NT_EXPECT(stats.sentRate < 12000.0f);
    center = 300.0f;
    s.run(400);
    NT_EXPECT(age(0) == 1e9f && age(300) < 1.0f && p.client->replicas.count() >= 199 && p.client->replicas.count() <= 202);
}

NT_TEST(Replication, Replay) {
    Session s;
    Array<Entity> all;
    Array<Array<f32>> truth; // at each tick
    for (u32 i = 0; i < 5; ++i) all.push(s.world.create(Replicated{.kind = i}, Place{}, Health{}));
    ReplicationServer recorder(s.world, nullptr, s.types, {});
    recorder.startRecording();
    for (u32 tick = 0; tick < 900; ++tick) {
        for (u32 i = 0; i < all.size(); ++i) s.world.getMut<Place>(all[i])->at = {static_cast<f32>(tick) * 0.01f * static_cast<f32>(i + 1), 0, 0};
        if (tick == 500) s.world.destroy(all[4]), all.pop();
        if (tick == 600) s.world.getMut<Health>(all[1])->points = 1;
        recorder.tick();
        if (tick == 300) recorder.recordEvent(Span<const u8>(reinterpret_cast<const u8*>("boom"), 4));
    }
    Array<u8> data = recorder.stopRecording();
    NT_LOG_INFO("NetworkTests", "a recording of 15 s: %u bytes", data.size());
    NT_EXPECT(data.size() < 40000 && !recorder.recording());
    ecs::World world;
    Array<u8> copy = data;
    Replay replay(world, s.types, nt::move(copy));
    NT_REQUIRE(replay.valid());
    u32 events = 0;
    replay.onEvent = [&](Span<const u8> e) { events += e.size() == 4; };
    NT_EXPECT_NEAR(replay.length(), 14.95, 0.05);
    const auto check = [&](f64 seconds, u32 count, i32 points) {
        NT_EXPECT_EQ(world.entityCount(), count);
        u32 right = 0;
        world.each<const Replicated, const Place, const Health>([&](Entity, const Replicated& r, const Place& p, const Health& h) {
            const f32 tick = static_cast<f32>(seconds * 60.0) + 2.0f; // the first one that was recorded is number 3
            right += abs(p.at.x - tick * 0.01f * static_cast<f32>(r.kind + 1)) < 0.02f && (r.kind != 1 || h.points == points);
        });
        NT_EXPECT_EQ(right, count);
    };
    for (u32 i = 0; i < 240; ++i) replay.update(1.0 / 60.0);
    check(4.0, 5, 100);
    NT_EXPECT(events == 0);
    for (u32 i = 0; i < 480; ++i) replay.update(1.0 / 60.0);
    check(12.0, 4, 1);
    NT_EXPECT(events == 1);
    replay.seek(7.0);
    check(7.0, 5, 100);
    replay.seek(14.0);
    check(14.0, 4, 1);
    replay.update(5.0);
    NT_EXPECT(replay.atEnd() && events == 1);
    replay.seek(0.0);
    check(0.0, 5, 100);
    test::fuzz(data, [&](Span<const u8> bytes) {
        Array<u8> damaged;
        for (const u8 b : bytes) damaged.push(b);
        ecs::World w;
        Replay r(w, s.types, nt::move(damaged));
        for (u32 i = 0; i < 6; ++i) r.update(0.5);
        r.seek(9.0);
    }, 60);
}

// Steps with numbers that are never those of the rounded ones that are sent
NT_TEST(Replication, PredictsWhatIsRounded) {
    SimulatedTransport::Desc line;
    line.latency = 0.05f, line.loss = 0.05f;
    LocalNetwork network;
    LocalNetwork::Port &a = network.add(), &b = network.add();
    SimulatedTransport left(a, line), right(b, line);
    Host host(left, {}), client(right, {});
    host.listen();
    struct Turned {
        Vec2 at{};
        Quat facing;
        f32 speed = 0.0f;
    };
    struct Aim {
        f32 angle = 0.0f;
    };
    ReplicatedTypes types;
    types.add<Turned>(
        [](auto& s, Turned& t) {
            s.position(t.at, 100.0f, 0.01f);
            s.rotation(t.facing);
            s.number(t.speed, 0.0f, 10.0f, 0.02f);
        },
        {.predicted = true});
    types.input<Aim>([](auto& s, Aim& i) { s.number(i.angle, -4.0f, 4.0f, 0.02f); });
    const auto walk = [](Turned& t, const Aim& i) {
        t.speed = min(t.speed + 0.0137f, 7.0f);
        t.facing = Quat::fromAxisAngle({0, 1, 0}, i.angle);
        t.at += Vec2{cos(i.angle), sin(i.angle)} * (t.speed / 60.0f);
    };
    ecs::World world, there;
    ReplicationServer server(world, &host, types);
    const PeerId peer = client.connect(a.endpoint());
    ReplicationClient replication(there, client, peer, types);
    replication.simulate([&](const Aim& i) {
        there.each<const Replicated, Turned>([&](Entity, const Replicated& r, Turned& t) {
            if (r.mine) walk(t, i);
        });
    });
    Entity entity;
    PeerId player;
    f64 time = 0.0;
    f32 apart = 0.0f;
    for (u32 step = 0; step < 3000; ++step) {
        host.update(time += 1.0 / 60.0);
        for (NetEvent e; host.next(e);) {
            if (!server.handle(e) && e.kind == NetEvent::Kind::Connected) entity = world.create(Replicated{.owner = player = e.peer}, Turned{});
        }
        for (Aim i; server.nextInput(player, i);) walk(*world.getMut<Turned>(entity), i);
        server.tick();
        host.flush();
        client.update(time);
        for (NetEvent e; client.next(e);) replication.handle(e);
        if (client.connected(peer)) replication.step(Aim{sin(static_cast<f32>(step) * 0.013f) * 3.0f});
        replication.update(1.0 / 60.0);
        client.flush();
    }
    there.each<const Turned>([&](Entity, const Turned& t) { apart = length(t.at - world.get<Turned>(entity)->at); });
    NT_LOG_INFO("NetworkTests", "%u corrections in 50 s", replication.prediction().corrections);
    NT_EXPECT(replication.prediction().corrections <= 3 && apart < 1.5f);
}

// A player, or somebody in the place of the server, can send anything.
NT_TEST(Replication, Garbage) {
    Session s;
    Player& p = s.join();
    p.steers = true;
    for (u32 i = 0; i < 20; ++i) s.world.create(Replicated{.kind = i, .owner = i == 0 ? p.there : PeerId{}}, Place{{static_cast<f32>(i), 0, 0}}, Title{String("name")}, Health{});
    s.run(60);
    Pcg32 random(12);
    for (u32 i = 0; i < 3000; ++i) {
        u8 bytes[300];
        for (u8& b : bytes) b = static_cast<u8>(random.nextU32() >> (random.nextU32() % 9));
        NetEvent e;
        e.channel = 1;
        e.data = {bytes, random.nextU32() % 300};
        e.peer = p.there;
        s.server.handle(e);
        e.peer = p.server;
        p.client->handle(e);
        if (i % 20 == 0) s.run(1);
    }
    s.run(5);
    NT_EXPECT(s.server.ticks() > 0);
}
