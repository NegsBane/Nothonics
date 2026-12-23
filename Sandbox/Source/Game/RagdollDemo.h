#pragma once

#include <Game/WorldDemo.h>

#include <Nothonics/Characters/LimpBody.h>
#include <Nothonics/Physics/Deformable.h>

namespace sandbox {

using namespace nt::characters;

// People who fall, limp or trying to stand, cloth that they fall onto, a flag in the wind, and things that are soft.
class RagdollDemo final : public WorldDemo {
public:
    RagdollDemo() : WorldDemo("Ragdoll") {}

private:
    bool build() override;
    void frame(nt::f32 dt) override;
    void step(nt::f32 dt) override;
    void widgets(nt::ui::Context& ui) override;
    void overlay(nt::ui::Context& ui) override { reticle(ui); }
    void clear() override;

    void buildCloth();
    void drop(nt::Vec3 feet, nt::Quat turned, nt::Vec3 velocity);

    PersonKit m_kits[2];
    nt::Array<nt::UniquePtr<LimpBody>> m_people;
    nt::physics::Deformable m_flag, m_net, m_curtain, m_jelly, m_pillow;
    nt::geometry::Mesh m_pillowMesh;
    nt::Array<nt::physics::SoftBinding> m_pillowBinding;
    nt::input::Action *m_drop = nullptr, *m_fire = nullptr, *m_blast = nullptr, *m_again = nullptr;
    nt::f32 m_strength = 0.0f, m_wind = 6.0f, m_waited = 0.0f;
    nt::u32 m_dropped = 0;
    bool m_rain = true, m_drawing = false;
};

} // namespace sandbox
