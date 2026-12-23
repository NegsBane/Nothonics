#pragma once

#include <Game/Person.h>
#include <Game/WorldDemo.h>

#include <Nothonics/Animation/Actions.h>
#include <Nothonics/Animation/BlendSpace.h>
#include <Nothonics/Animation/IK.h>
#include <Nothonics/Animation/StateMachine.h>

namespace sandbox {

// How poses come about: mixed from clips, chosen by a state machine, with gestures on top, and bent so that feet, hands
// and eyes are where they should be.
class AnimationDemo final : public WorldDemo {
public:
    AnimationDemo() : WorldDemo("Animation") {}

private:
    bool build() override;
    void frame(nt::f32 dt) override;
    void widgets(nt::ui::Context& ui) override;
    void overlay(nt::ui::Context& ui) override;

    void makeClips();
    void makeGraph();
    Entity figure(nt::Vec3 at, const nt::animation::Clip* clip);
    void drawBones(Entity figure);
    static void bend(nt::ecs::World& world, Entity entity, const nt::animation::Skeleton& skeleton, nt::Span<nt::Transform> local, void* user);

    PersonKit m_kit;
    nt::animation::KeyframeClip m_idle, m_walk, m_run, m_back, m_left, m_right, m_jump, m_wave, m_bow;
    nt::animation::BlendSpace m_space;
    nt::animation::AnimationGraph m_graph;
    nt::animation::JointMask m_upper;
    nt::animation::Action m_waving, m_bowing;
    nt::u32 m_forwards = 0, m_sideways = 0, m_jumps = 0;
    nt::animation::FootPlacement m_feet;
    Entity m_clipFigure, m_blendFigure, m_reachFigure, m_ball, m_steps[2];
    nt::Vec3 m_target{};
    nt::physics::ConvexHullData m_pedestal;
    nt::f32 m_hands[2] = {0.0f, 1.0f}; // how much the left and the right one hold the ball
    nt::u32 m_holding = 1;
    nt::f32 m_speed = 1.6f, m_across = 0.0f, m_reach = 1.0f, m_tempo = 1.0f, m_lastJump = 0.0f;
    nt::u32 m_clip = 1;
    bool m_bones = true, m_auto = true, m_ground = true;
    nt::input::Action* m_jumpKey = nullptr;
};

} // namespace sandbox
