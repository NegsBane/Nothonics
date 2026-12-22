#include "../Source/Unicode.h"
#include "UnicodeCases.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Number.h>
#include <Nothonics/Core/StringView.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::ui;

namespace {

StringView next(StringView& text, char separator) {
    const usize at = text.find(separator);
    const StringView part = at == StringView::kNotFound ? text : text.substr(0, at);
    text = at == StringView::kNotFound ? StringView() : text.substr(at + 1, text.size() - at - 1);
    return part;
}

// A line of BidiCharacterTest.txt
bool bidiCase(StringView line) {
    StringView characters = next(line, ';');
    u32 base = 0, level = 0;
    parseU32(next(line, ';'), base);
    parseU32(next(line, ';'), level);
    StringView wantedLevels = next(line, ';'), wantedOrder = line;
    Array<char32_t> text;
    while (!characters.empty()) {
        u32 c = 0;
        parseU32(next(characters, ' '), c, 16);
        text.push(static_cast<char32_t>(c));
    }
    Array<u8> levels, seen;
    if (unicode::resolveLevels(text.span(), static_cast<u8>(base), levels) != level) return false;
    unicode::resetWhitespace(text.span(), static_cast<u8>(level), levels.span());
    Array<u32> places, order;
    for (u32 i = 0; i < text.size(); ++i) {
        const StringView wanted = next(wantedLevels, ' ');
        u32 value = 0;
        if (wanted == "x") continue; // removed
        parseU32(wanted, value);
        if (levels[i] != value) return false;
        seen.push(levels[i]);
        places.push(i);
    }
    unicode::visualOrder(seen.span(), order);
    for (const u32 o : order) {
        u32 value = 0;
        parseU32(next(wantedOrder, ' '), value);
        if (places[o] != value) return false;
    }
    return true;
}

// A line of LineBreakTest.txt, with x and /
bool breakCase(StringView line) {
    next(line, ' ');
    Array<char32_t> text;
    Array<bool> wanted, after;
    while (!line.empty()) {
        u32 c = 0;
        parseU32(next(line, ' '), c, 16);
        text.push(static_cast<char32_t>(c));
        wanted.push(next(line, ' ') == "/");
    }
    unicode::lineBreaks(text.span(), after);
    for (u32 i = 0; i < text.size(); ++i) {
        if (after[i] != wanted[i]) return false;
    }
    return true;
}

} // namespace

NT_TEST(Unicode, Directions) {
    u32 wrong = 0;
    for (const char* line : kBidiCases) {
        if (bidiCase(line)) continue;
        if (++wrong <= 5) NT_LOG_WARNING("UnicodeTests", "%s", line);
    }
    NT_EXPECT_EQ(wrong, 0u);
}

NT_TEST(Unicode, LineBreaks) {
    u32 wrong = 0;
    for (const char* line : kLineBreakCases) {
        if (breakCase(line)) continue;
        if (++wrong <= 8) NT_LOG_WARNING("UnicodeTests", "%s", line);
    }
    NT_EXPECT_EQ(wrong, 0u);
}

NT_TEST(Unicode, Properties) {
    using namespace unicode;
    NT_EXPECT(properties(U'a').bidi() == Bidi::L && properties(U'\u05D0').bidi() == Bidi::R && properties(U'\u0628').bidi() == Bidi::AL);
    NT_EXPECT(properties(U'\u0628').joining() == Joining::D && properties(U'\u0627').joining() == Joining::R);
    NT_EXPECT(properties(U'\u0301').mark() && !properties(U'e').mark());
    NT_EXPECT(properties(U'\u4E00').wide() && properties(U'\u4E00').lineBreak() == Break::ID);
    NT_EXPECT_EQ(static_cast<u32>(mirrored(U'(')), static_cast<u32>(U')'));
    NT_EXPECT_EQ(static_cast<u32>(mirrored(U'a')), static_cast<u32>(U'a'));
    properties(static_cast<char32_t>(0xFFFFFFFF)); // whatever comes
}
