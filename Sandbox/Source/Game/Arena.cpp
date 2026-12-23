#include <Game/Arena.h>

#include <Nothonics/Core/BinaryStream.h>
#include <Nothonics/Math/Scalar.h>

using namespace nt;
using namespace nt::network;

namespace sandbox::arena {

namespace {
constexpr f32 kSpeed = 8.0f;
constexpr f64 kRest = 2.0;

template <typename Stream>
void describe(Stream& s, Shot& shot) {
    s.position(shot.from, 32.0f, 0.02f);
    s.position(shot.to, 64.0f, 0.02f);
    s.flag(shot.hit);
    s.whole(shot.who, 0u, 0xFFFFFFu);
    s.whole(shot.tick, 0u, 0xFFFFFFFFu);
}
// The other way round a circle is shorter sometimes.
f32 turn(f32 from, f32 to, f32 t) {
    f32 by = to - from;
    if (by > kPi) by -= 2.0f * kPi;
    if (by < -kPi) by += 2.0f * kPi;
    return from + by * t;
}
Vec2 along(f32 angle) { return {cos(angle), sin(angle)}; }
} // namespace

Span<const Wall> walls() {
    static constexpr Wall kWalls[] = {{{-7, 3.5f}, {0.5f, 2.5f}}, {{7, -3.5f}, {0.5f, 2.5f}}, {{0, 0}, {1.5f, 1.5f}}, {{-6, -5}, {3, 0.5f}}, {{6, 5}, {3, 0.5f}}, {{-12.5f, -1}, {1, 1}}, {{12.5f, 1}, {1, 1}}};
    return kWalls;
}

ReplicatedTypes types() {
    ReplicatedTypes t;
    t.add<Body>(
        [](auto& s, Body& b) {
            s.position(b.at, 32.0f, 0.002f);
            s.number(b.aim, -kPi, kPi, 0.01f);
        },
        [](Body& out, const Body& a, const Body& b, f32 k) {
            out.at = lerp(a.at, b.at, k);
            out.aim = turn(a.aim, b.aim, k);
        },
        {.predicted = true});
    t.add<Fighter>([](auto& s, Fighter& f) {
        s.whole(f.life, 0, kFullLife);
        s.whole(f.score, 0, 9999);
        s.whole(f.color, 0, 7);
    });
    t.add<Named>([](auto& s, Named& n) { s.text(n.text, 24); });
    t.input<Input>([](auto& s, Input& i) {
        s.whole(i.x, -1, 1);
        s.whole(i.y, -1, 1);
        s.number(i.aim, -kPi, kPi, 0.005f);
        s.flag(i.fire);
    });
    return t;
}

HostDesc hostDesc() {
    HostDesc d;
    d.protocol = kProtocol;
    d.channels.push(Delivery::Reliable);
    d.channels.push(Delivery::Unreliable);
    d.channels.push(Delivery::Unreliable);
    d.maxPeers = 16;
    return d;
}

void step(Body& body, const Input& input) {
    Vec2 way{static_cast<f32>(input.x), static_cast<f32>(input.y)};
    if (input.x && input.y) way *= 0.70710678f;
    body.at += way * (kSpeed / 60.0f);
    body.aim = input.aim;
    body.at = clamp(body.at, -kHalf + Vec2{kRadius}, kHalf - Vec2{kRadius});
    for (const Wall& w : walls()) {
        const Vec2 near = clamp(body.at, w.center - w.half, w.center + w.half), away = body.at - near;
        const f32 distance = length(away);
        if (distance >= kRadius) continue;
        if (distance > 1e-4f) {
            body.at = near + away * (kRadius / distance);
            continue;
        }
        const Vec2 from = body.at - w.center, left = w.half + Vec2{kRadius} - Vec2{abs(from.x), abs(from.y)}; // inside: out by the shortest way
        if (left.x < left.y) body.at.x += from.x < 0.0f ? -left.x : left.x;
        else body.at.y += from.y < 0.0f ? -left.y : left.y;
    }
}

f32 reach(Vec2 from, Vec2 direction, f32 far) {
    for (u32 axis = 0; axis < 2; ++axis) {
        if (abs(direction[axis]) > 1e-6f) far = min(far, max((kHalf[axis] - from[axis]) / direction[axis], (-kHalf[axis] - from[axis]) / direction[axis]));
    }
    for (const Wall& w : walls()) {
        f32 in = 0.0f, out = far;
        for (u32 axis = 0; axis < 2; ++axis) {
            const f32 d = abs(direction[axis]) < 1e-6f ? 1e-6f : direction[axis];
            const f32 a = (w.center[axis] - w.half[axis] - from[axis]) / d, b = (w.center[axis] + w.half[axis] - from[axis]) / d;
            in = max(in, min(a, b));
            out = min(out, max(a, b));
        }
        if (in < out) far = in;
    }
    return far;
}

// --- Server -------------------------------------------------------------------------------------------------------------------

Server::Server(Transport& transport, u32 bots) : host(transport, hostDesc()), replication(world, &host, types()) {
    host.listen();
    host.onJoin = [](JoinRequest& r) { return r.data.size() <= 24; };
    for (u32 i = 0; i < bots; ++i) {
        constexpr const char* kNames[] = {"Bolt", "Cog", "Gear", "Rivet", "Spring", "Valve", "Piston", "Lever"};
        enter({}, kNames[i % 8]);
    }
}

Vec2 Server::freePlace() {
    for (;;) {
        const Vec2 at{(m_random.nextFloat() * 2.0f - 1.0f) * (kHalf.x - 1.0f), (m_random.nextFloat() * 2.0f - 1.0f) * (kHalf.y - 1.0f)};
        Body moved{at};
        arena::step(moved, {});
        if (length(moved.at - at) < 1e-4f) return at;
    }
}

void Server::enter(PeerId peer, StringView name) {
    Player p;
    p.peer = peer;
    Fighter fighter;
    fighter.color = static_cast<u8>(m_colors++ % 8);
    p.entity = world.create(Replicated{.owner = peer}, Body{freePlace()}, move(fighter), Named{String(name)});
    p.mayFire = m_now + 1.0;
    m_players.push(move(p));
}

void Server::think(Player& bot) {
    const Body& me = *world.get<Body>(bot.entity);
    if (bot.thinks-- == 0) {
        bot.thinks = 20 + m_random.nextU32() % 50;
        bot.input.x = static_cast<i32>(m_random.nextU32() % 3) - 1;
        bot.input.y = static_cast<i32>(m_random.nextU32() % 3) - 1;
    }
    bot.input.fire = false;
    f32 nearest = 14.0f;
    for (const Player& other : m_players) {
        if (other.entity == bot.entity || world.get<Fighter>(other.entity)->life <= 0) continue;
        const Vec2 to = world.get<Body>(other.entity)->at - me.at;
        const f32 distance = length(to);
        if (distance >= nearest || distance < 0.01f || reach(me.at, to / distance, distance) < distance) continue;
        nearest = distance;
        // Slowly, and not quite right
        const f32 wanted = atan2(to.y, to.x);
        bot.input.aim = turn(me.aim, wanted, 0.08f);
        if (bot.input.aim > kPi) bot.input.aim -= 2.0f * kPi;
        if (bot.input.aim < -kPi) bot.input.aim += 2.0f * kPi;
        bot.input.fire = m_random.nextU32() % 40 == 0;
    }
}

void Server::use(Player& player, const Input& input, f64 view) {
    if (world.get<Fighter>(player.entity)->life <= 0) return; // the client does not move then either
    arena::step(*world.getMut<Body>(player.entity), input);
    if (input.fire && m_now >= player.mayFire - 0.1) fire(player, view); // inputs come a little early or late
}

void Server::fire(Player& player, f64 view) {
    player.mayFire = max(m_now, player.mayFire) + kReload;
    const Body& me = *world.get<Body>(player.entity);
    const Vec2 direction = along(me.aim);
    Shot shot;
    f32 far = reach(me.at, direction, kRange);
    Player* target = nullptr;
    // Against where the player saw the others; bots see them as they are.
    replication.rewind(player.peer, player.peer.isNull() ? static_cast<f64>(replication.ticks()) : view, [&] {
        for (Player& other : m_players) {
            if (other.entity == player.entity || world.get<Fighter>(other.entity)->life <= 0) continue;
            const Vec2 to = world.get<Body>(other.entity)->at - me.at;
            const f32 before = dot(to, direction), beside = abs(to.x * direction.y - to.y * direction.x);
            if (before <= 0.0f || beside >= kRadius) continue;
            const f32 at = before - sqrt(kRadius * kRadius - beside * beside);
            if (at < far) far = at, target = &other;
        }
    });
    shot.from = me.at + direction * kRadius;
    shot.to = me.at + direction * max(far, kRadius);
    shot.hit = target != nullptr;
    shot.who = world.get<Replicated>(player.entity)->id;
    shot.tick = replication.nextTick();
    if (target) {
        Fighter& hurt = *world.getMut<Fighter>(target->entity);
        if (--hurt.life <= 0) {
            target->back = m_now + kRest;
            Fighter& winner = *world.getMut<Fighter>(player.entity);
            winner.score = min(winner.score + 1, 9999);
        }
    }
    BitWriter s;
    describe(s, shot);
    host.sendToAll(kEffects, s.finish());
}

void Server::step(f64 now) {
    m_now = now;
    host.update(now);
    for (NetEvent e; host.next(e);) {
        if (replication.handle(e)) continue;
        if (e.kind == NetEvent::Kind::Connected) enter(e.peer, "");
        for (u32 i = 0; i < m_players.size(); ++i) {
            if (!(m_players[i].peer == e.peer) || e.peer.isNull()) continue;
            if (e.kind == NetEvent::Kind::Disconnected) {
                world.destroy(m_players[i].entity);
                m_players.removeAt(i);
            } else if (e.kind == NetEvent::Kind::Message && e.channel == kTalk && e.data.size() <= 24) {
                world.getMut<Named>(m_players[i].entity)->text = String(StringView(reinterpret_cast<const char*>(e.data.data()), e.data.size()));
            }
            break;
        }
    }
    for (Player& p : m_players) {
        if (world.get<Fighter>(p.entity)->life <= 0 && now >= p.back) {
            world.getMut<Fighter>(p.entity)->life = kFullLife;
            world.getMut<Body>(p.entity)->at = freePlace();
        }
        if (p.peer.isNull()) {
            think(p);
            use(p, p.input, 0.0);
            continue;
        }
        Input input;
        f64 view = 0.0;
        while (replication.nextInput(p.peer, input, &view)) use(p, input, view);
    }
    replication.tick();
    host.flush();
}

// --- Client -------------------------------------------------------------------------------------------------------------------

Client::Client(Transport& transport, const Endpoint& to, StringView name) : host(transport, hostDesc()), server(host.connect(to)), replication(world, host, server, types()) {
    host.send(server, kTalk, {reinterpret_cast<const u8*>(name.data()), min(name.size(), usize{24})}); // waits until it is connected
    replication.simulate([this](const Input& input) {
        world.each<const Replicated, Body, const Fighter>([&](ecs::Entity, const Replicated& r, Body& body, const Fighter& fighter) {
            if (r.mine && fighter.life > 0) arena::step(body, input);
        });
    });
}

// The own shots are seen at once, from where the player is seen, without asking the server; whether they count, it decides.
void Client::fire(f64 now) {
    Shot shot;
    bool ready = false;
    Vec2 at{}, direction{};
    world.each<const Replicated, const Body, const Fighter>([&](ecs::Entity, const Replicated& r, const Body& body, const Fighter& fighter) {
        if (r.mine && fighter.life > 0) ready = true, at = body.at, direction = along(body.aim), shot.who = r.id;
    });
    if (!ready) return;
    m_mayFire = now + kReload;
    f32 far = reach(at, direction, kRange);
    world.each<const Replicated, const Body, const Fighter>([&](ecs::Entity, const Replicated& r, const Body& body, const Fighter& fighter) {
        const Vec2 to = body.at - at;
        const f32 before = dot(to, direction), beside = abs(to.x * direction.y - to.y * direction.x);
        if (r.mine || fighter.life <= 0 || before <= 0.0f || beside >= kRadius) return;
        const f32 hit = before - sqrt(kRadius * kRadius - beside * beside);
        if (hit < far) far = hit, shot.hit = true;
    });
    shot.from = at + direction * kRadius;
    shot.to = at + direction * max(far, kRadius);
    shots.push(shot);
}

void Client::step(f64 now, const Input& input) {
    host.update(now);
    for (NetEvent e; host.next(e);) {
        if (replication.handle(e)) continue;
        if (e.kind == NetEvent::Kind::Connected) state = State::Playing;
        if (e.kind == NetEvent::Kind::Disconnected) state = State::Over, why = e.reason;
        if (e.kind != NetEvent::Kind::Message || e.channel != kEffects) continue;
        Shot shot;
        BitReader s(e.data);
        describe(s, shot);
        const ecs::Entity shooter = replication.replicas.entityOf(shot.who);
        if (!s.ok() || (!shooter.isNull() && world.get<Replicated>(shooter)->mine)) continue; // seen already
        replication.whenShown(shot.tick, [this, shot] { shots.push(shot); });
    }
    if (state == State::Playing) {
        replication.step(input);
        if (input.fire && now >= m_mayFire) fire(now);
    }
    replication.update(1.0 / 60.0);
    host.flush();
}

} // namespace sandbox::arena
