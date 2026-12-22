#include "HidGamepad.h"

namespace nt::platform::internal {

namespace {
using enum GamepadButton;
constexpr GamepadButton kNone = Count; // not a button of the standard layout
// Triggers that are only buttons
constexpr u32 kLeftTriggerButton = 6, kRightTriggerButton = 7;

// Most pads: X A B Y, the shoulders, the triggers, then the small buttons. Sony's have the same order.
constexpr GamepadButton kCommon[] = {X, A, B, Y, LeftShoulder, RightShoulder, kNone, kNone, Back, Start, LeftStick, RightStick, Guide};
constexpr GamepadButton kNintendo[] = {A, B, X, Y, LeftShoulder, RightShoulder, kNone, kNone, Back, Start, LeftStick, RightStick, Guide};
static_assert(sizeof(kCommon) == sizeof(kNintendo));

// The hats and some sticks rest slightly off the middle: that is for applyRadialDeadZone.
f32 centered(f32 value) { return value * 2.0f - 1.0f; }
} // namespace

void translateHid(u16 vendor, const HidSample& sample, GamepadState& state) {
    const GamepadButton* const map = vendor == kVendorNintendo ? kNintendo : kCommon;
    state.buttons = 0;
    for (u32 i = 0; i < sizeof(kCommon) / sizeof(kCommon[0]); ++i) {
        if (((sample.buttons >> i) & 1u) && map[i] != kNone) state.buttons |= 1u << static_cast<u32>(map[i]);
    }
    if (sample.hat >= 0 && sample.hat < 8) {
        const auto press = [&](GamepadButton button) { state.buttons |= 1u << static_cast<u32>(button); };
        if (sample.hat == 7 || sample.hat <= 1) press(DPadUp);
        if (sample.hat >= 1 && sample.hat <= 3) press(DPadRight);
        if (sample.hat >= 3 && sample.hat <= 5) press(DPadDown);
        if (sample.hat >= 5) press(DPadLeft);
    }
    const auto has = [&](HidAxis axis) { return sample.has[static_cast<u32>(axis)]; };
    const auto stick = [&](HidAxis axis) { return has(axis) ? centered(sample.axis[static_cast<u32>(axis)]) : 0.0f; };
    const auto set = [&](GamepadAxis axis, f32 value) { state.axes[static_cast<u32>(axis)] = value; };
    set(GamepadAxis::LeftX, stick(HidAxis::X));
    set(GamepadAxis::LeftY, -stick(HidAxis::Y)); // HID counts down
    // The right stick is Z and Rz, with Rx and Ry for the triggers; or it is Rx and Ry.
    const bool classic = has(HidAxis::Z) && has(HidAxis::Rz);
    set(GamepadAxis::RightX, stick(classic ? HidAxis::Z : HidAxis::Rx));
    set(GamepadAxis::RightY, -stick(classic ? HidAxis::Rz : HidAxis::Ry));
    const bool analog = classic && has(HidAxis::Rx) && has(HidAxis::Ry);
    const auto trigger = [&](HidAxis axis, u32 button) { return analog ? sample.axis[static_cast<u32>(axis)] : static_cast<f32>((sample.buttons >> button) & 1u); };
    set(GamepadAxis::LeftTrigger, trigger(HidAxis::Rx, kLeftTriggerButton));
    set(GamepadAxis::RightTrigger, trigger(HidAxis::Ry, kRightTriggerButton));
}

} // namespace nt::platform::internal
