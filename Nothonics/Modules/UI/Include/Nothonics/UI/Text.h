#pragma once

#include <Nothonics/UI/Font.h>

namespace nt::ui {

enum class TextDirection : u8 { Auto, LeftToRight, RightToLeft }; // Auto: each paragraph as its first letter

struct TextStyle {
    const FontFamily* family = nullptr;
    f32 size = 16.0f; // pixels per em
    TextDirection direction = TextDirection::Auto;
    bool ligatures = true; // such as "fi", if the font has them. Those that a script needs are always there
};

enum class TextAlign : u8 { Left, Center, Right };

struct TextRange { // from left to right, in pixels
    f32 left = 0.0f, right = 0.0f;
    u32 line = 0;
};

// UTF-8 text in lines: at every '\n', and where a line gets too long at the places that Unicode allows. Text from
// right to left, also mixed with the other kind, joined letters, ligatures and marks come out right if the font has
// what they need. (Scripts of India need letters to change places, which is not done.)
class TextLayout {
public:
    struct Glyph {
        u32 glyph = 0;
        u16 font = 0;       // in the family
        f32 x = 0.0f;       // from the layout's left edge
        f32 y = 0.0f;       // above the baseline
        u32 offset = 0;     // of the character, in bytes
    };
    // What the caret does not stop inside of, except between the letters of a ligature. In reading order.
    struct Cluster {
        u32 begin = 0, end = 0; // bytes
        f32 x = 0.0f, width = 0.0f;
        u16 parts = 1;
        bool rightToLeft = false;
    };
    struct Line {
        u32 firstGlyph = 0, glyphCount = 0;
        u32 firstCluster = 0, clusterCount = 0;
        u32 begin = 0, end = 0; // bytes, without the '\n' or the space at a line break
        f32 x = 0.0f, width = 0.0f;
        f32 top = 0.0f; // its baseline is at top + ascent
        bool rightToLeft = false;
    };

    // `wrapWidth` 0: no line breaks but '\n'. Alignment is within the wrap width, or the widest line.
    void build(const TextStyle& style, StringView text, f32 wrapWidth = 0.0f, TextAlign align = TextAlign::Left);

    const TextStyle& style() const { return m_style; }
    Vec2 size() const { return m_size; }
    f32 ascent() const { return m_ascent; }
    f32 lineHeight() const { return m_lineHeight; }
    const Array<Glyph>& glyphs() const { return m_glyphs; }
    const Array<Cluster>& clusters() const { return m_clusters; }
    const Array<Line>& lines() const { return m_lines; } // at least one

    // For editing: the top left of the caret before the character at a byte offset, and back to the nearest offset.
    Vec2 caretAt(u32 offset) const;
    u32 offsetAt(Vec2 position) const;
    u32 lineOf(u32 offset) const;
    // What a selection covers: several parts of a line where directions mix.
    void ranges(u32 begin, u32 end, Array<TextRange>& out) const;

private:
    struct Placed { // in the paragraph being laid out
        u32 firstGlyph, glyphCount;
        u32 firstCharacter, characterCount;
        f32 advance;
        bool blank;
    };
    struct Character {
        char32_t codepoint;
        u32 begin, end; // bytes
    };
    void shapeParagraph(bool directions, u8& level);
    void finishLine(u32 first, u32 end, f32 width, u8 level, bool directions);

    TextStyle m_style;
    Array<Glyph> m_glyphs;
    Array<Cluster> m_clusters;
    Array<Line> m_lines;
    Vec2 m_size;
    f32 m_ascent = 0.0f, m_lineHeight = 0.0f;
    // Of the paragraph being laid out; kept for their memory
    Array<Character> m_characters;
    Array<char32_t> m_codepoints;
    Array<u8> m_levels;
    Array<bool> m_breaks;
    Array<Placed> m_placed;
    Array<Glyph> m_shaped;
    Array<ShapedGlyph> m_run;
};

Vec2 measureText(const TextStyle& style, StringView text, f32 wrapWidth = 0.0f);

// The byte offset of the next or previous character that the caret stops at.
u32 nextCaret(StringView text, u32 offset);
u32 previousCaret(StringView text, u32 offset);

} // namespace nt::ui
