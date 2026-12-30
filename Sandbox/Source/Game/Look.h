#pragma once

#include <Nothonics/UI/Context.h>

// The colors and the letters of the Sandbox's own screens: the start screen and the Gallery, so that they look alike.
namespace sandbox::look {

using nt::ui::Color;

inline constexpr Color kBright = Color::hex(0xECEEF5), kMuted = Color::hex(0x9AA1B5), kSoft = Color::hex(0xC3C8D6); // letters
inline constexpr Color kAccent = Color::hex(0xFFC45C), kAccentBright = Color::hex(0xFFD98A), kOnAccent = Color::hex(0x1B1E28);
inline constexpr Color kPanel = Color::hex(0x171A25), kEdge = Color::hex(0x2A3042); // a panel and its border
inline constexpr Color kChosen = Color::hex(0x323B58), kHover = Color::hex(0x222739), kBar = Color::hex(0x59627E);

inline nt::ui::TextStyle textStyle(nt::ui::Context& ui, nt::f32 size) {
    nt::ui::TextStyle style;
    style.family = ui.fontFamily();
    style.size = size;
    return style;
}

} // namespace sandbox::look
