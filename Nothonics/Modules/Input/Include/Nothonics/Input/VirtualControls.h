#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Math/Vector.h>
#include <Nothonics/Input/Controls.h>
#include <Nothonics/Platform/Event.h>

// Virtual on-screen controls for touch screens: joysticks and buttons placed in screen regions.
// A finger that starts inside a control belongs to it until lifted (and is hidden from gesture
// recognition). They are input devices like any other: bind actions to
// Control::virtualControl(slot, VirtualPart::X / Y / Button). Drawing them is the UI's job: read
// each control's geometry and state.
namespace nt::input {

enum class VirtualControlType : u8 { Joystick, Button };

struct VirtualControl {
    String name;
    VirtualControlType type = VirtualControlType::Button;
    // Joystick: the touch region (center, radius) and how far the knob travels.
    Vec2 center{};
    f32 radius = 100.0f;
    f32 knobTravel = 60.0f;
    bool floating = false; // the stick centers wherever the finger lands inside the region
    // Button: a rectangle.
    Vec2 minimum{};
    Vec2 maximum{};

    // State.
    bool active = false;
    u32 touchId = 0;
    Vec2 origin{}; // where the stick is centered right now
    Vec2 value{};  // joystick: -1..1 (y up positive); button: x = 1 while pressed
};

class VirtualControls {
public:
    // Return the slot to bind to.
    u8 addJoystick(StringView name, Vec2 center, f32 radius, f32 knobTravel, bool floating = false);
    u8 addButton(StringView name, Vec2 minimum, Vec2 maximum);
    VirtualControl& control(u8 slot) { return m_controls[slot]; }
    const VirtualControl& control(u8 slot) const { return m_controls[slot]; }
    u32 count() const { return m_controls.size(); }
    // The slot of a named control, or 0xFF.
    u8 find(StringView name) const;

    // Returns true if a control took the touch (so other consumers should ignore it).
    bool handleEvent(const platform::Event& event);
    f32 value(u8 slot, u16 part) const;
    // Lets the mouse's left button act as a finger (for testing touch layouts on desktop).
    bool mouseEmulatesTouch = false;
    void releaseAll();

private:
    bool touchBegin(u32 id, Vec2 position);
    bool touchMove(u32 id, Vec2 position);
    bool touchEnd(u32 id);

    Array<VirtualControl> m_controls;
    bool m_mouseDown = false;
};

} // namespace nt::input
