#pragma once

// The mark in the middle of the screen that shows where a shot or a look goes. Bright with a dark edge, so that it can be
// seen on anything. The fields are for the settings menu of a game.
//
//   crosshair.spread = weapon.spread;                        // the lines move apart
//   crosshair.draw(ui.background(), screen * 0.5f, scale);   // under the windows

#include <Nothonics/UI/DrawList.h>

namespace nt::ui {

struct Crosshair {
    // In units: pixels at 100% scale.
    f32 length = 8.0f;  // of each of the four lines. 0: none
    f32 gap = 5.0f;     // between the middle and the lines
    f32 width = 2.0f;   // of the lines
    f32 dot = 1.5f;     // the radius of the one in the middle. 0: none
    f32 edge = 1.0f;    // of the dark edge. 0: none
    f32 spread = 0.0f;  // added to the gap
    Color color;        // white
    Color edgeColor = Color::hex(0x000000, 170);

    void draw(DrawList& list, Vec2 center, f32 scale = 1.0f) const;
};

} // namespace nt::ui
