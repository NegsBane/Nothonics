#include <Nothonics/Core/Memory.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/UI/GlyphAtlas.h>

namespace nt::ui {

namespace {
constexpr u32 kFirstHeight = 256;
constexpr u32 kGap = 1; // between glyphs, for filtering
} // namespace

GlyphAtlas::GlyphAtlas() {
    m_height = kFirstHeight;
    m_pixels.resize(kWidth * m_height);
    zeroMemory(m_pixels.data(), m_pixels.size());
}

void GlyphAtlas::beginFrame() {
    if (!m_full) return;
    m_full = false;
    m_glyphs.clear();
    m_shelves.clear();
    m_top = 0;
    zeroMemory(m_pixels.data(), m_pixels.size());
    m_changedFirst = 0;
    m_changedEnd = m_height;
}

bool GlyphAtlas::place(u32 width, u32 height, u32& x, u32& y) {
    const u32 w = width + kGap, h = height + kGap;
    if (w > kWidth) return false;
    Shelf* best = nullptr;
    for (Shelf& shelf : m_shelves) {
        // Not too high for it, or low glyphs would fill the shelves for high ones
        if (shelf.height < h || shelf.height > h + h / 2 + 4 || kWidth - shelf.used < w) continue;
        if (!best || shelf.height < best->height) best = &shelf;
    }
    if (!best) {
        const u32 rows = (h + 3) & ~3u;
        while (m_top + rows > m_height) {
            if (m_height >= kMaxHeight) return false;
            const u32 old = m_pixels.size();
            m_height *= 2;
            m_pixels.resize(kWidth * m_height);
            zeroMemory(m_pixels.data() + old, m_pixels.size() - old);
        }
        best = &m_shelves.push({m_top, rows, 0});
        m_top += rows;
    }
    x = best->used;
    y = best->y;
    best->used += w;
    return true;
}

GlyphAtlas::Glyph GlyphAtlas::find(const Font& font, u32 glyph, f32 size, u32 fraction, bool distance) {
    const u32 steps = distance ? 0 : static_cast<u32>(clamp(size, 1.0f, kLargest) * 4.0f + 0.5f); // quarters of a pixel
    const u64 key = static_cast<u64>(font.serial()) << 40 | static_cast<u64>(glyph & 0xFFFF) << 16 | static_cast<u64>(steps) << 3 | (distance ? 4u : fraction & 3u);
    if (const Glyph* known = m_glyphs.find(key)) return *known;
    if (m_full) return {};
    Glyph result;
    if (font.outline(glyph, m_outline)) {
        if (distance) rasterizeGlyphDistance(m_outline, kDistanceSize, kDistanceRange, m_bitmap);
        else rasterizeGlyph(m_outline, static_cast<f32>(steps) * 0.25f, static_cast<f32>(fraction) / static_cast<f32>(kFractions), m_bitmap);
        u32 x = 0, y = 0;
        if (m_bitmap.width > 0) {
            if (!place(m_bitmap.width, m_bitmap.height, x, y)) {
                m_full = true;
                return {};
            }
            for (u32 row = 0; row < m_bitmap.height; ++row) {
                copyMemory(m_pixels.data() + (y + row) * kWidth + x, m_bitmap.pixels.data() + row * m_bitmap.width, m_bitmap.width);
            }
            m_changedFirst = min(m_changedFirst, y);
            m_changedEnd = max(m_changedEnd, y + m_bitmap.height);
            result = {static_cast<u16>(x), static_cast<u16>(y), static_cast<u16>(m_bitmap.width), static_cast<u16>(m_bitmap.height),
                      static_cast<i16>(m_bitmap.left), static_cast<i16>(m_bitmap.top)};
        }
    }
    m_glyphs.set(key, result);
    return result;
}

bool GlyphAtlas::takeChanges(u32& firstRow, u32& rowCount) {
    if (m_changedFirst >= m_changedEnd) return false;
    firstRow = m_changedFirst;
    rowCount = m_changedEnd - m_changedFirst;
    m_changedFirst = kMaxU32;
    m_changedEnd = 0;
    return true;
}

} // namespace nt::ui
