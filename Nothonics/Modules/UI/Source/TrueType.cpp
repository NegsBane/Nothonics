#include <Nothonics/Core/Utf.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/UI/Font.h>

#include "BuiltinFont.h"

// The TrueType format: https://learn.microsoft.com/typography/opentype/spec/
// Offsets come from the file, so every read is checked: outside the data there are zeros.

namespace nt::ui {

namespace {
constexpr u32 kMaxDepth = 6;        // of glyphs made of glyphs
constexpr u32 kMaxSegments = 20000; // of one glyph
u32 gSerial = 0;                    // of the last font loaded
} // namespace

// --- Outlines ----------------------------------------------------------------------------------------------------

void GlyphOutline::clear() {
    segments.clear();
    strokeRadius = 0.0f;
    min = max = {};
}

void GlyphOutline::addLine(Vec2 from, Vec2 to) { segments.push({from, (from + to) * 0.5f, to, true}); }

void GlyphOutline::addCurve(Vec2 from, Vec2 control, Vec2 to) { segments.push({from, control, to, false}); }

void GlyphOutline::updateBounds() {
    if (segments.empty()) {
        min = max = {};
        return;
    }
    min = max = segments[0].from;
    const auto include = [this](Vec2 p) {
        min = {nt::min(min.x, p.x), nt::min(min.y, p.y)};
        max = {nt::max(max.x, p.x), nt::max(max.y, p.y)};
    };
    for (const Segment& s : segments) {
        include(s.from);
        include(s.to);
        if (s.line) continue;
        // Where the curve turns back in x and in y
        for (u32 axis = 0; axis < 2; ++axis) {
            const f32 a = s.from[axis], b = s.control[axis], c = s.to[axis], bend = a - 2.0f * b + c;
            const f32 t = bend != 0.0f ? (a - b) / bend : -1.0f;
            if (t > 0.0f && t < 1.0f) include(s.from * ((1 - t) * (1 - t)) + s.control * (2 * t * (1 - t)) + s.to * (t * t));
        }
    }
    min -= Vec2{strokeRadius};
    max += Vec2{strokeRadius};
}

// --- Reading -----------------------------------------------------------------------------------------------------

u16 Font::u16At(u32 offset) const {
    const u64 end = static_cast<u64>(offset) + 2;
    return end <= m_data.size() ? static_cast<u16>(m_data[offset] << 8 | m_data[offset + 1]) : 0;
}

u32 Font::u32At(u32 offset) const {
    const u64 end = static_cast<u64>(offset) + 4;
    if (end > m_data.size()) return 0;
    return static_cast<u32>(m_data[offset]) << 24 | static_cast<u32>(m_data[offset + 1]) << 16 | static_cast<u32>(m_data[offset + 2]) << 8 | m_data[offset + 3];
}

Font::Table Font::findTable(u32 faceOffset, const char* tag) const {
    const u32 count = u16At(faceOffset + 4);
    for (u32 i = 0; i < count; ++i) {
        const u32 record = faceOffset + 12 + i * 16;
        bool same = true;
        for (u32 c = 0; c < 4; ++c) same = same && byteAt(record + c) == static_cast<u8>(tag[c]);
        if (!same) continue;
        const Table table{u32At(record + 8), u32At(record + 12)};
        if (table.offset >= m_data.size()) return {};
        return {table.offset, min(table.size, m_data.size() - table.offset)};
    }
    return {};
}

bool Font::load(Array<u8> data, u32 face) {
    *this = Font();
    if (data.size() < 12 || data.size() > 0x7FFFFFFF) return false;
    m_data = move(data);
    const auto fail = [this] {
        *this = Font();
        return false;
    };
    u32 start = 0;
    if (u32At(0) == 0x74746366) { // "ttcf"
        if (face >= u32At(8) || face > 0xFFFF) return fail();
        start = u32At(12 + face * 4);
    } else if (face != 0) {
        return fail();
    }
    const u32 kind = u32At(start);
    const bool postScript = kind == 0x4F54544F; // "OTTO"
    if (kind != 0x00010000 && kind != 0x74727565 && !postScript) return fail(); // "true": from Apple

    const Table head = findTable(start, "head"), hhea = findTable(start, "hhea"), maxp = findTable(start, "maxp"), cmap = findTable(start, "cmap");
    m_loca = findTable(start, "loca");
    m_glyf = findTable(start, "glyf");
    m_hmtx = findTable(start, "hmtx");
    const u32 unitsPerEm = u16At(head.offset + 18);
    if (head.size < 54 || hhea.size < 36 || maxp.size < 6 || cmap.size < 4 || (m_loca.size == 0 && !postScript) || m_hmtx.size < 4 || unitsPerEm < 16) return fail();
    m_scale = 1.0f / static_cast<f32>(unitsPerEm);
    m_longLoca = u16At(head.offset + 50) != 0;
    m_metrics.ascent = i16At(hhea.offset + 4) * m_scale;
    m_metrics.descent = -i16At(hhea.offset + 6) * m_scale;
    m_metrics.lineGap = max(i16At(hhea.offset + 8) * m_scale, 0.0f);
    if (!(m_metrics.ascent + m_metrics.descent > 0.1f && m_metrics.ascent + m_metrics.descent < 10.0f)) m_metrics = {};
    m_advanceCount = min(static_cast<u32>(u16At(hhea.offset + 34)), m_hmtx.size / 4);
    u32 glyphs = u16At(maxp.offset + 4);
    if (postScript) {
        if (!loadCff(findTable(start, "CFF "))) return fail();
        glyphs = min(glyphs, m_cffGlyphs.count);
    } else {
        if (m_loca.size < 4) return fail();
        glyphs = min(glyphs, m_loca.size / (m_longLoca ? 4u : 2u) - 1);
    }
    if (m_advanceCount == 0 || glyphs == 0) return fail();

    // The character map with the most characters: format 12 (all of Unicode), then 4
    u32 best = 0;
    const u32 maps = u16At(cmap.offset + 2);
    for (u32 i = 0; i < maps; ++i) {
        const u32 record = cmap.offset + 4 + i * 8, platform = u16At(record), encoding = u16At(record + 2);
        const u32 offset = cmap.offset + u32At(record + 4), format = u16At(offset);
        if (platform != 0 && !(platform == 3 && (encoding == 0 || encoding == 1 || encoding == 10))) continue;
        const u32 score = format == 12 ? 4u : format == 4 ? 3u : format == 6 ? 2u : format == 0 ? 1u : 0u;
        if (score > best) {
            best = score;
            m_cmap = offset;
        }
    }
    if (best == 0) return fail();
    m_glyphCount = glyphs;
    m_faceOffset = start;
    m_serial = ++gSerial;

    m_gsub = findTable(start, "GSUB");
    m_gpos = findTable(start, "GPOS");
    const Table gdef = findTable(start, "GDEF");
    if (gdef.size >= 12) {
        const u32 classes = u16At(gdef.offset + 4), marks = u16At(gdef.offset + 10), sets = u16At(gdef.offset + 2) >= 2 ? u16At(gdef.offset + 12) : 0;
        m_glyphClasses = classes ? gdef.offset + classes : 0;
        m_markClasses = marks ? gdef.offset + marks : 0;
        m_markSets = sets ? gdef.offset + sets : 0;
    }
    readPairPositions(m_gpos);
    if (m_pairTables.empty()) {
        // Version 0 with a table of horizontal pairs
        const Table kern = findTable(start, "kern");
        if (kern.size >= 18 && u16At(kern.offset) == 0 && u16At(kern.offset + 2) > 0 && (u16At(kern.offset + 8) & 0xFF07) == 1) {
            const u32 pairs = min(static_cast<u32>(u16At(kern.offset + 10)), (kern.size - 18) / 6);
            m_kern = {kern.offset + 18, pairs};
        }
    }
    readName(findTable(start, "name"));
    return true;
}

void Font::readName(Table name) {
    const u32 count = u16At(name.offset + 2), strings = name.offset + u16At(name.offset + 4);
    for (u32 i = 0; name.size > 6 && i < count; ++i) {
        const u32 record = name.offset + 6 + i * 12;
        if (u16At(record) != 3 || u16At(record + 6) != 4 || (u16At(record + 4) & 0xFF) != 9) continue; // the full name in English, UTF-16
        const u32 length = min(static_cast<u32>(u16At(record + 8)) / 2, 64u), offset = strings + u16At(record + 10);
        char16_t wide[64];
        for (u32 c = 0; c < length; ++c) wide[c] = u16At(offset + c * 2);
        char utf8[256];
        const usize size = utf16ToUtf8(wide, length, utf8, sizeof(utf8));
        m_name = StringView(utf8, min(size, sizeof(utf8) - 1));
        return;
    }
}

// --- Characters --------------------------------------------------------------------------------------------------

u32 Font::glyph(char32_t codepoint) const {
    if (m_strokeRadius > 0.0f) return builtin::glyph(codepoint);
    if (m_glyphCount == 0) return 0;
    const auto entry = m_glyphs.emplace(static_cast<u32>(codepoint), 0u);
    if (entry.inserted) {
        const u32 found = lookUpGlyph(codepoint);
        *entry.value = found < m_glyphCount ? found : 0;
    }
    return *entry.value;
}

u32 Font::lookUpGlyph(char32_t codepoint) const {
    const u32 c = static_cast<u32>(codepoint), map = m_cmap;
    switch (u16At(map)) {
    case 0: return c < 256 ? byteAt(map + 6 + c) : 0;
    case 4: {
        if (c > 0xFFFF) return 0;
        const u32 segments = u16At(map + 6) / 2;
        const u32 ends = map + 14, starts = ends + segments * 2 + 2, deltas = starts + segments * 2, ranges = deltas + segments * 2;
        u32 low = 0, high = segments; // the first segment that ends at c or later
        while (low < high) {
            const u32 middle = (low + high) / 2;
            if (u16At(ends + middle * 2) < c) low = middle + 1;
            else high = middle;
        }
        if (low >= segments || u16At(starts + low * 2) > c) return 0;
        const u32 delta = u16At(deltas + low * 2), range = u16At(ranges + low * 2);
        if (range == 0) return (c + delta) & 0xFFFF;
        const u32 found = u16At(ranges + low * 2 + range + (c - u16At(starts + low * 2)) * 2);
        return found ? (found + delta) & 0xFFFF : 0;
    }
    case 6: {
        const u32 first = u16At(map + 6), count = u16At(map + 8);
        return c >= first && c - first < count ? u16At(map + 10 + (c - first) * 2) : 0;
    }
    case 12: {
        u32 low = 0, high = min(u32At(map + 12), m_data.size() / 12);
        while (low < high) {
            const u32 middle = (low + high) / 2, group = map + 16 + middle * 12;
            if (c < u32At(group)) high = middle;
            else if (c > u32At(group + 4)) low = middle + 1;
            else return u32At(group + 8) + (c - u32At(group));
        }
        return 0;
    }
    default: return 0;
    }
}

f32 Font::advance(u32 glyph) const {
    if (m_strokeRadius > 0.0f) return builtin::advance(glyph);
    if (m_glyphCount == 0) return 0.0f;
    return static_cast<f32>(u16At(m_hmtx.offset + min(glyph, m_advanceCount - 1) * 4)) * m_scale;
}

// --- Kerning -----------------------------------------------------------------------------------------------------

f32 Font::kerning(u32 left, u32 right) const {
    if (m_pairTables.empty() && m_kern.size == 0) return 0.0f;
    const auto entry = m_kernings.emplace(static_cast<u64>(left) << 32 | right, 0.0f);
    if (entry.inserted) *entry.value = lookUpKerning(left, right);
    return *entry.value;
}

// The lookups of the feature "kern", whatever the script.
void Font::readPairPositions(Table gpos) {
    if (gpos.size < 10) return;
    const u32 features = gpos.offset + u16At(gpos.offset + 6), lookups = gpos.offset + u16At(gpos.offset + 8);
    Array<u32> used;
    const u32 featureCount = u16At(features), lookupCount = u16At(lookups);
    for (u32 i = 0; i < featureCount; ++i) {
        const u32 record = features + 2 + i * 6;
        if (u32At(record) != 0x6B65726E) continue; // "kern"
        const u32 feature = features + u16At(record + 4), count = u16At(feature + 2);
        for (u32 k = 0; k < count; ++k) {
            const u32 lookup = u16At(feature + 4 + k * 2);
            bool known = lookup >= lookupCount;
            for (const u32 u : used) known = known || u == lookup;
            if (!known) used.push(lookup);
        }
    }
    for (const u32 index : used) {
        const u32 lookup = lookups + u16At(lookups + 2 + index * 2), type = u16At(lookup), count = u16At(lookup + 4);
        for (u32 k = 0; k < count && m_pairTables.size() < 4096; ++k) {
            u32 table = lookup + u16At(lookup + 6 + k * 2);
            u32 tableType = type;
            if (type == 9) { // an extension: a 32-bit offset to the real one
                tableType = u16At(table + 2);
                table += u32At(table + 4);
            }
            if (tableType == 2 && table < m_data.size()) m_pairTables.push({table, index});
        }
    }
}

// The glyph's place in a coverage table, or kMaxU32.
u32 Font::coverageIndex(u32 table, u32 glyph) const {
    const bool ranges = u16At(table) == 2;
    const u32 stride = ranges ? 6 : 2;
    u32 low = 0, high = u16At(table + 2);
    while (low < high) {
        const u32 middle = (low + high) / 2, record = table + 4 + middle * stride;
        const u32 first = u16At(record), last = ranges ? u16At(record + 2) : first;
        if (glyph < first) high = middle;
        else if (glyph > last) low = middle + 1;
        else return ranges ? u16At(record + 4) + (glyph - first) : middle;
    }
    return kMaxU32;
}

u32 Font::glyphClass(u32 table, u32 glyph) const {
    if (u16At(table) == 1) {
        const u32 first = u16At(table + 2);
        return glyph >= first && glyph - first < u16At(table + 4) ? u16At(table + 6 + (glyph - first) * 2) : 0;
    }
    u32 low = 0, high = u16At(table + 2);
    while (low < high) {
        const u32 middle = (low + high) / 2, record = table + 4 + middle * 6;
        if (glyph < u16At(record)) high = middle;
        else if (glyph > u16At(record + 2)) low = middle + 1;
        else return u16At(record + 4);
    }
    return 0;
}

f32 Font::lookUpKerning(u32 left, u32 right) const {
    if (m_kern.size > 0) {
        const u32 pair = left << 16 | right;
        u32 low = 0, high = m_kern.size;
        while (low < high) {
            const u32 middle = (low + high) / 2, record = m_kern.offset + middle * 6, key = u32At(record);
            if (pair < key) high = middle;
            else if (pair > key) low = middle + 1;
            else return i16At(record + 4) * m_scale;
        }
        return 0.0f;
    }
    i32 sum = 0;
    u32 done = kMaxU32; // the first table of a lookup that has the pair decides
    for (const PairTable& pair : m_pairTables) {
        if (pair.lookup == done) continue;
        const u32 table = pair.offset, covered = coverageIndex(table + u16At(table + 2), left);
        if (covered == kMaxU32) continue;
        const u32 first = u16At(table + 4), second = u16At(table + 6);
        const u32 firstSize = static_cast<u32>(__builtin_popcount(first & 0xFF)) * 2, secondSize = static_cast<u32>(__builtin_popcount(second & 0xFF)) * 2;
        const u32 advanceOffset = static_cast<u32>(__builtin_popcount(first & 3)) * 2;
        const bool hasAdvance = (first & 4) != 0;
        if (u16At(table) == 1) {
            const u32 set = table + u16At(table + 10 + covered * 2), stride = 2 + firstSize + secondSize;
            u32 low = 0, high = u16At(set);
            while (low < high) {
                const u32 middle = (low + high) / 2, record = set + 2 + middle * stride, key = u16At(record);
                if (right < key) high = middle;
                else if (right > key) low = middle + 1;
                else {
                    if (hasAdvance) sum += i16At(record + 2 + advanceOffset);
                    done = pair.lookup;
                    break;
                }
            }
        } else if (u16At(table) == 2) {
            const u32 classes = u16At(table + 14);
            const u32 a = glyphClass(table + u16At(table + 8), left), b = glyphClass(table + u16At(table + 10), right);
            if (a < u16At(table + 12) && b < classes && hasAdvance) sum += i16At(table + 16 + (a * classes + b) * (firstSize + secondSize) + advanceOffset);
            done = pair.lookup;
        }
    }
    return static_cast<f32>(sum) * m_scale;
}

// --- Glyphs ------------------------------------------------------------------------------------------------------

bool Font::outline(u32 glyph, GlyphOutline& out) const {
    out.clear();
    if (m_strokeRadius > 0.0f) {
        builtin::outline(glyph, out);
        if (!out.segments.empty()) out.strokeRadius = m_strokeRadius;
    } else if (!m_cffParts.empty()) {
        if (glyph >= m_glyphCount || !cffGlyph(glyph, out)) out.clear();
    } else {
        u32 budget = kMaxSegments;
        if (!addGlyph(glyph, {m_scale, 0.0f}, {0.0f, m_scale}, {}, 0, budget, out)) out.clear();
    }
    out.updateBounds();
    return !out.segments.empty();
}

bool Font::addGlyph(u32 glyph, Vec2 xAxis, Vec2 yAxis, Vec2 offset, u32 depth, u32& budget, GlyphOutline& out) const {
    if (glyph >= m_glyphCount || depth > kMaxDepth) return false;
    const u32 start = m_longLoca ? u32At(m_loca.offset + glyph * 4) : u16At(m_loca.offset + glyph * 2) * 2u;
    const u32 end = m_longLoca ? u32At(m_loca.offset + glyph * 4 + 4) : u16At(m_loca.offset + glyph * 2 + 2) * 2u;
    if (start == end) return true; // empty
    if (end < start || end > m_glyf.size || end - start < 10) return false;
    const u32 data = m_glyf.offset + start, limit = m_glyf.offset + end;
    const i32 contours = i16At(data);
    u32 at = data + 10;
    const auto place = [&](Vec2 p) { return xAxis * p.x + yAxis * p.y + offset; };

    if (contours < 0) { // made of other glyphs
        for (;;) {
            if (at + 4 > limit || budget == 0) return false;
            --budget;
            const u32 flags = u16At(at), part = u16At(at + 2);
            at += 4;
            Vec2 move;
            const bool words = flags & 0x1, isOffset = flags & 0x2;
            if (isOffset) move = words ? Vec2{static_cast<f32>(i16At(at)), static_cast<f32>(i16At(at + 2))}
                                       : Vec2{static_cast<f32>(static_cast<i8>(byteAt(at))), static_cast<f32>(static_cast<i8>(byteAt(at + 1)))};
            at += words ? 4 : 2;
            const auto fixed = [&] {
                const f32 value = static_cast<f32>(i16At(at)) / 16384.0f;
                at += 2;
                return value;
            };
            Vec2 x{1, 0}, y{0, 1};
            if (flags & 0x8) x.x = y.y = fixed();
            else if (flags & 0x40) x.x = fixed(), y.y = fixed();
            else if (flags & 0x80) x.x = fixed(), x.y = fixed(), y.x = fixed(), y.y = fixed();
            if (!addGlyph(part, xAxis * x.x + yAxis * x.y, xAxis * y.x + yAxis * y.y, place(move), depth + 1, budget, out)) return false;
            if (!(flags & 0x20)) return true;
        }
    }

    // Points in contours; two curve points in a row have one on the outline between them
    const u32 contourCount = static_cast<u32>(contours);
    if (contourCount == 0) return true;
    const u32 ends = at;
    const u32 points = u16At(ends + contourCount * 2 - 2) + 1u;
    at = ends + contourCount * 2;
    at += 2 + u16At(at); // skips the hinting program
    if (points > budget || at >= limit) return false;
    budget -= points;
    struct Point {
        Vec2 position;
        bool on;
    };
    Array<u8> flags;
    Array<Point> outline;
    flags.resize(points);
    outline.resize(points);
    for (u32 i = 0; i < points;) {
        if (at >= limit) return false;
        const u8 flag = byteAt(at++);
        u32 repeat = 1;
        if (flag & 0x8) repeat += byteAt(at++);
        for (; repeat > 0 && i < points; --repeat) flags[i++] = flag;
    }
    for (u32 axis = 0; axis < 2; ++axis) {
        const u8 isByte = axis == 0 ? 0x2 : 0x4, sameOrPositive = axis == 0 ? 0x10 : 0x20;
        i32 value = 0;
        for (u32 i = 0; i < points; ++i) {
            if (flags[i] & isByte) {
                const i32 step = byteAt(at++);
                value += flags[i] & sameOrPositive ? step : -step;
            } else if (!(flags[i] & sameOrPositive)) {
                value += i16At(at);
                at += 2;
            }
            outline[i].position[axis] = static_cast<f32>(value);
        }
    }
    if (at > limit) return false;
    for (u32 i = 0; i < points; ++i) outline[i] = {place(outline[i].position), (flags[i] & 1) != 0};

    u32 first = 0;
    for (u32 c = 0; c < contourCount; ++c) {
        const u32 last = u16At(ends + c * 2);
        if (last >= points || last + 1 < first) return false;
        const u32 count = last + 1 - first;
        const Point* p = outline.data() + first;
        first = last + 1;
        if (count < 2) continue;
        // Start on the outline
        const u32 begin = p[0].on ? 0u : p[count - 1].on ? count - 1 : kMaxU32;
        const Vec2 origin = begin == kMaxU32 ? (p[0].position + p[count - 1].position) * 0.5f : p[begin].position;
        Vec2 from = origin, control;
        bool curve = false;
        for (u32 i = 0; i < count; ++i) {
            const Point& next = p[begin == kMaxU32 ? i : (begin + 1 + i) % count];
            if (next.on) {
                if (curve) out.addCurve(from, control, next.position);
                else out.addLine(from, next.position);
                from = next.position;
                curve = false;
            } else {
                if (curve) {
                    const Vec2 middle = (control + next.position) * 0.5f;
                    out.addCurve(from, control, middle);
                    from = middle;
                }
                control = next.position;
                curve = true;
            }
        }
        if (curve) out.addCurve(from, control, origin);
        else if (from != origin) out.addLine(from, origin);
    }
    return true;
}

// --- Families ----------------------------------------------------------------------------------------------------

void FontFamily::find(char32_t codepoint, u32& font, u32& glyph) const {
    for (u32 i = 0; i < fonts.size(); ++i) {
        glyph = fonts[i]->glyph(codepoint);
        if (glyph != 0) {
            font = i;
            return;
        }
    }
    font = glyph = 0;
}

void Font::loadBuiltin(f32 weight) {
    *this = Font();
    m_name = StringView("Nothonics");
    m_metrics = builtin::kMetrics;
    m_glyphCount = builtin::glyphCount();
    m_serial = ++gSerial;
    m_strokeRadius = builtin::kStrokeRadius * clamp(weight, 0.3f, 2.5f);
}

} // namespace nt::ui
