#pragma once

#include <Nothonics/Platform/Gamepad.h>

// Gamepads that describe themselves (HID), in the order of buttons and axes that their makers chose.
namespace nt::platform::internal {

enum class HidAxis : u8 { X, Y, Z, Rx, Ry, Rz, Count };

struct HidSample {
    u32 buttons = 0; // bit 0: the button that HID calls 1
    i32 hat = -1;    // 0 up, 2 right, 4 down, 6 left; -1: released
    bool has[static_cast<u32>(HidAxis::Count)] = {};
    f32 axis[static_cast<u32>(HidAxis::Count)] = {}; // 0..1
};

inline constexpr u16 kVendorSony = 0x054C, kVendorNintendo = 0x057E;

void translateHid(u16 vendor, const HidSample& sample, GamepadState& state);

} // namespace nt::platform::internal
