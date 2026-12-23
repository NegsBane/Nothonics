#pragma once

#include <Game/WorldDemo.h>

namespace sandbox {

// A playground for the physics: every kind of shape and joint, stacks to knock over, and rays that ask what is there. The
// mouse takes things and drags them along.
class PhysicsDemo final : public WorldDemo {
public:
    PhysicsDemo() : WorldDemo("Physics") {}

private:
    bool build() override;
    void frame(nt::f32 dt) override;
    void widgets(nt::ui::Context& ui) override;
    void overlay(nt::ui::Context& ui) override { reticle(ui); }

    void buildShapes();
    void buildJoints();
    void buildStack();
    void joint(Entity a, Entity b, nt::physics::JointDesc desc);

    nt::input::Action *m_fire = nullptr, *m_blast = nullptr, *m_again = nullptr;
    nt::Array<Entity> m_loose, m_stack;
    Entity m_motor;
    nt::u32 m_stackKind = 0;
    bool m_drawing = false, m_probe = false, m_slow = false;
    nt::f32 m_gravity = 9.81f;
};

} // namespace sandbox
