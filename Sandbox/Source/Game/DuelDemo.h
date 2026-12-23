#pragma once

#include <Game/Fighter.h>
#include <Game/WorldDemo.h>

#include <Nothonics/Animation/RagdollBinding.h>
#include <Nothonics/Audio/Sound.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Gameplay/Cameras.h>
#include <Nothonics/Physics/Deformable.h>
#include <Nothonics/Render/Effects.h>

namespace sandbox {

// Two fighters with swords and shields. Blades really have to touch: a shield, the other blade, or one of the 14 parts of
// a body, each with a hit box around its bones. Nothing passes through anything.
class DuelDemo final : public WorldDemo {
public:
    DuelDemo() : WorldDemo("Duel") {}

private:
    enum class State : nt::u8 { Ready, Fight, Down, Won };

    // A computer that fights: looks, waits as long as people do, then decides.
    struct Brain {
        nt::Pcg32 random{1};
        nt::u32 seen = 0;           // attacks of the other that were noticed
        nt::f32 react = 0.0f;       // seconds until it does what it wants
        enum class Plan : nt::u8 { None, Block, Dodge } plan = Plan::None;
        nt::f32 hold = 0.0f;        // how long the shield stays up
        nt::f32 rest = 1.0f;        // until the next attack
        nt::u32 combo = 0, done = 0; // attacks that are still to follow; own ones so far
        nt::f32 circle = 1.0f, turn = 0.0f; // to which side, and until when
        nt::f32 aim = 0.0f;
        nt::Vec3 dodge{};
    };
    // Somebody who has lost
    struct Fallen {
        DuelDemo* demo;
        nt::physics::Ragdoll ragdoll;
        nt::Array<nt::physics::Pose> before; // one step ago
        Entity body, sword, shield;
        explicit Fallen(DuelDemo& owner) : demo(&owner), ragdoll(owner.physics()) {}
    };
    struct Note { // words where something happened
        nt::Vec3 at;
        nt::String text;
        nt::ui::Color color;
        nt::f32 age = 0.0f, size = 34.0f;
    };

    bool build() override;
    void frame(nt::f32 dt) override;
    void step(nt::f32 dt) override;
    void follow(nt::f32 dt) override;
    void widgets(nt::ui::Context& ui) override;
    void overlay(nt::ui::Context& ui) override;
    void clear() override;

    void buildArena();
    void describeEffects();
    void newRound();
    Command player(nt::f32 dt);
    Command think(nt::u32 who, nt::f32 dt);
    void resolve(Fighter& by, Fighter& to, const Contact& contact);
    void fall(nt::u32 who, nt::Vec3 push);
    static void posed(nt::ecs::World& world, Entity entity, const nt::animation::Skeleton& skeleton, nt::Span<nt::Transform> local, void* user);
    void note(nt::Vec3 at, nt::StringView text, nt::ui::Color color, nt::f32 size = 34.0f);
    void playAt(nt::Vec3 at, const nt::audio::Sound& sound, nt::f32 volume, nt::f32 pitch = 1.0f);
    void drawHitBoxes(const Fighter& fighter);
    void bars(nt::ui::Context& ui, nt::u32 who);
    bool stands(nt::u32 who) const { return m_fighters[who].act() != Fighter::Act::Fallen; }

    PersonKit m_kits[2];
    Fighter::Gear m_gear;
    nt::render::MaterialId m_colors[2] = {};
    Fighter m_fighters[2]; // 0: the player
    Brain m_brains[2];
    nt::UniquePtr<Fallen> m_fallen;
    nt::Array<nt::physics::RagdollBone> m_bones;
    nt::Array<nt::physics::Pose> m_rest;
    nt::Array<nt::u32> m_joints;
    nt::animation::RagdollBinding m_binding;
    nt::physics::Deformable m_banners[4];
    nt::gameplay::FollowCamera m_follow;
    nt::render::EffectDesc m_sparks, m_blow, m_dust, m_flame;
    nt::audio::Sound m_clang[3], m_knock, m_whoosh[2], m_thud, m_steps[2], m_parry;
    nt::Array<nt::Vec3> m_fires;
    nt::Array<Entity> m_lights;
    nt::Array<Note> m_notes;

    State m_state = State::Ready;
    nt::f32 m_wait = 0.0f, m_slow = 0.0f, m_kick = 0.0f, m_untouched = 1.0f;
    nt::u32 m_wins[2] = {}, m_round = 0, m_stepsHeard[2] = {}, m_swings[2] = {};
    nt::u32 m_skill = 1;
    bool m_hitBoxes = false, m_slowMotion = false, m_watch = false, m_keeps = true;
    nt::u32 m_blocks = 0, m_parries = 0, m_hits = 0, m_clashes = 0, m_partHits[kBodyParts] = {}; // for the log
    nt::input::Action *m_move = nullptr, *m_run = nullptr, *m_attack = nullptr, *m_thrust = nullptr, *m_block = nullptr, *m_dodge = nullptr, *m_boxes = nullptr, *m_again = nullptr, *m_keep = nullptr;
};

} // namespace sandbox
