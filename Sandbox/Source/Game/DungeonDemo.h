#pragma once

#include <Game/WorldDemo.h>

#include <Nothonics/Characters/Melee.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/ECS/World.h>
#include <Nothonics/Gameplay/Cameras.h>
#include <Nothonics/Packs/Medieval/Kit.h>

namespace sandbox {

using namespace nt::characters;
using nt::packs::medieval::Kind;

// A knight in a dungeon where nearly everything can be smashed. Things lose parts with every blow, and go to pieces after a
// few. Some hold others: a winch the chandelier, and gears the gate. What a blow does is the engine's (Runtime/Smashing.h), the
// things are from the Medieval pack; here is the place, its mechanism, and what is written.
class DungeonDemo final : public WorldDemo {
public:
    DungeonDemo() : WorldDemo("Dungeon") {}

private:
    struct Thing {
        Kind kind;
        Entity entity;
        nt::Vec3 home; // where it was put
        nt::u32 room = 0;
        nt::f32 skipped = 0.0f;  // the unattended knight cannot get there: not now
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
    void newGame();
    nt::u32 place(Kind kind, nt::Vec3 at, nt::f32 yaw = 0.0f, nt::Aabb anchors = nt::Aabb::empty());
    Entity slab(nt::Vec3 low, nt::Vec3 high, nt::render::MaterialId material, nt::f32 repeats, bool solid = true, nt::Vec3 up = {0, 1, 0});
    void hearSmashes();
    void ruined(nt::u32 index, nt::Vec3 at); // nothing is left of it: what comes of that
    void mechanism(nt::f32 dt);
    nt::runtime::Smashable& smashable(nt::u32 thing) { return *world().getMut<nt::runtime::Smashable>(m_things[thing].entity); }
    bool gone(nt::u32 thing) { return smashable(thing).ruined; }
    Command player();
    Command wander(nt::f32 dt); // nobody plays
    static nt::u32 roomOf(nt::Vec3 at);
    void note(nt::Vec3 at, nt::StringView text);
    nt::f32 vary() { return 0.92f + 0.16f * m_random.nextFloat(); }

    PersonKit m_kit;
    nt::packs::medieval::MedievalKit m_medieval;
    Fighter::Gear m_gear;
    nt::render::MaterialId m_colors = 0, m_walls = 0, m_floor = 0;
    Fighter m_knight;
    SmashingBlade m_blade;
    FighterSounds m_noises;
    nt::gameplay::FollowCamera m_follow;
    nt::gameplay::CameraShake m_shake;
    nt::render::EffectDesc m_glitter;
    nt::audio::Sound m_coins, m_whoosh[2], m_thud, m_steps[2], m_tick;

    nt::Array<Thing> m_things;
    nt::Array<Entity> m_loose;    // besides the things: flames, ropes, what else goes when it starts again
    nt::ecs::EventCursor<nt::runtime::SmashEvent> m_smashes;
    nt::Pcg32 m_random{7};

    // The gate and what moves it
    Gate m_gate = Gate::Shut;
    Entity m_bars, m_weight, m_flames[nt::packs::medieval::kCandles], m_ropes[2];
    nt::Array<Entity> m_links;
    nt::u32 m_gears[3] = {}, m_winch = 0, m_door = 0, m_wall = 0, m_chandelier = 0;
    nt::f32 m_turn = 0.0f, m_spin = 0.0f, m_ticks = 0.0f, m_lift = 0.0f, m_fallen = 0.0f;
    bool m_lampFalls = false;

    nt::u32 m_broken = 0, m_all = 0;
    nt::f32 m_slow = 0.0f, m_won = 0.0f;
    bool m_slowMotion = false, m_oneBlow = false, m_bodies = false;
    // The unattended knight
    nt::u32 m_target = kNobody;
    nt::f32 m_patience = 0.0f, m_rest = 0.0f;
    nt::input::Action *m_move = nullptr, *m_run = nullptr, *m_attack = nullptr, *m_heavy = nullptr, *m_thrust = nullptr, *m_dodge = nullptr, *m_again = nullptr;
};

} // namespace sandbox
