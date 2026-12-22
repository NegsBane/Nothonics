#pragma once

#include <Nothonics/UI/DrawList.h>

namespace nt::ui {

// Sizes in units: pixels at 100% scale. See Context::setScale for larger displays.
struct Style {
    f32 fontSize = 15.0f;
    f32 headingSize = 20.0f;
    f32 windowPadding = 10.0f;
    Vec2 itemPadding{9.0f, 4.0f}; // around the text of buttons and fields
    f32 spacing = 6.0f;           // between items
    f32 indent = 18.0f;           // of the children in a tree
    f32 radius = 4.0f;            // of the corners of items
    f32 windowRadius = 7.0f;
    f32 borderWidth = 1.0f;
    f32 scrollbar = 9.0f;
    f32 shadow = 14.0f;
    f32 labelPart = 0.38f;        // of a field's width, for the label before it
    f32 tooltipDelay = 0.45f;     // seconds

    Color text = Color::hex(0xE6E8EE);
    Color textDim = Color::hex(0x9AA1B2);
    Color window = Color::hex(0x1B1E27, 244);
    Color title = Color::hex(0x272C3A, 250);
    Color titleActive = Color::hex(0x323A50, 250);
    Color popup = Color::hex(0x242835, 252);
    Color border = Color::hex(0x3D4458);
    Color item = Color::hex(0x323848);
    Color itemHot = Color::hex(0x3F475C);
    Color itemDown = Color::hex(0x4C5672);
    Color field = Color::hex(0x12141B);
    Color accent = Color::hex(0x4F8CFF);
    Color accentHot = Color::hex(0x6EA1FF);
    Color accentText = Color::hex(0xFFFFFF);
    Color selection = Color::hex(0x4F8CFF, 110);
    Color stripe = Color::hex(0x212530); // every other row of a table
    Color focus = Color::hex(0xFFC857);     // the frame around what the keyboard or gamepad acts on
    Color veil = Color::hex(0x05060A, 140); // over what a modal window blocks
    Color shadowColor = Color::hex(0x000000, 120);
    Color warning = Color::hex(0xFFC457);
    Color error = Color::hex(0xFF6B6B);

    static Style dark() { return {}; }
    static Style light();
    static Style highContrast();
    // With every size times `scale`.
    Style scaled(f32 scale) const;
};

} // namespace nt::ui
