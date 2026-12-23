#pragma once

#include <Nothonics/Gameplay/Cameras.h>
#include <Nothonics/Input/InputSystem.h>
#include <Nothonics/Runtime/Engine.h>

namespace nt::runtime {

// A gameplay::FreeCamera with keys, for looking around in a world while a game is made: W A S D to move, Q and E down and up,
// Shift faster, the mouse with its right button held to look around; gamepad sticks and triggers; two fingers to move, one to
// look. It does not go into the ground or through things.
class FlyCamera {
public:
    void initialize(input::InputSystem& input); // adds the context "camera"
    void place(Vec3 position, Vec3 target);
    void update(Engine& engine, f32 deltaSeconds); // real time: also while paused
    Vec3 position() const { return m_camera.position; }
    void raiseTo(f32 height) { m_camera.position.y = max(m_camera.position.y, height); } // if it is lower

    Transform transform() const { return m_camera.pose().transform(); }

    f32 speed = 5.0f; // m/s

private:
    input::Action* m_move = nullptr;
    input::Action* m_rise = nullptr;
    input::Action* m_look = nullptr;
    input::Action* m_fast = nullptr;
    gameplay::FreeCamera m_camera;
    Vec2 m_lastTouch{};
    bool m_touching = false;
};

} // namespace nt::runtime
