#include "BlockFit.h"

#include <Nothonics/Core/Memory.h>

// ASTC with blocks of 4x4 pixels and 8 bit colors. A block of 128 bits starts with how it is made: the size and fineness of a
// grid of weights, whether one channel has weights of its own ("dual plane"), into how many groups ("partitions") the pixels
// fall, and how the two colors of each group are written. The colors follow, the weights come from the other end, backwards.
// Numbers are stored in ranges that are not only powers of two: five digits of base 3 share 8 bits, three of base 5 share 7.

namespace nt::asset::detail {
namespace {

// --- Numbers -------------------------------------------------------------------------------------------------------

struct Range {
    u16 levels;
    u8 bits;
    u8 base; // 3 or 5 for the digit above the bits, or 0
};
constexpr u32 kRanges = 21, kWeightRanges = 12, kSmallestColorRange = 4;
constexpr Range kRange[kRanges] = {
    {2, 1, 0},  {3, 0, 3},  {4, 2, 0},  {5, 0, 5},  {6, 1, 3},  {8, 3, 0},  {10, 1, 5},  {12, 2, 3},  {16, 4, 0},  {20, 2, 5},  {24, 3, 3},
    {32, 5, 0}, {40, 3, 5}, {48, 4, 3}, {64, 6, 0}, {80, 4, 5}, {96, 5, 3}, {128, 7, 0}, {160, 5, 5}, {192, 6, 3}, {256, 8, 0},
};

constexpr u32 bitCount(u32 range, u32 count) {
    const Range& r = kRange[range];
    return count * r.bits + (r.base == 3 ? (count * 8 + 4) / 5 : r.base == 5 ? (count * 7 + 2) / 3 : 0);
}

struct Digits {
    u8 d[5] = {};
};

constexpr Digits digits3(u32 t) {
    Digits out;
    u32 c = t & 31;
    if ((t >> 2 & 7) == 7) {
        c = (t >> 5 & 7) << 2 | (t & 3);
        out.d[4] = out.d[3] = 2;
    } else if ((t >> 5 & 3) == 3) {
        out.d[4] = 2;
        out.d[3] = static_cast<u8>(t >> 7 & 1);
    } else {
        out.d[4] = static_cast<u8>(t >> 7 & 1);
        out.d[3] = static_cast<u8>(t >> 5 & 3);
    }
    if ((c & 3) == 3) {
        out.d[2] = 2;
        out.d[1] = static_cast<u8>(c >> 4 & 1);
        out.d[0] = static_cast<u8>((c >> 3 & 1) << 1 | (c >> 2 & 1 & ~(c >> 3)));
    } else if ((c >> 2 & 3) == 3) {
        out.d[2] = out.d[1] = 2;
        out.d[0] = static_cast<u8>(c & 3);
    } else {
        out.d[2] = static_cast<u8>(c >> 4 & 1);
        out.d[1] = static_cast<u8>(c >> 2 & 3);
        out.d[0] = static_cast<u8>((c >> 1 & 1) << 1 | (c & 1 & ~(c >> 1)));
    }
    return out;
}

constexpr Digits digits5(u32 q) {
    Digits out;
    if ((q >> 1 & 3) == 3 && (q >> 5 & 3) == 0) {
        const u32 low = q & 1;
        out.d[2] = static_cast<u8>(low << 2 | ((q >> 4 & 1) & ~low) << 1 | ((q >> 3 & 1) & ~low));
        out.d[1] = out.d[0] = 4;
        return out;
    }
    u32 c = q & 31;
    if ((q >> 1 & 3) == 3) {
        out.d[2] = 4;
        c = (q >> 3 & 3) << 3 | (~(q >> 5) & 3) << 1 | (q & 1);
    } else {
        out.d[2] = static_cast<u8>(q >> 5 & 3);
    }
    if ((c & 7) == 5) {
        out.d[1] = 4;
        out.d[0] = static_cast<u8>(c >> 3 & 3);
    } else {
        out.d[1] = static_cast<u8>(c >> 3 & 3);
        out.d[0] = static_cast<u8>(c & 7);
    }
    return out;
}

// From digits to their code, the smallest one: its high bits are zero if the last digits are, and need not be stored.
struct Codes {
    u8 of3[243] = {}, of5[125] = {};
};
constexpr Codes makeCodes() {
    Codes out;
    for (u32 t = 256; t-- > 0;) {
        const Digits d = digits3(t);
        out.of3[d.d[0] + 3 * (d.d[1] + 3 * (d.d[2] + 3 * (d.d[3] + 3 * d.d[4])))] = static_cast<u8>(t);
    }
    for (u32 q = 128; q-- > 0;) {
        const Digits d = digits5(q);
        out.of5[d.d[0] + 5 * (d.d[1] + 5 * d.d[2])] = static_cast<u8>(q);
    }
    return out;
}
constexpr Codes kCodes = makeCodes();

// The bits of a number of `from` bits repeated until there are `to`
constexpr u32 repeat(u32 v, u32 from, u32 to) {
    u32 out = 0;
    for (i32 shift = static_cast<i32>(to) - static_cast<i32>(from);; shift -= static_cast<i32>(from)) {
        if (shift <= 0) return out | v >> -shift;
        out |= v << shift;
    }
}

// What a stored color number stands for, from 0 to 255
constexpr u32 colorOf(u32 range, u32 code) {
    const Range& r = kRange[range];
    if (r.base == 0) return repeat(code, r.bits, 8);
    const u32 low = code & ((1u << r.bits) - 1), digit = code >> r.bits, a = low & 1 ? 0x1FF : 0, h = low >> 1;
    u32 b = 0, c = 0;
    if (r.base == 3) {
        switch (r.bits) {
        case 1: c = 204; break;
        case 2: c = 93, b = h * 0b100010110; break;
        case 3: c = 44, b = h << 7 | h << 2 | h; break;
        case 4: c = 22, b = h << 6 | h; break;
        case 5: c = 11, b = h << 5 | h >> 2; break;
        default: c = 5, b = h << 4 | h >> 4; break;
        }
    } else {
        switch (r.bits) {
        case 1: c = 113; break;
        case 2: c = 54, b = h * 0b100001100; break;
        case 3: c = 26, b = h << 7 | h << 1 | h >> 1; break;
        case 4: c = 13, b = h << 6 | h >> 1; break;
        default: c = 6, b = h << 5 | h >> 3; break;
        }
    }
    const u32 t = (digit * c + b) ^ a;
    return (a & 0x80) | t >> 2;
}

// And a weight, from 0 to 64
constexpr u32 weightOf(u32 range, u32 code) {
    const Range& r = kRange[range];
    u32 v = 0;
    if (r.base == 0) {
        v = repeat(code, r.bits, 6);
    } else if (r.bits == 0) {
        constexpr u8 k3[3] = {0, 32, 63}, k5[5] = {0, 16, 32, 47, 63};
        v = r.base == 3 ? k3[code] : k5[code];
    } else {
        const u32 low = code & ((1u << r.bits) - 1), digit = code >> r.bits, a = low & 1 ? 0x7F : 0, h = low >> 1;
        u32 b = 0, c = 0;
        if (r.base == 3) {
            if (r.bits == 1) c = 50;
            else if (r.bits == 2) c = 23, b = h * 0b1000101;
            else c = 11, b = h << 5 | h;
        } else {
            if (r.bits == 1) c = 28;
            else c = 13, b = h * 0b1000010;
        }
        const u32 t = (digit * c + b) ^ a;
        v = (a & 0x20) | t >> 2;
    }
    return v > 32 ? v + 1 : v;
}

// The nearest codes for what is wanted
struct Nearest {
    u8 colors[kRanges][256] = {};
    u8 weights[kWeightRanges][65] = {};
};
constexpr Nearest makeNearest() {
    Nearest out;
    constexpr u32 kNone = 1000;
    for (u32 range = 0; range < kRanges; ++range) {
        const bool weights = range < kWeightRanges, colors = range >= kSmallestColorRange;
        for (u32 which = 0; which < 2; ++which) {
            if (which == 0 ? !colors : !weights) continue;
            const u32 top = which == 0 ? 256 : 65;
            u32 codes[256] = {};
            for (u32 v = 0; v < top; ++v) codes[v] = kNone;
            for (u32 code = 0; code < kRange[range].levels; ++code) codes[which == 0 ? colorOf(range, code) : weightOf(range, code)] = code;
            u32 last = 0;
            for (u32 v = 0; v < top; ++v) { // `last` is the nearest place with a code
                if (codes[v] != kNone) last = v;
                u32 next = v;
                while (next < top && codes[next] == kNone) ++next;
                const u32 place = next < top && next - v < v - last ? next : last;
                (which == 0 ? out.colors[range] : out.weights[range])[v] = static_cast<u8>(codes[place]);
            }
        }
    }
    return out;
}
constexpr Nearest kNearest = makeNearest();

// --- Bits ----------------------------------------------------------------------------------------------------------

struct Bits {
    u64 words[2] = {};
    u32 get(u32 at, u32 count) const {
        if (count == 0 || at >= 128) return 0;
        const u32 word = at >> 6, shift = at & 63;
        u64 v = words[word] >> shift;
        if (shift + count > 64 && word == 0) v |= words[1] << (64 - shift);
        return static_cast<u32>(v) & ((1u << count) - 1);
    }
    void put(u32 at, u32 count, u32 value) {
        if (count == 0) return;
        const u32 word = at >> 6, shift = at & 63;
        words[word] |= static_cast<u64>(value) << shift;
        if (shift + count > 64) words[1] |= static_cast<u64>(value) >> (64 - shift);
    }
    Bits reversed() const { return {{__builtin_bitreverse64(words[1]), __builtin_bitreverse64(words[0])}}; }
};

// How many bits of the shared code follow each number
constexpr u8 kShare3[5] = {2, 2, 1, 2, 1}, kShare5[3] = {3, 2, 2};

void readNumbers(const Bits& bits, u32 at, u32 range, u32 count, u8* out) {
    const Range& r = kRange[range];
    const u32 end = at + bitCount(range, count), group = r.base == 3 ? 5 : r.base == 5 ? 3 : 1;
    for (u32 i = 0; i < count; i += group) {
        u32 low[5] = {}, code = 0, shift = 0;
        for (u32 k = 0; k < group && i + k < count; ++k) {
            low[k] = bits.get(at, r.bits);
            at += r.bits;
            if (r.base == 0) break;
            // Bits after the end are zero: they belong to something else.
            const u32 wanted = r.base == 3 ? kShare3[k] : kShare5[k], there = at < end ? min(wanted, end - at) : 0;
            code |= bits.get(at, there) << shift;
            at += there;
            shift += wanted;
        }
        const Digits digits = r.base == 3 ? digits3(code) : r.base == 5 ? digits5(code) : Digits{};
        for (u32 k = 0; k < group && i + k < count; ++k) out[i + k] = static_cast<u8>(static_cast<u32>(digits.d[k]) << r.bits | low[k]);
    }
}

void writeNumbers(Bits& bits, u32 at, u32 range, u32 count, const u8* numbers) {
    const Range& r = kRange[range];
    const u32 end = at + bitCount(range, count), group = r.base == 3 ? 5 : r.base == 5 ? 3 : 1, mask = (1u << r.bits) - 1;
    for (u32 i = 0; i < count; i += group) {
        u32 digits[5] = {};
        for (u32 k = 0; k < group && i + k < count; ++k) digits[k] = numbers[i + k] >> r.bits;
        u32 code = r.base == 3   ? kCodes.of3[digits[0] + 3 * (digits[1] + 3 * (digits[2] + 3 * (digits[3] + 3 * digits[4])))]
                   : r.base == 5 ? kCodes.of5[digits[0] + 5 * (digits[1] + 5 * digits[2])]
                                 : 0;
        for (u32 k = 0; k < group && i + k < count; ++k) {
            bits.put(at, r.bits, numbers[i + k] & mask);
            at += r.bits;
            if (r.base == 0) break;
            const u32 wanted = r.base == 3 ? kShare3[k] : kShare5[k], there = at < end ? min(wanted, end - at) : 0;
            bits.put(at, there, code & ((1u << there) - 1));
            at += there;
            code >>= wanted;
        }
    }
}

// --- What a block is made of ---------------------------------------------------------------------------------------

// To which group a pixel belongs: patterns made by a hash of their number
struct Pattern {
    u32 random = 0;
    u8 seeds[8] = {};
    u32 groups = 0;
    constexpr Pattern(u32 seed, u32 count) : groups(count) {
        seed += (count - 1) * 1024;
        u32 p = seed;
        p ^= p >> 15;
        p -= p << 17;
        p += p << 7;
        p += p << 4;
        p ^= p >> 5;
        p += p << 16;
        p ^= p >> 7;
        p ^= p >> 3;
        p ^= p << 6;
        p ^= p >> 17;
        random = p;
        const u32 fine = seed & 2 ? 4 : 5, coarse = count == 3 ? 6 : 5;
        const u32 first = seed & 1 ? fine : coarse, second = seed & 1 ? coarse : fine;
        for (u32 i = 0; i < 8; ++i) {
            const u32 v = p >> (i * 4) & 15;
            seeds[i] = static_cast<u8>(v * v >> (i & 1 ? second : first));
        }
    }
    constexpr u32 at(u32 x, u32 y) const {
        x <<= 1; // in small blocks
        y <<= 1;
        const u32 a = (seeds[0] * x + seeds[1] * y + (random >> 14)) & 63, b = (seeds[2] * x + seeds[3] * y + (random >> 10)) & 63;
        const u32 c = groups < 3 ? 0 : (seeds[4] * x + seeds[5] * y + (random >> 6)) & 63, d = groups < 4 ? 0 : (seeds[6] * x + seeds[7] * y + (random >> 2)) & 63;
        return a >= b && a >= c && a >= d ? 0 : b >= c && b >= d ? 1 : c >= d ? 2 : 3;
    }
};

i32 clampByte(i32 v) { return clamp(v, 0, 255); }

constexpr u32 numbersOf(u32 mode) { return (mode / 4 + 1) * 2; }

// The two colors that numbers from 0 to 255 describe. False for floating point ones.
bool endsOf(u32 mode, const u8* numbers, i32 (&a)[4], i32 (&b)[4]) {
    i32 v[8] = {};
    for (u32 i = 0; i < numbersOf(mode); ++i) v[i] = numbers[i];
    const auto set = [](i32(&to)[4], i32 r, i32 g, i32 bl, i32 al) { to[0] = clampByte(r), to[1] = clampByte(g), to[2] = clampByte(bl), to[3] = clampByte(al); };
    // More precise for colors close to gray
    const auto contracted = [&](i32(&to)[4], i32 r, i32 g, i32 bl, i32 al) { set(to, (r + bl) >> 1, (g + bl) >> 1, bl, al); };
    // Turns a pair into a base and a signed offset.
    const auto split = [](i32& offset, i32& base) {
        base = base >> 1 | (offset & 0x80);
        offset = offset >> 1 & 0x3F;
        if (offset & 0x20) offset -= 0x40;
    };
    switch (mode) {
    case 0: set(a, v[0], v[0], v[0], 255), set(b, v[1], v[1], v[1], 255); return true;
    case 1: {
        const i32 low = v[0] >> 2 | (v[1] & 0xC0), high = low + (v[1] & 0x3F);
        set(a, low, low, low, 255), set(b, high, high, high, 255);
        return true;
    }
    case 4: set(a, v[0], v[0], v[0], v[2]), set(b, v[1], v[1], v[1], v[3]); return true;
    case 5:
        split(v[1], v[0]), split(v[3], v[2]);
        set(a, v[0], v[0], v[0], v[2]), set(b, v[0] + v[1], v[0] + v[1], v[0] + v[1], v[2] + v[3]);
        return true;
    case 6:
    case 10:
        set(a, v[0] * v[3] >> 8, v[1] * v[3] >> 8, v[2] * v[3] >> 8, mode == 10 ? v[4] : 255);
        set(b, v[0], v[1], v[2], mode == 10 ? v[5] : 255);
        return true;
    case 8:
    case 12: {
        const i32 first = mode == 12 ? v[6] : 255, second = mode == 12 ? v[7] : 255;
        if (v[1] + v[3] + v[5] >= v[0] + v[2] + v[4]) set(a, v[0], v[2], v[4], first), set(b, v[1], v[3], v[5], second);
        else contracted(a, v[1], v[3], v[5], second), contracted(b, v[0], v[2], v[4], first);
        return true;
    }
    case 9:
    case 13: {
        split(v[1], v[0]), split(v[3], v[2]), split(v[5], v[4]);
        if (mode == 13) split(v[7], v[6]);
        else v[6] = 255, v[7] = 0;
        if (v[1] + v[3] + v[5] >= 0) set(a, v[0], v[2], v[4], v[6]), set(b, v[0] + v[1], v[2] + v[3], v[4] + v[5], v[6] + v[7]);
        else contracted(a, v[0] + v[1], v[2] + v[3], v[4] + v[5], v[6] + v[7]), contracted(b, v[0], v[2], v[4], v[6]);
        return true;
    }
    default: return false;
    }
}

struct BlockMode {
    u32 width = 0, height = 0, range = 0;
    bool dual = false;
};

bool blockMode(u32 m, BlockMode& out) {
    const u32 a = m >> 5 & 3, b = m >> 7 & 3;
    u32 r = m >> 4 & 1;
    bool fine = (m >> 9 & 1) != 0;
    out.dual = (m >> 10 & 1) != 0;
    if (m & 3) {
        r |= (m & 3) << 1;
        switch (m >> 2 & 3) {
        case 0: out.width = b + 4, out.height = a + 2; break;
        case 1: out.width = b + 8, out.height = a + 2; break;
        case 2: out.width = a + 2, out.height = b + 8; break;
        default:
            if (b & 2) out.width = (b & 1) + 2, out.height = a + 2;
            else out.width = a + 2, out.height = (b & 1) + 6;
        }
    } else {
        r |= (m >> 2 & 3) << 1;
        switch (b) {
        case 0: out.width = 12, out.height = a + 2; break;
        case 1: out.width = a + 2, out.height = 12; break;
        case 2:
            out.width = a + 6, out.height = (m >> 9 & 3) + 6;
            fine = out.dual = false;
            break;
        default:
            if (a > 1) return false;
            out.width = a ? 10 : 6, out.height = a ? 6 : 10;
        }
    }
    if (r < 2) return false;
    out.range = r - 2 + (fine ? 6 : 0);
    return true;
}

// The finest range in which so many color numbers fit, or kRanges
u32 colorRange(u32 numbers, i32 bits) {
    for (u32 range = kRanges; range-- > kSmallestColorRange;) {
        if (static_cast<i32>(bitCount(range, numbers)) <= bits) return range;
    }
    return kRanges;
}

// --- Encoding ------------------------------------------------------------------------------------------------------

struct Masks {
    u16 of[1024] = {}; // the pixels of the second group
};
constexpr Masks makeMasks() {
    Masks out;
    for (u32 i = 0; i < 1024; ++i) {
        const Pattern pattern(i, 2);
        for (u32 p = 0; p < 16; ++p) out.of[i] = static_cast<u16>(out.of[i] | pattern.at(p % 4, p / 4) << p);
    }
    return out;
}
constexpr Masks kMasks = makeMasks();

constexpr u32 kOnePlane = 4;

struct Attempt {
    f32 error = kNothing;
    u32 mode = 0, groups = 1, pattern = 0, weightRange = 0, colorRange = 0;
    u32 plane = kOnePlane; // the channel with weights of its own
    u8 numbers[16] = {};
    u8 weights[2][16] = {};
};

// `attempt` says how the block shall be made; its error, numbers and weights are found here.
void tryAttempt(const Color* colors, Attempt attempt, u32 passes, Attempt& best) {
    const bool dual = attempt.plane != kOnePlane;
    const u32 count = numbersOf(attempt.mode) * attempt.groups, weightBits = bitCount(attempt.weightRange, dual ? 32 : 16);
    attempt.colorRange = colorRange(count, 128 - static_cast<i32>(weightBits) - (attempt.groups > 1 ? 29 : 17) - (dual ? 2 : 0));
    if (attempt.colorRange == kRanges) return;
    const u32 mask = attempt.groups > 1 ? kMasks.of[attempt.pattern] : 0;
    Color group[2][16], alone[2][16];
    u8 members[2][16];
    u32 sizes[2] = {};
    Line lines[2];
    for (u32 i = 0; i < 16; ++i) {
        const u32 g = mask >> i & 1, at = sizes[g]++;
        members[g][at] = static_cast<u8>(i);
        group[g][at] = colors[i];
        if (!dual) continue;
        alone[g][at].c[0] = colors[i].c[attempt.plane];
        group[g][at].c[attempt.plane] = 0.0f;
    }
    for (u32 g = 0; g < attempt.groups; ++g) {
        if (sizes[g] == 0) return;
        lines[g] = fitLine(group[g], sizes[g], 4);
        if (!dual) continue;
        const Line other = fitLine(alone[g], sizes[g], 1);
        lines[g].a.c[attempt.plane] = other.a.c[0];
        lines[g].b.c[attempt.plane] = other.b.c[0];
    }
    const u8* const nearest = kNearest.colors[attempt.colorRange];
    for (u32 pass = 0;; ++pass) {
        attempt.error = 0.0f;
        for (u32 g = 0; g < attempt.groups; ++g) {
            // Round the ends to what can be stored, in the order that means no contraction.
            const u32 channels = numbersOf(attempt.mode) / 2;
            u8* const numbers = attempt.numbers + g * channels * 2;
            u8 values[8] = {};
            i32 sums[2] = {};
            for (u32 k = 0; k < channels; ++k) {
                const u32 channel = attempt.mode == 4 && k == 1 ? 3 : k;
                for (u32 e = 0; e < 2; ++e) {
                    const Color& end = e ? lines[g].b : lines[g].a;
                    const u8 code = nearest[static_cast<u32>(clamp(end.c[channel] + 0.5f, 0.0f, 255.0f))];
                    numbers[k * 2 + e] = code;
                    values[k * 2 + e] = static_cast<u8>(colorOf(attempt.colorRange, code));
                    if (k < 3) sums[e] += values[k * 2 + e];
                }
            }
            if (attempt.mode >= 8 && sums[1] < sums[0]) {
                for (u32 k = 0; k < channels; ++k) swap(numbers[k * 2], numbers[k * 2 + 1]), swap(values[k * 2], values[k * 2 + 1]);
            }
            i32 a[4], b[4];
            endsOf(attempt.mode, values, a, b);
            for (u32 plane = 0; plane < (dual ? 2u : 1u); ++plane) {
                f32 from[4], step[4], length = 0.0f;
                for (u32 k = 0; k < 4; ++k) {
                    const bool here = !dual || (k == attempt.plane) == (plane == 1);
                    from[k] = here ? static_cast<f32>(a[k]) : 0.0f;
                    step[k] = here ? static_cast<f32>(b[k] - a[k]) : 0.0f;
                    length += step[k] * step[k];
                }
                const f32 scale = length > 0.0f ? 64.0f / length : 0.0f;
                for (u32 i = 0; i < sizes[g]; ++i) {
                    const u32 pixel = members[g][i];
                    f32 t = 0.0f;
                    for (u32 k = 0; k < 4; ++k) t += (colors[pixel].c[k] - from[k]) * step[k];
                    const u8 code = kNearest.weights[attempt.weightRange][static_cast<u32>(clamp(t * scale + 0.5f, 0.0f, 64.0f))];
                    attempt.weights[plane][pixel] = code;
                    const f32 w = static_cast<f32>(weightOf(attempt.weightRange, code)) / 64.0f;
                    for (u32 k = 0; k < 4; ++k) {
                        if (dual && (k == attempt.plane) != (plane == 1)) continue;
                        const f32 d = colors[pixel].c[k] - from[k] - step[k] * w;
                        attempt.error += d * d;
                    }
                }
            }
        }
        if (attempt.error < best.error) best = attempt;
        if (pass == passes || attempt.error == 0.0f) return;
        bool changed = false;
        for (u32 g = 0; g < attempt.groups; ++g) {
            for (u32 plane = 0; plane < (dual ? 2u : 1u); ++plane) {
                f32 weights[16];
                for (u32 i = 0; i < sizes[g]; ++i) weights[i] = static_cast<f32>(weightOf(attempt.weightRange, attempt.weights[plane][members[g][i]])) / 64.0f;
                Line line;
                if (!refit(plane ? alone[g] : group[g], weights, sizes[g], plane ? 1 : 4, 255.0f, line)) continue;
                changed = true;
                if (plane) {
                    lines[g].a.c[attempt.plane] = line.a.c[0];
                    lines[g].b.c[attempt.plane] = line.b.c[0];
                    continue;
                }
                for (u32 k = 0; k < 4; ++k) {
                    if (k == attempt.plane) continue;
                    lines[g].a.c[k] = line.a.c[k];
                    lines[g].b.c[k] = line.b.c[k];
                }
            }
        }
        if (!changed) return;
    }
}

void write(const Attempt& attempt, u8* out) {
    const bool dual = attempt.plane != kOnePlane;
    const u32 r = attempt.weightRange % 6 + 2;
    Bits bits;
    // A grid of 4x4 weights
    bits.put(0, 11, r >> 1 | (r & 1) << 4 | 2u << 5 | (attempt.weightRange >= 6 ? 1u << 9 : 0) | (dual ? 1u << 10 : 0));
    bits.put(11, 2, attempt.groups - 1);
    u32 at = 17;
    if (attempt.groups > 1) {
        bits.put(13, 10, attempt.pattern);
        bits.put(25, 4, attempt.mode); // the same in all groups
        at = 29;
    } else {
        bits.put(13, 4, attempt.mode);
    }
    writeNumbers(bits, at, attempt.colorRange, numbersOf(attempt.mode) * attempt.groups, attempt.numbers);
    u8 weights[32];
    const u32 planes = dual ? 2 : 1;
    for (u32 i = 0; i < 16; ++i) {
        for (u32 p = 0; p < planes; ++p) weights[i * planes + p] = attempt.weights[p][i];
    }
    Bits backwards;
    writeNumbers(backwards, 0, attempt.weightRange, 16 * planes, weights);
    if (dual) bits.put(128 - bitCount(attempt.weightRange, 32) - 2, 2, attempt.plane);
    backwards = backwards.reversed();
    bits.words[0] |= backwards.words[0];
    bits.words[1] |= backwards.words[1];
    copyMemory(out, bits.words, 16);
}

// Which pixels are on the far side of the middle of the line through all colors
u32 split(const Color* colors) {
    const Line line = fitLine(colors, 16, 4);
    f32 places[16], mean = 0.0f;
    for (u32 i = 0; i < 16; ++i) {
        places[i] = 0.0f;
        for (u32 k = 0; k < 4; ++k) places[i] += colors[i].c[k] * (line.b.c[k] - line.a.c[k]);
        mean += places[i] / 16.0f;
    }
    u32 mask = 0;
    for (u32 pass = 0; pass < 3; ++pass) {
        f32 sums[2] = {};
        u32 counts[2] = {};
        mask = 0;
        for (u32 i = 0; i < 16; ++i) {
            const u32 g = places[i] > mean;
            mask |= g << i;
            sums[g] += places[i];
            ++counts[g];
        }
        if (counts[0] == 0 || counts[1] == 0) break;
        mean = (sums[0] / static_cast<f32>(counts[0]) + sums[1] / static_cast<f32>(counts[1])) * 0.5f;
    }
    return mask;
}

} // namespace

void encodeAstc(const Color* colors, BlockQuality quality, u8* out) {
    bool same = true, opaque = true, gray = true;
    for (u32 i = 0; i < 16; ++i) {
        for (u32 k = 0; k < 4; ++k) same &= colors[i].c[k] == colors[0].c[k];
        opaque &= colors[i].c[3] == 255.0f;
        gray &= colors[i].c[0] == colors[i].c[1] && colors[i].c[0] == colors[i].c[2];
    }
    if (same) { // one color, with 16 bits each; it is not said for what area it holds
        Bits bits;
        bits.put(0, 12, 0xDFC);
        bits.put(12, 26, 0x3FFFFFF);
        bits.put(38, 26, 0x3FFFFFF);
        for (u32 k = 0; k < 4; ++k) bits.put(64 + k * 16, 16, static_cast<u32>(clamp(colors[0].c[k] + 0.5f, 0.0f, 255.0f)) * 257);
        copyMemory(out, bits.words, 16);
        return;
    }
    // Ranges of weights by their place in kRange, the most useful ones first
    enum : u32 { L3 = 1, L4, L5, L6, L8, L10, L12, L16, L20, L24, L32 };
    static constexpr u8 kOpaque[] = {L16, L12, L20, L8, L24, L32}, kOpaqueTwo[] = {L5, L4, L6, L3, L8}, kClear[] = {L10, L8, L12, L6, L16, L5}, kClearTwo[] = {L4, L3, L5};
    static constexpr u8 kPlanes[] = {L4, L5, L3, L6};
    const u32 level = quality == BlockQuality::Fast ? 0 : quality == BlockQuality::Normal ? 1 : 2;
    static constexpr u8 kPasses[] = {1, 2, 4}, kSingles[] = {1, 3, 6}, kDuals[] = {1, 2, 4}, kPatterns[] = {1, 4, 24};
    const u32 passes = kPasses[level], mode = opaque ? 8 : 12;
    Attempt best, next;
    if (gray) {
        next.mode = opaque ? 0 : 4;
        static constexpr u8 kGray[] = {L32, L16, L12, L24};
        for (u32 i = 0; i < kDuals[level]; ++i) next.weightRange = opaque ? kGray[i] : kGray[(i + 1) % 4], tryAttempt(colors, next, passes, best);
        if (!opaque) {
            next.plane = 3;
            for (u32 i = 0; i < kDuals[level]; ++i) next.weightRange = kPlanes[i], tryAttempt(colors, next, passes, best);
        }
    }
    next = Attempt{};
    next.mode = mode;
    for (u32 i = 0; i < kSingles[level] && best.error > 0.0f; ++i) {
        next.weightRange = (opaque ? kOpaque : kClear)[i];
        tryAttempt(colors, next, passes, best);
    }
    const f32 enough = level == 2 ? 0.0f : level == 1 ? 24.0f : 200.0f; // of squared error in the whole block
    if (best.error > enough) {
        // A channel that goes its own way: of those the one that is the farthest from the line through all
        f32 away[4] = {};
        const Line line = fitLine(colors, 16, 4);
        f32 length = 0.0f;
        for (u32 k = 0; k < 4; ++k) length += (line.b.c[k] - line.a.c[k]) * (line.b.c[k] - line.a.c[k]);
        for (u32 i = 0; i < 16 && length > 0.0f; ++i) {
            f32 t = 0.0f;
            for (u32 k = 0; k < 4; ++k) t += (colors[i].c[k] - line.a.c[k]) * (line.b.c[k] - line.a.c[k]) / length;
            for (u32 k = 0; k < 4; ++k) away[k] += abs(colors[i].c[k] - line.a.c[k] - (line.b.c[k] - line.a.c[k]) * t);
        }
        u32 farthest = 0;
        for (u32 k = 1; k < 4; ++k) {
            if (away[k] > away[farthest]) farthest = k;
        }
        for (u32 channel = 0; channel < (opaque ? 3u : 4u); ++channel) {
            if (level < 2 && channel != farthest) continue;
            next.plane = channel;
            for (u32 i = 0; i < kDuals[level]; ++i) next.weightRange = kPlanes[i], tryAttempt(colors, next, passes, best);
        }
        next.plane = kOnePlane;
    }
    if (best.error > enough && level > 0) {
        // Two groups: the patterns that are the most like the best way to split the pixels
        const u32 wanted = split(colors), take = kPatterns[level];
        u16 patterns[24];
        u8 distances[24];
        u32 found = 0;
        for (u32 i = 0; i < 1024; ++i) {
            const u32 mask = kMasks.of[i], off = static_cast<u32>(__builtin_popcount(mask ^ wanted)), distance = min(off, 16 - off);
            if (mask == 0 || mask == 0xFFFF || (found == take && distance >= distances[found - 1])) continue;
            bool known = false;
            for (u32 j = 0; j < found && !known; ++j) known = kMasks.of[patterns[j]] == mask || kMasks.of[patterns[j]] == (mask ^ 0xFFFF);
            if (known) continue;
            u32 place = found < take ? found++ : found - 1;
            for (; place > 0 && distances[place - 1] > distance; --place) patterns[place] = patterns[place - 1], distances[place] = distances[place - 1];
            patterns[place] = static_cast<u16>(i);
            distances[place] = static_cast<u8>(distance);
        }
        next.groups = 2;
        for (u32 j = 0; j < found; ++j) {
            next.pattern = patterns[j];
            const u32 ranges = opaque ? (level == 2 ? 5u : 2u) : (level == 2 ? 3u : 1u);
            for (u32 i = 0; i < ranges; ++i) next.weightRange = (opaque ? kOpaqueTwo : kClearTwo)[i], tryAttempt(colors, next, passes, best);
        }
    }
    write(best, out);
}

bool decodeAstc(const u8* data, u8 (&out)[16][4]) {
    const auto fail = [&] {
        for (u8(&p)[4] : out) p[0] = 255, p[1] = 0, p[2] = 255, p[3] = 255;
        return false;
    };
    Bits bits;
    copyMemory(bits.words, data, 16);
    if (bits.get(0, 9) == 0x1FC) { // one color
        if (bits.get(9, 3) != 6) return fail();
        const u32 left = bits.get(12, 13), right = bits.get(25, 13), top = bits.get(38, 13), bottom = bits.get(51, 13);
        if ((left & right & top & bottom) != 0x1FFF && (left >= right || top >= bottom)) return fail();
        for (u8(&p)[4] : out) {
            for (u32 k = 0; k < 4; ++k) p[k] = static_cast<u8>((bits.get(64 + k * 16, 16) * 255 + 32767) / 65535);
        }
        return true;
    }
    BlockMode grid;
    if (!blockMode(bits.get(0, 11), grid) || grid.width > 4 || grid.height > 4) return fail();
    const u32 planes = grid.dual ? 2 : 1, groups = bits.get(11, 2) + 1, count = grid.width * grid.height * planes;
    const u32 weightBits = bitCount(grid.range, count);
    if (weightBits < 24 || weightBits > 96 || (grid.dual && groups == 4)) return fail();
    u32 modes[4] = {}, start = 17, end = 128 - weightBits;
    if (groups == 1) {
        modes[0] = bits.get(13, 4);
    } else {
        start = 29;
        const u32 kind = bits.get(23, 2);
        if (kind == 0) {
            for (u32& mode : modes) mode = bits.get(25, 4);
        } else {
            const u32 extra = groups * 3 - 4;
            end -= extra;
            const u32 all = bits.get(25, 4) | bits.get(end, extra) << 4;
            for (u32 g = 0; g < groups; ++g) modes[g] = (kind - 1 + (all >> g & 1)) << 2 | (all >> (groups + g * 2) & 3);
        }
    }
    u32 plane = kOnePlane;
    if (grid.dual) {
        end -= 2;
        plane = bits.get(end, 2);
    }
    u32 total = 0;
    for (u32 g = 0; g < groups; ++g) total += numbersOf(modes[g]);
    const u32 range = colorRange(total, static_cast<i32>(end) - static_cast<i32>(start));
    if (total > 18 || range == kRanges) return fail();
    u8 numbers[18], weights[64];
    readNumbers(bits, start, range, total, numbers);
    for (u32 i = 0; i < total; ++i) numbers[i] = static_cast<u8>(colorOf(range, numbers[i]));
    readNumbers(bits.reversed(), 0, grid.range, count, weights);
    for (u32 i = 0; i < count; ++i) weights[i] = static_cast<u8>(weightOf(grid.range, weights[i]));
    i32 ends[4][2][4];
    bool known[4] = {}, all = true;
    for (u32 g = 0, at = 0; g < groups; at += numbersOf(modes[g]), ++g) {
        known[g] = endsOf(modes[g], numbers + at, ends[g][0], ends[g][1]);
        all &= known[g];
    }
    const Pattern pattern(bits.get(13, 10), groups);
    for (u32 i = 0; i < 16; ++i) {
        const u32 g = groups == 1 ? 0 : pattern.at(i % 4, i / 4);
        if (!known[g]) {
            out[i][0] = out[i][2] = out[i][3] = 255;
            out[i][1] = 0;
            continue;
        }
        // The grid is stretched over the block, in sixteenths.
        const u32 x = (342 * (i % 4) * (grid.width - 1) + 32) >> 6, y = (342 * (i / 4) * (grid.height - 1) + 32) >> 6;
        const u32 fx = x & 15, fy = y & 15, both = (fx * fy + 8) >> 4, corner = (x >> 4) + (y >> 4) * grid.width;
        const u32 shares[4] = {16 - fx - fy + both, fx - both, fy - both, both}, places[4] = {corner, corner + 1, corner + grid.width, corner + grid.width + 1};
        u32 w[2] = {8, 8};
        for (u32 c = 0; c < 4; ++c) {
            if (shares[c] == 0) continue;
            for (u32 p = 0; p < planes; ++p) w[p] += shares[c] * weights[places[c] * planes + p];
        }
        for (u32 k = 0; k < 4; ++k) {
            const u32 weight = w[k == plane ? 1 : 0] >> 4;
            const u32 value = (static_cast<u32>(ends[g][0][k]) * 257 * (64 - weight) + static_cast<u32>(ends[g][1][k]) * 257 * weight + 32) >> 6;
            out[i][k] = static_cast<u8>((value * 255 + 32767) / 65535);
        }
    }
    return all;
}

} // namespace nt::asset::detail
