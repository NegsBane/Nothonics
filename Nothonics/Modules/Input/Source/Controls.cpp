#include <Nothonics/Core/Number.h>
#include <Nothonics/Input/Controls.h>

namespace nt::input {
namespace {

// Key names without spaces, in platform::Key order (from Space on; letters and digits are generated).
const char* const kKeyNames[] = {
    "Space", "Enter", "Escape", "Tab", "Backspace", "Left", "Right", "Up", "Down",
    "LeftShift", "RightShift", "LeftControl", "RightControl", "LeftAlt", "RightAlt",
    "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12",
    "Insert", "Delete", "Home", "End", "PageUp", "PageDown", "CapsLock", "ScrollLock", "NumLock", "PrintScreen",
    "Pause", "Menu", "LeftSuper", "RightSuper", "Grave", "Minus", "Equals", "LeftBracket", "RightBracket",
    "Backslash", "Semicolon", "Apostrophe", "Comma", "Period", "Slash",
    "Numpad0", "Numpad1", "Numpad2", "Numpad3", "Numpad4", "Numpad5", "Numpad6", "Numpad7", "Numpad8", "Numpad9",
    "NumpadDecimal", "NumpadDivide", "NumpadMultiply", "NumpadSubtract", "NumpadAdd", "NumpadEnter",
};
static_assert(static_cast<u32>(platform::Key::Space) + sizeof(kKeyNames) / sizeof(kKeyNames[0]) ==
              static_cast<u32>(platform::Key::Count));

const char* const kMouseNames[] = {"Left", "Right", "Middle", "X1", "X2", "X", "Y", "DeltaX", "DeltaY", "Wheel", "WheelHorizontal"};
static_assert(sizeof(kMouseNames) / sizeof(kMouseNames[0]) == static_cast<u32>(MouseControl::Count));

const char* const kButtonNames[] = {"A", "B", "X", "Y", "LeftShoulder", "RightShoulder", "Back", "Start", "LeftStick",
                                    "RightStick", "DPadUp", "DPadDown", "DPadLeft", "DPadRight", "Guide"};
static_assert(sizeof(kButtonNames) / sizeof(kButtonNames[0]) == static_cast<u32>(platform::GamepadButton::Count));

const char* const kAxisNames[] = {"LeftX", "LeftY", "RightX", "RightY", "LeftTrigger", "RightTrigger"};
static_assert(sizeof(kAxisNames) / sizeof(kAxisNames[0]) == static_cast<u32>(platform::GamepadAxis::Count));

const char* const kTouchNames[] = {"Tap", "DoubleTap", "LongPress", "SwipeLeft", "SwipeRight", "SwipeUp", "SwipeDown",
                                   "PinchDelta", "RotateDelta", "PanX", "PanY", "TouchCount", "PrimaryX", "PrimaryY"};
static_assert(sizeof(kTouchNames) / sizeof(kTouchNames[0]) == static_cast<u32>(TouchControl::Count));

const char* const kVirtualParts[] = {"Button", "X", "Y"};

void appendKeyName(String& out, u16 code) {
    const u16 a = static_cast<u16>(platform::Key::A);
    const u16 zero = static_cast<u16>(platform::Key::Num0);
    const u16 space = static_cast<u16>(platform::Key::Space);
    if (code >= a && code < a + 26) {
        out.append(static_cast<char>('A' + (code - a)));
    } else if (code >= zero && code < zero + 10) {
        out.append("Num");
        out.append(static_cast<char>('0' + (code - zero)));
    } else if (code >= space && code < static_cast<u16>(platform::Key::Count)) {
        out.append(kKeyNames[code - space]);
    } else {
        out.append("Unknown");
    }
}

template <u32 N>
i32 indexOf(const char* const (&names)[N], StringView name) {
    for (u32 i = 0; i < N; ++i) {
        if (name == names[i]) return static_cast<i32>(i);
    }
    return -1;
}

} // namespace

bool Control::isButton() const {
    switch (device) {
    case Device::Keyboard: return true;
    case Device::Mouse: return code < static_cast<u16>(MouseControl::X);
    case Device::Gamepad: return code < kGamepadAxisBase;
    case Device::Touch: return code <= static_cast<u16>(TouchControl::SwipeDown);
    case Device::Virtual: return code == static_cast<u16>(VirtualPart::Button);
    case Device::None: return false;
    }
    return false;
}

String controlName(Control control) {
    String name;
    switch (control.device) {
    case Device::Keyboard:
        name.append("Keyboard/");
        appendKeyName(name, control.code);
        break;
    case Device::Mouse:
        name.append("Mouse/");
        name.append(control.code < static_cast<u16>(MouseControl::Count) ? kMouseNames[control.code] : "Unknown");
        break;
    case Device::Gamepad:
        name.append("Gamepad");
        if (control.index != kAnyGamepad) name.append(static_cast<char>('1' + control.index));
        name.append('/');
        if (control.code < kGamepadAxisBase) {
            name.append(control.code < static_cast<u16>(platform::GamepadButton::Count) ? kButtonNames[control.code] : "Unknown");
        } else {
            const u16 axis = control.code - kGamepadAxisBase;
            name.append(axis < static_cast<u16>(platform::GamepadAxis::Count) ? kAxisNames[axis] : "Unknown");
        }
        break;
    case Device::Touch:
        name.append("Touch/");
        name.append(control.code < static_cast<u16>(TouchControl::Count) ? kTouchNames[control.code] : "Unknown");
        break;
    case Device::Virtual:
        name.appendFormat("Virtual/%u/%s", control.index, control.code < 3 ? kVirtualParts[control.code] : "Unknown");
        break;
    case Device::None: name.append("None"); break;
    }
    return name;
}

Control parseControl(StringView name) {
    usize slash = 0;
    while (slash < name.size() && name[slash] != '/') ++slash;
    if (slash >= name.size()) return {};
    const StringView device = name.substr(0, slash);
    const StringView rest = name.substr(slash + 1);
    if (device == "Keyboard") {
        if (rest.size() == 1 && rest[0] >= 'A' && rest[0] <= 'Z') {
            return Control::key(static_cast<platform::Key>(static_cast<u16>(platform::Key::A) + (rest[0] - 'A')));
        }
        if (rest.size() == 4 && rest.substr(0, 3) == "Num" && rest[3] >= '0' && rest[3] <= '9') {
            return Control::key(static_cast<platform::Key>(static_cast<u16>(platform::Key::Num0) + (rest[3] - '0')));
        }
        const i32 index = indexOf(kKeyNames, rest);
        return index < 0 ? Control{} : Control::key(static_cast<platform::Key>(static_cast<u16>(platform::Key::Space) + index));
    }
    if (device == "Mouse") {
        const i32 index = indexOf(kMouseNames, rest);
        return index < 0 ? Control{} : Control::mouse(static_cast<MouseControl>(index));
    }
    if (device.size() >= 7 && device.substr(0, 7) == "Gamepad") {
        u8 gamepad = kAnyGamepad;
        if (device.size() == 8 && device[7] >= '1' && device[7] <= '4') gamepad = static_cast<u8>(device[7] - '1');
        else if (device.size() != 7) return {};
        const i32 button = indexOf(kButtonNames, rest);
        if (button >= 0) return Control::gamepadButton(static_cast<platform::GamepadButton>(button), gamepad);
        const i32 axis = indexOf(kAxisNames, rest);
        return axis < 0 ? Control{} : Control::gamepadAxis(static_cast<platform::GamepadAxis>(axis), gamepad);
    }
    if (device == "Touch") {
        const i32 index = indexOf(kTouchNames, rest);
        return index < 0 ? Control{} : Control::touch(static_cast<TouchControl>(index));
    }
    if (device == "Virtual") {
        usize second = 0;
        while (second < rest.size() && rest[second] != '/') ++second;
        u32 slot = 0;
        if (second >= rest.size() || !parseU32(rest.substr(0, second), slot) || slot > 255) return {};
        const i32 part = indexOf(kVirtualParts, rest.substr(second + 1));
        return part < 0 ? Control{} : Control::virtualControl(static_cast<u8>(slot), static_cast<VirtualPart>(part));
    }
    return {};
}

} // namespace nt::input
