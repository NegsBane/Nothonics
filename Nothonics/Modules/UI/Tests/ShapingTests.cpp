#include <Nothonics/Asset/Image.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>
#include <Nothonics/UI/GlyphRaster.h>
#include <Nothonics/UI/Text.h>

using namespace nt;
using namespace nt::ui;

namespace {

struct Bytes {
    Array<u8> data;
    void u16s(u32 v) { data.push(static_cast<u8>(v >> 8)), data.push(static_cast<u8>(v)); }
    void u32s(u32 v) { u16s(v >> 16), u16s(v & 0xFFFF); }
    void tag(const char* t) {
        for (u32 i = 0; i < 4; ++i) data.push(static_cast<u8>(t[i]));
    }
    void append(const Bytes& b) {
        for (const u8 v : b.data) data.push(v);
    }
};

// Glyphs without outlines: 1 'f', 2 'i', 3 the ligature of both, 4 the mark U+0301, 5 Beh and 6 to 8 its forms at the
// end, in the middle and at the start, 9 'e', 10 Alef. All as wide as a half em, the ligature 0.8.
Array<u8> makeFont() {
    constexpr u32 kGlyphs = 11;
    Bytes head, hhea, maxp, hmtx, cmap, loca, glyf, gsub, gpos;
    for (u32 i = 0; i < 9; ++i) head.u16s(0);
    head.u16s(1000);
    for (u32 i = 0; i < 17; ++i) head.u16s(0);
    hhea.u32s(0x10000), hhea.u16s(800), hhea.u16s(static_cast<u32>(-200) & 0xFFFF), hhea.u16s(0);
    for (u32 i = 0; i < 12; ++i) hhea.u16s(0);
    hhea.u16s(kGlyphs);
    maxp.u32s(0x10000), maxp.u16s(kGlyphs);
    for (u32 i = 0; i < kGlyphs; ++i) hmtx.u16s(i == 3 ? 800 : 500), hmtx.u16s(0);
    for (u32 i = 0; i <= kGlyphs; ++i) loca.u16s(0);
    glyf.u32s(0);
    struct Pair {
        u32 c, g;
    };
    const Pair pairs[] = {{'e', 9}, {'f', 1}, {'i', 2}, {0x301, 4}, {0x627, 10}, {0x628, 5}};
    cmap.u16s(0), cmap.u16s(1), cmap.u16s(3), cmap.u16s(10), cmap.u32s(12);
    cmap.u16s(12), cmap.u16s(0), cmap.u32s(16 + 6 * 12), cmap.u32s(0), cmap.u32s(6);
    for (const Pair& p : pairs) cmap.u32s(p.c), cmap.u32s(p.c), cmap.u32s(p.g);

    const auto coverage = [](Bytes& b, u32 glyph) { b.u16s(1), b.u16s(1), b.u16s(glyph); };
    // Scripts, features and lookups: one language for all, using every feature
    const auto header = [](Bytes& b, Span<const char* const> features, u32 lookups) {
        const u32 count = static_cast<u32>(features.size());
        const u32 scriptSize = 2 + 6 + 4 + 6 + count * 2, featureSize = 2 + count * 6 + count * 6;
        b.u32s(0x10000), b.u16s(10), b.u16s(10 + scriptSize), b.u16s(10 + scriptSize + featureSize);
        b.u16s(1), b.tag("DFLT"), b.u16s(8);
        b.u16s(4), b.u16s(0);
        b.u16s(0), b.u16s(0xFFFF), b.u16s(count);
        for (u32 i = 0; i < count; ++i) b.u16s(i);
        b.u16s(count);
        for (u32 i = 0; i < count; ++i) b.tag(features[i]), b.u16s(2 + count * 6 + i * 6);
        for (u32 i = 0; i < count; ++i) b.u16s(0), b.u16s(1), b.u16s(i);
        b.u16s(lookups);
    };
    const char* const features[] = {"fina", "init", "liga", "medi"};
    header(gsub, features, 4);
    // Lookups follow each other: single ones have 6 + 2 + 8 + 6 bytes
    Bytes lookups[4];
    const u32 forms[] = {6, 8, 0, 7};
    for (u32 i = 0; i < 4; ++i) {
        Bytes& l = lookups[i];
        if (i == 2) {
            l.u16s(4), l.u16s(8), l.u16s(1), l.u16s(8); // ignoring marks
            l.u16s(1), l.u16s(18), l.u16s(1), l.u16s(8);
            l.u16s(1), l.u16s(4), l.u16s(3), l.u16s(2), l.u16s(2);
            coverage(l, 1);
        } else {
            l.u16s(1), l.u16s(0), l.u16s(1), l.u16s(8);
            l.u16s(2), l.u16s(8), l.u16s(1), l.u16s(forms[i]);
            coverage(l, 5);
        }
    }
    u32 offset = 2 + 4 * 2;
    for (const Bytes& l : lookups) gsub.u16s(offset), offset += l.data.size();
    for (const Bytes& l : lookups) gsub.append(l);
    // The mark on 'e': its (100, 600) at (300, 700)
    const char* const marks[] = {"mark"};
    header(gpos, marks, 1);
    gpos.u16s(4);
    gpos.u16s(4), gpos.u16s(0), gpos.u16s(1), gpos.u16s(8);
    gpos.u16s(1), gpos.u16s(12), gpos.u16s(18), gpos.u16s(1), gpos.u16s(24), gpos.u16s(36);
    coverage(gpos, 4), coverage(gpos, 9);
    gpos.u16s(1), gpos.u16s(0), gpos.u16s(6), gpos.u16s(1), gpos.u16s(100), gpos.u16s(600);
    gpos.u16s(1), gpos.u16s(4), gpos.u16s(1), gpos.u16s(300), gpos.u16s(700);

    struct Entry {
        const char* tag;
        const Bytes* table;
    };
    const Entry entries[] = {{"GPOS", &gpos}, {"GSUB", &gsub}, {"cmap", &cmap}, {"glyf", &glyf}, {"head", &head}, {"hhea", &hhea}, {"hmtx", &hmtx}, {"loca", &loca}, {"maxp", &maxp}};
    Bytes file, body;
    file.u32s(0x10000), file.u16s(9), file.u16s(0), file.u16s(0), file.u16s(0);
    for (const Entry& e : entries) {
        file.tag(e.tag), file.u32s(0), file.u32s(12 + 9 * 16 + body.data.size()), file.u32s(e.table->data.size());
        body.append(*e.table);
        while (body.data.size() % 4) body.data.push(0);
    }
    file.append(body);
    return move(file.data);
}

} // namespace

NT_TEST(Shaping, LigaturesFormsAndMarks) {
    Font font;
    NT_REQUIRE(font.load(makeFont()));
    NT_EXPECT(font.hasLigatures());
    FontFamily family;
    family.fonts.push(&font);
    TextStyle style{&family, 10.0f};
    TextLayout layout;

    layout.build(style, "efie");
    NT_REQUIRE(layout.glyphs().size() == 3);
    NT_EXPECT_EQ(layout.glyphs()[1].glyph, 3u);
    NT_EXPECT_NEAR(layout.size().x, 18.0f, 1e-3f);
    NT_EXPECT_EQ(layout.clusters()[1].parts, 2);
    // The caret goes through its middle
    NT_EXPECT_NEAR(layout.caretAt(1).x, 5.0f, 1e-3f);
    NT_EXPECT_NEAR(layout.caretAt(2).x, 9.0f, 1e-3f);
    NT_EXPECT_NEAR(layout.caretAt(3).x, 13.0f, 1e-3f);
    NT_EXPECT_EQ(layout.offsetAt({8.9f, 1.0f}), 2u);
    Array<TextRange> ranges;
    layout.ranges(2, 4, ranges);
    NT_REQUIRE(ranges.size() == 1);
    NT_EXPECT_NEAR(ranges[0].left, 9.0f, 1e-3f);
    NT_EXPECT_NEAR(ranges[0].right, 18.0f, 1e-3f);
    style.ligatures = false;
    layout.build(style, "efie");
    NT_EXPECT_EQ(layout.glyphs().size(), 4u);
    style.ligatures = true;

    // A mark sits on its letter, takes no room and is one with it
    layout.build(style, "ee\u0301e");
    NT_REQUIRE(layout.glyphs().size() == 4);
    NT_EXPECT_EQ(layout.clusters().size(), 3u);
    NT_EXPECT_NEAR(layout.size().x, 15.0f, 1e-3f);
    NT_EXPECT_NEAR(layout.glyphs()[2].x, 5.0f + 2.0f, 1e-3f);
    NT_EXPECT_NEAR(layout.glyphs()[2].y, 1.0f, 1e-3f);
    NT_EXPECT_EQ(nextCaret("ee\u0301e", 1), 4u);
    NT_EXPECT_EQ(previousCaret("ee\u0301e", 4), 1u);

    // Four times Beh: start, middle, middle, end; from right to left. Alef joins only what is before it
    layout.build(style, "\u0628\u0628\u0628\u0628");
    NT_REQUIRE(layout.glyphs().size() == 4);
    const u32 forms[] = {8, 7, 7, 6};
    for (u32 i = 0; i < 4; ++i) {
        NT_EXPECT_EQ(layout.glyphs()[i].glyph, forms[i]);
        NT_EXPECT_NEAR(layout.glyphs()[i].x, 15.0f - 5.0f * static_cast<f32>(i), 1e-3f);
    }
    layout.build(style, "\u0628\u0627\u0628");
    NT_EXPECT(layout.glyphs()[0].glyph == 8 && layout.glyphs()[1].glyph == 10 && layout.glyphs()[2].glyph == 5);
    // A joiner that is not seen keeps a letter's form as if there was one more
    layout.build(style, "\u0628\u200D");
    NT_EXPECT_EQ(layout.glyphs()[0].glyph, 8u);
    NT_EXPECT_NEAR(layout.size().x, 5.0f, 1e-3f);
    // Without one, a non-joiner parts them
    layout.build(style, "\u0628\u200C\u0628");
    NT_EXPECT_EQ(layout.glyphs()[0].glyph, 5u);

    test::fuzz(makeFont().span(), [](Span<const u8> damaged) {
        Array<u8> copy;
        for (const u8 b : damaged) copy.push(b);
        Font f;
        if (!f.load(move(copy))) return;
        FontFamily one;
        one.fonts.push(&f);
        TextLayout l;
        l.build({&one, 10.0f}, "efie\u0301 \u0628\u0628\u0301\u0628 fi", 30.0f);
    }, test::kFuzzInputs / 10); // (each lays out a whole text)
}

NT_TEST(Shaping, BothDirections) {
    Font font;
    NT_REQUIRE(font.load(makeFont()));
    FontFamily family;
    family.fonts.push(&font);
    TextStyle style{&family, 10.0f};
    TextLayout layout;
    // "ee " then two letters from right to left, then " ee"
    const StringView text = "ee\u0627\u0628ee";
    layout.build(style, text);
    const f32 places[] = {0, 5, 15, 10, 20, 25};
    for (u32 i = 0; i < 6; ++i) NT_EXPECT_NEAR(layout.glyphs()[i].x, places[i], 1e-3f);
    NT_EXPECT(!layout.lines()[0].rightToLeft);
    // The caret before a letter from right to left is at its right
    NT_EXPECT_NEAR(layout.caretAt(2).x, 20.0f, 1e-3f);
    NT_EXPECT_NEAR(layout.caretAt(4).x, 15.0f, 1e-3f);
    NT_EXPECT_NEAR(layout.caretAt(6).x, 20.0f, 1e-3f);
    NT_EXPECT_EQ(layout.offsetAt({13.0f, 0.0f}), 4u);
    // From inside one part into the other: two pieces
    Array<TextRange> ranges;
    layout.ranges(1, 4, ranges);
    NT_EXPECT_EQ(ranges.size(), 2u);
    // The whole goes the other way when it starts so, or when it is told to
    layout.build(style, "\u0627\u0628 ee");
    NT_EXPECT(layout.lines()[0].rightToLeft);
    NT_EXPECT_NEAR(layout.glyphs()[0].x, 20.0f, 1e-3f);
    NT_EXPECT_NEAR(layout.glyphs()[3].x, 0.0f, 1e-3f);
    style.direction = TextDirection::RightToLeft;
    layout.build(style, "ee \u0627\u0628");
    NT_EXPECT_NEAR(layout.glyphs()[0].x, 15.0f, 1e-3f);
    style.direction = TextDirection::Auto;
    // Lines: broken in reading order, the space at the end out of the way
    layout.build(style, "\u0627\u0628 \u0628\u0628", 12.0f);
    NT_REQUIRE(layout.lines().size() == 2);
    NT_EXPECT_NEAR(layout.lines()[0].width, 10.0f, 1e-3f);
    NT_EXPECT_NEAR(layout.glyphs()[0].x, 5.0f, 1e-3f);
    NT_EXPECT_NEAR(layout.glyphs()[1].x, 0.0f, 1e-3f);
    // Every place the caret can be at leads back to it
    const StringView mixed = "ee \u0628\u0627 fie\u0301 \u0628 (e)";
    layout.build(style, mixed);
    NT_EXPECT_NEAR(layout.size().x, layout.lines()[0].width, 1e-3f);
    f32 covered = 0.0f;
    for (const TextLayout::Cluster& c : layout.clusters()) {
        covered += c.width;
        for (const TextLayout::Cluster& o : layout.clusters()) NT_EXPECT(&c == &o || c.x + c.width <= o.x + 1e-3f || o.x + o.width <= c.x + 1e-3f);
    }
    NT_EXPECT_NEAR(covered, layout.size().x, 1e-2f);
}

NT_TEST(Shaping, LineBreaksByUnicode) {
    Font font;
    font.loadBuiltin();
    FontFamily family;
    family.fonts.push(&font);
    const TextStyle style{&family, 20.0f};
    TextLayout layout;
    const auto lines = [&](StringView text, f32 width) {
        layout.build(style, text, width);
        String all;
        for (const TextLayout::Line& line : layout.lines()) {
            if (!all.empty()) all.append('|');
            all.append(text.substr(line.begin, line.end - line.begin));
        }
        return all;
    };
    const f32 letter = measureText(style, "n").x;
    NT_EXPECT(lines("well-known things", letter * 8.0f) == "well-|known|things");
    NT_EXPECT(lines("nnn (nnn) nnn", letter * 6.5f) == "nnn|(nnn)|nnn");
    NT_EXPECT(lines("10\u00A0000\u00A0km far", letter * 5.0f).view().contains("|") == true); // not at the fixed spaces unless it must
    NT_EXPECT(lines("a 10\u00A0km", letter * 5.5f) == "a|10\u00A0km");
    NT_EXPECT(lines("nn/nn nnn", letter * 5.2f).view().startsWith("nn/"));
    // No line starts with an ideographic full stop or a closing bracket
    NT_EXPECT(lines("\u4E00\u4E00\u4E00\u3002\u4E00", measureText(style, "\u4E00\u4E00\u4E00").x + 1.0f) == "\u4E00\u4E00|\u4E00\u3002\u4E00");
}

#if !defined(__wasm__)
// With the fonts of Windows, if they are there; a picture to look at.
NT_TEST(Shaping, RealFonts) {
    constexpr const char* kPaths[] = {"C:/Windows/Fonts/segoeui.ttf", "C:/Windows/Fonts/arial.ttf", "C:/Windows/Fonts/calibri.ttf", "C:/Windows/Fonts/times.ttf", "C:/Windows/Fonts/Gabriola.ttf"};
    asset::Image page;
    page.width = 1000;
    page.height = 760;
    page.pixels.resize(page.width * page.height * 4);
    for (u8& p : page.pixels) p = 255;
    f32 y = 8.0f;
    GlyphOutline outline;
    GlyphBitmap bitmap;
    const auto write = [&](const FontFamily& family, StringView text, f32 wrap) {
        TextLayout layout;
        layout.build({&family, 26.0f}, text, wrap);
        for (const TextLayout::Line& line : layout.lines()) {
            for (u32 g = 0; g < line.glyphCount; ++g) {
                const TextLayout::Glyph& glyph = layout.glyphs()[line.firstGlyph + g];
                if (!family.fonts[glyph.font]->outline(glyph.glyph, outline)) continue;
                const f32 x = 10.0f + glyph.x, base = floor(y + line.top + layout.ascent() - glyph.y + 0.5f);
                rasterizeGlyph(outline, 26.0f, x - floor(x), bitmap);
                for (u32 k = 0; k < bitmap.pixels.size(); ++k) {
                    const i32 px = static_cast<i32>(floor(x)) + bitmap.left + static_cast<i32>(k % bitmap.width), py = static_cast<i32>(base) + bitmap.top + static_cast<i32>(k / bitmap.width);
                    if (px < 0 || py < 0 || px >= static_cast<i32>(page.width) || py >= static_cast<i32>(page.height)) continue;
                    u8* p = page.pixels.data() + (static_cast<u32>(py) * page.width + static_cast<u32>(px)) * 4;
                    for (u32 c = 0; c < 3; ++c) p[c] = min(p[c], static_cast<u8>(255 - bitmap.pixels[k]));
                }
            }
        }
        y += layout.size().y;
    };
    u32 found = 0, ligatures = 0;
    for (const char* path : kPaths) {
        Array<u8> data;
        if (platform::readFile(path, data) != platform::FileError::None) continue;
        Font font;
        NT_REQUIRE(font.load(move(data)));
        FontFamily family;
        family.fonts.push(&font);
        ++found;
        write(family, "Office fjord affluent titre e\u0301a\u0308 q\u0323\u0301 | \u05E9\u05B8\u05DC\u05D5\u05B9\u05DD \u05E2\u05D5\u05DC\u05DD (abc) 123", 0.0f);
        write(family, "\u0627\u0644\u0633\u0644\u0627\u0645 \u0639\u0644\u064A\u0643\u0645 \u0645\u064F\u062D\u064E\u0645\u0651\u064E\u062F \u0644\u0627 12.5% - Nothonics (engine) \u0627\u0644\u0644\u063A\u0629 \u0627\u0644\u0639\u0631\u0628\u064A\u0629", 480.0f);
        // Lam and alef are one, in the middle of a word (in some fonts still two glyphs)
        TextLayout layout;
        layout.build({&family, 26.0f}, "\u0633\u0644\u0627\u0645");
        for (const TextLayout::Cluster& c : layout.clusters()) ligatures += c.parts == 2 ? 1 : 0;
        NT_EXPECT(layout.lines()[0].rightToLeft);
    }
    if (found == 5) NT_EXPECT(ligatures > 0);
    platform::createDirectory("RenderTestOutput");
    Array<u8> png;
    asset::encodePng(page, png);
    platform::writeFile("RenderTestOutput/ui_scripts.png", png.data(), png.size());
}
#endif
