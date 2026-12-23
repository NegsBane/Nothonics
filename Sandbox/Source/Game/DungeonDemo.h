#pragma once

#include <Game/Breakables.h>
#include <Game/Fighter.h>
#include <Game/WorldDemo.h>

#include <Nothonics/Audio/Sound.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/ECS/World.h>
#include <Nothonics/Gameplay/Cameras.h>
#include <Nothonics/Render/Effects.h>

namespace sandbox {

// A knight in a dungeon where nearly everything can be smashed. Things lose parts with every blow, and go to pieces after a
// few. Some hold others: a winch the chandelier, and gears the gate.
class DungeonDemo final : public WorldDemo {
public:
    DungeonDemo() : WorldDemo("Dungeon") {}

private:
    struct Thing {
        Kind kind;
        Entity entity;
        nt::Vec3 home; // where it was put
        nt::u32 room = 0;
        nt::u32 blows = 0;
        bool gone = false;       // nothing is left to smash
        nt::f32 sinceBlow = 9.0f;
        Entity light;            // of a torch or a brazier, with its flame
        nt::f32 bright = 0.0f, phase = 0.0f;
        nt::f32 turned = 0.0f;   // gears
        nt::f32 skipped = 0.0f;  // the unattended knight cannot get there: not now
    };
    struct Blow {
        nt::u32 thing = kNobody;  // or the masonry
        BladeHit hit;
        bool heavy = false, last = false, debris = false;
    };
    struct Note {
        nt::Vec3 at;
        nt::String text;
        nt::f32 age = 0.0f;
    };
    enum class Gate : nt::u8 { Shut, Falling, Open };
    static constexpr nt::u32 kNobody = 0xFFFFFFFFu;

    bool build() override;
    void frame(nt::f32 dt) override;
    void step(nt::f32 dt) override;
    void follow(nt::f32 dt) override;
    void widgets(nt::ui::Context& ui) override;
    void overlay(nt::ui::Context& ui) override;
    void clear() override;

    void buildRooms();
    void buildMechanism();
    void describeEffects();
    void newGame();
    nt::u32 place(Kind kind, nt::Vec3 at, nt::f32 yaw = 0.0f, nt::Aabb anchors = nt::Aabb::empty());
    Entity slab(nt::Vec3 low, nt::Vec3 high, nt::render::MaterialId material, nt::f32 repeats, bool solid = true, nt::Vec3 up = {0, 1, 0});
    Entity beam(nt::Vec3 from, nt::Vec3 to, nt::f32 radius, nt::render::MaterialId material);

    static void meets(void* user, const BladeHit& hit, BladePasses& passes);
    void resolve(const Blow& blow);
    void ruin(nt::u32 index, nt::Vec3 at);  // nothing is left of it: what comes of that
    void darken(Thing& thing, bool sparks);
    void hearBreaks();
    void mechanism(nt::f32 dt);
    nt::u32 thingOf(nt::physics::BodyId body) const;
    nt::Vec3 nearestOn(const Thing& thing, nt::Vec3 to) const; // of its box
    nt::Vec3 middleOf(const Thing& thing) const;
    nt::u32 targetFor(nt::Vec3 from, nt::Vec3 ahead, nt::f32 reach) const;
    void aimAt(Command& command, nt::u32 thing) const;
    Command player();
    Command wander(nt::f32 dt); // nobody plays
    static nt::u32 roomOf(nt::Vec3 at);
    void playAt(nt::Vec3 at, const nt::audio::Sound& sound, nt::f32 volume, nt::f32 pitch = 1.0f);
    void note(nt::Vec3 at, nt::StringView text);
    nt::f32 vary() { return 0.92f + 0.16f * m_random.nextFloat(); }

    PersonKit m_kit;
    BreakableKit m_models;
    Fighter::Gear m_gear;
    nt::render::MaterialId m_colors = 0, m_walls = 0, m_floor = 0;
    Fighter m_knight;
    nt::gameplay::FollowCamera m_follow;
    nt::gameplay::CameraShake m_shake;
    nt::render::EffectDesc m_flame, m_fire, m_candle, m_sparks, m_burst, m_splinters, m_shards, m_dust, m_cloud, m_glitter;
    nt::audio::Sound m_crack[3], m_shatter[3], m_crumble[2], m_clang[2], m_coins, m_knock, m_whoosh[2], m_thud, m_steps[2], m_burning, m_tick;

    nt::Array<Thing> m_things;
    nt::Array<Entity> m_loose;    // besides the things: flames, ropes, what else goes when it starts again
    nt::Array<Blow> m_blows;      // of this frame
    nt::Array<nt::u32> m_struck;  // by this attack
    nt::Array<Note> m_notes;
    nt::ecs::EventCursor<nt::runtime::BreakEvent> m_breaks;
    nt::Pcg32 m_random{7};

    // The gate and what moves it
    Gate m_gate = Gate::Shut;
    Entity m_bars, m_weight, m_flames[kCandles], m_ropes[2];
    nt::Array<Entity> m_links;
    nt::u32 m_gears[3] = {}, m_winch = 0, m_door = 0, m_wall = 0, m_chandelier = 0, m_gearBlows = 0;
    nt::f32 m_turn = 0.0f, m_spin = 0.0f, m_ticks = 0.0f, m_lift = 0.0f, m_fallen = 0.0f;
    bool m_lampFalls = false;

    nt::u32 m_attacksSeen = 0, m_stepsHeard = 0, m_broken = 0, m_pieces = 0, m_all = 0;
    nt::f32 m_slow = 0.0f, m_won = 0.0f;
    bool m_slowMotion = false, m_oneBlow = false, m_bodies = false;
    // The unattended knight
    nt::u32 m_target = kNobody, m_aimed = kNobody; // walks to; what the next blow is meant for
    nt::f32 m_patience = 0.0f, m_rest = 0.0f;
    nt::input::Action *m_move = nullptr, *m_run = nullptr, *m_attack = nullptr, *m_heavy = nullptr, *m_thrust = nullptr, *m_dodge = nullptr, *m_again = nullptr;
};

} // namespace sandbox
