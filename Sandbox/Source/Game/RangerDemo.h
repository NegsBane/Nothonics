#pragma once

#include <Game/WorldDemo.h>

#include <Nothonics/Core/Random.h>
#include <Nothonics/Gameplay/Cameras.h>
#include <Nothonics/Packs/Medieval/Kit.h>
#include <Nothonics/Packs/Medieval/Ranger.h>
#include <Nothonics/Physics/Shape.h>
#include <Nothonics/Render/Foliage.h>
#include <Nothonics/Runtime/Model.h>
#include <Nothonics/Terrain/Heightfield.h>
#include <Nothonics/Terrain/Materials.h>

namespace sandbox {

// A ranger with a bow in a clearing of an old forest: targets that stand, swing and slide along, and things to shoot to pieces.
class RangerDemo final : public WorldDemo {
public:
    RangerDemo() : WorldDemo("Ranger") {}

private:
    bool build() override;
    bool loading() const override { return !m_person.exists(); } // until the model is here, or cannot come
    void frame(nt::f32 dt) override;
    void step(nt::f32 dt) override;
    void follow(nt::f32 dt) override;
    void widgets(nt::ui::Context& ui) override;
    void overlay(nt::ui::Context& ui) override;
    void clear() override;

    void buildLand();
    void plant();
    void buildRange();
    void newGame();
    bool enter(); // the ranger, when the model has loaded
    nt::Vec3 aimed(); // what is under the middle of the screen
    nt::characters::ArrowEnd met(const nt::characters::ArrowHit& hit);
    nt::f32 landAt(nt::f32 x, nt::f32 z) const { return m_field.sample(x, z); }

    struct Mark {
        Entity entity;
        nt::Vec3 home{};
        nt::f32 slides = 0.0f; // meters to each side
    };

    // The land
    nt::terrain::Heightfield m_field;
    nt::physics::ConvexHullData m_logs[2], m_rocks[9]; // as solid as they look
    nt::terrain::SplatMap m_splat;
    nt::Array<nt::terrain::MaterialLayer> m_layers;
    nt::render::FoliageRenderer m_grass;
    nt::packs::medieval::MedievalKit m_medieval;
    nt::packs::medieval::StrawTarget m_targets;

    // The ranger
    nt::asset::AssetHandle<nt::runtime::Model> m_model;
    nt::packs::medieval::Ranger m_ranger;
    nt::packs::medieval::RangerBow m_bow;
    nt::characters::Person m_person;
    nt::characters::Archer m_archer;
    nt::characters::Arrows m_arrows;
    nt::audio::Sound m_steps[2], m_bell;
    nt::render::EffectDesc m_straw, m_dirt;

    nt::Array<Mark> m_marks;
    nt::Array<Entity> m_things;
    nt::gameplay::FollowCamera m_follow;
    nt::gameplay::CameraShake m_shake;
    nt::input::Action *m_move = nullptr, *m_run = nullptr, *m_jump = nullptr, *m_draw = nullptr, *m_aim = nullptr, *m_crouch = nullptr, *m_again = nullptr;
    nt::Pcg32 m_random{5};
    nt::Vec3 m_target{};
    nt::u32 m_score = 0, m_hits = 0, m_best = 0;
    nt::f32 m_zoom = 0.0f, m_time = 0.0f, m_walked = 0.0f, m_flash = 0.0f, m_stride = 0.0f;
    bool m_wantsJump = false, m_failed = false;
};

} // namespace sandbox
