#pragma once

#include <Nothonics/UI/Font.h>

// The built-in font: letters as strokes of one width, drawn for Nothonics.
namespace nt::ui::builtin {

inline constexpr f32 kUnit = 1.0f / 22.0f; // the grid that the letters are drawn on, in em
inline constexpr f32 kStrokeRadius = 0.85f * kUnit;
inline constexpr FontMetrics kMetrics{20.0f * kUnit, 6.0f * kUnit, 0.0f};

u32 glyph(char32_t codepoint); // 0: none
u32 glyphCount();
f32 advance(u32 glyph);
void outline(u32 glyph, GlyphOutline& out);

} // namespace nt::ui::builtin
