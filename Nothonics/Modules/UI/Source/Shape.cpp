#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/UI/Font.h>

#include "Unicode.h"

// From characters to placed glyphs with the tables GSUB, GPOS and GDEF: ligatures, the forms of joined scripts, and
// marks at their places. https://learn.microsoft.com/typography/opentype/spec/chapter2
// Not done: reordering as Indic scripts need it, cursive attachment, vertical text.

namespace nt::ui {

namespace {

constexpr u32 kMaxNesting = 6;
constexpr u32 kMaxMatch = 32;
constexpr u32 kBudget = 200000; // steps for one run, whatever a damaged font says

constexpr u32 tag(const char (&t)[5]) { return static_cast<u32>(t[0]) << 24 | static_cast<u32>(t[1]) << 16 | static_cast<u32>(t[2]) << 8 | static_cast<u32>(t[3]); }

enum : u8 { kIsolated = 1, kFinal = 2, kMedial = 4, kInitial = 8 };

struct Feature {
    u32 tag;
    u8 stage, forms;
    bool ligature;
};
// In the order that joined scripts need; for the others it does no harm
constexpr Feature kSubstitutions[] = {
    {tag("ccmp"), 0, 0, false}, {tag("locl"), 0, 0, false}, {tag("isol"), 1, kIsolated, false}, {tag("fina"), 2, kFinal, false}, {tag("medi"), 3, kMedial, false},
    {tag("init"), 4, kInitial, false}, {tag("rlig"), 5, 0, false}, {tag("calt"), 6, 0, true}, {tag("liga"), 7, 0, true}, {tag("clig"), 7, 0, true},
};
constexpr Feature kPositions[] = {{tag("dist"), 0, 0, false}, {tag("abvm"), 0, 0, false}, {tag("blwm"), 0, 0, false}, {tag("mark"), 0, 0, false}, {tag("mkmk"), 0, 0, false}};

// Bit 1 to 3 of the lookup's flag
constexpr u32 kIgnoreBases = 2, kIgnoreLigatures = 4, kIgnoreMarks = 8, kFilterMarks = 16;

} // namespace

u32 scriptOf(char32_t c) {
    struct Range {
        u32 first, last, script;
    };
    constexpr Range kRanges[] = {
        {0x0041, 0x005A, tag("latn")}, {0x0061, 0x007A, tag("latn")}, {0x00C0, 0x02AF, tag("latn")}, {0x0370, 0x03FF, tag("grek")}, {0x0400, 0x052F, tag("cyrl")},
        {0x0530, 0x058F, tag("armn")}, {0x0591, 0x05FF, tag("hebr")}, {0x0600, 0x06FF, tag("arab")}, {0x0700, 0x074F, tag("syrc")}, {0x0750, 0x077F, tag("arab")},
        {0x0780, 0x07BF, tag("thaa")}, {0x07C0, 0x07FF, tag("nko ")}, {0x0860, 0x086F, tag("syrc")}, {0x0870, 0x08FF, tag("arab")}, {0x0900, 0x097F, tag("dev2")},
        {0x0980, 0x09FF, tag("bng2")}, {0x0E00, 0x0E7F, tag("thai")}, {0x0E80, 0x0EFF, tag("lao ")}, {0x10A0, 0x10FF, tag("geor")}, {0x1100, 0x11FF, tag("hang")},
        {0x1800, 0x18AF, tag("mong")}, {0x1E00, 0x1EFF, tag("latn")}, {0x1F00, 0x1FFF, tag("grek")}, {0x2C60, 0x2C7F, tag("latn")}, {0x3041, 0x30FF, tag("kana")},
        {0x3400, 0x9FFF, tag("hani")}, {0xAC00, 0xD7FF, tag("hang")}, {0xFB00, 0xFB06, tag("latn")}, {0xFB1D, 0xFB4F, tag("hebr")}, {0xFB50, 0xFDFF, tag("arab")},
        {0xFE70, 0xFEFC, tag("arab")}, {0x20000, 0x3FFFF, tag("hani")},
    };
    for (const Range& r : kRanges) {
        if (c >= r.first && c <= r.last) return r.script;
    }
    return 0;
}

// The lookups of the features for a script: of GSUB, or of GPOS.
void Font::readFeatures(Table table, u32 script, bool positions, Array<FeatureUse>& out) const {
    if (table.size < 10) return;
    const u32 scripts = table.offset + u16At(table.offset + 4), features = table.offset + u16At(table.offset + 6), lookups = table.offset + u16At(table.offset + 8);
    const u32 wanted[] = {script, tag("DFLT"), tag("latn")};
    u32 found = 0;
    for (u32 w = 0; w < 3 && found == 0; ++w) {
        for (u32 i = 0; i < u16At(scripts); ++i) {
            if (u32At(scripts + 2 + i * 6) == wanted[w]) found = scripts + u16At(scripts + 6 + i * 6);
        }
    }
    if (found == 0) return;
    const u32 language = u16At(found) ? found + u16At(found) : u16At(found + 2) ? found + u16At(found + 8) : 0;
    if (language == 0) return;
    const Span<const Feature> known = positions ? Span<const Feature>(kPositions) : Span<const Feature>(kSubstitutions);
    const u32 count = u16At(language + 4), all = u16At(features), lookupCount = u16At(lookups);
    for (u32 i = 0; i <= count; ++i) {
        const u32 index = i == count ? u16At(language + 2) : u16At(language + 6 + i * 2); // the last: a required one
        if (index >= all) continue;
        const u32 record = features + 2 + index * 6, feature = features + u16At(record + 4);
        Feature use{0, 0, 0, false};
        for (const Feature& k : known) {
            if (k.tag == u32At(record)) use = k;
        }
        if (use.tag == 0 && i != count) continue;
        for (u32 k = 0; k < u16At(feature + 2) && out.size() < 1000; ++k) {
            const u32 lookup = u16At(feature + 4 + k * 2);
            bool twice = lookup >= lookupCount;
            for (const FeatureUse& u : out) twice = twice || (u.lookup == lookup && u.stage == use.stage && u.forms == use.forms);
            if (!twice) out.push({static_cast<u16>(lookup), use.stage, use.forms, use.ligature});
        }
    }
    sort(out.span(), [](const FeatureUse& a, const FeatureUse& b) { return a.stage != b.stage ? a.stage < b.stage : a.lookup < b.lookup; });
}

const Font::ShapePlan& Font::planFor(u32 script) const {
    for (const ShapePlan& plan : m_plans) {
        if (plan.script == script) return plan;
    }
    ShapePlan plan;
    plan.script = script;
    readFeatures(m_gsub, script, false, plan.substitutions);
    readFeatures(m_gpos, script, true, plan.positions);
    for (const FeatureUse& u : plan.substitutions) plan.ligatures = plan.ligatures || u.ligature;
    m_plans.push(move(plan));
    return m_plans.back();
}

bool Font::hasLigatures() const { return m_glyphCount > 0 && m_gsub.size > 0 && planFor(tag("latn")).ligatures; }

struct Shaper {
    const Font& font;
    Array<ShapedGlyph>& run;
    bool positions; // GPOS, not GSUB
    u32 budget = kBudget;

    // Of the lookup in use
    u32 flags = 0, filter = 0;

    u8 kindOf(const ShapedGlyph& g) const {
        if (font.m_glyphClasses != 0) return static_cast<u8>(min(font.glyphClass(font.m_glyphClasses, g.glyph), 255u));
        return g.mark ? 3 : 1;
    }
    bool ignored(const ShapedGlyph& g) const {
        if ((flags & 0xFF1E) == 0) return false;
        const u8 kind = g.kind;
        if ((kind == 1 && (flags & kIgnoreBases)) || (kind == 2 && (flags & kIgnoreLigatures)) || (kind == 3 && (flags & kIgnoreMarks))) return true;
        if (kind != 3) return false;
        if (flags & kFilterMarks) return font.m_markSets != 0 && font.coverageIndex(font.m_markSets + font.u32At(font.m_markSets + 4 + filter * 4), g.glyph) == kMaxU32;
        return (flags >> 8) != 0 && (font.m_markClasses == 0 || font.glyphClass(font.m_markClasses, g.glyph) != flags >> 8);
    }
    u32 following(u32 at) const { // the next one that counts, or the end
        for (++at; at < run.size() && ignored(run[at]);) ++at;
        return at;
    }
    u32 preceding(u32 at) const { // kMaxU32: none
        while (at-- > 0) {
            if (!ignored(run[at])) return at;
        }
        return kMaxU32;
    }
    void put(u32 at, u32 glyph) {
        run[at].glyph = glyph;
        run[at].kind = kindOf(run[at]);
        run[at].substituted = true;
    }

    u32 lookupTable(u32 index) const {
        const u32 list = positions ? font.m_gpos.offset + font.u16At(font.m_gpos.offset + 8) : font.m_gsub.offset + font.u16At(font.m_gsub.offset + 8);
        return index < font.u16At(list) ? list + font.u16At(list + 2 + index * 2) : 0;
    }

    // At one place. True if it did something; `at` is then behind it.
    bool apply(u32 lookup, u32& at, u32 depth) {
        const u32 table = lookupTable(lookup);
        if (table == 0 || depth > kMaxNesting) return false;
        const u32 flagsBefore = flags, filterBefore = filter, count = font.u16At(table + 4);
        flags = font.u16At(table + 2);
        filter = font.u16At(table + 6 + count * 2);
        bool done = false;
        if (!ignored(run[at])) {
            for (u32 i = 0; i < count && !done && budget > 0; ++i) {
                --budget;
                u32 type = font.u16At(table), sub = table + font.u16At(table + 6 + i * 2);
                if (type == (positions ? 9u : 7u)) {
                    type = font.u16At(sub + 2);
                    sub += font.u32At(sub + 4);
                }
                if (sub >= font.m_data.size()) continue;
                done = positions ? position(type, sub, at, depth) : substitute(type, sub, at, depth);
            }
        }
        flags = flagsBefore;
        filter = filterBefore;
        return done;
    }

    bool substitute(u32 type, u32 t, u32& at, u32 depth) {
        if (type == 5 || type == 6) return context(type == 6, t, at, depth);
        const u32 covered = font.coverageIndex(t + font.u16At(t + 2), run[at].glyph);
        if (covered == kMaxU32) return false;
        switch (type) {
        case 1:
            if (font.u16At(t) == 1) put(at, (run[at].glyph + font.u16At(t + 4)) & 0xFFFF);
            else if (covered < font.u16At(t + 4)) put(at, font.u16At(t + 6 + covered * 2));
            ++at;
            return true;
        case 2: { // one becomes several
            const u32 sequence = t + font.u16At(t + 6 + covered * 2), count = font.u16At(sequence);
            if (covered >= font.u16At(t + 4) || count == 0 || count > 16 || run.size() > 60000) return false;
            const ShapedGlyph first = run[at];
            for (u32 i = 1; i < count; ++i) {
                run.push({});
                for (u32 k = run.size() - 1; k > at + i; --k) run[k] = run[k - 1];
                run[at + i] = first;
            }
            for (u32 i = 0; i < count; ++i) put(at + i, font.u16At(sequence + 2 + i * 2));
            at += count;
            return true;
        }
        case 4: return ligate(t + font.u16At(t + 6 + covered * 2), at);
        default: return false;
        }
    }

    bool ligate(u32 set, u32& at) {
        for (u32 l = 0; l < font.u16At(set); ++l) {
            const u32 ligature = set + font.u16At(set + 2 + l * 2), parts = font.u16At(ligature + 2);
            if (parts == 0 || parts > kMaxMatch) continue;
            u32 places[kMaxMatch] = {at};
            bool matches = true;
            for (u32 p = 1; p < parts && matches; ++p) {
                places[p] = following(places[p - 1]);
                matches = places[p] < run.size() && run[places[p]].glyph == font.u16At(ligature + 4 + (p - 1) * 2);
                budget -= min(budget, 1u);
            }
            if (!matches) continue;
            // The marks in between belong to the part before them; those behind to the last one
            const u32 last = places[parts - 1];
            u32 part = 0;
            for (u32 i = at + 1; i <= last; ++i) {
                if (part + 1 < parts && i == places[part + 1]) ++part;
                else run[i].part = static_cast<u8>(part);
                run[i].character = min(run[i].character, run[at].character);
            }
            u32 behind = last + 1;
            for (; behind < run.size() && run[behind].mark; ++behind) {
                run[behind].part = static_cast<u8>(parts - 1);
                run[behind].character = run[at].character;
            }
            put(at, font.u16At(ligature));
            run[at].mark = run[at].mark && parts == 1;
            for (u32 p = parts - 1; p > 0; --p) run.removeAt(places[p]);
            ++at;
            return true;
        }
        return false;
    }

    // How a rule names a glyph: itself, its class or a coverage table
    enum class By { Glyph, Class, Coverage };
    bool fits(By by, u32 base, u32 value, u32 glyph) const {
        if (by == By::Glyph) return value == glyph;
        if (by == By::Class) return font.glyphClass(base, glyph) == value;
        return font.coverageIndex(base + value, glyph) != kMaxU32;
    }
    // `input` starts with the first glyph's successor, unless by coverage
    bool rule(By by, u32 at, const u32 (&bases)[3], u32 back, u32 backCount, u32 input, u32 inputCount, u32 ahead, u32 aheadCount, u32 (&places)[kMaxMatch]) {
        if (inputCount == 0 || inputCount > kMaxMatch) return false;
        budget -= min(budget, 1u);
        places[0] = at;
        for (u32 i = by == By::Coverage ? 0 : 1; i < inputCount; ++i) {
            if (i > 0) places[i] = following(places[i - 1]);
            if (places[i] >= run.size() || !fits(by, bases[1], font.u16At(input + (by == By::Coverage ? i : i - 1) * 2), run[places[i]].glyph)) return false;
        }
        u32 p = at;
        for (u32 i = 0; i < backCount; ++i) {
            p = preceding(p);
            if (p == kMaxU32 || !fits(by, bases[0], font.u16At(back + i * 2), run[p].glyph)) return false;
        }
        p = places[inputCount - 1];
        for (u32 i = 0; i < aheadCount; ++i) {
            p = following(p);
            if (p >= run.size() || !fits(by, bases[2], font.u16At(ahead + i * 2), run[p].glyph)) return false;
        }
        return true;
    }
    void nested(u32 records, u32 count, u32 (&places)[kMaxMatch], u32 inputCount, u32& at, u32 depth) {
        u32 end = places[inputCount - 1] + 1;
        for (u32 r = 0; r < count && r < kMaxMatch; ++r) {
            const u32 which = font.u16At(records + r * 4);
            if (which >= inputCount || places[which] >= run.size()) continue;
            const u32 size = run.size();
            u32 place = places[which];
            apply(font.u16At(records + r * 4 + 2), place, depth + 1);
            // What comes after it has moved
            const i32 moved = static_cast<i32>(run.size()) - static_cast<i32>(size);
            for (u32 i = which + 1; i < inputCount; ++i) places[i] = static_cast<u32>(max(static_cast<i32>(places[i]) + moved, static_cast<i32>(places[which])));
            end = static_cast<u32>(max(static_cast<i32>(end) + moved, static_cast<i32>(at) + 1));
        }
        at = max(end, at + 1);
    }

    bool context(bool chained, u32 t, u32& at, u32 depth) {
        const u32 format = font.u16At(t);
        u32 places[kMaxMatch];
        if (format == 3) {
            const u32 bases[3] = {t, t, t};
            u32 back = t + 4, backCount = chained ? font.u16At(t + 2) : 0, input, inputCount, ahead = 0, aheadCount = 0, records, recordCount;
            if (chained) {
                input = back + backCount * 2 + 2;
                inputCount = font.u16At(input - 2);
                ahead = input + inputCount * 2 + 2;
                aheadCount = font.u16At(ahead - 2);
                records = ahead + aheadCount * 2 + 2;
                recordCount = font.u16At(records - 2);
            } else {
                inputCount = font.u16At(t + 2);
                recordCount = font.u16At(t + 4);
                input = t + 6;
                records = input + inputCount * 2;
            }
            if (!rule(By::Coverage, at, bases, back, backCount, input, inputCount, ahead, aheadCount, places)) return false;
            nested(records, recordCount, places, inputCount, at, depth);
            return true;
        }
        if (format != 1 && format != 2) return false;
        const u32 covered = font.coverageIndex(t + font.u16At(t + 2), run[at].glyph);
        if (covered == kMaxU32) return false;
        const By by = format == 1 ? By::Glyph : By::Class;
        u32 bases[3] = {t, t, t}, sets = t + 4, set = covered;
        if (format == 2) {
            if (chained) {
                for (u32 b = 0; b < 3; ++b) bases[b] = t + font.u16At(t + 4 + b * 2);
                sets = t + 10;
            } else {
                bases[1] = t + font.u16At(t + 4);
                sets = t + 6;
            }
            set = font.glyphClass(bases[1], run[at].glyph);
        }
        if (set >= font.u16At(sets) || font.u16At(sets + 2 + set * 2) == 0) return false;
        const u32 rules = t + font.u16At(sets + 2 + set * 2);
        for (u32 r = 0; r < font.u16At(rules) && budget > 0; ++r) {
            const u32 one = rules + font.u16At(rules + 2 + r * 2);
            u32 back = 0, backCount = 0, input, inputCount, ahead = 0, aheadCount = 0, records, recordCount;
            if (chained) {
                back = one + 2;
                backCount = font.u16At(one);
                input = back + backCount * 2 + 2;
                inputCount = font.u16At(input - 2);
                ahead = input + (inputCount ? inputCount - 1 : 0) * 2 + 2;
                aheadCount = font.u16At(ahead - 2);
                records = ahead + aheadCount * 2 + 2;
                recordCount = font.u16At(records - 2);
            } else {
                inputCount = font.u16At(one);
                recordCount = font.u16At(one + 2);
                input = one + 4;
                records = input + (inputCount ? inputCount - 1 : 0) * 2;
            }
            if (!rule(by, at, bases, back, backCount, input, inputCount, ahead, aheadCount, places)) continue;
            nested(records, recordCount, places, inputCount, at, depth);
            return true;
        }
        return false;
    }

    Vec2 anchor(u32 t) const { return Vec2{static_cast<f32>(font.i16At(t + 2)), static_cast<f32>(font.i16At(t + 4))} * font.m_scale; }

    bool position(u32 type, u32 t, u32& at, u32 depth) {
        if (type == 7 || type == 8) return context(type == 8, t, at, depth);
        const u32 covered = font.coverageIndex(t + font.u16At(t + 2), run[at].glyph);
        if (covered == kMaxU32) return false;
        ShapedGlyph& g = run[at];
        if (type == 1) {
            const u32 format = font.u16At(t + 4);
            u32 value = t + 6;
            if (font.u16At(t) == 2) value = t + 8 + covered * static_cast<u32>(__builtin_popcount(format & 0xFF)) * 2;
            f32 v[4] = {};
            for (u32 i = 0; i < 4; ++i) {
                if (!(format >> i & 1)) continue;
                v[i] = static_cast<f32>(font.i16At(value)) * font.m_scale;
                value += 2;
            }
            g.offset += Vec2{v[0], v[1]};
            g.advance += v[2];
            ++at;
            return true;
        }
        if (type < 4 || type > 6) return false;
        // A mark: on what is before it
        u32 base = at;
        if (type == 6) {
            base = preceding(at);
            if (base == kMaxU32 || run[base].kind != 3 || run[base].part != g.part) return false;
        } else {
            while (base > 0 && run[base - 1].kind == 3) --base;
            if (base == 0) return false;
            --base;
        }
        const u32 under = font.coverageIndex(t + font.u16At(t + 4), run[base].glyph);
        if (under == kMaxU32) return false;
        const u32 classes = font.u16At(t + 6), marks = t + font.u16At(t + 8);
        u32 bases = t + font.u16At(t + 10);
        const u32 markClass = font.u16At(marks + 2 + covered * 4);
        if (covered >= font.u16At(marks) || under >= font.u16At(bases) || markClass >= classes) return false;
        u32 record = under;
        if (type == 5) {
            bases += font.u16At(bases + 2 + under * 2);
            const u32 parts = font.u16At(bases);
            if (parts == 0) return false;
            record = min(static_cast<u32>(g.part), parts - 1);
        }
        const u32 place = font.u16At(bases + 2 + (record * classes + markClass) * 2);
        if (place == 0) return false;
        g.offset = anchor(bases + place) - anchor(marks + font.u16At(marks + 4 + covered * 4));
        g.base = base;
        ++at;
        return true;
    }

    void runFeatures(const Array<FontFeatureUse>& uses, bool ligatures) {
        for (const FontFeatureUse& use : uses) {
            if (use.ligature && !ligatures) continue;
            for (u32 at = 0; at < run.size() && budget > 0;) {
                --budget;
                if ((use.forms != 0 && !(run[at].forms & use.forms)) || !apply(use.lookup, at, 0)) ++at;
            }
        }
    }
};

void Font::shape(Array<ShapedGlyph>& run, u32 script, bool rightToLeft, bool ligatures) const {
    if (run.empty()) return;
    // Which letters are joined
    const auto type = [&](u32 i) { return unicode::properties(run[i].codepoint).joining(); };
    using unicode::Joining;
    u32 before = kMaxU32;
    bool joins = false; // the last letter joins the next one
    for (u32 i = 0; i < run.size(); ++i) {
        ShapedGlyph& g = run[i];
        g.mark = unicode::properties(g.codepoint).mark();
        g.base = kMaxU32;
        const Joining j = type(i);
        if (j == Joining::T) continue;
        const bool here = joins && (j == Joining::D || j == Joining::R || j == Joining::C);
        if (here && before != kMaxU32) run[before].forms = run[before].forms == kFinal ? kMedial : run[before].forms == kIsolated ? kInitial : run[before].forms;
        g.forms = j == Joining::U || j == Joining::C ? 0 : here ? kFinal : kIsolated;
        joins = j == Joining::D || j == Joining::L || j == Joining::C;
        before = i;
    }
    if (m_strokeRadius <= 0.0f) {
        const ShapePlan& plan = planFor(script ? script : tag("latn"));
        Shaper shaper{*this, run, false};
        for (ShapedGlyph& g : run) g.kind = shaper.kindOf(g);
        if (m_gsub.size > 0) shaper.runFeatures(plan.substitutions, ligatures);
        for (ShapedGlyph& g : run) {
            const bool zero = g.kind == 3 && unicode::properties(g.codepoint).bidi() == unicode::Bidi::NSM;
            g.advance = zero ? 0.0f : advance(g.glyph);
        }
        shaper.positions = true;
        if (m_gpos.size > 0) shaper.runFeatures(plan.positions, true);
    } else {
        for (ShapedGlyph& g : run) g.advance = advance(g.glyph), g.kind = g.mark ? 3 : 1;
    }
    u32 last = kMaxU32;
    for (u32 i = 0; i < run.size(); ++i) {
        ShapedGlyph& g = run[i];
        if (!g.substituted && unicode::ignorable(g.codepoint)) {
            g.glyph = glyph(U' ');
            g.advance = 0.0f;
            continue;
        }
        if (g.kind == 3) continue;
        if (last != kMaxU32) run[last].advance += kerning(run[last].glyph, g.glyph);
        last = i;
    }
    // From each glyph's place to one within its cluster, from the left
    for (u32 begin = 0; begin < run.size();) {
        u32 end = begin;
        f32 whole = 0.0f;
        for (; end < run.size() && run[end].character == run[begin].character; ++end) whole += run[end].advance;
        f32 pen = rightToLeft ? whole : 0.0f;
        for (u32 i = begin; i < end; ++i) {
            ShapedGlyph& g = run[i];
            if (rightToLeft) pen -= g.advance;
            if (g.base != kMaxU32 && g.base >= begin && g.base < i) g.offset += run[g.base].offset;
            else g.offset.x += pen;
            if (!rightToLeft) pen += g.advance;
            g.advance = 0.0f;
        }
        run[begin].advance = whole;
        begin = end;
    }
}

} // namespace nt::ui
