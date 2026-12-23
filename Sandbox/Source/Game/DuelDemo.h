#pragma once

#include <Game/WorldDemo.h>

#include <Nothonics/Characters/LimpBody.h>
#include <Nothonics/Characters/Melee.h>
#include <Nothonics/Gameplay/Cameras.h>
#include <Nothonics/Physics/Deformable.h>

namespace sandbox {

using namespace nt::characters;

// Two fighters with swords and shields. Blades really have to touch: a shield, the other blade, or one of the 14 parts of
// a body, each with a hit box around its bones. Nothing passes through anything.
class DuelDemo final : public WorldDemo {
public:
    DuelDemo() : WorldDemo("Duel") {}

private:
    enum class State : nt::u8 { Ready, Fight, Down, Won };

    bool build() override;
    void frame(nt::f32 dt) override;
    void step(nt::f32 dt) override;
    void follow(nt::f32 dt) override;
    void widgets(nt::ui::Context& ui) override;
    void overlay(nt::ui::Context& ui) override;
    void clear() override;

    void buildArena();
    void newRound();
    Command player();
    void resolve(Fighter& by, Fighter& to, const Contact& contact);
    void note(nt::Vec3 at, nt::StringView text, nt::ui::Color color, nt::f32 size = 34.0f);
    void bars(nt::ui::Context& ui, nt::u32 who);
    bool stands(nt::u32 who) const { return m_fighters[who].act() != Fighter::Act::Fallen; }

    PersonKit m_kits[2];
    Fighter::Gear m_gear;
    nt::render::MaterialId m_colors[2] = {};
    Fighter m_fighters[2]; // 0: the player
    FighterMind m_minds[2];
    FighterSounds m_noises[2];
    FallenFighter m_fallen;
    nt::physics::Deformable m_banners[4];
    nt::gameplay::FollowCamera m_follow;
    nt::render::EffectDesc m_sparks, m_blow, m_dust, m_flame;
    nt::audio::Sound m_clang[3], m_knock, m_whoosh[2], m_thud, m_steps[2], m_parry;
    nt::Array<nt::Vec3> m_fires;

    State m_state = State::Ready;
    nt::f32 m_wait = 0.0f, m_slow = 0.0f, m_kick = 0.0f, m_untouched = 1.0f;
    nt::u32 m_wins[2] = {}, m_round = 0;
    nt::u32 m_skill = 1;
    bool m_hitBoxes = false, m_slowMotion = false, m_watch = false, m_keeps = true, m_overHeads = false;
    nt::u32 m_blocks = 0, m_parries = 0, m_hits = 0, m_clashes = 0, m_partHits[kBodyParts] = {}; // for the log
    nt::input::Action *m_move = nullptr, *m_run = nullptr, *m_attack = nullptr, *m_thrust = nullptr, *m_block = nullptr, *m_dodge = nullptr, *m_boxes = nullptr, *m_again = nullptr, *m_keep = nullptr;
};

} // namespace sandbox
