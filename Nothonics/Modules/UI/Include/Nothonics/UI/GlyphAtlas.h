#pragma once

#include <Nothonics/Core/HashMap.h>
#include <Nothonics/UI/GlyphRaster.h>

namespace nt::ui {

// The glyphs in use, in one picture with one channel: each at the sizes it is drawn at, large ones as distances.
// When it is full and cannot grow, it starts over with the next frame, and text misses new glyphs until then.
class GlyphAtlas {
public:
    static constexpr u32 kWidth = 1024;
    static constexpr u32 kMaxHeight = 4096;
    static constexpr f32 kDistanceSize = 48.0f;  // pixels per em of glyphs kept as distances
    static constexpr f32 kDistanceRange = 6.0f;  // pixels from the edge to the ends of the scale
    static constexpr f32 kLargest = 72.0f;       // pixels per em up to which glyphs are kept at their size
    static constexpr u32 kFractions = 4;         // positions within a pixel

    struct Glyph {
        u16 x = 0, y = 0, width = 0, height = 0; // in the picture; no width: nothing to draw
        i16 left = 0, top = 0;                   // from the origin on the baseline, y down
    };

    GlyphAtlas();
    void beginFrame();
    // `size` in pixels per em. `fraction` (below kFractions) is for glyphs at their size.
    Glyph find(const Font& font, u32 glyph, f32 size, u32 fraction, bool distance);

    u32 height() const { return m_height; }
    const u8* pixels() const { return m_pixels.data(); }
    // The rows that changed since the last call. False if none did.
    bool takeChanges(u32& firstRow, u32& rowCount);
    u32 glyphCount() const { return m_glyphs.size(); }

private:
    struct Shelf {
        u32 y = 0, height = 0, used = 0;
    };
    bool place(u32 width, u32 height, u32& x, u32& y);

    HashMap<u64, Glyph> m_glyphs;
    Array<Shelf> m_shelves;
    Array<u8> m_pixels;
    u32 m_height = 0;
    u32 m_top = 0;         // of the free rows
    u32 m_changedFirst = kMaxU32, m_changedEnd = 0;
    bool m_full = false;
    GlyphOutline m_outline;
    GlyphBitmap m_bitmap;
};

} // namespace nt::ui
