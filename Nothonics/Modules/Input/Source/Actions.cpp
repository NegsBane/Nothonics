#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Input/Actions.h>

namespace nt::input {

Binding& Action::bind(Control control) {
    Binding binding;
    binding.kind = Binding::Kind::Single;
    binding.controls[0] = control;
    binding.controlCount = 1;
    m_bindings.push(binding);
    return m_bindings.back();
}

Binding& Action::bindComposite1D(Control negative, Control positive) {
    Binding binding;
    binding.kind = Binding::Kind::Composite1D;
    binding.controls[0] = negative;
    binding.controls[1] = positive;
    binding.controlCount = 2;
    m_bindings.push(binding);
    return m_bindings.back();
}

Binding& Action::bindComposite2D(Control up, Control down, Control left, Control right) {
    Binding binding;
    binding.kind = Binding::Kind::Composite2D;
    binding.controls[0] = up;
    binding.controls[1] = down;
    binding.controls[2] = left;
    binding.controls[3] = right;
    binding.controlCount = 4;
    m_bindings.push(binding);
    return m_bindings.back();
}

Binding& Action::bindStick(Control x, Control y) {
    Binding binding;
    binding.kind = Binding::Kind::Stick;
    binding.controls[0] = x;
    binding.controls[1] = y;
    binding.controlCount = 2;
    m_bindings.push(binding);
    return m_bindings.back();
}

void Action::setState(f32 value, Vec2 vector, bool down, f64 deltaSeconds) {
    if (m_waits) {
        m_waits = down;
        value = 0, vector = {}, down = false;
    }
    m_pressed = down && !m_down;
    m_released = !down && m_down;
    m_held = down ? (m_pressed ? 0.0f : m_held + static_cast<f32>(deltaSeconds)) : 0.0f;
    m_down = down;
    m_value = value;
    m_vector = vector;
}

void Action::resetState() {
    m_released = m_down;
    m_waits = false;
    m_pressed = false;
    m_down = false;
    m_value = 0;
    m_vector = {};
    m_held = 0;
}

InputContext::~InputContext() {
    for (Action* action : m_actions) deleteObject(heapAllocator(), action);
}

Action& InputContext::addAction(StringView name, ActionType type) {
    Action* action = newObject<Action>(heapAllocator(), name, type);
    m_actions.push(action);
    return *action;
}

Action* InputContext::find(StringView name) {
    for (Action* action : m_actions) {
        if (action->name() == name) return action;
    }
    return nullptr;
}

} // namespace nt::input
