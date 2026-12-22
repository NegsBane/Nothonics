#include "PlatformInternal.h"

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/Gamepad.h>
#include <Nothonics/Platform/Window.h>

namespace nt::platform {

const char* keyName(Key key) {
    static const char* const kNames[] = {
        "Unknown",
        "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U", "V",
        "W", "X", "Y", "Z",
        "0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
        "Space", "Enter", "Escape", "Tab", "Backspace",
        "Left", "Right", "Up", "Down",
        "Left Shift", "Right Shift", "Left Ctrl", "Right Ctrl", "Left Alt", "Right Alt",
        "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12",
        "Insert", "Delete", "Home", "End", "Page Up", "Page Down",
        "Caps Lock", "Scroll Lock", "Num Lock", "Print Screen", "Pause", "Menu",
        "Left Super", "Right Super",
        "`", "-", "=", "[", "]", "\\", ";", "'", ",", ".", "/",
        "Numpad 0", "Numpad 1", "Numpad 2", "Numpad 3", "Numpad 4", "Numpad 5", "Numpad 6", "Numpad 7", "Numpad 8",
        "Numpad 9", "Numpad .", "Numpad /", "Numpad *", "Numpad -", "Numpad +", "Numpad Enter",
    };
    static_assert(sizeof(kNames) / sizeof(kNames[0]) == static_cast<u32>(Key::Count));
    const u32 index = static_cast<u32>(key);
    return index < static_cast<u32>(Key::Count) ? kNames[index] : "Unknown";
}

void applyRadialDeadZone(f32& x, f32& y, f32 deadZone) {
    const f32 magnitude = sqrt(x * x + y * y);
    if (magnitude <= deadZone) {
        x = 0.0f;
        y = 0.0f;
        return;
    }
    const f32 scaled = min((magnitude - deadZone) / (1.0f - deadZone), 1.0f);
    x = x / magnitude * scaled;
    y = y / magnitude * scaled;
}

namespace {
constexpr u32 kDeviceEventCapacity = 64;
Event g_deviceEvents[kDeviceEventCapacity];
u32 g_deviceHead = 0;
u32 g_deviceCount = 0;
} // namespace

bool pollDeviceEvent(Event& event) {
    if (g_deviceCount == 0) {
        return false;
    }
    event = g_deviceEvents[g_deviceHead];
    g_deviceHead = (g_deviceHead + 1) % kDeviceEventCapacity;
    --g_deviceCount;
    return true;
}

namespace internal {

void pushDeviceEvent(const Event& event) {
    if (g_deviceCount < kDeviceEventCapacity) {
        g_deviceEvents[(g_deviceHead + g_deviceCount) % kDeviceEventCapacity] = event;
        ++g_deviceCount;
    }
}

Event makeTextEvent(Window* window, u32 codepoint) {
    Event event{};
    event.type = EventType::TextInput;
    event.window = window;
    event.text.codepoint = codepoint;
    char* out = event.text.utf8;
    if (codepoint < 0x80) {
        out[0] = static_cast<char>(codepoint);
        out[1] = '\0';
    } else if (codepoint < 0x800) {
        out[0] = static_cast<char>(0xC0 | (codepoint >> 6));
        out[1] = static_cast<char>(0x80 | (codepoint & 0x3F));
        out[2] = '\0';
    } else if (codepoint < 0x10000) {
        out[0] = static_cast<char>(0xE0 | (codepoint >> 12));
        out[1] = static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F));
        out[2] = static_cast<char>(0x80 | (codepoint & 0x3F));
        out[3] = '\0';
    } else {
        out[0] = static_cast<char>(0xF0 | (codepoint >> 18));
        out[1] = static_cast<char>(0x80 | ((codepoint >> 12) & 0x3F));
        out[2] = static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F));
        out[3] = static_cast<char>(0x80 | (codepoint & 0x3F));
        out[4] = '\0';
    }
    return event;
}

} // namespace internal
} // namespace nt::platform
