#include <Nothonics/Asset/Image.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Utf.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>
#include <Nothonics/UI/FontFile.h>
#include <Nothonics/UI/GlyphRaster.h>

using namespace nt;
using namespace nt::ui;

namespace {

// Writes a small TrueType font: glyph 1 (A) a square of 500 units, 2 (B) a circle of curve points only, 3 (C) both, B moved up.
struct FontWriter {
    Array<u8> bytes;
    void u8s(u32 v) { bytes.push(static_cast<u8>(v)); }
    void u16s(u32 v) { u8s(v >> 8), u8s(v & 0xFF); }
    void i16s(i32 v) { u16s(static_cast<u32>(v) & 0xFFFF); }
    void u32s(u32 v) { u16s(v >> 16), u16s(v & 0xFFFF); }
    void append(const FontWriter& other) {
        for (const u8 b : other.bytes) bytes.push(b);
    }
};

// The same font with PostScript outlines; its circle is of cubic curves.
struct CharString : FontWriter {
    CharString& n(i32 v) {
        if (v >= -107 && v <= 107) u8s(static_cast<u32>(v + 139));
        else u8s(28), i16s(v);
        return *this;
    }
    CharString& op(u32 o) {
        u8s(o);
        return *this;
    }
};

void writeIndex(FontWriter& out, Span<const CharString> entries) {
    out.u16s(static_cast<u32>(entries.size()));
    if (entries.empty()) return;
    out.u8s(2);
    u32 offset = 1;
    out.u16s(offset);
    for (const CharString& e : entries) out.u16s(offset += e.bytes.size());
    for (const CharString& e : entries) out.append(e);
}

void writeCff(FontWriter& out) {
    CharString glyphs[5], name[1], global[1], local[1];
    glyphs[0].op(14);
    // The square, after a width
    glyphs[1].n(33).n(100).n(0).op(21).n(500).n(500).n(-500).op(6).op(14);
    // Stems and a mask, then the circle in a subroutine (0 is called as -107)
    glyphs[2].n(33).n(0).n(400).op(18).n(0).n(400).op(19).u8s(0xC0);
    glyphs[2].n(200).n(0).op(21).n(-107).op(10).op(14);
    local[0].n(110).n(90).n(90).n(110).op(31);         // to the right, then up
    local[0].n(110).n(-90).n(90).n(-110).op(30);       // up, then to the left
    local[0].n(-110).n(-90).n(-90).n(-110).op(31);
    local[0].n(-110).n(90).n(-90).n(110).op(30).op(11);
    // The square again, by a subroutine of the whole font; ends without "endchar"
    global[0].n(500).n(500).n(-500).op(6).op(11);
    glyphs[3].n(100).op(22).n(-107).op(29);
    name[0].u8s('T');

    const auto top = [](u32 charStrings, u32 privateSize, u32 privateOffset) {
        CharString t;
        t.u8s(29), t.u32s(charStrings), t.op(17);
        t.u8s(29), t.u32s(privateSize), t.u8s(29), t.u32s(privateOffset), t.op(18);
        return t;
    };
    FontWriter body; // after the first dictionary
    writeIndex(body, {});
    writeIndex(body, global);
    const u32 glyphsAt = body.bytes.size();
    writeIndex(body, glyphs);
    const u32 privateAt = body.bytes.size();
    CharString priv;
    priv.n(2).op(19); // the subroutines are right behind
    body.append(priv);
    writeIndex(body, local);

    out.u8s(1), out.u8s(0), out.u8s(4), out.u8s(2);
    writeIndex(out, name);
    CharString tops[1] = {top(0, 0, 0)};
    const u32 start = out.bytes.size() + 7 + tops[0].bytes.size();
    tops[0] = top(start + glyphsAt, priv.bytes.size(), start + privateAt);
    writeIndex(out, tops);
    out.append(body);
}

void makeFont(Array<u8>& out, bool gpos, bool postScript = false) {
    FontWriter head, hhea, maxp, hmtx, cmap, loca, glyf, pairs;
    for (u32 i = 0; i < 9; ++i) head.u16s(0);
    head.u16s(1000); // units per em
    for (u32 i = 0; i < 17; ++i) head.u16s(0); // short offsets
    hhea.u32s(0x10000);
    hhea.i16s(800), hhea.i16s(-200), hhea.i16s(100);
    for (u32 i = 0; i < 12; ++i) hhea.u16s(0);
    hhea.u16s(3); // advances
    maxp.u32s(0x10000), maxp.u16s(5);
    hmtx.u16s(400), hmtx.u16s(0), hmtx.u16s(600), hmtx.u16s(0), hmtx.u16s(700), hmtx.u16s(0), hmtx.u16s(0), hmtx.u16s(0);

    cmap.u16s(0), cmap.u16s(1), cmap.u16s(3), cmap.u16s(1), cmap.u32s(12);
    // A..C are glyphs 1..3 by difference; e has an entry in the glyph list
    cmap.u16s(4), cmap.u16s(16 + 3 * 8 + 2), cmap.u16s(0), cmap.u16s(6), cmap.u16s(0), cmap.u16s(0), cmap.u16s(0);
    cmap.u16s('C'), cmap.u16s('e'), cmap.u16s(0xFFFF), cmap.u16s(0);
    cmap.u16s('A'), cmap.u16s('e'), cmap.u16s(0xFFFF);
    cmap.i16s(1 - 'A'), cmap.u16s(0), cmap.u16s(1);
    cmap.u16s(0), cmap.u16s(4), cmap.u16s(0);
    cmap.u16s(4);

    u32 starts[6] = {0, 0, 0, 0, 0, 0};
    starts[1] = glyf.bytes.size();
    glyf.i16s(1), glyf.i16s(100), glyf.i16s(0), glyf.i16s(600), glyf.i16s(500);
    glyf.u16s(3), glyf.u16s(0);
    for (u32 i = 0; i < 4; ++i) glyf.u8s(0x01);
    glyf.i16s(100), glyf.i16s(0), glyf.i16s(500), glyf.i16s(0);
    glyf.i16s(0), glyf.i16s(500), glyf.i16s(0), glyf.i16s(-500);
    starts[2] = glyf.bytes.size();
    glyf.i16s(1), glyf.i16s(0), glyf.i16s(0), glyf.i16s(400), glyf.i16s(400);
    glyf.u16s(3), glyf.u16s(0);
    glyf.u8s(0x08), glyf.u8s(3); // four curve points
    glyf.i16s(0), glyf.i16s(0), glyf.i16s(400), glyf.i16s(0);
    glyf.i16s(0), glyf.i16s(400), glyf.i16s(0), glyf.i16s(-400);
    starts[3] = glyf.bytes.size();
    glyf.i16s(-1), glyf.i16s(0), glyf.i16s(0), glyf.i16s(600), glyf.i16s(900);
    glyf.u16s(0x20 | 0x3), glyf.u16s(1), glyf.i16s(0), glyf.i16s(0);
    glyf.u16s(0x8 | 0x2), glyf.u16s(2), glyf.u8s(10), glyf.u8s(100), glyf.i16s(0x2000); // half the size
    starts[4] = starts[5] = glyf.bytes.size();
    for (const u32 s : starts) loca.u16s(s / 2);

    if (gpos) {
        pairs.u32s(0x10000), pairs.u16s(0), pairs.u16s(10), pairs.u16s(24);
        pairs.u16s(1), pairs.u32s(0x6B65726E), pairs.u16s(8); // features: one, "kern"
        pairs.u16s(0), pairs.u16s(1), pairs.u16s(0);
        pairs.u16s(1), pairs.u16s(4);                                 // lookups: one
        pairs.u16s(2), pairs.u16s(0), pairs.u16s(2), pairs.u16s(10), pairs.u16s(34); // pairs, two tables
        // A then B: -50
        pairs.u16s(1), pairs.u16s(18), pairs.u16s(4), pairs.u16s(0), pairs.u16s(1), pairs.u16s(12);
        pairs.u16s(1), pairs.u16s(2), pairs.i16s(-50);
        pairs.u16s(1), pairs.u16s(1), pairs.u16s(1);
        // By class: glyphs 1..2 before class 1 (glyph 3): -80
        pairs.u16s(2), pairs.u16s(24), pairs.u16s(4), pairs.u16s(0), pairs.u16s(32), pairs.u16s(36), pairs.u16s(1), pairs.u16s(2);
        pairs.i16s(0), pairs.i16s(-80);
        pairs.u16s(0), pairs.u16s(0);
        pairs.u16s(1), pairs.u16s(2), pairs.u16s(1), pairs.u16s(2);
        pairs.u16s(2), pairs.u16s(0);
        pairs.u16s(1), pairs.u16s(3), pairs.u16s(1), pairs.u16s(1);
    } else {
        pairs.u16s(0), pairs.u16s(1), pairs.u16s(0), pairs.u16s(6 + 8 + 12), pairs.u16s(1);
        pairs.u16s(2), pairs.u16s(0), pairs.u16s(0), pairs.u16s(0);
        pairs.u16s(1), pairs.u16s(2), pairs.i16s(-50), pairs.u16s(2), pairs.u16s(1), pairs.i16s(30);
    }

    struct Entry {
        const char* tag;
        const FontWriter* table;
    };
    const Entry entries[] = {{gpos ? "GPOS" : "kern", &pairs}, {"cmap", &cmap}, {"glyf", &glyf}, {"head", &head}, {"hhea", &hhea}, {"hmtx", &hmtx}, {"loca", &loca}, {"maxp", &maxp}};
    FontWriter cff;
    if (postScript) writeCff(cff);
    FontWriter file, body;
    file.u32s(postScript ? 0x4F54544F : 0x10000), file.u16s(8), file.u16s(0), file.u16s(0), file.u16s(0);
    for (Entry e : entries) {
        if (postScript && e.table == &glyf) e = {"CFF ", &cff};
        if (postScript && e.table == &loca) e.tag = "none";
        for (u32 c = 0; c < 4; ++c) file.u8s(static_cast<u8>(e.tag[c]));
        file.u32s(0), file.u32s(12 + 8 * 16 + body.bytes.size()), file.u32s(e.table->bytes.size());
        body.append(*e.table);
        while (body.bytes.size() % 4) body.u8s(0);
    }
    file.append(body);
    out = move(file.bytes);
}

u32 total(const GlyphBitmap& bitmap) {
    u32 sum = 0;
    for (const u8 p : bitmap.pixels) sum += p;
    return sum;
}

} // namespace

NT_TEST(Font, TrueType) {
    for (u32 variant = 0; variant < 2; ++variant) {
        Array<u8> file;
        makeFont(file, variant == 1);
        Font font;
        NT_REQUIRE(font.load(file));
        NT_EXPECT_EQ(font.glyph(U'A'), 1u);
        NT_EXPECT_EQ(font.glyph(U'C'), 3u);
        NT_EXPECT_EQ(font.glyph(U'e'), 4u);
        NT_EXPECT_EQ(font.glyph(U'D'), 0u);
        NT_EXPECT_EQ(font.glyph(U'\u4E00'), 0u);
        NT_EXPECT_NEAR(font.metrics().ascent, 0.8f, 1e-6f);
        NT_EXPECT_NEAR(font.metrics().descent, 0.2f, 1e-6f);
        NT_EXPECT_NEAR(font.metrics().lineHeight(), 1.1f, 1e-6f);
        NT_EXPECT_NEAR(font.advance(1), 0.6f, 1e-6f);
        NT_EXPECT_NEAR(font.advance(4), 0.7f, 1e-6f); // the last one repeats
        NT_EXPECT_NEAR(font.kerning(1, 2), -0.05f, 1e-6f);
        NT_EXPECT_NEAR(font.kerning(2, 1), variant == 0 ? 0.03f : 0.0f, 1e-6f);
        NT_EXPECT_NEAR(font.kerning(1, 3), variant == 1 ? -0.08f : 0.0f, 1e-6f); // from the second table
        NT_EXPECT_NEAR(font.kerning(2, 3), variant == 1 ? -0.08f : 0.0f, 1e-6f);

        GlyphOutline outline;
        NT_REQUIRE(font.outline(1, outline));
        NT_EXPECT_EQ(outline.segments.size(), 4u);
        NT_EXPECT_NEAR(outline.min.x, 0.1f, 1e-6f);
        NT_EXPECT_NEAR(outline.max.y, 0.5f, 1e-6f);
        NT_REQUIRE(font.outline(2, outline));
        NT_EXPECT_EQ(outline.segments.size(), 4u);
        NT_EXPECT_NEAR(outline.max.x, 0.4f, 1e-5f);
        NT_REQUIRE(font.outline(3, outline));
        NT_EXPECT_EQ(outline.segments.size(), 8u);
        NT_EXPECT_NEAR(outline.segments[4].from.y, 0.1f + 0.1f, 0.11f);
        NT_EXPECT(!font.outline(4, outline)); // empty
    }
    Font none;
    NT_EXPECT(!none.load({}));
    NT_EXPECT(!none.loaded());
    NT_EXPECT_EQ(none.glyph(U'A'), 0u);
}

NT_TEST(Font, PostScriptOutlines) {
    Array<u8> file;
    makeFont(file, true, true);
    Font font;
    NT_REQUIRE(font.load(file));
    NT_EXPECT_EQ(font.glyph(U'A'), 1u);
    NT_EXPECT_NEAR(font.kerning(1, 2), -0.05f, 1e-6f);
    GlyphOutline outline;
    GlyphBitmap bitmap;
    const u32 squares[] = {1, 3};
    for (const u32 square : squares) {
        NT_REQUIRE(font.outline(square, outline));
        NT_EXPECT_EQ(outline.segments.size(), 4u); // the last side is implied
        NT_EXPECT_NEAR(outline.min.x, 0.1f, 1e-6f);
        NT_EXPECT_NEAR(outline.max.x, 0.6f, 1e-6f);
        NT_EXPECT_NEAR(outline.min.y, 0.0f, 1e-6f);
        NT_EXPECT_NEAR(outline.max.y, 0.5f, 1e-6f);
        rasterizeGlyph(outline, 20.0f, 0.0f, bitmap);
        NT_EXPECT_EQ(total(bitmap), 100u * 255u);
    }
    // A circle with a radius of 200 units: the quadratic curves keep to it
    NT_REQUIRE(font.outline(2, outline));
    NT_EXPECT(outline.segments.size() >= 8 && outline.segments.size() <= 32);
    for (const GlyphOutline::Segment& s : outline.segments) {
        NT_EXPECT_NEAR(length(s.from - Vec2{0.2f, 0.2f}), 0.2f, 0.0005f);
        NT_EXPECT_NEAR(length(s.from * 0.25f + s.control * 0.5f + s.to * 0.25f - Vec2{0.2f, 0.2f}), 0.2f, 0.0008f);
    }
    NT_EXPECT(outline.segments.back().to == outline.segments[0].from);
    NT_EXPECT(!font.outline(0, outline));
    NT_EXPECT(!font.outline(4, outline));
}

// Only some characters, with the parts they are made of
NT_TEST(Font, Subsets) {
    for (u32 variant = 0; variant < 3; ++variant) {
        Array<u8> file, small, all;
        makeFont(file, variant == 1, variant == 2);
        Font font, part, copy;
        NT_REQUIRE(font.load(file));
        const char32_t wanted[] = {U'C', U'C', U'Z'}, one[] = {U'A'}, none[] = {U'Z'};
        NT_REQUIRE(makeFontSubset(font, wanted, small) && part.load(small));
        NT_EXPECT(part.glyph(U'C') == 3 && part.glyph(U'A') == 0 && part.glyph(U'e') == 0 && part.advance(3) == font.advance(3) && part.kerning(1, 3) == font.kerning(1, 3));
        GlyphOutline a, b;
        NT_EXPECT(font.outline(3, a) && part.outline(3, b) && a.segments.size() == b.segments.size() && a.max.x == b.max.x && a.max.y == b.max.y);
        NT_REQUIRE(makeFontSubset(font, one, small) && part.load(small));
        NT_EXPECT(part.glyph(U'A') == 1 && part.outline(1, b) && b.segments.size() == 4 && !part.outline(2, b) && !part.outline(3, b));
        NT_EXPECT(!makeFontSubset(font, none, small));
        NT_REQUIRE(makeFontSubset(font, {}, all) && copy.load(all));
        NT_EXPECT(copy.glyph(U'e') == 4 && copy.outline(2, b));
        test::fuzz(file.span(), [&](Span<const u8> damaged) {
            Array<u8> work, out;
            for (const u8 v : damaged) work.push(v);
            Font broken;
            if (broken.load(move(work))) makeFontSubset(broken, wanted, out);
        }, 500);
    }
}

NT_TEST(Font, DamagedFiles) {
    for (u32 variant = 0; variant < 3; ++variant) {
        Array<u8> file;
        makeFont(file, variant == 1, variant == 2);
        test::fuzz(file.span(), [](Span<const u8> damaged) {
            Array<u8> copy;
            copy.resize(static_cast<u32>(damaged.size()));
            for (u32 i = 0; i < copy.size(); ++i) copy[i] = damaged[i];
            Font font;
            if (!font.load(move(copy))) return;
            GlyphOutline outline;
            GlyphBitmap bitmap;
            for (u32 glyph = 0; glyph < 6; ++glyph) {
                if (font.outline(glyph, outline)) rasterizeGlyph(outline, 16.0f, 0.25f, bitmap);
                font.advance(glyph);
                font.kerning(glyph, 2);
                font.glyph(U'A' + glyph);
            }
        });
    }
}

NT_TEST(Font, Coverage) {
    Array<u8> file;
    makeFont(file, false);
    Font font;
    NT_REQUIRE(font.load(move(file)));
    GlyphOutline outline;
    GlyphBitmap bitmap;
    font.outline(1, outline);
    rasterizeGlyph(outline, 20.0f, 0.0f, bitmap); // a square of 10 pixels, 2 to the right
    NT_EXPECT_EQ(bitmap.width, 10u);
    NT_EXPECT_EQ(bitmap.height, 10u);
    NT_EXPECT_EQ(bitmap.left, 2);
    NT_EXPECT_EQ(bitmap.top, -10);
    NT_EXPECT_EQ(total(bitmap), 100u * 255u);
    rasterizeGlyph(outline, 20.0f, 0.5f, bitmap);
    NT_EXPECT_EQ(bitmap.width, 11u);
    NT_EXPECT_EQ(static_cast<u32>(bitmap.pixels[0]), 128u);
    NT_EXPECT_EQ(static_cast<u32>(bitmap.pixels[10]), 128u);
    // The area of the curved glyph: between the parabola arcs 5/6 of the square around the points
    font.outline(2, outline);
    rasterizeGlyph(outline, 100.0f, 0.0f, bitmap);
    NT_EXPECT_NEAR(static_cast<f32>(total(bitmap)) / 255.0f, 1600.0f * 5.0f / 6.0f, 6.0f);

    // The distance passes one half where the edge is
    font.outline(1, outline);
    rasterizeGlyphDistance(outline, 40.0f, 4.0f, bitmap);
    NT_EXPECT_EQ(bitmap.left, 0);
    const u32 middle = bitmap.height / 2 * bitmap.width;
    NT_EXPECT_EQ(static_cast<u32>(bitmap.pixels[middle]), 16u);      // 3.5 pixels outside
    NT_EXPECT_EQ(static_cast<u32>(bitmap.pixels[middle + 4]), 143u); // half a pixel inside
    NT_EXPECT_EQ(static_cast<u32>(bitmap.pixels[middle + 12]), 255u);
}

NT_TEST(Font, Builtin) {
    Font font;
    font.loadBuiltin();
    GlyphOutline outline;
    GlyphBitmap bitmap;
    for (char32_t c = U'!'; c < 127; ++c) {
        const u32 glyph = font.glyph(c);
        NT_EXPECT(glyph != 0);
        NT_EXPECT(font.advance(glyph) > 0.1f && font.advance(glyph) < 1.0f);
        NT_REQUIRE(font.outline(glyph, outline));
        NT_EXPECT(outline.max.y <= font.metrics().ascent && outline.min.y >= -font.metrics().descent);
        NT_EXPECT(outline.min.x > -0.01f && outline.max.x < font.advance(glyph) + 0.01f);
        rasterizeGlyph(outline, 16.0f, 0.0f, bitmap);
        NT_EXPECT(total(bitmap) > 255u);
    }
    const char32_t more[] = {U'\u00E4', U'\u00D6', U'\u00DF', U'\u0159', U'\u20AC', U'\u2192'};
    for (const char32_t c : more) NT_EXPECT(font.glyph(c) != 0);
    // Every letter of the European languages with Latin script
    const StringView alphabets = "\u010D\u010F\u011B\u0148\u0159\u0161\u0165\u016F\u017E\u013E\u013A\u0155\u0105\u0119\u0142\u0144\u015B\u017A\u017C\u0151\u0171\u0103\u0219\u021B\u011F\u0131\u015F\u0101\u0113\u0123\u012B\u0137\u013C\u0146\u016B\u0117\u012F\u0173\u0111\u00F0\u00FE\u00F8\u00E6\u0153\u010B\u0121\u0127"
                                 "\u010C\u010E\u011A\u0147\u0158\u0160\u0164\u016E\u017D\u013D\u0139\u0154\u0104\u0118\u0141\u0143\u015A\u0179\u017B\u0150\u0170\u0102\u0218\u021A\u011E\u0130\u015E\u0100\u0112\u0122\u012A\u0136\u013B\u0145\u016A\u0116\u012E\u0172\u0110\u00D0\u00DE\u00D8\u00C6\u0152\u010A\u0120\u0126";
    for (usize at = 0; at < alphabets.size();) {
        const char32_t c = decodeUtf8(alphabets, at);
        const u32 glyph = font.glyph(c);
        if (glyph == 0) NT_LOG_WARNING("FontTests", "No letter for U+%04X", static_cast<u32>(c));
        NT_EXPECT(glyph != 0);
        NT_REQUIRE(font.outline(glyph, outline));
        const bool fits = outline.max.y <= font.metrics().ascent && outline.min.y >= -font.metrics().descent && outline.max.x < font.advance(glyph) + 0.01f;
        if (!fits) {
            NT_LOG_WARNING("FontTests", "U+%04X is %.3f to %.3f high and %.3f wide (%.3f)", static_cast<u32>(c), static_cast<f64>(outline.min.y),
                           static_cast<f64>(outline.max.y), static_cast<f64>(outline.max.x), static_cast<f64>(font.advance(glyph)));
        }
        NT_EXPECT(fits);
    }
    NT_EXPECT_EQ(font.glyph(U'\u4E00'), 0u);
    NT_EXPECT(font.advance(font.glyph(U'\u00C4')) == font.advance(font.glyph(U'A')));
    NT_EXPECT(font.outline(0, outline)); // the box
    NT_EXPECT(!font.outline(font.glyph(U' '), outline));

    // Icons and other scripts come from the next font
    Array<u8> file;
    makeFont(file, false);
    Font small;
    NT_REQUIRE(small.load(move(file)));
    FontFamily family;
    family.fonts.pushAll(&small, &font);
    u32 which = 9, glyph = 9;
    family.find(U'A', which, glyph);
    NT_EXPECT_EQ(which, 0u);
    family.find(U'z', which, glyph);
    NT_EXPECT_EQ(which, 1u);
    family.find(U'\u4E00', which, glyph);
    NT_EXPECT(which == 0 && glyph == 0);
}

#if !defined(__wasm__)
// Pictures to look at, with the system's fonts beside the built-in one.
NT_TEST(Font, Specimen) {
    asset::Image page;
    page.width = 1100;
    page.height = 620;
    page.pixels.resize(page.width * page.height * 4);
    for (u8& p : page.pixels) p = 255;
    f32 y = 10.0f;
    const auto write = [&](const Font& font, f32 size, StringView text, bool distance) {
        f32 x = 10.0f;
        y += size * font.metrics().lineHeight();
        const f32 baseline = floor(y - size * font.metrics().descent);
        GlyphOutline outline;
        GlyphBitmap bitmap;
        u32 previous = 0;
        for (usize i = 0; i < text.size();) {
            const u32 glyph = font.glyph(decodeUtf8(text, i));
            x += font.kerning(previous, glyph) * size;
            previous = glyph;
            if (font.outline(glyph, outline)) {
                if (distance) rasterizeGlyphDistance(outline, size, 4.0f, bitmap);
                else rasterizeGlyph(outline, size, x - floor(x), bitmap);
                for (u32 py = 0; py < bitmap.height; ++py) {
                    for (u32 px = 0; px < bitmap.width; ++px) {
                        const i32 tx = static_cast<i32>(floor(x)) + bitmap.left + static_cast<i32>(px), ty = static_cast<i32>(baseline) + bitmap.top + static_cast<i32>(py);
                        if (tx < 0 || ty < 0 || tx >= static_cast<i32>(page.width) || ty >= static_cast<i32>(page.height)) continue;
                        u8* p = page.pixels.data() + (static_cast<u32>(ty) * page.width + static_cast<u32>(tx)) * 4;
                        const u8 shade = static_cast<u8>(255 - bitmap.pixels[py * bitmap.width + px]);
                        for (u32 c = 0; c < 3; ++c) p[c] = min(p[c], shade);
                    }
                }
            }
            x += font.advance(glyph) * size;
        }
    };
    Font builtin, bold, system;
    builtin.loadBuiltin();
    bold.loadBuiltin(1.6f);
    const StringView pangram = "The quick brown fox jumps over the lazy dog. AVATAR To Ty 0123456789 (x + y) * 42% @home #1 \"quoted\" {a[i]}";
    const f32 sizes[] = {12.0f, 14.0f, 16.0f, 20.0f};
    for (const f32 size : sizes) write(builtin, size, pangram, false);
    write(bold, 16.0f, pangram, false);
    write(builtin, 34.0f, "ABCDEFGHIJKLMNOPQRSTUVWXYZ &$?!;:'", false);
    write(builtin, 34.0f, "abcdefghijklmnopqrstuvwxyz ~^<>=|\\/_", false);
    write(builtin, 28.0f, "\u010F\u013E\u0165\u013D\u013A\u0125 \u00C4\u00D6\u00DC \u00E4\u00F6\u00FC\u00DF \u00E9\u00E8\u00EA\u00E7 \u00E5\u00F8\u00E6 \u0159\u0161\u017E \u0142\u0105 \u20AC\u00A3\u00A5\u00A7\u00B0\u00B5 \u2190\u2191\u2192\u2193 \u2713\u2715 \u25B2\u25BC\u25CF \u201Cx\u201D \u2014 \u2026", false);
    write(builtin, 40.0f, "Distances", true);
    const char* const paths[] = {"C:/Windows/Fonts/segoeui.ttf", "C:/Windows/Fonts/arial.ttf", "C:/Windows/Fonts/cambria.ttc"};
    for (const char* path : paths) {
        Array<u8> data;
        if (platform::readFile(path, data) != platform::FileError::None) continue;
        NT_REQUIRE(system.load(move(data)));
        NT_EXPECT(!system.name().empty());
        write(system, 16.0f, pangram, false);
        write(system, 26.0f, "AVATAR To Ty \u00C4\u00E9\u0159 \u0416\u0444 \u03A9\u03BB", false);
    }
    platform::createDirectory("RenderTestOutput");
    Array<u8> png;
    asset::encodePng(page, png);
    platform::writeFile("RenderTestOutput/ui_fonts.png", png.data(), png.size());
}
#endif
