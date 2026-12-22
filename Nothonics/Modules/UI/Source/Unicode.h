#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>

// What the layout of text has to know about characters. Tables in UnicodeData.cpp.
namespace nt::ui::unicode {

enum class Bidi : u8 { L, R, AL, EN, ES, ET, AN, CS, NSM, BN, B, S, WS, ON, LRE, LRO, RLE, RLO, PDF, LRI, RLI, FSI, PDI };
// Classes of UAX 14, after its rule LB1; some split as its other rules need it
enum class Break : u8 {
    AL, HL, NU, ID, IDcn, CM, ZWJ, SP, BK, CR, LF, NL, ZW, WJ, GL, CB, B2, BA, BB, HY, Hyphen, CL, CP, EX, IN, NS, OP, QU, QUi, QUf, IS, PO, PR, SY, EB, EM, RI,
    H2, H3, JL, JV, JT, AP, AK, DC, AS, VF, VI
};
enum class Joining : u8 { U, R, L, D, C, T };

struct Properties {
    u16 bits = 0;
    Bidi bidi() const { return static_cast<Bidi>(bits & 31); }
    Break lineBreak() const { return static_cast<Break>(bits >> 5 & 63); }
    Joining joining() const { return static_cast<Joining>(bits >> 11 & 7); }
    bool mark() const { return bits >> 14 & 1; } // belongs to the character before it
    bool wide() const { return bits >> 15; }     // East Asian
};
Properties properties(char32_t c);
char32_t mirrored(char32_t c); // brackets and such, for text from right to left
bool ignorable(char32_t c);    // not to be seen: joiners, direction marks

// The levels of the bidirectional algorithm (UAX 9) up to its rule I2, for one paragraph. Odd: right to left.
// `base`: 0 left to right, 1 right to left, 2 as its first letter. Returns the level of the paragraph.
u8 resolveLevels(Span<const char32_t> text, u8 base, Array<u8>& levels);
// Rule L1 for one line: trailing spaces and what is before tabs get the paragraph's level.
void resetWhitespace(Span<const char32_t> line, u8 paragraph, Span<u8> levels);
// Rule L2: which one comes first, second, ... from the left.
void visualOrder(Span<const u8> levels, Array<u32>& order);

// Whether a line can end after each character (UAX 14); after the last one always.
void lineBreaks(Span<const char32_t> text, Array<bool>& after);

extern const u32 kRunCount, kMirrorCount, kBracketCount;
extern const u32 kRunStarts[];
extern const u16 kRunValues[];
extern const u16 kMirrors[][2];
extern const u16 kBrackets[][3];

} // namespace nt::ui::unicode
