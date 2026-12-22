#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Utf.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/UI/FontFile.h>

#include "Unicode.h"

namespace nt::ui {
namespace {

constexpr u32 tag(const char (&t)[5]) { return static_cast<u32>(t[0]) << 24 | static_cast<u32>(t[1]) << 16 | static_cast<u32>(t[2]) << 8 | static_cast<u32>(t[3]); }

struct BigEndian {
    Array<u8> bytes;
    void u16s(u32 v) { bytes.push(static_cast<u8>(v >> 8)), bytes.push(static_cast<u8>(v)); }
    void u32s(u32 v) { u16s(v >> 16), u16s(v & 0xFFFF); }
    void copy(Span<const u8> data) {
        const u32 at = bytes.size();
        bytes.resize(at + static_cast<u32>(data.size()));
        if (!data.empty()) __builtin_memcpy(bytes.data() + at, data.data(), data.size());
    }
};

} // namespace

struct FontSubsetter {
    const Font& font;
    Array<bool> kept;    // glyphs
    Array<bool> lookups; // of GSUB that can be reached
    u32 budget = 50'000'000;

    u32 u16At(u32 offset) const { return font.u16At(offset); }
    u32 u32At(u32 offset) const { return font.u32At(offset); }
    bool keep(u32 glyph) { // true if it is new
        if (glyph >= kept.size() || kept[glyph]) return false;
        return kept[glyph] = true;
    }
    bool reach(u32 lookup) {
        if (lookup >= lookups.size() || lookups[lookup]) return false;
        return lookups[lookup] = true;
    }

    template <typename F>
    void eachCovered(u32 coverage, const F& f) { // f(index, glyph) for the glyphs that are kept
        const bool ranges = u16At(coverage) == 2;
        for (u32 i = 0; i < u16At(coverage + 2) && budget > 0; ++i) {
            const u32 record = coverage + 4 + i * (ranges ? 6 : 2);
            const u32 first = u16At(record), last = ranges ? u16At(record + 2) : first, index = ranges ? u16At(record + 4) : i;
            for (u32 g = first; g <= last && budget > 0; ++g) {
                --budget;
                if (g < kept.size() && kept[g]) f(index + (g - first), g);
            }
        }
    }

    bool substitutions(u32 type, u32 t) {
        bool more = false;
        switch (type) {
        case 1:
            eachCovered(t + u16At(t + 2), [&](u32 index, u32 glyph) {
                if (u16At(t) == 1) more |= keep((glyph + u16At(t + 4)) & 0xFFFF);
                else if (index < u16At(t + 4)) more |= keep(u16At(t + 6 + index * 2));
            });
            break;
        case 2:
        case 3:
            eachCovered(t + u16At(t + 2), [&](u32 index, u32) {
                const u32 sequence = t + u16At(t + 6 + index * 2);
                for (u32 i = 0; index < u16At(t + 4) && i < u16At(sequence) && i < 256; ++i) more |= keep(u16At(sequence + 2 + i * 2));
            });
            break;
        case 4:
            eachCovered(t + u16At(t + 2), [&](u32 index, u32) {
                const u32 set = t + u16At(t + 6 + index * 2);
                for (u32 l = 0; index < u16At(t + 4) && l < u16At(set) && budget > 0; ++l) {
                    const u32 ligature = set + u16At(set + 2 + l * 2), parts = u16At(ligature + 2);
                    bool all = parts > 0 && parts <= 32;
                    for (u32 p = 1; p < parts && all; ++p) {
                        const u32 part = u16At(ligature + 4 + (p - 1) * 2);
                        all = part < kept.size() && kept[part];
                    }
                    if (all) more |= keep(u16At(ligature));
                    --budget;
                }
            });
            break;
        case 5:
        case 6: more = rules(type == 6, t); break;
        default: break;
        }
        return more;
    }

    // The lookups that rules use; whether a rule can ever fit is not asked.
    bool rules(bool chained, u32 t) {
        bool more = false;
        const auto records = [&](u32 at, u32 count) {
            for (u32 r = 0; r < count && r < 64; ++r) more |= reach(u16At(at + r * 4 + 2));
        };
        const u32 format = u16At(t);
        if (format == 3) {
            if (chained) {
                u32 at = t + 2;
                for (u32 list = 0; list < 3; ++list) at += 2 + u16At(at) * 2;
                records(at + 2, u16At(at));
            } else {
                records(t + 6 + u16At(t + 2) * 2, u16At(t + 4));
            }
            return more;
        }
        if (format != 1 && format != 2) return false;
        const u32 sets = t + (format == 1 ? 4 : chained ? 10 : 6);
        for (u32 s = 0; s < u16At(sets) && budget > 0; ++s) {
            if (u16At(sets + 2 + s * 2) == 0) continue;
            const u32 set = t + u16At(sets + 2 + s * 2);
            for (u32 r = 0; r < u16At(set) && budget > 0; ++r) {
                --budget;
                const u32 rule = set + u16At(set + 2 + r * 2);
                if (chained) {
                    u32 at = rule;
                    at += 2 + u16At(at) * 2;
                    at += 2 + (max(u16At(at), 1u) - 1) * 2;
                    at += 2 + u16At(at) * 2;
                    records(at + 2, u16At(at));
                } else {
                    records(rule + 4 + (max(u16At(rule), 1u) - 1) * 2, u16At(rule + 2));
                }
            }
        }
        return more;
    }

    // All glyphs that shaping can make out of the kept ones
    void close() {
        const Font::Table gsub = font.m_gsub;
        if (gsub.size < 10) return;
        const u32 list = gsub.offset + u16At(gsub.offset + 8);
        lookups.resize(u16At(list));
        for (bool& l : lookups) l = false;
        Array<Font::FeatureUse> uses;
        const u32 scripts = gsub.offset + u16At(gsub.offset + 4);
        for (u32 i = 0; i < u16At(scripts) && i < 200; ++i) {
            uses.clear();
            font.readFeatures(gsub, u32At(scripts + 2 + i * 6), false, uses);
            for (const Font::FeatureUse& u : uses) reach(u.lookup);
        }
        for (bool more = true; more && budget > 0;) {
            more = false;
            for (u32 l = 0; l < lookups.size(); ++l) {
                if (!lookups[l]) continue;
                const u32 table = list + u16At(list + 2 + l * 2);
                for (u32 i = 0; i < u16At(table + 4) && budget > 0; ++i) {
                    --budget;
                    u32 type = u16At(table), sub = table + u16At(table + 6 + i * 2);
                    if (type == 7) type = u16At(sub + 2), sub += u32At(sub + 4);
                    more |= substitutions(type, sub);
                }
            }
        }
    }

    // A glyph's place in the file, without the hinting program; the parts of a glyph made of others are kept too.
    void addGlyph(u32 glyph, BigEndian& out) {
        const Font& f = font;
        const u32 start = f.m_longLoca ? u32At(f.m_loca.offset + glyph * 4) : u16At(f.m_loca.offset + glyph * 2) * 2;
        const u32 end = f.m_longLoca ? u32At(f.m_loca.offset + glyph * 4 + 4) : u16At(f.m_loca.offset + glyph * 2 + 2) * 2;
        if (end > f.m_glyf.size || end < start || end - start < 10) return;
        const u32 data = f.m_glyf.offset + start, limit = f.m_glyf.offset + end;
        const Span<const u8> all = f.m_data.span();
        const i32 contours = f.i16At(data);
        const u32 first = out.bytes.size();
        if (contours < 0) {
            out.copy(all.subspan(data, 10));
            for (u32 at = data + 10; at + 4 <= limit;) {
                const u32 flags = u16At(at);
                const u32 size = 4 + (flags & 1 ? 4u : 2u) + (flags & 0x8 ? 2u : flags & 0x40 ? 4u : flags & 0x80 ? 8u : 0u);
                if (at + size > limit) break;
                out.u16s(flags & ~0x100u);
                out.copy(all.subspan(at + 2, size - 2));
                at += size;
                if (!(flags & 0x20)) break;
            }
        } else {
            const u32 program = data + 10 + static_cast<u32>(contours) * 2;
            const u32 points = program + 2 + u16At(program);
            if (contours == 0 || points > limit) return;
            out.copy(all.subspan(data, program - data));
            out.u16s(0);
            out.copy(all.subspan(points, limit - points));
        }
        while ((out.bytes.size() - first) % 4) out.bytes.push(0);
    }
    void keepParts() {
        const Font& f = font;
        for (bool more = true; more;) { // parts can have parts
            more = false;
            for (u32 g = 0; g < kept.size(); ++g) {
                if (!kept[g]) continue;
                const u32 start = f.m_longLoca ? u32At(f.m_loca.offset + g * 4) : u16At(f.m_loca.offset + g * 2) * 2;
                const u32 end = f.m_longLoca ? u32At(f.m_loca.offset + g * 4 + 4) : u16At(f.m_loca.offset + g * 2 + 2) * 2;
                if (end > f.m_glyf.size || end < start || end - start < 10 || f.i16At(f.m_glyf.offset + start) >= 0) continue;
                for (u32 at = f.m_glyf.offset + start + 10; at + 4 <= f.m_glyf.offset + end;) {
                    const u32 flags = u16At(at), part = u16At(at + 2);
                    if (keep(part)) more = true;
                    at += 4 + (flags & 1 ? 4u : 2u) + (flags & 0x8 ? 2u : flags & 0x40 ? 4u : flags & 0x80 ? 8u : 0u);
                    if (!(flags & 0x20)) break;
                }
            }
        }
    }

    bool make(Span<const char32_t> wanted, Array<u8>& out) {
        const Font& f = font;
        const Span<const u8> all = f.m_data.span();
        const bool postScript = !f.m_cffParts.empty();
        const u32 start = f.m_faceOffset;
        struct Pair {
            u32 character, glyph;
        };
        Array<Pair> map;
        kept.resize(f.m_glyphCount);
        for (bool& k : kept) k = wanted.empty();
        kept[0] = true;
        // Every character that the font has and that is wanted
        const auto add = [&](u32 c) {
            if (const u32 glyph = f.lookUpGlyph(c); glyph != 0 && glyph < f.m_glyphCount) {
                map.push({c, glyph});
                keep(glyph);
            }
        };
        if (wanted.empty()) {
            for (u32 c = 0; c <= 0x10FFFF; ++c) add(c);
        } else {
            Array<char32_t> sorted;
            for (const char32_t c : wanted) sorted.push(c);
            sort(sorted.span());
            for (u32 i = 0; i < sorted.size(); ++i) {
                if (i == 0 || sorted[i] != sorted[i - 1]) add(sorted[i]);
            }
        }
        if (map.empty()) return false;
        if (!wanted.empty()) close();
        if (!postScript) keepParts();
        u32 count = f.m_glyphCount;
        while (!postScript && count > 1 && !kept[count - 1]) --count;

        // Runs of characters with glyphs in a row
        BigEndian cmap;
        cmap.u16s(0), cmap.u16s(1), cmap.u16s(3), cmap.u16s(10), cmap.u32s(12);
        u32 groups = 0;
        for (u32 i = 0; i < map.size(); ++i) groups += i == 0 || map[i].character != map[i - 1].character + 1 || map[i].glyph != map[i - 1].glyph + 1;
        cmap.u16s(12), cmap.u16s(0), cmap.u32s(16 + groups * 12), cmap.u32s(0), cmap.u32s(groups);
        for (u32 i = 0; i < map.size();) {
            u32 last = i;
            while (last + 1 < map.size() && map[last + 1].character == map[last].character + 1 && map[last + 1].glyph == map[last].glyph + 1) ++last;
            cmap.u32s(map[i].character), cmap.u32s(map[last].character), cmap.u32s(map[i].glyph);
            i = last + 1;
        }

        BigEndian glyf, loca, hmtx, head, hhea, maxp, cff;
        if (postScript) {
            const Font::Table table = f.findTable(start, "CFF ");
            cff.copy(all.subspan(table.offset, table.size));
            for (u32 g = 0; g < f.m_glyphCount; ++g) {
                u32 begin = 0, end = 0;
                if (kept[g] || !f.cffEntry(f.m_cffGlyphs, g, begin, end) || begin < table.offset || end > table.offset + table.size) continue;
                for (u32 b = begin; b < end; ++b) cff.bytes[b - table.offset] = 14; // "endchar"
            }
        } else {
            for (u32 g = 0; g < count; ++g) {
                loca.u32s(glyf.bytes.size());
                if (kept[g]) addGlyph(g, glyf);
            }
            loca.u32s(glyf.bytes.size());
            if (glyf.bytes.empty()) glyf.u32s(0);
        }
        const u32 advances = min(f.m_advanceCount, count);
        for (u32 g = 0; g < advances; ++g) {
            const bool used = kept[g] || g + 1 == advances; // the last one is for all that follow
            hmtx.u16s(used ? u16At(f.m_hmtx.offset + g * 4) : 0u);
            hmtx.u16s(used ? u16At(f.m_hmtx.offset + g * 4 + 2) : 0u);
        }
        for (u32 g = advances; g < count; ++g) hmtx.u16s(0);
        const auto copyTable = [&](const char* name, BigEndian& to) {
            const Font::Table table = f.findTable(start, name);
            to.copy(all.subspan(table.offset, table.size));
        };
        const auto set16 = [](BigEndian& table, u32 offset, u32 value) {
            table.bytes[offset] = static_cast<u8>(value >> 8);
            table.bytes[offset + 1] = static_cast<u8>(value);
        };
        copyTable("head", head);
        copyTable("hhea", hhea);
        copyTable("maxp", maxp);
        if (!postScript) set16(head, 50, 1); // long offsets
        set16(hhea, 34, advances);
        set16(maxp, 4, count);

        BigEndian copied[7];
        const char* const names[7] = {"GDEF", "GPOS", "GSUB", "OS/2", "kern", "name", "post"};
        struct Entry {
            u32 name;
            const BigEndian* table;
        };
        Array<Entry> entries;
        for (u32 i = 0; i < 7; ++i) {
            if (i == 6) { // without the names of glyphs
                const Font::Table post = f.findTable(start, "post");
                if (post.size >= 32) {
                    copied[i].copy(all.subspan(post.offset, 32));
                    set16(copied[i], 0, 3), set16(copied[i], 2, 0);
                }
            } else {
                copyTable(names[i], copied[i]);
            }
            const auto* n = reinterpret_cast<const u8*>(names[i]);
            if (!copied[i].bytes.empty()) entries.push({static_cast<u32>(n[0]) << 24 | static_cast<u32>(n[1]) << 16 | static_cast<u32>(n[2]) << 8 | n[3], &copied[i]});
        }
        entries.push({tag("cmap"), &cmap}), entries.push({tag("head"), &head}), entries.push({tag("hhea"), &hhea}), entries.push({tag("hmtx"), &hmtx}), entries.push({tag("maxp"), &maxp});
        if (postScript) entries.push({tag("CFF "), &cff});
        else entries.push({tag("glyf"), &glyf}), entries.push({tag("loca"), &loca});
        sort(entries.span(), [](const Entry& a, const Entry& b) { return a.name < b.name; });

        BigEndian file;
        const u32 tables = entries.size(), power = 31 - static_cast<u32>(__builtin_clz(tables));
        file.u32s(postScript ? tag("OTTO") : 0x00010000u);
        file.u16s(tables), file.u16s(16u << power), file.u16s(power), file.u16s((tables - (1u << power)) * 16);
        u32 offset = 12 + tables * 16;
        for (const Entry& e : entries) {
            u32 sum = 0;
            for (u32 b = 0; b < e.table->bytes.size(); ++b) sum += static_cast<u32>(e.table->bytes[b]) << (24 - b % 4 * 8);
            file.u32s(e.name), file.u32s(sum), file.u32s(offset), file.u32s(e.table->bytes.size());
            offset += (e.table->bytes.size() + 3) & ~3u;
        }
        for (const Entry& e : entries) {
            file.copy(e.table->bytes.span());
            while (file.bytes.size() % 4) file.bytes.push(0);
        }
        out = move(file.bytes);
        return true;
    }
};

bool makeFontSubset(const Font& font, Span<const char32_t> characters, Array<u8>& out) {
    if (!font.loaded() || font.m_strokeRadius > 0.0f) return false;
    FontSubsetter subsetter{font, {}, {}};
    return subsetter.make(characters, out);
}

namespace {

bool fail(String* error, String message) {
    if (error) *error = move(message);
    return false;
}

void eachText(const JsonValue& value, FunctionRef<void(StringView)> visit) {
    visit(value.asString());
    for (const JsonValue& item : value.items()) eachText(item, visit);
    for (const JsonMember& member : value.members()) eachText(member.value, visit);
}

// "U+0041" or "U+0041-005A"
bool parseRange(StringView text, u32& first, u32& last) {
    u32* const ends[2] = {&first, &last};
    u32 digits = 0, end = 0;
    text = text.substr(2);
    first = last = 0;
    for (const char c : text) {
        if (c == '-' && end == 0 && digits > 0) {
            end = 1;
            digits = 0;
            continue;
        }
        const i32 digit = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (digit < 0 || ++digits > 6) return false;
        *ends[end] = *ends[end] << 4 | static_cast<u32>(digit);
    }
    if (digits == 0) return false;
    if (end == 0) last = first;
    return first <= last && last <= 0x10FFFF;
}

} // namespace

bool makeFontFile(Span<const u8> file, FileLoader load, Array<u8>& out, String* error) {
    JsonDocument document;
    if (!parseAssetText(file, document, error)) return false;
    const JsonValue& text = document.root();
    if (assetReference(text["file"]).empty()) return fail(error, "\"file\" must be the path of a font: \"@Fonts/Inter.ttf\"");
    const StringView path = text["file"].asString();
    Array<u8> source;
    if (!load(path, source)) return fail(error, String::format("'%.*s' cannot be read", static_cast<int>(path.size()), path.data()));
    Font font;
    const i64 face = text["face"].asInt();
    if (face < 0 || !font.load(move(source), static_cast<u32>(min<i64>(face, 0xFFFF)))) return fail(error, String::format("'%.*s' is damaged, no TrueType or OpenType font, or does not have this face", static_cast<int>(path.size()), path.data()));

    Array<bool> wanted;
    const auto want = [&](u32 c) {
        if (wanted.empty()) {
            wanted.resize(0x110000);
            for (bool& w : wanted) w = false;
        }
        if (c >= 0x20 && c <= 0x10FFFF) wanted[c] = true;
    };
    const auto wantAll = [&](StringView characters) {
        for (usize i = 0; i < characters.size();) want(static_cast<u32>(decodeUtf8(characters, i)));
    };
    for (const JsonValue& item : text["characters"].items()) {
        const StringView characters = item.asString();
        u32 first = 0, last = 0;
        if (characters.startsWith("U+") && characters.size() > 2) {
            if (!parseRange(characters, first, last)) return fail(error, String::format("'%.*s' is no range such as \"U+0041-005A\"", static_cast<int>(characters.size()), characters.data()));
            for (u32 c = first; c <= last; ++c) want(c);
        } else {
            wantAll(characters);
        }
    }
    for (const JsonValue& item : text["charactersOf"].items()) {
        Array<u8> data;
        if (!load(item.asString(), data)) return fail(error, String::format("'%.*s' cannot be read", static_cast<int>(item.asString().size()), item.asString().data()));
        const StringView content(reinterpret_cast<const char*>(data.data()), data.size());
        wantAll(content);
        JsonDocument json; // where characters may be written as \u1234
        if (isAssetText(data.span()) && json.parse(content)) eachText(json.root(), wantAll);
    }
    Array<char32_t> characters;
    if (!wanted.empty()) {
        // What the user interface itself writes, and the other half of brackets for text from right to left
        wanted[U' '] = wanted[U'\u2026'] = wanted[U'\u2022'] = true;
        for (u32 c = 0; c < wanted.size(); ++c) {
            if (!wanted[c]) continue;
            characters.push(static_cast<char32_t>(c));
            if (const char32_t other = unicode::mirrored(static_cast<char32_t>(c)); other != c && other < wanted.size()) characters.push(other);
        }
    }
    return makeFontSubset(font, characters.span(), out) || fail(error, "the font has none of these characters");
}

bool loadFont(Span<const u8> file, FileLoader load, Font& out, String* error) {
    Array<u8> data;
    if (isAssetText(file)) {
        if (!makeFontFile(file, load, data, error)) return false;
    } else {
        data.resize(static_cast<u32>(file.size()));
        if (!file.empty()) __builtin_memcpy(data.data(), file.data(), file.size());
    }
    return out.load(move(data)) || fail(error, "damaged, or no TrueType or OpenType font");
}

} // namespace nt::ui
