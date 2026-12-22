#pragma once

#include <Nothonics/Input/InputSystem.h>
#include <Nothonics/Math/Transform.h>

namespace sandbox {

// Flies through a 3D demo: W A S D to move, Q and E down and up, Shift faster, the mouse with its right
// button held to look around; gamepad sticks and triggers; two fingers to move, one to look.
class FreeCamera {
public:
    void initialize(nt::input::InputSystem& input);
    void place(nt::Vec3 position, nt::Vec3 target);
    void update(const nt::input::InputSystem& input, nt::f32 deltaSeconds); // real time: also while paused

    nt::Transform transform() const;

    nt::f32 speed = 5.0f; // m/s

private:
    nt::input::Action* m_move = nullptr;
    nt::input::Action* m_rise = nullptr;
    nt::input::Action* m_look = nullptr;
    nt::input::Action* m_fast = nullptr;
    nt::Vec3 m_position{};
    nt::Vec2 m_lastTouch{};
    bool m_touching = false;
    nt::f32 m_yaw = 0.0f; // radians; 0 looks along -z
    nt::f32 m_pitch = 0.0f;
};

} // namespace sandbox
