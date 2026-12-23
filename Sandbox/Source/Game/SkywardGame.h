#pragma once

#include <Game/Person.h>
#include <Game/WorldDemo.h>

#include <Nothonics/Audio/Sound.h>
#include <Nothonics/Gameplay/Cameras.h>
#include <Nothonics/Render/Effects.h>

namespace sandbox {

// A small 3D game from the title to the end: three groups of floating islands. The portal at the end of each opens when
// all of its crystals are found; spiked balls roll around, and towers shoot at those who come near.
class SkywardGame final : public WorldDemo {
public:
    SkywardGame() : WorldDemo("Skyward") {}

private:
    enum class State : nt::u8 { Title, Playing, Paused, Dying, Cleared, Won, Over };
    enum class Way : nt::u8 { Jump, Bridge, Ferry }; // how to get to an island
    struct Plan {
        nt::f32 turn, gap, rise, radius; // from the island before: degrees, meters from rim to rim, meters up
        Way way;
        // c crystal, h crystal high up, r ball that rolls from side to side, R ball that goes around, s tower that shoots,
        // t tree, P portal
        const char* things;
    };
    struct Island {
        nt::Vec3 at;
        nt::f32 radius, heading;
        Way way; // to here
        nt::u32 ferry;
    };
    struct Crystal {
        Entity entity;
        nt::Vec3 at;
        nt::u32 island;
        bool taken = false;
    };
    struct Roller {
        Entity entity;
        nt::u32 island;
        bool around;
        nt::f32 phase;
        nt::Vec3 at{};
    };
    struct Tower {
        Entity eye;
        nt::Vec3 at;
        nt::f32 wait;
    };
    struct Shot {
        Entity entity;
        nt::Vec3 at, velocity;
        nt::f32 left;
    };
    struct Ferry {
        Entity entity;
        nt::Vec3 from, to;
        nt::f32 seconds;
    };

    bool build() override;
    void frame(nt::f32 dt) override;
    void step(nt::f32 dt) override;
    void follow(nt::f32 dt) override;
    void widgets(nt::ui::Context&) override {}
    void overlay(nt::ui::Context& ui) override;
    void clear() override;
    bool framed() const override { return false; }

    static nt::Span<const Plan> planOf(nt::u32 level);
    static constexpr nt::u32 kLevels = 3;
    void start(nt::u32 level);
    void leave();
    void addIsland(nt::u32 index, nt::f32 radius, nt::Vec3 at);
    void arrive(nt::u32 island); // stands there, unhurt for a moment
    void hurt();
    void setState(State state);
    void play(const nt::audio::Sound& sound, nt::f32 volume = 0.6f, nt::f32 pitch = 1.0f);
    nt::Vec3 bot(bool& jump); // plays by itself
    Entity keep(Entity entity) { return m_all.push(entity); }
    nt::Vec3 ferryAt(const Ferry& ferry, nt::f32 time) const;
    bool overIsland(nt::Vec3 at, nt::u32& island) const;

    PersonKit m_kit;
    Person m_person;
    nt::gameplay::FollowCamera m_follow;
    nt::render::EffectDesc m_sparkle, m_burst, m_swirl;
    nt::render::MeshId m_crystalMesh = {}, m_ballMesh = {}, m_portalMesh = {}, m_pine = {}, m_oak = {};
    nt::audio::Sound m_jumpSound, m_crystalSound, m_hurtSound, m_shotSound, m_openSound, m_winSound, m_music;

    // The level
    nt::Array<Entity> m_all;
    nt::Array<nt::UniquePtr<nt::physics::TriangleMeshData>> m_ground, m_groundBefore;
    nt::Array<Island> m_islands;
    nt::Array<Crystal> m_crystals;
    nt::Array<Roller> m_rollers;
    nt::Array<Tower> m_towers;
    nt::Array<Shot> m_shots;
    nt::Array<Ferry> m_ferries;
    Entity m_portal, m_portalLight;
    nt::Vec3 m_portalAt{};
    nt::u32 m_level = 0, m_taken = 0, m_here = 0; // here: the island where the player stood last
    bool m_open = false;

    nt::u32 m_lives = 3, m_hurts = 0;
    nt::f32 m_time = 0.0f, m_best = 0.0f, m_safe = 0.0f, m_wait = 0.0f, m_wanted = 1.0f, m_levelTime = 0.0f, m_stuck = 0.0f;
    State m_state = State::Title;
    bool m_crossing = false, m_leaping = false;
    nt::input::Action *m_move = nullptr, *m_jump = nullptr, *m_pause = nullptr;
};

} // namespace sandbox
