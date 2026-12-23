#pragma once

#include <Nothonics/Core/String.h>
#include <Nothonics/Core/StringView.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Math/Vector.h>
#include <Nothonics/Render/ShapeRenderer2D.h>

// A built-in 5x7 pixel font for debug text, menus and overlays, drawn with ShapeRenderer2D
// rectangles (no textures). Covers printable ASCII plus a few symbols: ² · — … ° ↑ ↓ ← →.
// Other characters draw as '?'. Text is UTF-8; '\n' starts a new line.
//
// Draw in a screen-space batch (ShapeRenderer2D::beginScreen): positions are pixels, y down.
// `scale` is the size of one font pixel in screen pixels (2 gives 10x14-pixel glyphs).
namespace nt::render {

inline constexpr u32 kGlyphWidth = 5;
inline constexpr u32 kGlyphHeight = 7;
inline constexpr u32 kGlyphAdvance = 6; // glyph width plus one pixel of spacing
inline constexpr u32 kLineAdvance = 10; // glyph height plus three pixels of spacing

// Draws text with its top-left corner at `position`. Returns the size of the drawn text.
Vec2 drawText(ShapeRenderer2D& shapes, Vec2 position, StringView text, f32 scale, LinearColor color);

// Size the text would occupy, in screen pixels.
Vec2 measureText(StringView text, f32 scale);

// The largest scale, from `least` to `scale`, with which the text is at most `width` pixels wide; whole numbers, which
// look best. `least` when even that is too wide: then wrapText helps.
f32 fitText(StringView text, f32 width, f32 scale, f32 least = 1.0f);

// The same text with line breaks at spaces, so that it is at most `width` pixels wide, if no word is wider. Where columns
// are set apart by several spaces, lines end there if they can.
String wrapText(StringView text, f32 width, f32 scale);

// The glyph of a code point: kGlyphHeight rows, kGlyphWidth bits each (the most significant of the
// low kGlyphWidth bits is the leftmost pixel). Unknown code points give '?'.
const u8* glyphRows(char32_t c);

} // namespace nt::render
