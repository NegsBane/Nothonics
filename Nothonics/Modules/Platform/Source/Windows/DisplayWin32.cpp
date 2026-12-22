#include "Win32Common.h"

#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/Display.h>
#include <Nothonics/Platform/Locale.h>

#include <shellscalingapi.h>

namespace nt::platform {
namespace {

struct Found {
    HMONITOR handle;
    MONITORINFOEXW info;
};

void find(Array<Found>& monitors) {
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR monitor, HDC, LPRECT, LPARAM user) -> BOOL {
        auto& list = *reinterpret_cast<Array<Found>*>(user);
        Found found{monitor, {}};
        found.info.cbSize = sizeof(found.info);
        if (GetMonitorInfoW(monitor, &found.info)) {
            list.push(found);
            if ((found.info.dwFlags & MONITORINFOF_PRIMARY) && list.size() > 1) nt::swap(list[0], list.back());
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&monitors));
}

// The name on the case ("DELL U2720Q") for a device name ("\\.\DISPLAY1").
bool caseName(const wchar_t* device, char (&name)[64]) {
    UINT32 pathCount = 0, modeCount = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) != ERROR_SUCCESS) return false;
    Array<DISPLAYCONFIG_PATH_INFO> paths;
    Array<DISPLAYCONFIG_MODE_INFO> modes;
    paths.resize(pathCount);
    modes.resize(modeCount);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(), &modeCount, modes.data(), nullptr) != ERROR_SUCCESS) return false;
    for (u32 i = 0; i < pathCount; ++i) {
        DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
        source.header = {DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof(source), paths[i].sourceInfo.adapterId, paths[i].sourceInfo.id};
        if (DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS || lstrcmpW(source.viewGdiDeviceName, device) != 0) continue;
        DISPLAYCONFIG_TARGET_DEVICE_NAME target{};
        target.header = {DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof(target), paths[i].targetInfo.adapterId, paths[i].targetInfo.id};
        if (DisplayConfigGetDeviceInfo(&target.header) != ERROR_SUCCESS || target.monitorFriendlyDeviceName[0] == L'\0') return false;
        String text;
        win32::appendWide(text, target.monitorFriendlyDeviceName);
        formatString(name, sizeof(name), "%s", text.cStr());
        return true;
    }
    return false;
}

DisplayMode modeOf(const DEVMODEW& mode) {
    return {mode.dmPelsWidth, mode.dmPelsHeight, mode.dmDisplayFrequency > 1 ? mode.dmDisplayFrequency : 0}; // 0 and 1: the default
}

} // namespace

void displays(Array<Display>& result) {
    result.clear();
    Array<Found> monitors;
    find(monitors);
    for (const Found& found : monitors) {
        Display display;
        const RECT area = found.info.rcMonitor, work = found.info.rcWork;
        if (!caseName(found.info.szDevice, display.name)) formatString(display.name, sizeof(display.name), "Display %u", result.size() + 1);
        display.primary = (found.info.dwFlags & MONITORINFOF_PRIMARY) != 0;
        display.x = area.left;
        display.y = area.top;
        display.mode = {static_cast<u32>(area.right - area.left), static_cast<u32>(area.bottom - area.top), 0};
        DEVMODEW mode{};
        mode.dmSize = sizeof(mode);
        if (EnumDisplaySettingsW(found.info.szDevice, ENUM_CURRENT_SETTINGS, &mode)) display.mode.refreshRate = modeOf(mode).refreshRate;
        display.workX = work.left;
        display.workY = work.top;
        display.workWidth = static_cast<u32>(work.right - work.left);
        display.workHeight = static_cast<u32>(work.bottom - work.top);
        UINT dpiX = USER_DEFAULT_SCREEN_DPI, dpiY = dpiX;
        if (SUCCEEDED(GetDpiForMonitor(found.handle, MDT_EFFECTIVE_DPI, &dpiX, &dpiY))) display.dpiScale = static_cast<f32>(dpiX) / USER_DEFAULT_SCREEN_DPI;
        result.push(display);
    }
}

void displayModes(u32 display, Array<DisplayMode>& modes) {
    modes.clear();
    Array<Found> monitors;
    find(monitors);
    if (display >= monitors.size()) return;
    DEVMODEW mode{};
    mode.dmSize = sizeof(mode);
    for (DWORD i = 0; EnumDisplaySettingsW(monitors[display].info.szDevice, i, &mode); ++i) {
        const DisplayMode found = modeOf(mode);
        bool known = mode.dmBitsPerPel < 32;
        for (const DisplayMode& m : modes) known |= m == found;
        if (!known) modes.push(found);
    }
    sort(modes.span(), [](const DisplayMode& a, const DisplayMode& b) {
        const u64 sizeA = static_cast<u64>(a.width) * a.height, sizeB = static_cast<u64>(b.width) * b.height;
        return sizeA != sizeB ? sizeA > sizeB : a.width != b.width ? a.width > b.width : a.refreshRate > b.refreshRate;
    });
}

u32 windowDisplay(const Window* window) {
    const HMONITOR handle = MonitorFromWindow(static_cast<HWND>(windowNativeHandles(window).window), MONITOR_DEFAULTTONEAREST);
    Array<Found> monitors;
    find(monitors);
    for (u32 i = 0; i < monitors.size(); ++i) {
        if (monitors[i].handle == handle) return i;
    }
    return 0;
}

void moveWindowToDisplay(Window* window, u32 display) {
    Array<Found> monitors;
    find(monitors);
    if (display >= monitors.size()) return;
    const HWND hwnd = static_cast<HWND>(windowNativeHandles(window).window);
    const bool cover = windowMode(window) == WindowMode::Fullscreen;
    const RECT area = cover ? monitors[display].info.rcMonitor : monitors[display].info.rcWork;
    if (cover) {
        SetWindowPos(hwnd, nullptr, area.left, area.top, area.right - area.left, area.bottom - area.top, SWP_NOZORDER | SWP_NOACTIVATE);
        return;
    }
    // The size may change with the display's scale: center it afterwards.
    SetWindowPos(hwnd, nullptr, area.left, area.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    RECT rect;
    GetWindowRect(hwnd, &rect);
    const LONG width = rect.right - rect.left, height = rect.bottom - rect.top;
    const LONG x = area.left + max(area.right - area.left - width, 0L) / 2, y = area.top + max(area.bottom - area.top - height, 0L) / 2;
    SetWindowPos(hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

// --- Locale ----------------------------------------------------------------------------------

const Locale& systemLocale() {
    static const Locale locale = [] {
        Locale l;
        wchar_t text[LOCALE_NAME_MAX_LENGTH];
        const auto get = [&](LCTYPE type) { return GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, type, text, LOCALE_NAME_MAX_LENGTH) > 0; };
        if (get(LOCALE_SISO639LANGNAME)) win32::appendWide(l.language, text);
        if (get(LOCALE_SISO3166CTRYNAME)) win32::appendWide(l.region, text);
        if (get(LOCALE_SDECIMAL) && text[0] < 128) l.decimalSeparator = static_cast<char>(text[0]);
        if (get(LOCALE_IMEASURE)) l.metric = text[0] == L'0';
        if (get(LOCALE_ITIME)) l.clock24 = text[0] == L'1';
        if (get(LOCALE_IFIRSTDAYOFWEEK)) l.firstWeekday = static_cast<u32>(text[0] - L'0' + 1) % 7; // Windows counts from Monday
        return l;
    }();
    return locale;
}

void preferredLanguages(Array<String>& tags) {
    tags.clear();
    ULONG count = 0, length = 0;
    Array<wchar_t> names;
    if (GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, nullptr, &length)) {
        names.resize(length);
        if (GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, names.data(), &length)) {
            for (const wchar_t* name = names.data(); *name; name += lstrlenW(name) + 1) {
                String tag;
                win32::appendWide(tag, name);
                tags.push(nt::move(tag));
            }
        }
    }
    if (tags.empty()) tags.push(String(systemLocale().language));
}

} // namespace nt::platform
