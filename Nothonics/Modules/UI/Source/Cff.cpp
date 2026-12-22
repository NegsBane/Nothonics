#include <Nothonics/Math/Scalar.h>
#include <Nothonics/UI/Font.h>

// PostScript outlines of OpenType fonts (.otf): the "CFF " table with Type 2 charstrings.
//   https://adobe-type-tools.github.io/font-tech-notes/pdfs/5176.CFF.pdf, 5177.Type2.pdf
// As in TrueType.cpp every read is checked, and outside the data there are zeros.

namespace nt::ui {

namespace {
constexpr u32 kMaxCalls = 10;       // of subroutines within each other, as the format says
constexpr u32 kStack = 192;         // more than the 48 of the format, for fonts that do not care
constexpr u32 kMaxSteps = 200000;   // operators of one glyph
constexpr f32 kTolerance = 0.0004f; // of curves, em
} // namespace

Font::CffIndex Font::cffIndex(u32 offset) const {
    CffIndex index;
    index.count = u16At(offset);
    if (index.count == 0) {
        index.end = offset + 2;
        return index;
    }
    index.offsetSize = byteAt(offset + 2);
    index.offsets = offset + 3;
    if (index.offsetSize < 1 || index.offsetSize > 4) return {};
    index.data = index.offsets + (index.count + 1) * index.offsetSize - 1; // (offsets start at 1)
    index.end = index.data + cffOffset(index, index.count);
    if (index.end > m_data.size() || index.end < index.data) return {};
    return index;
}

u32 Font::cffOffset(const CffIndex& index, u32 entry) const {
    u32 value = 0;
    for (u32 i = 0; i < index.offsetSize; ++i) value = value << 8 | byteAt(index.offsets + entry * index.offsetSize + i);
    return value;
}

bool Font::cffEntry(const CffIndex& index, u32 entry, u32& begin, u32& end) const {
    if (entry >= index.count) return false;
    begin = index.data + cffOffset(index, entry);
    end = index.data + cffOffset(index, entry + 1);
    return begin <= end && end <= index.end;
}

// The operands of an operator in a dictionary; escaped ones are 1200 and up. Returns how many there are.
u32 Font::cffDictionary(u32 begin, u32 end, u32 wanted, Span<f64> out) const {
    f64 operands[48];
    u32 count = 0;
    for (u32 at = begin; at < end;) {
        const u32 b = byteAt(at++);
        f64 value = 0.0;
        if (b <= 21) {
            const u32 op = b == 12 ? 1200u + byteAt(at++) : b;
            if (op == wanted) {
                const u32 n = min(count, static_cast<u32>(out.size()));
                for (u32 i = 0; i < n; ++i) out[i] = operands[i];
                return n;
            }
            count = 0;
            continue;
        }
        if (b == 28) value = i16At(at), at += 2;
        else if (b == 29) value = static_cast<i32>(u32At(at)), at += 4;
        else if (b == 30) { // decimal digits, two a byte
            f64 mantissa = 0.0, sign = 1.0;
            i32 exponent = 0, exponentSign = 1, shift = 0;
            u32 part = 0; // 0: whole, 1: fraction, 2: exponent
            for (bool done = false; !done && at < end;) {
                const u32 pair = byteAt(at++);
                for (u32 k = 0; k < 2 && !done; ++k) {
                    const u32 digit = k == 0 ? pair >> 4 : pair & 15;
                    if (digit < 10) {
                        if (part == 2) exponent = min(exponent * 10 + static_cast<i32>(digit), 100);
                        else mantissa = mantissa * 10.0 + digit, shift += part == 1 ? 1 : 0;
                    } else if (digit == 10) part = 1;
                    else if (digit == 11) part = 2;
                    else if (digit == 12) part = 2, exponentSign = -1;
                    else if (digit == 14) sign = -1.0;
                    else done = true;
                }
            }
            i32 power = exponent * exponentSign - shift;
            for (; power > 0; --power) mantissa *= 10.0;
            for (; power < 0; ++power) mantissa /= 10.0;
            value = mantissa * sign;
        } else if (b >= 32 && b <= 246) value = static_cast<i32>(b) - 139;
        else if (b >= 247 && b <= 250) value = (static_cast<i32>(b) - 247) * 256 + byteAt(at++) + 108;
        else if (b >= 251 && b <= 254) value = -(static_cast<i32>(b) - 251) * 256 - byteAt(at++) - 108;
        else continue;
        if (count < 48) operands[count++] = value;
    }
    return 0;
}

bool Font::loadCff(Table table) {
    if (table.size < 8 || byteAt(table.offset) != 1) return false;
    const CffIndex names = cffIndex(table.offset + byteAt(table.offset + 2));
    const CffIndex tops = cffIndex(names.end), strings = cffIndex(tops.end);
    u32 top = 0, topEnd = 0;
    if (names.end == 0 || strings.end == 0 || !cffEntry(tops, 0, top, topEnd)) return false;
    m_cffGlobals = cffIndex(strings.end);
    f64 value[6];
    if (cffDictionary(top, topEnd, 1206, value) == 1 && value[0] != 2.0) return false; // Type 1 charstrings: never seen in OpenType
    const auto offsetIn = [&](f64 v) { return table.offset + static_cast<u32>(clamp(v, 0.0, static_cast<f64>(table.size))); };
    if (cffDictionary(top, topEnd, 17, value) != 1) return false;
    m_cffGlyphs = cffIndex(offsetIn(value[0]));
    if (m_cffGlyphs.count == 0) return false;
    f64 matrix[6];
    const f32 topScale = cffDictionary(top, topEnd, 1207, matrix) == 6 && matrix[0] > 0.0 ? static_cast<f32>(matrix[0]) : 0.0f;
    const auto addPrivate = [&](u32 begin, u32 end, f32 scale) {
        CffPart part;
        part.scale = scale > 0.0f ? scale : m_scale;
        f64 place[2], subrs[1];
        if (cffDictionary(begin, end, 18, place) == 2) {
            const u32 start = offsetIn(place[1]), stop = min(start + static_cast<u32>(clamp(place[0], 0.0, 65536.0)), m_data.size());
            if (cffDictionary(start, stop, 19, subrs) == 1) part.locals = cffIndex(start + static_cast<u32>(clamp(subrs[0], 0.0, static_cast<f64>(table.size))));
        }
        m_cffParts.push(part);
    };
    if (cffDictionary(top, topEnd, 1236, value) == 1) { // made of several fonts: those for Chinese, Japanese, Korean
        const CffIndex parts = cffIndex(offsetIn(value[0]));
        for (u32 i = 0; i < min(parts.count, 256u); ++i) {
            u32 begin = 0, end = 0;
            if (!cffEntry(parts, i, begin, end)) return false;
            f64 own[6];
            f32 scale = cffDictionary(begin, end, 1207, own) == 6 && own[0] > 0.0 ? static_cast<f32>(own[0]) : 0.0f;
            if (scale > 0.0f && topScale > 0.0f) scale *= topScale;
            else if (scale == 0.0f) scale = topScale;
            addPrivate(begin, end, scale);
        }
        if (cffDictionary(top, topEnd, 1237, value) == 1) m_cffSelect = offsetIn(value[0]);
    } else {
        addPrivate(top, topEnd, topScale);
    }
    return !m_cffParts.empty();
}

u32 Font::cffPartOf(u32 glyph) const {
    if (m_cffSelect == 0) return 0;
    if (byteAt(m_cffSelect) == 0) return byteAt(m_cffSelect + 1 + glyph);
    u32 low = 0, high = u16At(m_cffSelect + 1); // ranges
    while (low + 1 < high) {
        const u32 middle = (low + high) / 2;
        if (u16At(m_cffSelect + 3 + middle * 3) <= glyph) low = middle;
        else high = middle;
    }
    return byteAt(m_cffSelect + 3 + low * 3 + 2);
}

bool Font::cffGlyph(u32 glyph, GlyphOutline& out) const {
    u32 at = 0, end = 0;
    const u32 partIndex = cffPartOf(glyph);
    if (partIndex >= m_cffParts.size() || !cffEntry(m_cffGlyphs, glyph, at, end)) return false;
    const CffPart& part = m_cffParts[partIndex];
    const f32 scale = part.scale;

    struct Call {
        u32 at, end;
    } calls[kMaxCalls];
    u32 depth = 0;
    f32 stack[kStack], stored[32] = {};
    u32 count = 0, hints = 0;
    bool open = false, begun = false;
    Vec2 start, p;
    const auto close = [&] {
        if (open && p != start) out.addLine(p * scale, start * scale);
        open = false;
    };
    const auto moveBy = [&](f32 x, f32 y) {
        close();
        p += Vec2{x, y};
        start = p;
        open = true;
    };
    const auto lineBy = [&](f32 x, f32 y) {
        const Vec2 to = p + Vec2{x, y};
        if (open && to != p) out.addLine(p * scale, to * scale);
        p = to;
    };
    // A cubic curve as quadratic ones
    const auto curveBy = [&](f32 x1, f32 y1, f32 x2, f32 y2, f32 x3, f32 y3) {
        const Vec2 a = p, b = a + Vec2{x1, y1}, c = b + Vec2{x2, y2}, d = c + Vec2{x3, y3};
        p = d;
        if (!open) return;
        const Vec2 third = d - c * 3.0f + b * 3.0f - a;
        const f32 error = length(third) * scale * 0.0481125f; // sqrt(3) / 36
        u32 pieces = 1;
        while (pieces < 16 && error > kTolerance * static_cast<f32>(pieces * pieces * pieces)) ++pieces;
        const auto point = [&](f32 t) {
            const f32 s = 1.0f - t;
            return a * (s * s * s) + b * (3.0f * s * s * t) + c * (3.0f * s * t * t) + d * (t * t * t);
        };
        const auto slope = [&](f32 t) {
            const f32 s = 1.0f - t;
            return (b - a) * (3.0f * s * s) + (c - b) * (6.0f * s * t) + (d - c) * (3.0f * t * t);
        };
        Vec2 from = a;
        const f32 step = 1.0f / static_cast<f32>(pieces);
        for (u32 i = 0; i < pieces; ++i) {
            const f32 t0 = static_cast<f32>(i) * step, t1 = i + 1 == pieces ? 1.0f : t0 + step;
            const Vec2 to = i + 1 == pieces ? d : point(t1);
            // The middle of the controls that fit either end
            const Vec2 control = (from + slope(t0) * (step * 0.5f) + to - slope(t1) * (step * 0.5f)) * 0.5f;
            out.addCurve(from * scale, control * scale, to * scale);
            from = to;
        }
    };
    const auto bias = [](u32 subrs) { return subrs < 1240 ? 107 : subrs < 33900 ? 1131 : 32768; };

    for (u32 steps = 0; steps < kMaxSteps; ++steps) {
        if (at >= end) {
            // (Missing "return" and "endchar" are common.)
            if (depth == 0) break;
            --depth;
            at = calls[depth].at;
            end = calls[depth].end;
            continue;
        }
        const u32 b = byteAt(at++);
        if (b >= 32 || b == 28) {
            f32 value = 0.0f;
            if (b == 28) value = i16At(at), at += 2;
            else if (b <= 246) value = static_cast<f32>(static_cast<i32>(b) - 139);
            else if (b <= 250) value = static_cast<f32>((static_cast<i32>(b) - 247) * 256 + byteAt(at++) + 108);
            else if (b <= 254) value = static_cast<f32>(-(static_cast<i32>(b) - 251) * 256 - byteAt(at++) - 108);
            else value = static_cast<f32>(static_cast<i32>(u32At(at))) / 65536.0f, at += 4;
            if (count >= kStack) return false;
            stack[count++] = value;
            continue;
        }
        // The first operator may have one more operand, the width; hmtx knows that.
        const auto drop = [&](u32 operands) {
            if (!begun && count > operands) {
                for (u32 i = 1; i < count; ++i) stack[i - 1] = stack[i];
                --count;
            }
            begun = true;
        };
        switch (b) {
        case 1: case 3: case 18: case 23: // stems, only for hinting
            if (!begun && (count & 1)) --count;
            begun = true;
            hints += count / 2;
            count = 0;
            break;
        case 19: case 20: // hint masks, with the stems before them
            if (!begun && (count & 1)) --count;
            begun = true;
            hints += count / 2;
            at += (hints + 7) / 8;
            count = 0;
            break;
        case 21:
            drop(2);
            if (count >= 2) moveBy(stack[count - 2], stack[count - 1]);
            count = 0;
            break;
        case 22:
            drop(1);
            if (count >= 1) moveBy(stack[count - 1], 0);
            count = 0;
            break;
        case 4:
            drop(1);
            if (count >= 1) moveBy(0, stack[count - 1]);
            count = 0;
            break;
        case 5:
            for (u32 i = 0; i + 2 <= count; i += 2) lineBy(stack[i], stack[i + 1]);
            count = 0;
            break;
        case 6: case 7:
            for (u32 i = 0; i < count; ++i) {
                if (((i & 1) == 0) == (b == 6)) lineBy(stack[i], 0);
                else lineBy(0, stack[i]);
            }
            count = 0;
            break;
        case 8: case 24: {
            u32 i = 0;
            for (; i + 6 <= count; i += 6) curveBy(stack[i], stack[i + 1], stack[i + 2], stack[i + 3], stack[i + 4], stack[i + 5]);
            if (b == 24 && i + 2 <= count) lineBy(stack[i], stack[i + 1]);
            count = 0;
            break;
        }
        case 25: {
            u32 i = 0;
            for (; i + 8 <= count; i += 2) lineBy(stack[i], stack[i + 1]);
            if (i + 6 <= count) curveBy(stack[i], stack[i + 1], stack[i + 2], stack[i + 3], stack[i + 4], stack[i + 5]);
            count = 0;
            break;
        }
        case 26: { // vertical at both ends
            u32 i = count & 1;
            f32 x = i ? stack[0] : 0.0f;
            for (; i + 4 <= count; i += 4, x = 0.0f) curveBy(x, stack[i], stack[i + 1], stack[i + 2], 0, stack[i + 3]);
            count = 0;
            break;
        }
        case 27: { // horizontal at both ends
            u32 i = count & 1;
            f32 y = i ? stack[0] : 0.0f;
            for (; i + 4 <= count; i += 4, y = 0.0f) curveBy(stack[i], y, stack[i + 1], stack[i + 2], stack[i + 3], 0);
            count = 0;
            break;
        }
        case 30: case 31: { // in turn
            bool horizontal = b == 31;
            for (u32 i = 0; i + 4 <= count; i += 4, horizontal = !horizontal) {
                const f32 last = count - i == 5 ? stack[i + 4] : 0.0f;
                if (horizontal) curveBy(stack[i], 0, stack[i + 1], stack[i + 2], last, stack[i + 3]);
                else curveBy(0, stack[i], stack[i + 1], stack[i + 2], stack[i + 3], last);
            }
            count = 0;
            break;
        }
        case 10: case 29: {
            const CffIndex& subrs = b == 10 ? part.locals : m_cffGlobals;
            if (count == 0 || depth >= kMaxCalls) return false;
            const i32 index = static_cast<i32>(stack[--count]) + bias(subrs.count);
            calls[depth++] = {at, end};
            if (index < 0 || !cffEntry(subrs, static_cast<u32>(index), at, end)) return false;
            break;
        }
        case 11:
            if (depth == 0) return false;
            --depth;
            at = calls[depth].at;
            end = calls[depth].end;
            break;
        case 14:
            close();
            return out.segments.size() < 20000;
        case 12: {
            const u32 op = byteAt(at++);
            const auto take = [&] { return count > 0 ? stack[--count] : 0.0f; };
            const auto put = [&](f32 v) {
                if (count < kStack) stack[count++] = v;
            };
            f32 y = 0.0f, x = 0.0f;
            switch (op) {
            case 34: // hflex
                if (count >= 7) {
                    const f32* s = stack;
                    curveBy(s[0], 0, s[1], s[2], s[3], 0);
                    curveBy(s[4], 0, s[5], -s[2], s[6], 0);
                }
                count = 0;
                break;
            case 35: // flex
                if (count >= 12) {
                    const f32* s = stack;
                    curveBy(s[0], s[1], s[2], s[3], s[4], s[5]);
                    curveBy(s[6], s[7], s[8], s[9], s[10], s[11]);
                }
                count = 0;
                break;
            case 36: // hflex1
                if (count >= 9) {
                    const f32* s = stack;
                    curveBy(s[0], s[1], s[2], s[3], s[4], 0);
                    curveBy(s[5], 0, s[6], s[7], s[8], -(s[1] + s[3] + s[7]));
                }
                count = 0;
                break;
            case 37: // flex1
                if (count >= 11) {
                    const f32* s = stack;
                    const f32 dx = s[0] + s[2] + s[4] + s[6] + s[8], dy = s[1] + s[3] + s[5] + s[7] + s[9];
                    curveBy(s[0], s[1], s[2], s[3], s[4], s[5]);
                    if (abs(dx) > abs(dy)) curveBy(s[6], s[7], s[8], s[9], s[10], -dy);
                    else curveBy(s[6], s[7], s[8], s[9], -dx, s[10]);
                }
                count = 0;
                break;
            case 3: y = take(), x = take(), put(x != 0.0f && y != 0.0f ? 1.0f : 0.0f); break;
            case 4: y = take(), x = take(), put(x != 0.0f || y != 0.0f ? 1.0f : 0.0f); break;
            case 5: put(take() == 0.0f ? 1.0f : 0.0f); break;
            case 9: put(abs(take())); break;
            case 10: y = take(), x = take(), put(x + y); break;
            case 11: y = take(), x = take(), put(x - y); break;
            case 12: y = take(), x = take(), put(y != 0.0f ? x / y : 0.0f); break;
            case 14: put(-take()); break;
            case 15: y = take(), x = take(), put(x == y ? 1.0f : 0.0f); break;
            case 18: take(); break;
            case 20: y = take(), x = take(); if (y >= 0.0f && y < 32.0f) stored[static_cast<u32>(y)] = x; break;
            case 21: y = take(), put(y >= 0.0f && y < 32.0f ? stored[static_cast<u32>(y)] : 0.0f); break;
            case 22: {
                const f32 v2 = take(), v1 = take(), s2 = take(), s1 = take();
                put(v1 <= v2 ? s1 : s2);
                break;
            }
            case 23: put(0.5f); break; // "random"
            case 24: y = take(), x = take(), put(x * y); break;
            case 26: put(sqrt(max(take(), 0.0f))); break;
            case 27: x = take(), put(x), put(x); break;
            case 28: y = take(), x = take(), put(y), put(x); break;
            case 29: {
                const u32 back = static_cast<u32>(clamp(take(), 0.0f, static_cast<f32>(kStack)));
                put(back < count ? stack[count - 1 - back] : 0.0f);
                break;
            }
            case 30: {
                const i32 by = static_cast<i32>(clamp(take(), -1000.0f, 1000.0f));
                const u32 n = static_cast<u32>(clamp(take(), 0.0f, static_cast<f32>(count)));
                if (n < 2) break;
                f32 rolled[kStack];
                const i32 size = static_cast<i32>(n), shift = ((by % size) + size) % size;
                for (u32 i = 0; i < n; ++i) rolled[(i + static_cast<u32>(shift)) % n] = stack[count - n + i];
                for (u32 i = 0; i < n; ++i) stack[count - n + i] = rolled[i];
                break;
            }
            default: count = 0; break;
            }
            break;
        }
        default: count = 0; break;
        }
        if (out.segments.size() >= 20000) return false;
    }
    close();
    return true;
}

} // namespace nt::ui
