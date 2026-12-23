#pragma once

#include <Nothonics/Gameplay/Cameras.h>
#include <Nothonics/Input/InputSystem.h>
#include <Nothonics/Runtime/Engine.h>

namespace sandbox {

// Flies through a 3D demo: W A S D to move, Q and E down and up, Shift faster, the mouse with its right
// button held to look around; gamepad sticks and triggers; two fingers to move, one to look. It does not go into the ground
// or through things.
class FreeCamera {
public:
    void initialize(nt::input::InputSystem& input);
    void place(nt::Vec3 position, nt::Vec3 target);
    void update(nt::runtime::Engine& engine, nt::f32 deltaSeconds); // real time: also while paused
    nt::Vec3 position() const { return m_camera.position; }
    void raiseTo(nt::f32 height) { m_camera.position.y = nt::max(m_camera.position.y, height); } // if it is lower

    nt::Transform transform() const { return m_camera.pose().transform(); }

    nt::f32 speed = 5.0f; // m/s

private:
    nt::input::Action* m_move = nullptr;
    nt::input::Action* m_rise = nullptr;
    nt::input::Action* m_look = nullptr;
    nt::input::Action* m_fast = nullptr;
    nt::gameplay::FreeCamera m_camera;
    nt::Vec2 m_lastTouch{};
    bool m_touching = false;
};

} // namespace sandbox
