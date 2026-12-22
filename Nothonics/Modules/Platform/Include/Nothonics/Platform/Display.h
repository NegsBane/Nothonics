#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Platform/Window.h>

namespace nt::platform {

struct DisplayMode {
    u32 width = 0;
    u32 height = 0;
    u32 refreshRate = 0; // per second; 0: unknown
    friend constexpr bool operator==(const DisplayMode&, const DisplayMode&) = default;
};

struct Display {
    char name[64] = {};
    bool primary = false;
    i32 x = 0, y = 0; // on the desktop that all displays share, in pixels
    DisplayMode mode; // the current one
    i32 workX = 0, workY = 0; // without the taskbar
    u32 workWidth = 0, workHeight = 0;
    f32 dpiScale = 1.0f;
};

// The connected displays, the primary one first. A DisplaysChanged event tells when to ask again.
// The Web: only the one that the page is on.
void displays(Array<Display>& result);
// Every size and refresh rate that a display offers, largest first.
void displayModes(u32 display, Array<DisplayMode>& modes);
u32 windowDisplay(const Window* window);
// Centers the window on a display, or covers that display if the window is fullscreen.
void moveWindowToDisplay(Window* window, u32 display);

} // namespace nt::platform
