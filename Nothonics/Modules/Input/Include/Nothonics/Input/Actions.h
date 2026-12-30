#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Input/Controls.h>
#include <Nothonics/Math/Vector.h>

// Actions: what the game wants ("jump", "move", "aim"), fed by bindings to device controls.
//
//   InputContext& play = input.addContext("gameplay", 0);
//   Action& jump = play.addAction("jump", ActionType::Button);
//   jump.bind(Control::key(Key::Space));
//   jump.bind(Control::gamepadButton(GamepadButton::A));
//   Action& move = play.addAction("move", ActionType::Vector2);
//   move.bindComposite2D(Control::key(Key::W), Control::key(Key::S), Control::key(Key::A), Control::key(Key::D));
//   move.bindStick(Control::gamepadAxis(GamepadAxis::LeftX), Control::gamepadAxis(GamepadAxis::LeftY))
//       .process(Processor::radialDeadZone(0.2f));
//   ... each frame after input.update(): if (jump.pressed()) ...; Vec2 m = move.vector();
namespace nt::input {

enum class ActionType : u8 {
    Button,  // on/off (an analog control counts as on past the press threshold)
    Axis,    // one value
    Vector2, // two values
};

// A step applied to a binding's value, in order.
struct Processor {
    enum class Kind : u8 { DeadZone, RadialDeadZone, Scale, Invert, Curve, Clamp, Normalize };
    Kind kind;
    f32 a = 0;
    f32 b = 0;

    // |v| below `minimum` reads 0, above `maximum` 1, linear in between (sign kept).
    static constexpr Processor deadZone(f32 minimum, f32 maximum = 1.0f) { return {Kind::DeadZone, minimum, maximum}; }
    // For sticks: on the vector's length, so diagonals are not clipped.
    static constexpr Processor radialDeadZone(f32 minimum, f32 maximum = 1.0f) { return {Kind::RadialDeadZone, minimum, maximum}; }
    // Sensitivity: multiplies (x by a, y by b; b = 0 means use a).
    static constexpr Processor scale(f32 x, f32 y = 0.0f) { return {Kind::Scale, x, y}; }
    // Negates x (a != 0) and/or y (b != 0).
    static constexpr Processor invert(bool x = true, bool y = false) { return {Kind::Invert, x ? 1.0f : 0.0f, y ? 1.0f : 0.0f}; }
    // Response curve: sign(v) * |v|^exponent (> 1: finer control near the center).
    static constexpr Processor curve(f32 exponent) { return {Kind::Curve, exponent, 0}; }
    static constexpr Processor clamp(f32 minimum, f32 maximum) { return {Kind::Clamp, minimum, maximum}; }
    // Vectors longer than 1 are shortened to 1.
    static constexpr Processor normalize() { return {Kind::Normalize, 0, 0}; }
};

struct Binding {
    enum class Kind : u8 {
        Single,      // one control
        Composite1D, // controls: negative, positive
        Composite2D, // controls: up, down, left, right (normalized, so diagonals are not faster)
        Stick,       // controls: x axis, y axis
    };
    static constexpr u32 kMaxProcessors = 4;

    Kind kind = Kind::Single;
    Control controls[4];
    u8 controlCount = 1;
    Processor processors[kMaxProcessors];
    u8 processorCount = 0;
    u8 modifiers = 0; // platform::KeyModifier bits that must be held (Ctrl+S)

    // Builder: add a processor (up to kMaxProcessors).
    Binding& process(const Processor& processor) {
        if (processorCount < kMaxProcessors) processors[processorCount++] = processor;
        return *this;
    }
    Binding& requireModifiers(u8 keyModifiers) {
        modifiers = keyModifiers;
        return *this;
    }
};

class Action {
public:
    Action(StringView name, ActionType type) : m_name(name), m_type(type) {}

    Binding& bind(Control control);
    Binding& bindComposite1D(Control negative, Control positive);
    Binding& bindComposite2D(Control up, Control down, Control left, Control right);
    Binding& bindStick(Control x, Control y);
    Binding& binding(u32 index) { return m_bindings[index]; }
    const Binding& binding(u32 index) const { return m_bindings[index]; }
    u32 bindingCount() const { return m_bindings.size(); }
    void clearBindings() { m_bindings.clear(); }

    StringView name() const { return m_name; }
    ActionType type() const { return m_type; }

    // State, updated by InputSystem::update.
    bool down() const { return m_down; }
    bool pressed() const { return m_pressed; }   // went down this frame
    bool released() const { return m_released; } // went up this frame
    f32 value() const { return m_value; }        // Axis; Button: 0..1; Vector2: x
    Vec2 vector() const { return m_vector; }
    f32 heldSeconds() const { return m_held; }
    // The analog level at which a Button action counts as down.
    f32 pressThreshold = 0.5f;
    // What is held now was meant for something else: the action stays idle until it was let go once. For the click
    // that captures the mouse, and the key that closed a menu. Can be called from an event, before the update.
    void waitForRelease() { m_waits = true; }

    // Internal (InputSystem).
    void setState(f32 value, Vec2 vector, bool down, f64 deltaSeconds);
    void resetState();
    Array<Binding>& bindings() { return m_bindings; }

private:
    String m_name;
    ActionType m_type;
    Array<Binding> m_bindings;
    f32 m_value = 0;
    Vec2 m_vector{};
    bool m_down = false;
    bool m_pressed = false;
    bool m_released = false;
    bool m_waits = false;
    f32 m_held = 0;
};

// A set of actions that is active together (gameplay, menu, vehicle...). Contexts are layered by
// priority: higher ones are evaluated first, and the controls their active actions use are
// consumed (lower contexts see them as idle), unless consumesInput is off. A context with
// blocksLower hides all input from the contexts below it (a modal menu).
class InputContext {
public:
    InputContext(StringView name, i32 priority) : m_name(name), m_priority(priority) {}
    ~InputContext();
    InputContext(const InputContext&) = delete;
    InputContext& operator=(const InputContext&) = delete;

    Action& addAction(StringView name, ActionType type);
    Action* find(StringView name);
    u32 actionCount() const { return m_actions.size(); }
    Action& action(u32 index) { return *m_actions[index]; }

    StringView name() const { return m_name; }
    i32 priority() const { return m_priority; }
    bool enabled = true;
    bool consumesInput = true;
    bool blocksLower = false;

private:
    String m_name;
    i32 m_priority;
    Array<Action*> m_actions;
};

} // namespace nt::input
