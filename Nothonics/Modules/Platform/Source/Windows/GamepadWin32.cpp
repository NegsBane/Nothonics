// Gamepads through XInput, loaded at run time (xinput1_4.dll ships with Windows 8 and later), and all others through
// raw input: the device describes its reports, and hid.dll takes them apart.

#include "Win32Common.h"

#include "../HidGamepad.h"
#include "../PlatformInternal.h"

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Format.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Platform/Gamepad.h>

#include <hidsdi.h>
#include <xinput.h>

namespace nt::platform {
namespace {

using XInputGetStateFn = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
using XInputSetStateFn = DWORD(WINAPI*)(DWORD, XINPUT_VIBRATION*);

struct XInput {
    bool loaded = false;
    XInputGetStateFn getState = nullptr;
    XInputSetStateFn setState = nullptr;
};

XInput& xinput() {
    static XInput api;
    if (!api.loaded) {
        api.loaded = true;
        HMODULE library = LoadLibraryW(L"xinput1_4.dll");
        if (!library) {
            library = LoadLibraryW(L"xinput9_1_0.dll");
        }
        if (library) {
            api.getState = reinterpret_cast<XInputGetStateFn>(reinterpret_cast<void*>(GetProcAddress(library, "XInputGetState")));
            api.setState = reinterpret_cast<XInputSetStateFn>(reinterpret_cast<void*>(GetProcAddress(library, "XInputSetState")));
        }
    }
    return api;
}

GamepadState g_states[kMaxGamepads];
i32 g_xinputSlot[XUSER_MAX_COUNT] = {-1, -1, -1, -1}; // where each XInput controller is in g_states

struct HidPad {
    HANDLE device = nullptr;
    u32 slot = 0;
    u16 vendor = 0;
    Array<u8> description; // PHIDP_PREPARSED_DATA
    HIDP_CAPS caps{};
    Array<HIDP_VALUE_CAPS> values;
    HANDLE file = INVALID_HANDLE_VALUE; // to make it rumble
    PHIDP_PREPARSED_DATA parsed() { return reinterpret_cast<PHIDP_PREPARSED_DATA>(description.data()); }
};
HidPad* g_hid[kMaxGamepads] = {};

i32 freeSlot() {
    for (u32 i = 0; i < kMaxGamepads; ++i) {
        if (!g_states[i].connected) return static_cast<i32>(i);
    }
    return -1;
}
// Polling an empty slot costs about a millisecond, so empty slots are rechecked every 2 seconds.
Instant g_lastEmptyScan{};
bool g_scannedOnce = false;

f32 thumb(SHORT value) { return value < 0 ? static_cast<f32>(value) / 32768.0f : static_cast<f32>(value) / 32767.0f; }

void translate(const XINPUT_GAMEPAD& pad, GamepadState& state) {
    struct Mapping {
        WORD xinput;
        GamepadButton button;
    };
    static const Mapping kButtons[] = {
        {XINPUT_GAMEPAD_A, GamepadButton::A},
        {XINPUT_GAMEPAD_B, GamepadButton::B},
        {XINPUT_GAMEPAD_X, GamepadButton::X},
        {XINPUT_GAMEPAD_Y, GamepadButton::Y},
        {XINPUT_GAMEPAD_LEFT_SHOULDER, GamepadButton::LeftShoulder},
        {XINPUT_GAMEPAD_RIGHT_SHOULDER, GamepadButton::RightShoulder},
        {XINPUT_GAMEPAD_BACK, GamepadButton::Back},
        {XINPUT_GAMEPAD_START, GamepadButton::Start},
        {XINPUT_GAMEPAD_LEFT_THUMB, GamepadButton::LeftStick},
        {XINPUT_GAMEPAD_RIGHT_THUMB, GamepadButton::RightStick},
        {XINPUT_GAMEPAD_DPAD_UP, GamepadButton::DPadUp},
        {XINPUT_GAMEPAD_DPAD_DOWN, GamepadButton::DPadDown},
        {XINPUT_GAMEPAD_DPAD_LEFT, GamepadButton::DPadLeft},
        {XINPUT_GAMEPAD_DPAD_RIGHT, GamepadButton::DPadRight},
    };
    state.buttons = 0;
    for (const Mapping& mapping : kButtons) {
        if (pad.wButtons & mapping.xinput) {
            state.buttons |= 1u << static_cast<u32>(mapping.button);
        }
    }
    state.axes[static_cast<u32>(GamepadAxis::LeftX)] = thumb(pad.sThumbLX);
    state.axes[static_cast<u32>(GamepadAxis::LeftY)] = thumb(pad.sThumbLY);
    state.axes[static_cast<u32>(GamepadAxis::RightX)] = thumb(pad.sThumbRX);
    state.axes[static_cast<u32>(GamepadAxis::RightY)] = thumb(pad.sThumbRY);
    state.axes[static_cast<u32>(GamepadAxis::LeftTrigger)] = static_cast<f32>(pad.bLeftTrigger) / 255.0f;
    state.axes[static_cast<u32>(GamepadAxis::RightTrigger)] = static_cast<f32>(pad.bRightTrigger) / 255.0f;
}

void pushConnection(u32 index, bool connected) {
    Event event{};
    event.type = connected ? EventType::GamepadConnected : EventType::GamepadDisconnected;
    event.gamepad = index;
    internal::pushDeviceEvent(event);
}

} // namespace

namespace internal {

void updateGamepads() {
    XInput& api = xinput();
    if (!api.getState) {
        return;
    }
    const bool scanEmpty = !g_scannedOnce || g_lastEmptyScan.elapsed().seconds() >= 2.0;
    if (scanEmpty) {
        g_lastEmptyScan = Instant::now();
        g_scannedOnce = true;
    }
    for (u32 i = 0; i < XUSER_MAX_COUNT; ++i) {
        i32& slot = g_xinputSlot[i];
        if (slot < 0 && !scanEmpty) {
            continue;
        }
        XINPUT_STATE xstate{};
        const bool connected = api.getState(i, &xstate) == ERROR_SUCCESS;
        if (connected) {
            if (slot < 0) {
                slot = freeSlot();
                if (slot < 0) continue;
                GamepadState& state = g_states[slot];
                state.connected = true;
                formatString(state.name, sizeof(state.name), "XInput controller %u", i + 1);
                pushConnection(static_cast<u32>(slot), true);
            }
            translate(xstate.Gamepad, g_states[slot]);
        } else if (slot >= 0) {
            g_states[slot] = GamepadState{};
            pushConnection(static_cast<u32>(slot), false);
            slot = -1;
        }
    }
}

void handleHidDevice(void* device, bool connected) {
    if (!connected) {
        for (HidPad*& pad : g_hid) {
            if (!pad || pad->device != device) continue;
            g_states[pad->slot] = GamepadState{};
            pushConnection(pad->slot, false);
            if (pad->file != INVALID_HANDLE_VALUE) CloseHandle(pad->file);
            deleteObject(heapAllocator(), pad);
            pad = nullptr;
        }
        return;
    }
    for (const HidPad* pad : g_hid) {
        if (pad && pad->device == device) return; // each window reports it
    }
    wchar_t path[512];
    UINT length = 512, size = 0;
    if (GetRawInputDeviceInfoW(device, RIDI_DEVICENAME, path, &length) == static_cast<UINT>(-1)) return;
    for (const wchar_t* c = path; *c; ++c) {
        if (c[0] == L'I' && c[1] == L'G' && c[2] == L'_') return; // XInput has it
    }
    const i32 slot = freeSlot();
    if (slot < 0 || GetRawInputDeviceInfoW(device, RIDI_PREPARSEDDATA, nullptr, &size) != 0 || size == 0) return;
    HidPad* pad = newObject<HidPad>(heapAllocator());
    pad->device = device;
    pad->slot = static_cast<u32>(slot);
    pad->description.resize(size);
    RID_DEVICE_INFO info{};
    info.cbSize = sizeof(info);
    UINT infoSize = sizeof(info);
    USHORT count = 0;
    if (GetRawInputDeviceInfoW(device, RIDI_PREPARSEDDATA, pad->description.data(), &size) == static_cast<UINT>(-1) ||
        GetRawInputDeviceInfoW(device, RIDI_DEVICEINFO, &info, &infoSize) == static_cast<UINT>(-1) || HidP_GetCaps(pad->parsed(), &pad->caps) != HIDP_STATUS_SUCCESS) {
        deleteObject(heapAllocator(), pad);
        return;
    }
    pad->vendor = static_cast<u16>(info.hid.dwVendorId);
    count = pad->caps.NumberInputValueCaps;
    pad->values.resize(count);
    if (count > 0) HidP_GetValueCaps(HidP_Input, pad->values.data(), &count, pad->parsed());
    pad->values.resize(count);
    GamepadState& state = g_states[slot];
    state = GamepadState{};
    state.connected = true;
    pad->file = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    wchar_t product[128] = {};
    String name;
    if (pad->file != INVALID_HANDLE_VALUE && HidD_GetProductString(pad->file, product, sizeof(product) - sizeof(wchar_t))) win32::appendWide(name, product);
    formatString(state.name, sizeof(state.name), "%s", name.empty() ? "Gamepad" : name.cStr());
    for (HidPad*& place : g_hid) {
        if (place) continue;
        place = pad;
        break;
    }
    pushConnection(pad->slot, true);
}

void handleHidInput(const void* rawInput) {
    const RAWINPUT& raw = *static_cast<const RAWINPUT*>(rawInput);
    HidPad* pad = nullptr;
    for (HidPad* p : g_hid) {
        if (p && p->device == raw.header.hDevice) pad = p;
    }
    if (!pad || raw.data.hid.dwCount == 0) return;
    // Only the newest report counts
    PCHAR report = reinterpret_cast<PCHAR>(const_cast<BYTE*>(raw.data.hid.bRawData)) + static_cast<usize>(raw.data.hid.dwSizeHid) * (raw.data.hid.dwCount - 1);
    const ULONG reportSize = raw.data.hid.dwSizeHid;
    HidSample sample;
    USAGE pressed[64];
    ULONG count = 64;
    if (HidP_GetUsages(HidP_Input, HID_USAGE_PAGE_BUTTON, 0, pressed, &count, pad->parsed(), report, reportSize) != HIDP_STATUS_SUCCESS) return; // a report about something else
    for (ULONG i = 0; i < count; ++i) {
        if (pressed[i] >= 1 && pressed[i] <= 32) sample.buttons |= 1u << (pressed[i] - 1);
    }
    for (const HIDP_VALUE_CAPS& caps : pad->values) {
        if (caps.UsagePage != HID_USAGE_PAGE_GENERIC) continue;
        const USAGE first = caps.IsRange ? caps.Range.UsageMin : caps.NotRange.Usage, last = caps.IsRange ? caps.Range.UsageMax : caps.NotRange.Usage;
        for (u32 usage = first; usage <= last; ++usage) {
            ULONG value = 0;
            if (HidP_GetUsageValue(HidP_Input, HID_USAGE_PAGE_GENERIC, 0, static_cast<USAGE>(usage), &value, pad->parsed(), report, reportSize) != HIDP_STATUS_SUCCESS) continue;
            const u32 bits = caps.BitSize < 32 ? caps.BitSize : 32;
            i64 low = caps.LogicalMin, high = caps.LogicalMax, now = value;
            if (low < 0 && bits < 32 && (value >> (bits - 1))) now -= 1ll << bits; // a negative number
            if (high <= low) high = low + (1ll << bits) - 1;                       // written as -1 in 16 bits
            if (usage == HID_USAGE_GENERIC_HATSWITCH) {
                sample.hat = now >= low && now <= high ? static_cast<i32>((now - low) * 8 / (high - low + 1)) : -1;
            } else if (usage >= HID_USAGE_GENERIC_X && usage <= HID_USAGE_GENERIC_RZ) {
                const u32 axis = usage - HID_USAGE_GENERIC_X; // X Y Z Rx Ry Rz, as in HidAxis
                sample.has[axis] = true;
                const f32 place = static_cast<f32>(now - low) / static_cast<f32>(high - low);
                sample.axis[axis] = place < 0.0f ? 0.0f : place > 1.0f ? 1.0f : place;
            }
        }
    }
    translateHid(pad->vendor, sample, g_states[pad->slot]);
}

} // namespace internal

bool gamepadState(u32 index, GamepadState& state) {
    if (index >= kMaxGamepads) {
        state = GamepadState{};
        return false;
    }
    state = g_states[index];
    return state.connected;
}

bool setGamepadRumble(u32 index, f32 lowFrequency, f32 highFrequency) {
    if (index >= kMaxGamepads || !g_states[index].connected) {
        return false;
    }
    auto toMotor = [](f32 value) {
        const f32 clamped = value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
        return static_cast<WORD>(clamped * 65535.0f);
    };
    for (const HidPad* pad : g_hid) {
        if (!pad || pad->slot != index) continue;
        // Sony's gamepads on a cable; through Bluetooth they need another protocol.
        const ULONG size = pad->caps.OutputReportByteLength;
        if (pad->vendor != internal::kVendorSony || pad->file == INVALID_HANDLE_VALUE || size < 32 || size > 64) return false;
        u8 report[64] = {};
        const u8 low = static_cast<u8>(toMotor(lowFrequency) >> 8), high = static_cast<u8>(toMotor(highFrequency) >> 8);
        if (size == 32) { // DualShock 4
            report[0] = 0x05;
            report[1] = 0x01;
            report[4] = high;
            report[5] = low;
        } else { // DualSense
            report[0] = 0x02;
            report[1] = 0x03;
            report[3] = high;
            report[4] = low;
        }
        return HidD_SetOutputReport(pad->file, report, size) != FALSE;
    }
    XInput& api = xinput();
    XINPUT_VIBRATION vibration{toMotor(lowFrequency), toMotor(highFrequency)};
    for (u32 i = 0; i < XUSER_MAX_COUNT; ++i) {
        if (g_xinputSlot[i] == static_cast<i32>(index)) return api.setState && api.setState(i, &vibration) == ERROR_SUCCESS;
    }
    return false;
}

} // namespace nt::platform
