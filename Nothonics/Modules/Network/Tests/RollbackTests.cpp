#include <Nothonics/Core/BinaryStream.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Network/Rollback.h>
#include <Nothonics/Network/Transport.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::network;

namespace {

// A game where every input at every step matters for all that follows
struct Duel {
    u64 state[3] = {1, 2, 3};
    void step(Span<const u8> inputs) {
        for (u32 i = 0; i < inputs.size(); ++i) state[i % 3] = state[i % 3] * 6364136223846793005ull + inputs[i] + (state[(i + 1) % 3] >> 40);
    }
};

struct Arena {
    LocalNetwork network;
    struct Side {
        Duel game;
        UniquePtr<Rollback> rollback;
        UniquePtr<SimulatedTransport> line;
        LocalNetwork::Port* port;
        Pcg32 random;
        u32 steps = 0;
    };
    Array<UniquePtr<Side>> sides;
    f64 time = 0.0;
    u32 refused = 0;

    Arena(u32 players, const SimulatedTransport::Desc& quality) {
        for (u32 i = 0; i < players; ++i) {
            sides.push(makeUnique<Side>());
            Side& s = *sides.back();
            s.port = &network.add();
            SimulatedTransport::Desc d = quality;
            d.seed = i + 1;
            s.line = makeUnique<SimulatedTransport>(*s.port, d);
            s.random = Pcg32(i + 50);
            s.rollback = makeUnique<Rollback>(RollbackDesc{.players = players, .me = i});
            s.rollback->save = [&s](Array<u8>& out) {
                out.resize(sizeof(Duel));
                copyMemory(out.data(), &s.game, sizeof(Duel));
            };
            s.rollback->load = [&s](Span<const u8> in) { copyMemory(&s.game, in.data(), sizeof(Duel)); };
            s.rollback->advance = [&s](Span<const u8> inputs, bool) { s.game.step(inputs); };
            s.rollback->send = [this, &s](u32 to, Span<const u8> data) { s.line->send(sides[to]->port->endpoint(), data); };
        }
    }
    void run(u32 frames, u32 until = kMaxU32) {
        for (u32 n = 0; n < frames; ++n) {
            time += 1.0 / 60.0;
            for (const UniquePtr<Side>& s : sides) {
                s->line->update(time);
                u8 buffer[kMaxPacket];
                Endpoint from;
                for (i32 size; (size = s->line->receive(buffer, from)) >= 0;) {
                    for (u32 i = 0; i < sides.size(); ++i) {
                        if (sides[i]->port->endpoint() == from) refused += !s->rollback->receive(i, {buffer, static_cast<usize>(size)});
                    }
                }
                const u8 buttons = s->rollback->frame() < 600 ? static_cast<u8>(s->random.nextU32() % 5 == 0 ? s->random.nextU32() : 1) : u8{0};
                if (s->rollback->frame() < until) s->steps += s->rollback->step(&buttons);
            }
        }
    }
};

} // namespace

NT_TEST(Rollback, SameGame) {
    for (u32 players = 2; players <= 4; ++players) {
        SimulatedTransport::Desc line;
        line.latency = 0.04f, line.jitter = 0.02f, line.loss = 0.15f, line.twice = 0.1f;
        Arena a(players, line);
        a.run(900);
        // Late inputs are for steps that are done already: some more steps without new ones settle it.
        const u32 end = a.sides[0]->rollback->frame() + 40;
        a.run(200, end);
        const RollbackStats& stats = a.sides[0]->rollback->stats();
        NT_LOG_INFO("NetworkTests", "%u players: %u steps, %u rollbacks, the longest %u, waited %u", players, a.sides[0]->rollback->frame(), stats.rollbacks, stats.longest, stats.waited);
        NT_EXPECT(end > 700 && stats.rollbacks > 50 && stats.longest > 2 && stats.longest <= 8);
        NT_EXPECT_EQ(a.refused, 0u);
        for (const UniquePtr<Arena::Side>& s : a.sides) {
            NT_EXPECT(s->rollback->frame() == end && s->rollback->confirmed() + 12 > end && !s->rollback->diverged());
            for (u32 i = 0; i < 3; ++i) NT_EXPECT(s->game.state[i] == a.sides[0]->game.state[i]);
        }
    }
}

NT_TEST(Rollback, WaitsAndNotices) {
    Arena a(2, {});
    a.run(60);
    NT_EXPECT(a.sides[0]->rollback->stats().waited < 5 && !a.sides[0]->rollback->diverged());
    a.sides[1]->game.state[0] ^= 4; // a bug
    a.run(60);
    NT_EXPECT(a.sides[0]->rollback->diverged() && a.sides[1]->rollback->diverged() && a.sides[0]->rollback->divergedAt() <= 90);
    SimulatedTransport::Desc dead;
    dead.loss = 1.0f;
    a.sides[1]->line->set(dead);
    const u32 before = a.sides[0]->rollback->frame();
    a.run(100);
    NT_EXPECT(a.sides[0]->rollback->frame() <= before + 12 && a.sides[0]->rollback->stats().waited > 80);
    a.sides[1]->line->set({});
    a.run(30);
    NT_EXPECT(a.sides[0]->rollback->frame() > before + 20);
    // Anything
    BinaryWriter w;
    for (u32 v = 0; v < 12; ++v) w.write(v & 1 ? 3u : 0u);
    test::fuzz(w.bytes(), [&](Span<const u8> data) { a.sides[0]->rollback->receive(1, data); });
    a.run(10);
}
