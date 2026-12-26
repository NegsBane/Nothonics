#pragma once

#include <Nothonics/Characters/Fighter.h>
#include <Nothonics/Core/Random.h>

// Fighters against each other and against things: the rules of a blow, the sounds of it, a blade that smashes, and
// somebody who fights by themselves.
namespace nt::characters {

// What comes of a blade that has met something of the other one: guards, balance and health change. The game adds sparks,
// sounds and words.
//
//   if (const Contact contact = a.take(); contact.kind != Contact::Kind::None) {
//       const Exchange e = settle(a, b, contact);
//       if (e.what == Exchange::What::Hit && b.health <= 0.0f) fallen.fall(engine, b, kit, e.push * 3.0f);
//   }
struct Exchange {
    enum class What : u8 { Blocked, Parried, GuardBroken, Clash, Hit } what = What::Blocked;
    BodyPart part = BodyPart::Chest;
    f32 damage = 0.0f;
    Vec3 push{}; // where the blow drives them, of length 1
};
// harm: how much of the usual damage is done, for easier and harder opponents.
Exchange settle(Fighter& by, Fighter& to, const Contact& contact, f32 harm = 1.0f);

// Plays the blade in the air and the boots on the ground. The sounds must outlive it.
struct FighterSounds {
    const audio::Sound* swing = nullptr;
    const audio::Sound* greatSwing = nullptr; // over the head
    const audio::Sound* steps[2] = {};
    f32 volume = 1.0f;

    struct Heard {
        bool swing = false, step = false; // begins in this frame
    };
    Heard play(runtime::Engine& engine, const Fighter& fighter); // each frame, after Fighter::update

private:
    u32 m_swings = 0, m_steps = 0;
};

// The hit boxes of the body, the blade and the shield, for tests. Parts that were hit a moment ago are red.
void drawHitBoxes(render::DebugDraw& draw, const Fighter& fighter);

// --- Somebody who fights by themselves ----------------------------------------------------------------------------------------------

// Looks, waits as long as people do, then decides.
class FighterMind {
public:
    explicit FighterMind(u32 seed = 1) : m_random(seed) {}
    Command think(const Fighter& me, const Fighter& other, f32 dt);

    f32 skill = 0.6f;            // 0 to 1
    f32 rest = 1.0f;             // seconds until the first attack, then until the next one
    Vec3 middle{};               // stays within this circle
    f32 radius = 1e6f;

private:
    enum class Plan : u8 { None, Block, Dodge };
    Pcg32 m_random;
    u32 m_seen = 0;              // attacks of the other that were noticed
    f32 m_react = 0.0f;          // seconds until it does what it wants
    Plan m_plan = Plan::None;
    f32 m_hold = 0.0f;           // how long the shield stays up
    u32 m_combo = 0, m_done = 0; // attacks that are still to follow; own ones so far
    f32 m_circle = 1.0f, m_turn = 0.0f; // to which side, and until when
    f32 m_aim = 0.0f;
    Vec3 m_dodge{};
};

// --- A blade that smashes things ----------------------------------------------------------------------------------------------------

// Lets the blade of a Fighter smash what has a runtime::Smashable. Parts that lie around are swept aside, and walls throw it
// back. Not to be moved in memory.
//
//   blade.hold(engine, knight);                            // after Fighter::create
//   each frame:  blade.aim(command, where they look);      // help for players: toward what is near
//                knight.update(dt, command, ...);
//   after the engine has placed everything (lateSystems):  knight.place(nullptr);
//                for (const Landed& l : blade.land()) camera.shake(l.ruined ? 0.4f : 0.3f);
class SmashingBlade {
public:
    struct Landed {
        ecs::Entity entity; // null: masonry
        Vec3 at{};
        bool heavy = false, ruined = false, debris = false;
    };

    void hold(runtime::Engine& engine, Fighter& fighter);
    // Turns the next attack toward the thing in front that is meant, at its height. Returns it, or null.
    ecs::Entity aim(Command& command, Vec3 ahead, f32 reach = 1.9f);
    void aimAt(Command& command, ecs::Entity thing);
    static void meets(void* user, const BladeHit& hit, BladePasses& passes); // for those who look first what it is
    Span<const Landed> land(); // does what the blade has met in this frame

    bool ruins = false;                            // one blow is enough for anything
    const runtime::SmashStyle* masonry = nullptr;  // where a wall is struck

private:
    struct Met {
        ecs::Entity entity;
        BladeHit hit;
        bool heavy = false, ruins = false, debris = false;
    };
    bool strikesNew(ecs::Entity entity); // once per attack

    runtime::Engine* m_engine = nullptr;
    Fighter* m_fighter = nullptr;
    ecs::Entity m_aimed;
    u32 m_attack = 0;
    bool m_strikes = false; // in the last frame
    Array<ecs::Entity> m_struck; // by this attack
    Array<Met> m_met;            // in this frame
    Array<Landed> m_landed;
};

} // namespace nt::characters
