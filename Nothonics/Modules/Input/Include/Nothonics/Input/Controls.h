#pragma once

#include <Nothonics/Core/String.h>
#include <Nothonics/Core/StringView.h>
#include <Nothonics/Platform/Event.h>
#include <Nothonics/Platform/Gamepad.h>

// Controls: every input the game can bind to, addressed the same way whatever the device.
// A control reads as a number: buttons 0 or 1; sticks and triggers -1..1 or 0..1; mouse position in
// pixels; mouse motion in device counts; gestures as per-frame amounts.
//
// Controls have stable text names for saved bindings and menus: "Keyboard/W", "Mouse/Left",
// "Mouse/DeltaX", "Gamepad/A" (any gamepad), "Gamepad2/LeftX" (the second), "Touch/SwipeLeft",
// "Virtual/Stick/X".
namespace nt::input {

enum class Device : u8 { None, Keyboard, Mouse, Gamepad, Touch, Virtual };

enum class MouseControl : u16 {
    Left,
    Right,
    Middle,
    X1,
    X2,
    X,      // position, framebuffer pixels
    Y,
    DeltaX, // raw motion this frame (device counts; positive right)
    DeltaY, // positive down
    Wheel,  // notches this frame (positive away from the user)
    WheelHorizontal,
    Count,
};

// Gamepad buttons use their GamepadButton value; axes start here.
inline constexpr u16 kGamepadAxisBase = 32;

enum class TouchControl : u16 {
    Tap,         // 1 on the frame a tap ends
    DoubleTap,
    LongPress,   // 1 on the frame a press becomes long
    SwipeLeft,   // 1 on the frame a swipe ends
    SwipeRight,
    SwipeUp,
    SwipeDown,
    PinchDelta,  // two-finger scale change this frame (0.1 = 10% wider)
    RotateDelta, // two-finger rotation this frame, radians (counter-clockwise positive)
    PanX,        // two-finger movement this frame, pixels
    PanY,
    TouchCount,  // fingers down
    PrimaryX,    // first finger position
    PrimaryY,
    Count,
};

// Virtual (on-screen) controls: index = the control's slot, code = which value.
enum class VirtualPart : u16 { Button, X, Y };

inline constexpr u8 kAnyGamepad = 0xFF;

struct Control {
    Device device = Device::None;
    u16 code = 0;
    u8 index = 0; // gamepad (kAnyGamepad: any) or virtual control slot

    static constexpr Control key(platform::Key key) { return {Device::Keyboard, static_cast<u16>(key), 0}; }
    static constexpr Control mouse(MouseControl control) { return {Device::Mouse, static_cast<u16>(control), 0}; }
    static constexpr Control gamepadButton(platform::GamepadButton button, u8 gamepad = kAnyGamepad) {
        return {Device::Gamepad, static_cast<u16>(button), gamepad};
    }
    static constexpr Control gamepadAxis(platform::GamepadAxis axis, u8 gamepad = kAnyGamepad) {
        return {Device::Gamepad, static_cast<u16>(kGamepadAxisBase + static_cast<u16>(axis)), gamepad};
    }
    static constexpr Control touch(TouchControl control) { return {Device::Touch, static_cast<u16>(control), 0}; }
    static constexpr Control virtualControl(u8 slot, VirtualPart part) { return {Device::Virtual, static_cast<u16>(part), slot}; }

    constexpr bool valid() const { return device != Device::None; }
    // True for on/off controls (keys, buttons, taps), false for analog ones.
    bool isButton() const;
    constexpr u32 key32() const { return (static_cast<u32>(device) << 24) | (static_cast<u32>(index) << 16) | code; }
    friend constexpr bool operator==(Control, Control) = default;
};

// "Keyboard/W", "Gamepad2/LeftX"... (virtual controls need the system to name them: "Virtual/3/X").
String controlName(Control control);
// Parses a name from controlName. Returns an invalid control if it is not recognized.
Control parseControl(StringView name);

} // namespace nt::input
