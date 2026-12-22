#pragma once

#include <Nothonics/UI/Font.h>

// Turns glyph outlines into pictures: coverage for text at its real size, and signed distances for text that is
// scaled, rotated or large.
namespace nt::ui {

struct GlyphBitmap {
    u32 width = 0, height = 0;
    i32 left = 0, top = 0; // of the first pixel, from the origin on the baseline; y down
    Array<u8> pixels;      // rows from the top
};

// Coverage in 0..255. `offset`: a fraction of a pixel to the right.
void rasterizeGlyph(const GlyphOutline& outline, f32 pixelsPerEm, f32 offset, GlyphBitmap& out);

// The distance to the edge: 128 on it, 255 `range` pixels inside, 0 as far outside.
void rasterizeGlyphDistance(const GlyphOutline& outline, f32 pixelsPerEm, f32 range, GlyphBitmap& out);

} // namespace nt::ui
