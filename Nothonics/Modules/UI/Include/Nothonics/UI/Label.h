#pragma once

#include <Nothonics/UI/DrawList.h>
#include <Nothonics/UI/Text.h>

// What games write over the picture, without a window around it.
namespace nt::ui {

// Text with a dark edge, so that it can be read on anything. size: of the letters, in pixels. at: the middle of the line,
// or its left or right end. Returns how wide it is.
f32 drawLabel(DrawList& list, const FontFamily& family, Vec2 at, f32 size, StringView text, Color color = {}, TextAlign align = TextAlign::Center);
// Lives: `left` of `all` hearts in a row. at: the middle of the first one.
void drawHearts(DrawList& list, Vec2 at, u32 left, u32 all, f32 scale = 1.0f);

} // namespace nt::ui
