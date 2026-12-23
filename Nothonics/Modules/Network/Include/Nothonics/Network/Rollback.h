#pragma once

// Games between a few players without a server, where every step counts: fighting games, for example. Each computer runs the
// whole game, and only inputs are sent. Nobody waits for the others: what they do is guessed (the same as before), and when a
// guess was wrong, the game goes back to that step and repeats those since. For that the game must be deterministic - the same
// inputs, in the same order, give the same result on every computer - and fast enough for several steps in a frame.
//
//   Rollback rollback({.players = 2, .me = number, .inputSize = sizeof(Buttons)});
//   rollback.save = ...; rollback.load = ...;                // all that the steps change
//   rollback.advance = [&](Span<const u8> inputs, bool repeating) { step(as<Buttons>(inputs)); };
//   rollback.send = [&](u32 player, Span<const u8> data) { host.send(peers[player], kUnreliable, data); };
//   each message: rollback.receive(player, data);
//   each fixed step: rollback.step(&myButtons);

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/Span.h>

namespace nt::network {

struct RollbackDesc {
    u32 players = 2;
    u32 me = 0;         // 0 to players - 1
    u32 inputSize = 1;  // bytes of one player's input
    u32 delay = 2;      // steps until one's own input counts. Each one more is felt, but saves the others a wrong guess
    u32 most = 8;       // steps to go back. When the others are later than that, the game waits
    u32 checkEvery = 30; // steps, to see whether all have the same game
};

struct RollbackStats {
    u32 rollbacks = 0, repeated = 0; // how often, and how many steps
    u32 longest = 0;
    u32 waited = 0;                  // steps
};

class Rollback {
public:
    explicit Rollback(const RollbackDesc& desc);

    Delegate<void(Array<u8>& state)> save; // into an array that may hold an old one
    Delegate<void(Span<const u8> state)> load;
    // One step with the inputs of all players, one after the other. `repeating`: its sounds and effects have been there already.
    Delegate<void(Span<const u8> inputs, bool repeating)> advance;
    Delegate<void(u32 player, Span<const u8> data)> send; // may lose it

    // The next step. False: no step now, because the others are too late or this one is ahead of them.
    bool step(const void* input);
    bool receive(u32 player, Span<const u8> data); // false: it makes no sense

    u32 frame() const { return m_frame; }
    u32 confirmed() const { return m_confirmed; } // steps before that one are final
    bool diverged() const { return m_diverged != kMaxU32; } // the games are no longer the same: nothing can repair that
    u32 divergedAt() const { return m_diverged; }
    const RollbackStats& stats() const { return m_stats; }

private:
    static constexpr u32 kKept = 128; // steps
    struct Player {
        Array<u8> inputs; // a ring
        u32 have = 0;     // all before are known
        u32 knows = 0;    // which of mine it has
        i32 ahead = 0;    // of us, as it sees it
    };
    struct Check {
        u32 frame = kMaxU32;
        u64 hash = 0;
    };
    u8* input(Player& player, u32 frame) { return player.inputs.data() + frame % kKept * m_desc.inputSize; }
    void runStep(u32 frame, bool repeating);
    void repeat();
    void confirm();
    void tell();
    void compare(const Check& a, const Check& b);

    RollbackDesc m_desc;
    Array<Player> m_players;
    Array<Array<u8>> m_states; // at the start of a step, a ring
    Array<u8> m_used;          // the inputs that the steps had, a ring
    Array<u8> m_now;
    u32 m_frame = 0, m_confirmed = 0, m_wrong = kMaxU32, m_lastWait = 0;
    Check m_mine[4];
    Array<Check> m_theirs; // four of each
    u32 m_diverged = kMaxU32;
    RollbackStats m_stats;
};

} // namespace nt::network
