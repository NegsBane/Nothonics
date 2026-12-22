#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Math/Vector.h>

// Fonts: TrueType and OpenType files (.ttf, .otf, .ttc) and a built-in one that needs no file. Everything is in em units: multiply by
// the font size. y points up, 0 is the baseline.
namespace nt::ui {

// The shape of a glyph.
struct GlyphOutline {
    struct Segment {
        Vec2 from, control, to; // a quadratic curve; a line has its control point in the middle
        bool line = false;
    };
    Array<Segment> segments; // closed contours to fill, or the center lines of strokes
    f32 strokeRadius = 0.0f; // of strokes; 0: contours
    Vec2 min, max;           // bounds, with the strokes' width

    void clear();
    void addLine(Vec2 from, Vec2 to);
    void addCurve(Vec2 from, Vec2 control, Vec2 to);
    void updateBounds();
};

struct FontMetrics {
    f32 ascent = 0.8f;
    f32 descent = 0.2f; // positive
    f32 lineGap = 0.0f;
    f32 lineHeight() const { return ascent + descent + lineGap; }
};

// While characters become glyphs: see Font::shape.
struct ShapedGlyph {
    u32 glyph = 0;
    char32_t codepoint = 0;
    u32 character = 0; // which one; the first of a ligature. Glyphs with the same one are a cluster
    Vec2 offset;       // from the left end of its cluster, on the baseline
    f32 advance = 0.0f; // of the whole cluster, in its first glyph
    // For the work in between
    u32 base = 0;
    u8 forms = 0, kind = 0, part = 0;
    bool mark = false, substituted = false;
};
struct FontFeatureUse {
    u16 lookup = 0;
    u8 stage = 0, forms = 0;
    bool ligature = false;
};
u32 scriptOf(char32_t c); // its OpenType tag, 0 for characters of all scripts

// Only for one thread at a time: lookups fill caches.
class Font {
public:
    // Latin letters with accents, digits, punctuation, common symbols and arrows. Weight: 1 regular, about 1.6 bold.
    void loadBuiltin(f32 weight = 1.0f);
    // Keeps the data. `face`: in a collection (.ttc). False if it is not a TrueType or OpenType font, or damaged.
    bool load(Array<u8> data, u32 face = 0);
    bool loaded() const { return m_glyphCount > 0; }

    // 0 if the font does not have the character. Glyph 0 is the box shown for those.
    u32 glyph(char32_t codepoint) const;
    u32 glyphCount() const { return m_glyphCount; }
    f32 advance(u32 glyph) const;
    // To add between two glyphs, usually negative.
    f32 kerning(u32 left, u32 right) const;
    // Characters of one script and direction, in reading order and with the glyphs of glyph(), become the glyphs to
    // draw: ligatures, joined letters, marks at their places, kerning. Marks have the character of what they are on.
    void shape(Array<ShapedGlyph>& run, u32 script, bool rightToLeft, bool ligatures = true) const;
    bool hasLigatures() const; // for Latin letters
    // False if the glyph is empty (a space) or damaged.
    bool outline(u32 glyph, GlyphOutline& out) const;
    const FontMetrics& metrics() const { return m_metrics; }
    StringView name() const { return m_name; }
    u32 serial() const { return m_serial; } // changes with every load

private:
    friend struct Shaper;
    friend struct FontSubsetter;
    friend bool makeFontSubset(const Font& font, Span<const char32_t> characters, Array<u8>& out);
    using FeatureUse = FontFeatureUse;
    struct ShapePlan {
        u32 script = 0;
        Array<FeatureUse> substitutions, positions;
        bool ligatures = false;
    };
    struct Table {
        u32 offset = 0, size = 0;
    };
    struct CffIndex { // a list of byte strings
        u32 count = 0, offsetSize = 0, offsets = 0, data = 0, end = 0;
    };
    struct CffPart { // CJK fonts have several
        f32 scale = 0.0f;
        CffIndex locals;
    };
    struct PairTable {
        u32 offset = 0; // in the file
        u32 lookup = 0;
    };
    u8 byteAt(u32 offset) const { return offset < m_data.size() ? m_data[offset] : 0; }
    u16 u16At(u32 offset) const;
    i16 i16At(u32 offset) const { return static_cast<i16>(u16At(offset)); }
    u32 u32At(u32 offset) const;
    Table findTable(u32 faceOffset, const char* tag) const;
    u32 lookUpGlyph(char32_t codepoint) const;
    f32 lookUpKerning(u32 left, u32 right) const;
    u32 coverageIndex(u32 table, u32 glyph) const;
    u32 glyphClass(u32 table, u32 glyph) const;
    void readPairPositions(Table gpos);
    void readName(Table name);
    void readFeatures(Table table, u32 script, bool positions, Array<FeatureUse>& out) const;
    const ShapePlan& planFor(u32 script) const;
    // PostScript outlines (Cff.cpp)
    bool loadCff(Table table);
    CffIndex cffIndex(u32 offset) const;
    u32 cffOffset(const CffIndex& index, u32 entry) const;
    bool cffEntry(const CffIndex& index, u32 entry, u32& begin, u32& end) const;
    u32 cffDictionary(u32 begin, u32 end, u32 wanted, Span<f64> out) const;
    u32 cffPartOf(u32 glyph) const;
    bool cffGlyph(u32 glyph, GlyphOutline& out) const;
    bool addGlyph(u32 glyph, Vec2 xAxis, Vec2 yAxis, Vec2 offset, u32 depth, u32& budget, GlyphOutline& out) const;

    Array<u8> m_data;
    String m_name;
    FontMetrics m_metrics;
    u32 m_glyphCount = 0;
    u32 m_serial = 0;
    f32 m_strokeRadius = 0.0f; // of the built-in font
    f32 m_scale = 1.0f;        // font units to em
    bool m_longLoca = false;
    u32 m_advanceCount = 0;
    Table m_loca, m_glyf, m_hmtx;
    u32 m_cmap = 0;       // the chosen subtable
    u32 m_faceOffset = 0; // of the list of tables
    CffIndex m_cffGlyphs, m_cffGlobals;
    Array<CffPart> m_cffParts; // empty: TrueType outlines
    u32 m_cffSelect = 0;       // which part a glyph belongs to
    Table m_kern;   // pairs of the kern table
    Array<PairTable> m_pairTables; // of the GPOS table
    Table m_gsub, m_gpos;
    u32 m_glyphClasses = 0, m_markClasses = 0, m_markSets = 0; // of GDEF, 0: none
    mutable Array<ShapePlan> m_plans;
    mutable HashMap<u32, u32> m_glyphs;
    mutable HashMap<u64, f32> m_kernings;
};

// Fonts tried in turn until one has the character: a text font, then others for more scripts or for icons.
struct FontFamily {
    Array<const Font*> fonts; // the first one gives the line height

    // The font (index) and glyph for a character; the first font's box if none has it.
    void find(char32_t codepoint, u32& font, u32& glyph) const;
};

} // namespace nt::ui
