#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Test.h>
#include <Nothonics/UI/DrawList.h>

using namespace nt;
using namespace nt::ui;

namespace {

struct Fonts {
    Font font;
    FontFamily family;
    TextStyle style;
    Fonts() {
        font.loadBuiltin();
        family.fonts.push(&font);
        style = {&family, 20.0f};
    }
    f32 width(StringView text) const { return measureText(style, text).x; }
};

StringView lineText(const TextLayout& layout, StringView text, u32 line) {
    const TextLayout::Line& l = layout.lines()[line];
    return text.substr(l.begin, l.end - l.begin);
}

} // namespace

NT_TEST(Text, Lines) {
    const Fonts f;
    TextLayout layout;
    layout.build(f.style, "one\ntwo\n");
    NT_EXPECT_EQ(layout.lines().size(), 3u);
    NT_EXPECT_NEAR(layout.size().y, layout.lineHeight() * 3.0f, 1e-3f);
    NT_EXPECT_NEAR(layout.size().x, max(f.width("one"), f.width("two")), 1e-3f);
    layout.build(f.style, "");
    NT_EXPECT_EQ(layout.lines().size(), 1u);
    NT_EXPECT_NEAR(layout.size().y, layout.lineHeight(), 1e-3f);

    // Between words, without the spaces there
    const StringView text = "alpha beta  gamma delta";
    layout.build(f.style, text, f.width("alpha beta") + 1.0f);
    NT_REQUIRE(layout.lines().size() == 2 || layout.lines().size() == 3);
    NT_EXPECT(lineText(layout, text, 0) == "alpha beta");
    NT_EXPECT(lineText(layout, text, 1).startsWith("gamma"));
    NT_EXPECT_NEAR(layout.lines()[0].width, f.width("alpha beta"), 1e-3f);
    NT_EXPECT_NEAR(layout.glyphs()[layout.lines()[1].firstGlyph].x, 0.0f, 1e-3f);
    // A word that is too long breaks inside
    layout.build(f.style, "mmmmmmmmmm", f.width("mmmm") + 1.0f);
    NT_EXPECT_EQ(layout.lines().size(), 3u);
    // Every line keeps to the width, whatever it is
    const StringView story = "The quick brown fox jumps over the lazy dog,   again and\tagain \xE4\xB8\x80\xE4\xBA\x8C\xE4\xB8\x89 until it stops.";
    for (f32 width = 30.0f; width < 700.0f; width += 13.0f) {
        layout.build(f.style, story, width);
        u32 glyphs = 0;
        for (const TextLayout::Line& line : layout.lines()) {
            NT_EXPECT(line.width <= width + 0.01f);
            NT_EXPECT_EQ(line.firstGlyph, glyphs);
            glyphs += line.glyphCount;
        }
        NT_EXPECT_EQ(glyphs, layout.glyphs().size());
    }

    layout.build(f.style, "wide line\nx", 0.0f, TextAlign::Right);
    NT_EXPECT_NEAR(layout.lines()[1].x, f.width("wide line") - f.width("x"), 1e-3f);
    layout.build(f.style, "x", 100.0f, TextAlign::Center);
    NT_EXPECT_NEAR(layout.glyphs()[0].x, (100.0f - f.width("x")) * 0.5f, 1e-3f);
}

NT_TEST(Text, Carets) {
    const Fonts f;
    TextLayout layout;
    const StringView text = "ab\xC3\xA4 cd\nefg";
    layout.build(f.style, text);
    const u32 offsets[] = {0, 1, 2, 4, 5, 6, 7, 8, 9, 10, 11};
    for (const u32 offset : offsets) {
        const Vec2 caret = layout.caretAt(offset);
        NT_EXPECT_EQ(layout.offsetAt({caret.x, caret.y + 3.0f}), offset);
    }
    NT_EXPECT_NEAR(layout.caretAt(8).x, 0.0f, 1e-3f);
    NT_EXPECT_NEAR(layout.caretAt(8).y, layout.lineHeight(), 1e-3f);
    NT_EXPECT_EQ(layout.offsetAt({1000.0f, 1000.0f}), 11u);
    NT_EXPECT_EQ(layout.offsetAt({-5.0f, -5.0f}), 0u);
}

NT_TEST(DrawList, Batches) {
    const Fonts f;
    GlyphAtlas atlas;
    DrawList list;
    list.begin(&atlas, {{0, 0}, {200, 100}});
    list.fill({{0, 0}, {50, 50}}, Color::hex(0xFF0000));
    list.text({10, 10}, f.style, "Hello", {});
    list.image(1, {{0, 0}, {10, 10}});
    NT_EXPECT_EQ(list.commands().size(), 1u); // one draw, though of three kinds
    list.image(2, {{0, 0}, {10, 10}});
    NT_EXPECT_EQ(list.commands().size(), 2u);
    list.fill({{300, 0}, {350, 50}}, {}); // outside
    NT_EXPECT_EQ(list.quads().size(), 1u + 5u + 2u);
    list.pushClip({{20, 20}, {400, 40}});
    NT_EXPECT(list.clip() == (Rect{{20, 20}, {200, 40}}));
    list.fill({{0, 0}, {15, 15}}, {});
    NT_EXPECT_EQ(list.commands().size(), 2u);
    list.fill({{0, 0}, {25, 25}}, {});
    NT_EXPECT_EQ(list.commands().size(), 3u);
    list.popClip();
    DrawList second;
    second.begin(&atlas, {{0, 0}, {200, 100}});
    second.line({0, 0}, {10, 10}, {});
    list.append(second);
    NT_EXPECT_EQ(list.commands().back().first, list.quads().size() - 1);
}

NT_TEST(DrawList, Atlas) {
    const Fonts f;
    GlyphAtlas atlas;
    u32 first = 0, rows = 0;
    NT_EXPECT(!atlas.takeChanges(first, rows));
    const GlyphAtlas::Glyph a = atlas.find(f.font, f.font.glyph(U'A'), 20.0f, 0, false);
    NT_EXPECT(a.width > 8 && a.height > 12);
    NT_REQUIRE(atlas.takeChanges(first, rows));
    NT_EXPECT_EQ(rows, static_cast<u32>(a.height));
    const GlyphAtlas::Glyph again = atlas.find(f.font, f.font.glyph(U'A'), 20.0f, 0, false);
    NT_EXPECT(again.x == a.x && again.y == a.y);
    NT_EXPECT(!atlas.takeChanges(first, rows));
    NT_EXPECT_EQ(atlas.glyphCount(), 1u);
    // No two glyphs overlap; it grows, fills up and starts over
    Array<u8> used;
    used.resize(GlyphAtlas::kWidth * GlyphAtlas::kMaxHeight);
    for (u8& u : used) u = 0;
    bool overlap = false, full = false;
    for (u32 size = 40; size < 72 && !full; ++size) {
        for (u32 glyph = 1; glyph < 200 && !full; ++glyph) {
            for (u32 fraction = 0; fraction < 4; ++fraction) {
                const GlyphAtlas::Glyph g = atlas.find(f.font, glyph, static_cast<f32>(size), fraction, false);
                full = full || (g.width == 0 && glyph != f.font.glyph(U' '));
                for (u32 y = 0; y < g.height; ++y) {
                    for (u32 x = 0; x < g.width; ++x) overlap = overlap || used[(g.y + y) * GlyphAtlas::kWidth + g.x + x]++ != 0;
                }
            }
        }
    }
    NT_EXPECT(!overlap);
    NT_EXPECT(full);
    NT_EXPECT_EQ(atlas.height(), GlyphAtlas::kMaxHeight);
    atlas.beginFrame();
    NT_EXPECT_EQ(atlas.glyphCount(), 0u);
    NT_EXPECT(atlas.find(f.font, 5, 20.0f, 0, false).width > 0);
}
