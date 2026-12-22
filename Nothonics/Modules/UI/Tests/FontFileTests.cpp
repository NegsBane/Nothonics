#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Utf.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>
#include <Nothonics/UI/FontFile.h>
#include <Nothonics/UI/Text.h>

using namespace nt;
using namespace nt::ui;

#if !defined(__wasm__)
namespace {

Span<const u8> bytesOf(StringView text) { return {reinterpret_cast<const u8*>(text.data()), text.size()}; }

bool sameOutline(const Font& a, const Font& b, u32 glyph) {
    GlyphOutline x, y;
    a.outline(glyph, x);
    b.outline(glyph, y);
    if (x.segments.size() != y.segments.size()) return false;
    for (u32 i = 0; i < x.segments.size(); ++i) {
        const GlyphOutline::Segment &s = x.segments[i], &o = y.segments[i];
        if (!(s.from == o.from && s.control == o.control && s.to == o.to && s.line == o.line)) return false;
    }
    return true;
}

} // namespace

// With the fonts of Windows, if they are there. (FontTests.cpp has subsets of made-up fonts of both kinds.)
NT_TEST(FontFile, RealFonts) {
    constexpr const char* kPaths[] = {"C:/Windows/Fonts/segoeui.ttf", "C:/Windows/Fonts/arial.ttf", "C:/Windows/Fonts/cambria.ttc", "C:/Windows/Fonts/Gabriola.ttf"};
    const StringView sample = "Office fjord affluent, \u00C4rger e\u0301a\u0308 \u0627\u0644\u0633\u0644\u0627\u0645 \u0639\u0644\u064A\u0643\u0645 (abc) 12%";
    for (const char* path : kPaths) {
        Array<u8> data, small;
        if (platform::readFile(path, data) != platform::FileError::None) continue;
        const u32 size = data.size();
        const auto load = [&](StringView name, Array<u8>& out) {
            if (name == "@Text.json") {
                const StringView text = "{\"a\": [\"\\u00C4\\u062a\"]}";
                out.resize(static_cast<u32>(text.size()));
                __builtin_memcpy(out.data(), text.data(), text.size());
                return true;
            }
            out = data;
            return name == "@Real.ttf";
        };
        Font whole, part;
        String error;
        NT_REQUIRE(whole.load(data));
        const char* const text = R"({"file": "@Real.ttf", "characters": ["U+0020-007E", "U+0300-0308", "U+0620-0652"], "charactersOf": ["@Text.json"]})";
        if (!NT_EXPECT(makeFontFile(bytesOf(text), load, small, &error) && loadFont(small.span(), load, part, &error))) {
            NT_LOG_ERROR("UiTests", "%s: %s", path, error.cStr());
            continue;
        }
        NT_LOG_INFO("UiTests", "%s: %u of %u KB, %u of %u glyphs", path, small.size() / 1024, size / 1024, part.glyphCount(), whole.glyphCount());
        NT_EXPECT(small.size() < size * 0.7f && part.name() == whole.name() && part.metrics().ascent == whole.metrics().ascent);
        NT_EXPECT(part.glyph(U'\u00C4') == whole.glyph(U'\u00C4') && part.glyph(U'\u00C4') != 0 && part.glyph(U'\u00D6') == 0 && part.glyph(U'\u2026') == whole.glyph(U'\u2026'));
        // The same text looks the same.
        FontFamily families[2];
        families[0].fonts.push(&whole);
        families[1].fonts.push(&part);
        TextLayout layouts[2];
        for (u32 i = 0; i < 2; ++i) layouts[i].build({&families[i], 20.0f}, sample, 0.0f);
        NT_REQUIRE(layouts[0].glyphs().size() == layouts[1].glyphs().size());
        for (u32 g = 0; g < layouts[0].glyphs().size(); ++g) {
            const TextLayout::Glyph &a = layouts[0].glyphs()[g], &b = layouts[1].glyphs()[g];
            NT_EXPECT(a.glyph == b.glyph && a.x == b.x && a.y == b.y && sameOutline(whole, part, a.glyph));
        }
        // Everything stays without a list.
        Array<u8> all;
        Font copy;
        NT_REQUIRE(makeFontSubset(whole, {}, all) && copy.load(move(all)));
        u32 different = 0;
        for (u32 c = 0; c < 0x30000; c += c < 0x3000 ? 1 : 7) different += copy.glyph(static_cast<char32_t>(c)) != whole.glyph(static_cast<char32_t>(c));
        for (u32 g = 0; g < whole.glyphCount(); g += 13) different += !sameOutline(whole, copy, g) || whole.advance(g) != copy.advance(g);
        NT_EXPECT_EQ(different, 0u);
    }
    Font font;
    String error;
    const auto nothing = [](StringView, Array<u8>&) { return false; };
    const char* const wrong[] = {"{}", R"({"file": "@Real.ttf"})", R"({"file": 5})", "abc"};
    for (const char* bad : wrong) {
        error.clear();
        NT_EXPECT(!loadFont(bytesOf(bad), nothing, font, &error) && !error.empty());
    }
}
#endif
