#include "Unicode.h"

#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::ui::unicode {

namespace {

constexpr u8 kMaxLevel = 125;
constexpr u32 kNone = kMaxU32;

bool isIsolate(Bidi c) { return c == Bidi::LRI || c == Bidi::RLI || c == Bidi::FSI; }
bool isRemoved(Bidi c) { return c == Bidi::LRE || c == Bidi::LRO || c == Bidi::RLE || c == Bidi::RLO || c == Bidi::PDF || c == Bidi::BN; }
bool isNeutral(Bidi c) { return c == Bidi::B || c == Bidi::S || c == Bidi::WS || c == Bidi::ON || isIsolate(c) || c == Bidi::PDI; }

// 1 or 0 as the first strong character outside of isolates; `otherwise` without one. Up to the PDI that ends an isolate.
u8 firstStrong(Span<const Bidi> classes, u32 from, u8 otherwise, bool toPdi) {
    u32 depth = 0;
    for (u32 i = from; i < classes.size(); ++i) {
        const Bidi c = classes[i];
        if (isIsolate(c)) ++depth;
        else if (c == Bidi::PDI) {
            if (depth == 0 && toPdi) break;
            if (depth > 0) --depth;
        } else if (depth == 0) {
            if (c == Bidi::L) return 0;
            if (c == Bidi::R || c == Bidi::AL) return 1;
        }
    }
    return otherwise;
}

const u16* bracketOf(char32_t c) {
    if (c > 0xFFFF) return nullptr;
    u32 low = 0, high = kBracketCount;
    while (low < high) {
        const u32 middle = (low + high) / 2;
        if (kBrackets[middle][0] < c) low = middle + 1;
        else high = middle;
    }
    return low < kBracketCount && kBrackets[low][0] == c ? kBrackets[low] : nullptr;
}

u16 canonicalBracket(u16 c) { return c == 0x2329 ? 0x3008 : c == 0x232A ? 0x3009 : c; }

// Rules W1 to N2 and I for the characters `at` of one isolating run sequence.
void resolveSequence(Span<const char32_t> text, Span<const Bidi> original, Span<Bidi> classes, Span<u8> levels, Span<const u32> at, Bidi before, Bidi after) {
    const u32 count = static_cast<u32>(at.size());
    const u8 level = levels[at[0]];
    const Bidi embedding = level & 1 ? Bidi::R : Bidi::L;
    const auto c = [&](u32 i) -> Bidi& { return classes[at[i]]; };
    // W1 to W3
    Bidi strong = before;
    for (u32 i = 0; i < count; ++i) {
        if (c(i) == Bidi::NSM) {
            const Bidi previous = i == 0 ? before : c(i - 1);
            c(i) = isIsolate(previous) || previous == Bidi::PDI ? Bidi::ON : previous;
        }
    }
    for (u32 i = 0; i < count; ++i) {
        if (c(i) == Bidi::L || c(i) == Bidi::R || c(i) == Bidi::AL) strong = c(i);
        else if (c(i) == Bidi::EN && strong == Bidi::AL) c(i) = Bidi::AN;
    }
    for (u32 i = 0; i < count; ++i) {
        if (c(i) == Bidi::AL) c(i) = Bidi::R;
    }
    // W4: a separator between two numbers
    for (u32 i = 1; i + 1 < count; ++i) {
        if (c(i) == Bidi::ES && c(i - 1) == Bidi::EN && c(i + 1) == Bidi::EN) c(i) = Bidi::EN;
        else if (c(i) == Bidi::CS && c(i - 1) == c(i + 1) && (c(i - 1) == Bidi::EN || c(i - 1) == Bidi::AN)) c(i) = c(i - 1);
    }
    // W5, W6: percent signs and the like beside a number
    for (u32 i = 0; i < count; ++i) {
        if (c(i) != Bidi::ET) continue;
        u32 end = i;
        while (end < count && c(end) == Bidi::ET) ++end;
        const bool number = (i > 0 && c(i - 1) == Bidi::EN) || (end < count && c(end) == Bidi::EN);
        for (u32 k = i; k < end; ++k) c(k) = number ? Bidi::EN : Bidi::ON;
        i = end - 1;
    }
    for (u32 i = 0; i < count; ++i) {
        if (c(i) == Bidi::ES || c(i) == Bidi::CS) c(i) = Bidi::ON;
    }
    // W7
    strong = before;
    for (u32 i = 0; i < count; ++i) {
        if (c(i) == Bidi::L || c(i) == Bidi::R) strong = c(i);
        else if (c(i) == Bidi::EN && strong == Bidi::L) c(i) = Bidi::L;
    }
    // N0: both brackets of a pair go one way
    struct Pair {
        u32 open, close;
    };
    struct Opening {
        u16 closing;
        u32 at;
    };
    Array<Pair> pairs;
    Opening stack[63];
    u32 depth = 0;
    for (u32 i = 0; i < count; ++i) {
        if (c(i) != Bidi::ON) continue;
        const u16* bracket = bracketOf(text[at[i]]);
        if (!bracket) continue;
        if (bracket[2]) {
            if (depth == 63) break;
            stack[depth++] = {canonicalBracket(bracket[1]), i};
            continue;
        }
        for (u32 d = depth; d-- > 0;) {
            if (stack[d].closing != canonicalBracket(bracket[0])) continue;
            pairs.push({stack[d].at, i});
            depth = d;
            break;
        }
    }
    sort(pairs.span(), [](const Pair& a, const Pair& b) { return a.open < b.open; });
    const auto direction = [&](u32 i) { return c(i) == Bidi::L ? Bidi::L : c(i) == Bidi::R || c(i) == Bidi::EN || c(i) == Bidi::AN ? Bidi::R : Bidi::ON; };
    for (const Pair& pair : pairs) {
        bool same = false, other = false;
        for (u32 i = pair.open + 1; i < pair.close && !same; ++i) {
            const Bidi d = direction(i);
            same = d == embedding;
            other = other || (d != Bidi::ON && d != embedding);
        }
        Bidi result = Bidi::ON;
        if (same) {
            result = embedding;
        } else if (other) {
            Bidi context = before;
            for (u32 i = pair.open; i-- > 0;) {
                if (direction(i) == Bidi::ON) continue;
                context = direction(i);
                break;
            }
            result = context != embedding ? context : embedding;
        }
        if (result == Bidi::ON) continue;
        const u32 both[] = {pair.open, pair.close};
        for (const u32 b : both) {
            c(b) = result;
            for (u32 i = b + 1; i < count && original[at[i]] == Bidi::NSM; ++i) c(i) = result;
        }
    }
    // N1, N2: the rest goes with what is on both sides, or with the embedding
    for (u32 i = 0; i < count; ++i) {
        if (!isNeutral(c(i))) continue;
        u32 end = i;
        while (end < count && isNeutral(c(end))) ++end;
        const Bidi left = i == 0 ? before : direction(i - 1), right = end == count ? after : direction(end);
        for (u32 k = i; k < end; ++k) c(k) = left == right ? left : embedding;
        i = end - 1;
    }
    for (u32 i = 0; i < count; ++i) {
        const Bidi final = c(i);
        if (level & 1) levels[at[i]] = static_cast<u8>(final == Bidi::R ? level : level + 1);
        else levels[at[i]] = static_cast<u8>(final == Bidi::R ? level + 1 : final == Bidi::L ? level : level + 2);
    }
}

} // namespace

Properties properties(char32_t c) {
    // Latin letters are most of all text
    static u16 direct[0x250];
    static bool ready = false;
    const auto search = [](u32 code) {
        u32 low = 0, high = kRunCount;
        while (high - low > 1) {
            const u32 middle = (low + high) / 2;
            if (kRunStarts[middle] <= code) low = middle;
            else high = middle;
        }
        return kRunValues[low];
    };
    if (c < 0x250) {
        if (!__atomic_load_n(&ready, __ATOMIC_ACQUIRE)) {
            for (u32 i = 0; i < 0x250; ++i) __atomic_store_n(&direct[i], search(i), __ATOMIC_RELAXED); // the same from every thread
            __atomic_store_n(&ready, true, __ATOMIC_RELEASE);
        }
        return {__atomic_load_n(&direct[c], __ATOMIC_RELAXED)};
    }
    return {search(static_cast<u32>(c))};
}

char32_t mirrored(char32_t c) {
    if (c > 0xFFFF) return c;
    u32 low = 0, high = kMirrorCount;
    while (low < high) {
        const u32 middle = (low + high) / 2;
        if (kMirrors[middle][0] < c) low = middle + 1;
        else high = middle;
    }
    return low < kMirrorCount && kMirrors[low][0] == c ? static_cast<char32_t>(kMirrors[low][1]) : c;
}

bool ignorable(char32_t c) {
    return c == 0xAD || c == 0x61C || (c >= 0x200B && c <= 0x200F) || (c >= 0x202A && c <= 0x202E) || (c >= 0x2060 && c <= 0x206F) || (c >= 0xFE00 && c <= 0xFE0F) || c == 0xFEFF ||
           (c >= 0xE0000 && c <= 0xE0FFF);
}

// --- Directions --------------------------------------------------------------------------------------------------

u8 resolveLevels(Span<const char32_t> text, u8 base, Array<u8>& levels) {
    const u32 count = static_cast<u32>(text.size());
    Array<Bidi> original, classes;
    original.resize(count);
    levels.resize(count);
    for (u32 i = 0; i < count; ++i) original[i] = properties(text[i]).bidi();
    const u8 paragraph = base < 2 ? base : firstStrong(original.span(), 0, 0, false);
    classes = original;

    // X1 to X8: embeddings, overrides and isolates
    struct Status {
        u8 level;
        Bidi override; // ON: none
        bool isolate;
    };
    Status stack[kMaxLevel + 2];
    u32 depth = 1, overflowIsolates = 0, overflowEmbeddings = 0, validIsolates = 0;
    stack[0] = {paragraph, Bidi::ON, false};
    // Which PDI ends an isolate (BD9)
    Array<u32> partner, open;
    partner.resize(count);
    for (u32& p : partner) p = kNone;
    for (u32 i = 0; i < count; ++i) {
        if (isIsolate(original[i])) open.push(i);
        else if (original[i] == Bidi::PDI && !open.empty()) {
            partner[open.back()] = i;
            partner[i] = open.back();
            open.pop();
        }
    }
    for (u32 i = 0; i < count; ++i) {
        const Bidi c = original[i];
        const Status& top = stack[depth - 1];
        const auto next = [&](bool right) { return static_cast<u8>(right ? (top.level + 1) | 1 : (top.level + 2) & ~1); };
        switch (c) {
        case Bidi::RLE:
        case Bidi::LRE:
        case Bidi::RLO:
        case Bidi::LRO: {
            levels[i] = top.level;
            const u8 level = next(c == Bidi::RLE || c == Bidi::RLO);
            if (level <= kMaxLevel && overflowIsolates == 0 && overflowEmbeddings == 0) stack[depth++] = {level, c == Bidi::RLO ? Bidi::R : c == Bidi::LRO ? Bidi::L : Bidi::ON, false};
            else if (overflowIsolates == 0) ++overflowEmbeddings;
            break;
        }
        case Bidi::RLI:
        case Bidi::LRI:
        case Bidi::FSI: {
            levels[i] = top.level;
            if (top.override != Bidi::ON) classes[i] = top.override;
            const u8 level = next(c == Bidi::RLI || (c == Bidi::FSI && firstStrong(original.span(), i + 1, 0, true) == 1));
            if (level <= kMaxLevel && overflowIsolates == 0 && overflowEmbeddings == 0) {
                ++validIsolates;
                stack[depth++] = {level, Bidi::ON, true};
            } else {
                ++overflowIsolates;
            }
            break;
        }
        case Bidi::PDI: {
            if (overflowIsolates > 0) {
                --overflowIsolates;
            } else if (validIsolates > 0) {
                overflowEmbeddings = 0;
                while (!stack[depth - 1].isolate) --depth;
                --depth;
                --validIsolates;
            }
            const Status& now = stack[depth - 1];
            levels[i] = now.level;
            if (now.override != Bidi::ON) classes[i] = now.override;
            break;
        }
        case Bidi::PDF:
            levels[i] = top.level;
            if (overflowIsolates > 0) break;
            if (overflowEmbeddings > 0) --overflowEmbeddings;
            else if (!top.isolate && depth >= 2) --depth;
            break;
        case Bidi::B: levels[i] = paragraph; break;
        case Bidi::BN: levels[i] = top.level; break;
        default:
            levels[i] = top.level;
            if (top.override != Bidi::ON) classes[i] = top.override;
            break;
        }
    }

    // X10: runs of one level, joined over the isolates between them
    struct Run {
        u32 begin, end; // in `kept`
    };
    Array<u32> kept, runOf; // characters that X9 does not remove
    Array<Run> runs;
    runOf.resize(count);
    for (u32 i = 0; i < count; ++i) {
        if (isRemoved(original[i])) continue;
        if (runs.empty() || levels[kept.back()] != levels[i]) runs.push({kept.size(), kept.size()});
        runOf[i] = runs.size() - 1;
        kept.push(i);
        runs.back().end = kept.size();
    }
    Array<u8> embedded = levels; // those of rule X, for the ends of the sequences
    Array<u32> sequence;
    for (const Run& start : runs) {
        const u32 head = kept[start.begin];
        if (original[head] == Bidi::PDI && partner[head] != kNone) continue; // belongs to an earlier one
        sequence.clear();
        const Run* run = &start;
        for (;;) {
            for (u32 k = run->begin; k < run->end; ++k) sequence.push(kept[k]);
            const u32 last = kept[run->end - 1];
            if (!isIsolate(original[last]) || partner[last] == kNone) break;
            run = &runs[runOf[partner[last]]];
        }
        const u8 level = embedded[head];
        const u8 before = start.begin > 0 ? embedded[kept[start.begin - 1]] : paragraph;
        const bool open_ = isIsolate(original[kept[run->end - 1]]);
        const u8 after = run->end < kept.size() && !open_ ? embedded[kept[run->end]] : paragraph;
        resolveSequence(text, original.span(), classes.span(), levels.span(), sequence.span(), max(level, before) & 1 ? Bidi::R : Bidi::L, max(level, after) & 1 ? Bidi::R : Bidi::L);
    }
    // Those removed go with what is before them
    for (u32 i = 0; i < count; ++i) {
        if (isRemoved(original[i])) levels[i] = i > 0 ? levels[i - 1] : paragraph;
    }
    return paragraph;
}

void resetWhitespace(Span<const char32_t> line, u8 paragraph, Span<u8> levels) {
    bool trailing = true;
    for (u32 i = static_cast<u32>(line.size()); i-- > 0;) {
        const Bidi c = properties(line[i]).bidi();
        if (c == Bidi::B || c == Bidi::S) trailing = true;
        else if (c != Bidi::WS && !isIsolate(c) && c != Bidi::PDI && !isRemoved(c)) trailing = false;
        if (trailing) levels[i] = paragraph;
    }
}

void visualOrder(Span<const u8> levels, Array<u32>& order) {
    const u32 count = static_cast<u32>(levels.size());
    order.resize(count);
    u8 highest = 0, lowestOdd = 255;
    for (u32 i = 0; i < count; ++i) {
        order[i] = i;
        highest = max(highest, levels[i]);
        if (levels[i] & 1) lowestOdd = min(lowestOdd, levels[i]);
    }
    for (u32 level = highest; level >= lowestOdd && level > 0; --level) {
        for (u32 i = 0; i < count; ++i) {
            if (levels[order[i]] < level) continue;
            u32 end = i;
            while (end < count && levels[order[end]] >= level) ++end;
            for (u32 a = i, b = end - 1; a < b; ++a, --b) swap(order[a], order[b]);
            i = end;
        }
    }
}

// --- Lines -------------------------------------------------------------------------------------------------------

void lineBreaks(Span<const char32_t> text, Array<bool>& after) {
    using enum Break;
    const u32 count = static_cast<u32>(text.size());
    after.resize(count);
    for (bool& a : after) a = false;
    if (count == 0) return;
    after[count - 1] = true;

    // LB9, LB10: a character with its marks is one
    struct Unit {
        Break kind;
        bool wide, joiner; // ends with a ZWJ
        u32 last;
    };
    Array<Unit> units;
    const auto carries = [](Break b) { return b != BK && b != CR && b != LF && b != NL && b != SP && b != ZW; };
    for (u32 i = 0; i < count; ++i) {
        const Properties p = properties(text[i]);
        const Break kind = p.lineBreak();
        if (kind == CM || kind == ZWJ) {
            if (!units.empty() && carries(units.back().kind)) {
                units.back().last = i;
                units.back().joiner = kind == ZWJ;
                continue;
            }
            units.push({AL, false, kind == ZWJ, i});
            continue;
        }
        units.push({kind, p.wide(), false, i});
    }

    const u32 total = units.size();
    const auto is = [](Break b, auto... kinds) { return ((b == kinds) || ...); };
    const auto quote = [&](Break b) { return is(b, QU, QUi, QUf); };
    const auto letter = [&](Break b) { return is(b, AL, HL, DC); };
    const auto hangul = [&](Break b) { return is(b, JL, JV, JT, H2, H3); };
    const auto picture = [&](Break b) { return is(b, ID, IDcn, EB, EM); };
    const auto after2 = [&](Break b) { return b == BA || b == Hyphen; };
    u32 flags = 0;  // regional indicators in a row
    // The last one before i's spaces
    u32 solid = 0;
    // A number with its separators ends here; or that and a closing bracket
    bool number = false, closed = false;
    for (u32 i = 0; i + 1 < total; ++i) {
        const Unit& ua = units[i];
        const Unit& ub = units[i + 1];
        const Break a = ua.kind, b = ub.kind;
        if (a != SP) solid = i;
        flags = a == RI ? flags + 1 : 0;
        closed = number && (a == CL || a == CP);
        number = a == NU || (number && (a == SY || a == IS));
        const Break s = units[solid].kind;
        const bool sees = a != SP || solid != i; // s is valid
        const u32 next = i + 2;
        const auto decide = [&]() -> bool {
            if (a == BK || (a == CR && b != LF) || a == LF || a == NL) return true;
            if (a == CR) return false;
            if (is(b, BK, CR, LF, NL, SP, ZW)) return false;
            if (sees && s == ZW) return true;                                 // LB8
            if (ua.joiner) return false;                                      // LB8a
            if (b == WJ || a == WJ || a == GL) return false;                  // LB11, LB12
            if (b == GL && !is(a, SP, BA, Hyphen, HY)) return false;          // LB12a
            if (is(b, CL, CP, EX, SY)) return false;                          // LB13
            if (sees && s == OP) return false;                                // LB14
            if (sees && s == QUi) {                                           // LB15a
                const Break p = solid > 0 ? units[solid - 1].kind : BK;
                if (is(p, BK, CR, LF, NL, OP, QU, QUi, QUf, GL, SP, ZW)) return false;
            }
            if (b == QUf) {                                                   // LB15b
                const Break n = next < total ? units[next].kind : BK;
                if (is(n, SP, GL, WJ, CL, QU, QUi, QUf, CP, EX, IS, SY, BK, CR, LF, NL, ZW)) return false;
            }
            if (a == SP && b == IS && next < total && units[next].kind == NU) return true; // LB15c
            if (b == IS) return false;                                        // LB15d
            if (sees && (s == CL || s == CP) && b == NS) return false;        // LB16
            if (sees && s == B2 && b == B2) return false;                     // LB17
            if (a == SP) return true;                                         // LB18
            if (is(b, QU, QUf) || is(a, QU, QUi)) return false;               // LB19
            if (quote(b) && (!ua.wide || next >= total || !units[next].wide)) return false; // LB19a
            if (quote(a) && (!ub.wide || i == 0 || !units[i - 1].wide)) return false;
            if (a == CB || b == CB) return true;                              // LB20
            if ((a == HY || a == Hyphen) && (b == AL || b == DC)) {           // LB20a
                const Break p = i > 0 ? units[i - 1].kind : BK;
                if (is(p, BK, CR, LF, NL, SP, ZW, CB, GL)) return false;
            }
            if (after2(b) || b == HY || b == NS || a == BB) return false;     // LB21
            if (i > 0 && units[i - 1].kind == HL && (a == HY || (after2(a) && !ua.wide)) && b != HL) return false; // LB21a
            if (a == SY && b == HL) return false;                             // LB21b
            if (b == IN) return false;                                        // LB22
            if ((letter(a) && b == NU) || (a == NU && letter(b))) return false; // LB23
            if ((a == PR && picture(b)) || (picture(a) && b == PO)) return false; // LB23a
            if (((a == PR || a == PO) && letter(b)) || (letter(a) && (b == PR || b == PO))) return false; // LB24
            if ((closed || number) && (b == PO || b == PR)) return false;     // LB25
            if (a == PO || a == PR) {
                if (b == NU) return false;
                if (b == OP && next < total && (units[next].kind == NU || (units[next].kind == IS && next + 1 < total && units[next + 1].kind == NU))) return false;
            }
            if ((a == HY || a == IS || number) && b == NU) return false;
            if (a == JL && is(b, JL, JV, H2, H3)) return false;               // LB26
            if ((a == JV || a == H2) && (b == JV || b == JT)) return false;
            if ((a == JT || a == H3) && b == JT) return false;
            if ((hangul(a) && b == PO) || (a == PR && hangul(b))) return false; // LB27
            if (letter(a) && letter(b)) return false;                         // LB28
            if (a == AP && is(b, AK, DC, AS)) return false;                   // LB28a
            if (is(a, AK, DC, AS) && (b == VF || b == VI)) return false;
            if (i > 0 && is(units[i - 1].kind, AK, DC, AS) && a == VI && (b == AK || b == DC)) return false;
            if (is(a, AK, DC, AS) && is(b, AK, DC, AS) && next < total && units[next].kind == VF) return false;
            if (a == IS && letter(b)) return false;                           // LB29
            if ((letter(a) || a == NU) && b == OP && !ub.wide) return false;  // LB30
            if (a == CP && !ua.wide && (letter(b) || b == NU)) return false;
            if (a == RI && b == RI && (flags & 1)) return false;              // LB30a
            if ((a == EB || a == IDcn) && b == EM) return false;              // LB30b
            return true;
        };
        after[ua.last] = decide();
    }
}

} // namespace nt::ui::unicode
