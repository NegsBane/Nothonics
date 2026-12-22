#pragma once

#include <Nothonics/Core/Types.h>

// Gamepads in the standard layout (Xbox-style: A at the bottom). On Windows through XInput, and through
// HID for those that it does not know (PlayStation, Switch and others); the Gamepad API on the Web. Read the state once per frame after pumpEvents(); connections and disconnections
// also arrive as GamepadConnected / GamepadDisconnected device events.
namespace nt::platform {

inline constexpr u32 kMaxGamepads = 4;

enum class GamepadButton : u8 {
    A, // bottom face button (Cross)
    B, // right (Circle)
    X, // left (Square)
    Y, // top (Triangle)
    LeftShoulder,
    RightShoulder,
    Back, // View / Select / Share
    Start, // Menu / Options
    LeftStick,
    RightStick,
    DPadUp,
    DPadDown,
    DPadLeft,
    DPadRight,
    Guide, // the logo button (not reported by XInput)
    Count,
};

enum class GamepadAxis : u8 {
    LeftX,  // -1 left .. +1 right
    LeftY,  // -1 down .. +1 up
    RightX,
    RightY,
    LeftTrigger,  // 0 .. 1
    RightTrigger, // 0 .. 1
    Count,
};

struct GamepadState {
    bool connected = false;
    char name[64] = {};
    u32 buttons = 0; // bit per GamepadButton
    f32 axes[static_cast<u32>(GamepadAxis::Count)] = {};

    bool pressed(GamepadButton button) const { return (buttons >> static_cast<u32>(button)) & 1u; }
    f32 axis(GamepadAxis which) const { return axes[static_cast<u32>(which)]; }
};

// Returns false (and a disconnected state) for an empty slot.
bool gamepadState(u32 index, GamepadState& state);
// Vibration strength 0..1 for the low-frequency (left, heavy) and high-frequency (right, light)
// motors, until changed. Returns false if the gamepad cannot rumble.
bool setGamepadRumble(u32 index, f32 lowFrequency, f32 highFrequency);

// Rescales a stick so that the circle of radius `deadZone` reads as zero and the rest stays
// continuous up to 1 (sticks rarely rest exactly at the center).
void applyRadialDeadZone(f32& x, f32& y, f32 deadZone = 0.15f);

} // namespace nt::platform
