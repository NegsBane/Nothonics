#include <Nothonics/Input/VirtualControls.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::input {

namespace {
constexpr u32 kMouseTouchId = 0xFFFFFFF0u;
}

u8 VirtualControls::addJoystick(StringView name, Vec2 center, f32 radius, f32 knobTravel, bool floating) {
    VirtualControl control;
    control.name = String(name);
    control.type = VirtualControlType::Joystick;
    control.center = center;
    control.origin = center;
    control.radius = radius;
    control.knobTravel = knobTravel > 0 ? knobTravel : radius;
    control.floating = floating;
    m_controls.push(nt::move(control));
    return static_cast<u8>(m_controls.size() - 1);
}

u8 VirtualControls::addButton(StringView name, Vec2 minimum, Vec2 maximum) {
    VirtualControl control;
    control.name = String(name);
    control.type = VirtualControlType::Button;
    control.minimum = minimum;
    control.maximum = maximum;
    m_controls.push(nt::move(control));
    return static_cast<u8>(m_controls.size() - 1);
}

u8 VirtualControls::find(StringView name) const {
    for (u32 i = 0; i < m_controls.size(); ++i) {
        if (m_controls[i].name == name) return static_cast<u8>(i);
    }
    return 0xFF;
}

bool VirtualControls::touchBegin(u32 id, Vec2 position) {
    for (VirtualControl& control : m_controls) {
        if (control.active) continue;
        if (control.type == VirtualControlType::Joystick) {
            if (length(position - control.center) <= control.radius) {
                control.active = true;
                control.touchId = id;
                control.origin = control.floating ? position : control.center;
                touchMove(id, position);
                return true;
            }
        } else if (position.x >= control.minimum.x && position.x <= control.maximum.x && position.y >= control.minimum.y &&
                   position.y <= control.maximum.y) {
            control.active = true;
            control.touchId = id;
            control.value = {1, 0};
            return true;
        }
    }
    return false;
}

bool VirtualControls::touchMove(u32 id, Vec2 position) {
    for (VirtualControl& control : m_controls) {
        if (!control.active || control.touchId != id) continue;
        if (control.type == VirtualControlType::Joystick) {
            Vec2 offset = position - control.origin;
            const f32 distance = length(offset);
            if (distance > control.knobTravel) offset = offset * (control.knobTravel / distance);
            control.value = Vec2{offset.x, -offset.y} / control.knobTravel; // screen y down; value y up
        }
        return true;
    }
    return false;
}

bool VirtualControls::touchEnd(u32 id) {
    for (VirtualControl& control : m_controls) {
        if (!control.active || control.touchId != id) continue;
        control.active = false;
        control.value = {};
        control.origin = control.center;
        return true;
    }
    return false;
}

bool VirtualControls::handleEvent(const platform::Event& event) {
    using platform::EventType;
    switch (event.type) {
    case EventType::TouchBegin: return touchBegin(event.touch.id, {event.touch.x, event.touch.y});
    case EventType::TouchMove: return touchMove(event.touch.id, {event.touch.x, event.touch.y});
    case EventType::TouchEnd:
    case EventType::TouchCancel: return touchEnd(event.touch.id);
    case EventType::MouseButtonDown:
        if (mouseEmulatesTouch && event.mouseButton.button == platform::MouseButton::Left) {
            m_mouseDown = true;
            return touchBegin(kMouseTouchId, {static_cast<f32>(event.mouseButton.x), static_cast<f32>(event.mouseButton.y)});
        }
        return false;
    case EventType::MouseMove:
        if (mouseEmulatesTouch && m_mouseDown) {
            return touchMove(kMouseTouchId, {static_cast<f32>(event.mouseMove.x), static_cast<f32>(event.mouseMove.y)});
        }
        return false;
    case EventType::MouseButtonUp:
        if (mouseEmulatesTouch && m_mouseDown && event.mouseButton.button == platform::MouseButton::Left) {
            m_mouseDown = false;
            return touchEnd(kMouseTouchId);
        }
        return false;
    default: return false;
    }
}

f32 VirtualControls::value(u8 slot, u16 part) const {
    if (slot >= m_controls.size()) return 0.0f;
    const VirtualControl& control = m_controls[slot];
    switch (static_cast<VirtualPart>(part)) {
    case VirtualPart::Button: return control.active ? 1.0f : 0.0f;
    case VirtualPart::X: return control.value.x;
    case VirtualPart::Y: return control.value.y;
    }
    return 0.0f;
}

void VirtualControls::releaseAll() {
    for (VirtualControl& control : m_controls) {
        control.active = false;
        control.value = {};
        control.origin = control.center;
    }
    m_mouseDown = false;
}

} // namespace nt::input
