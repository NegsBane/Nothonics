#include "BlockFit.h"

#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Memory.h>

// ETC2 and EAC. A block of ETC2 has 64 bits, the first byte is the highest. Its pixels are counted down the columns. Three
// kinds of blocks: two halves, each with one color and four brightnesses of it (the older ETC1); four colors around two
// ("T" and "H"), which are marked by numbers that overflow in the first kind; and smooth ones, a plane through three colors.

namespace nt::asset::detail {
namespace {

constexpr i32 kBrightness[8][2] = {{2, 8}, {5, 17}, {9, 29}, {13, 42}, {18, 60}, {24, 80}, {33, 106}, {47, 183}};
constexpr i32 kDistances[8] = {3, 6, 11, 16, 23, 32, 41, 64};
constexpr i32 kAlphas[16][8] = {
    {-3, -6, -9, -15, 2, 5, 8, 14}, {-3, -7, -10, -13, 2, 6, 9, 12}, {-2, -5, -8, -13, 1, 4, 7, 12}, {-2, -4, -6, -13, 1, 3, 5, 12},
    {-3, -6, -8, -12, 2, 5, 7, 11}, {-3, -7, -9, -11, 2, 6, 8, 10},  {-4, -7, -8, -11, 3, 6, 7, 10}, {-3, -5, -8, -11, 2, 4, 7, 10},
    {-2, -6, -8, -10, 1, 5, 7, 9},  {-2, -5, -8, -10, 1, 4, 7, 9},   {-2, -4, -8, -10, 1, 3, 7, 9},  {-2, -5, -7, -10, 1, 4, 6, 9},
    {-3, -4, -7, -10, 2, 3, 6, 9},  {-1, -2, -3, -10, 0, 1, 2, 9},   {-4, -6, -8, -9, 3, 5, 7, 8},   {-3, -5, -7, -9, 2, 4, 6, 8},
};

struct Rgb {
    i32 c[3] = {};
};

u8 toByte(i32 v) { return static_cast<u8>(clamp(v, 0, 255)); }
i32 from4(i32 v) { return v * 17; }
i32 from5(i32 v) { return v << 3 | v >> 2; }
i32 from6(i32 v) { return v << 2 | v >> 4; }
i32 from7(i32 v) { return v << 1 | v >> 6; }
// By how much the four colors of a half differ from its own; by the two bits of an index.
i32 brightness(u32 table, u32 index) { return index & 2 ? -kBrightness[table][index & 1] : kBrightness[table][index & 1]; }

u64 readBig(const u8* p) {
    u64 v = 0;
    for (u32 i = 0; i < 8; ++i) v = v << 8 | p[i];
    return v;
}
void writeBig(u64 v, u8* p) {
    for (u32 i = 0; i < 8; ++i) p[i] = static_cast<u8>(v >> (56 - i * 8));
}
u32 bits(u64 v, u32 low, u32 count) { return static_cast<u32>(v >> low) & ((1u << count) - 1); }

struct Etc2Mode {
    enum class Kind : u8 { Halves, T, H, Planar } kind = Kind::Halves;
    Rgb a, b, c;      // the halves' colors; or the T's and H's; or the plane's
    Rgb palette[4];   // T and H
};

Etc2Mode modeOf(u64 v) {
    Etc2Mode m;
    if (!bits(v, 33, 1)) {
        for (u32 k = 0; k < 3; ++k) {
            m.a.c[k] = from4(static_cast<i32>(bits(v, 60 - k * 8, 4)));
            m.b.c[k] = from4(static_cast<i32>(bits(v, 56 - k * 8, 4)));
        }
        return m;
    }
    for (u32 k = 0; k < 3; ++k) {
        const i32 base = static_cast<i32>(bits(v, 59 - k * 8, 5)), change = static_cast<i32>(bits(v, 56 - k * 8, 3) ^ 4) - 4, other = base + change;
        m.a.c[k] = from5(base);
        m.b.c[k] = from5(other & 31);
        if (other >= 0 && other <= 31) continue;
        m.kind = k == 0 ? Etc2Mode::Kind::T : k == 1 ? Etc2Mode::Kind::H : Etc2Mode::Kind::Planar;
        break;
    }
    const auto at4 = [&](u32 low) { return from4(static_cast<i32>(bits(v, low, 4))); };
    if (m.kind == Etc2Mode::Kind::T) {
        m.a = {{from4(static_cast<i32>(bits(v, 59, 2) << 2 | bits(v, 56, 2))), at4(52), at4(48)}};
        m.b = {{at4(44), at4(40), at4(36)}};
        const i32 d = kDistances[bits(v, 34, 2) << 1 | bits(v, 32, 1)];
        m.palette[0] = m.a;
        m.palette[2] = m.b;
        for (u32 k = 0; k < 3; ++k) m.palette[1].c[k] = toByte(m.b.c[k] + d), m.palette[3].c[k] = toByte(m.b.c[k] - d);
    } else if (m.kind == Etc2Mode::Kind::H) {
        const u32 a[3] = {bits(v, 59, 4), bits(v, 56, 3) << 1 | bits(v, 52, 1), bits(v, 51, 1) << 3 | bits(v, 47, 3)};
        const u32 b[3] = {bits(v, 43, 4), bits(v, 39, 4), bits(v, 35, 4)};
        const bool order = (a[0] << 8 | a[1] << 4 | a[2]) >= (b[0] << 8 | b[1] << 4 | b[2]);
        const i32 d = kDistances[bits(v, 34, 1) << 2 | bits(v, 32, 1) << 1 | (order ? 1 : 0)];
        for (u32 k = 0; k < 3; ++k) {
            m.a.c[k] = from4(static_cast<i32>(a[k]));
            m.b.c[k] = from4(static_cast<i32>(b[k]));
            m.palette[0].c[k] = toByte(m.a.c[k] + d);
            m.palette[1].c[k] = toByte(m.a.c[k] - d);
            m.palette[2].c[k] = toByte(m.b.c[k] + d);
            m.palette[3].c[k] = toByte(m.b.c[k] - d);
        }
    } else if (m.kind == Etc2Mode::Kind::Planar) {
        const auto i = [&](u32 low, u32 count) { return static_cast<i32>(bits(v, low, count)); };
        m.a = {{from6(i(57, 6)), from7(i(56, 1) << 6 | i(49, 6)), from6(i(48, 1) << 5 | i(43, 2) << 3 | i(39, 3))}};
        m.b = {{from6(i(34, 5) << 1 | i(32, 1)), from7(i(25, 7)), from6(i(19, 6))}};
        m.c = {{from6(i(13, 6)), from7(i(6, 7)), from6(i(0, 6))}};
    }
    return m;
}

// --- Encoding ------------------------------------------------------------------------------------------------------

struct Pixels {
    Rgb p[16];
};

struct Best {
    i64 error = 1ll << 60;
    u64 block = 0;
};

i32 squared(i32 v) { return v * v; }
f32 squareOf(f32 v) { return v * v; }

struct Half {
    i32 error = 0x7FFFFFFF;
    u32 table = 0;
    u32 indices = 0; // two bits per pixel, in the order of the list
};

// The best table for eight pixels around a color.
Half tryHalf(const Rgb* pixels, const Rgb& color, i32 limit) {
    Half best;
    best.error = limit;
    for (u32 table = 0; table < 8; ++table) {
        Rgb shades[4];
        for (u32 i = 0; i < 4; ++i) {
            for (u32 k = 0; k < 3; ++k) shades[i].c[k] = toByte(color.c[k] + brightness(table, i));
        }
        i32 error = 0;
        u32 indices = 0;
        for (u32 p = 0; p < 8 && error < best.error; ++p) {
            i32 nearest = 0x7FFFFFFF;
            u32 index = 0;
            for (u32 i = 0; i < 4; ++i) {
                const i32 d = squared(pixels[p].c[0] - shades[i].c[0]) + squared(pixels[p].c[1] - shades[i].c[1]) + squared(pixels[p].c[2] - shades[i].c[2]);
                if (d < nearest) nearest = d, index = i;
            }
            error += nearest;
            indices |= index << (p * 2);
        }
        if (error < best.error) best = {error, table, indices};
    }
    return best;
}

struct HalfChoice {
    Half half;
    Rgb stored; // 4 or 5 bits each
};

// Colors near the average, and near where the chosen shades would put it. `near`: at most so far from this one that three
// bits can say it.
HalfChoice chooseHalf(const Rgb* pixels, bool fine, BlockQuality quality, const Rgb* near, bool second) {
    const i32 top = fine ? 31 : 15;
    HalfChoice best;
    f32 mean[3] = {};
    for (u32 p = 0; p < 8; ++p) {
        for (u32 k = 0; k < 3; ++k) mean[k] += static_cast<f32>(pixels[p].c[k]) / 8.0f;
    }
    const auto attempt = [&](Rgb stored) {
        Rgb color;
        for (u32 k = 0; k < 3; ++k) {
            stored.c[k] = clamp(stored.c[k], 0, top);
            if (near) stored.c[k] = second ? clamp(stored.c[k], max(near->c[k] - 4, 0), min(near->c[k] + 3, 31)) : clamp(stored.c[k], max(near->c[k] - 3, 0), min(near->c[k] + 4, 31));
            color.c[k] = fine ? from5(stored.c[k]) : from4(stored.c[k]);
        }
        const Half half = tryHalf(pixels, color, best.half.error);
        if (half.error < best.half.error) best = {half, stored};
    };
    const auto around = [&](const f32 (&center)[3]) {
        Rgb rounded;
        for (u32 k = 0; k < 3; ++k) rounded.c[k] = static_cast<i32>(center[k] * static_cast<f32>(top) / 255.0f + 0.5f);
        attempt(rounded);
        if (quality == BlockQuality::Fast) return;
        for (i32 d = -1; d <= 1; d += 2) attempt({{rounded.c[0] + d, rounded.c[1] + d, rounded.c[2] + d}});
        if (quality != BlockQuality::High) return;
        for (i32 i = 0; i < 27; ++i) attempt({{rounded.c[0] + i % 3 - 1, rounded.c[1] + i / 3 % 3 - 1, rounded.c[2] + i / 9 - 1}});
    };
    around(mean);
    for (u32 pass = 0; pass < (quality == BlockQuality::High ? 2u : quality == BlockQuality::Normal ? 1u : 0u) && best.half.error > 0; ++pass) {
        f32 center[3] = {};
        for (u32 p = 0; p < 8; ++p) {
            const f32 change = static_cast<f32>(brightness(best.half.table, best.half.indices >> (p * 2) & 3));
            for (u32 k = 0; k < 3; ++k) center[k] += (static_cast<f32>(pixels[p].c[k]) - change) / 8.0f;
        }
        around(center);
    }
    return best;
}

// Where the pixels of a half are: flipped halves lie above each other.
u32 pixelOfHalf(bool flip, u32 half, u32 i) { return flip ? (half * 2 + i / 4) * 4 + i % 4 : (i / 2) * 4 + half * 2 + i % 2; }
// The place of a pixel's index in the block
u32 placeOf(u32 pixel) { return pixel % 4 * 4 + pixel / 4; }

void encodeHalves(const Pixels& pixels, BlockQuality quality, Best& best) {
    for (u32 flip = 0; flip < 2; ++flip) {
        Rgb halves[2][8];
        for (u32 h = 0; h < 2; ++h) {
            for (u32 i = 0; i < 8; ++i) halves[h][i] = pixels.p[pixelOfHalf(flip != 0, h, i)];
        }
        const auto finish = [&](const HalfChoice& a, const HalfChoice& b, bool fine) {
            const i64 error = static_cast<i64>(a.half.error) + b.half.error;
            if (error >= best.error) return;
            u64 v = 0;
            for (u32 k = 0; k < 3; ++k) {
                if (fine) v |= static_cast<u64>(a.stored.c[k]) << (59 - k * 8) | static_cast<u64>((b.stored.c[k] - a.stored.c[k]) & 7) << (56 - k * 8);
                else v |= static_cast<u64>(a.stored.c[k]) << (60 - k * 8) | static_cast<u64>(b.stored.c[k]) << (56 - k * 8);
            }
            v |= static_cast<u64>(a.half.table) << 37 | static_cast<u64>(b.half.table) << 34 | static_cast<u64>(fine) << 33 | static_cast<u64>(flip) << 32;
            for (u32 h = 0; h < 2; ++h) {
                for (u32 i = 0; i < 8; ++i) {
                    const u32 index = (h ? b : a).half.indices >> (i * 2) & 3, place = placeOf(pixelOfHalf(flip != 0, h, i));
                    v |= static_cast<u64>(index & 1) << place | static_cast<u64>(index >> 1) << (place + 16);
                }
            }
            best = {error, v};
        };
        const HalfChoice a = chooseHalf(halves[0], true, quality, nullptr, false), b = chooseHalf(halves[1], true, quality, nullptr, false);
        bool close = true;
        for (u32 k = 0; k < 3; ++k) close &= b.stored.c[k] - a.stored.c[k] >= -4 && b.stored.c[k] - a.stored.c[k] <= 3;
        if (close) {
            finish(a, b, true);
            continue;
        }
        finish(a, chooseHalf(halves[1], true, quality, &a.stored, true), true);
        finish(chooseHalf(halves[0], true, quality, &b.stored, false), b, true);
        finish(chooseHalf(halves[0], false, quality, nullptr, false), chooseHalf(halves[1], false, quality, nullptr, false), false);
    }
}

// What makes the sum of a color of five bits and a change of three leave the range from 0 to 31: `high` are the lower two
// bits of the first and `low` those of the second, the others are free.
u64 overflowing(u32 high, u32 low, u32 at) { return static_cast<u64>(high + low >= 4 ? 7u << 2 | high : high) << (at + 3) | static_cast<u64>(high + low >= 4 ? low : 4 | low) << at; }
// And what keeps it inside: the highest bit of the first is free.
u64 staying(u32 four, u32 three, u32 at) {
    const i32 change = static_cast<i32>(three ^ 4) - 4;
    return static_cast<u64>(static_cast<i32>(four) + change < 0 ? 16 | four : four) << (at + 3) | static_cast<u64>(three) << at;
}

void encodeTwoColors(const Pixels& pixels, const Color* colors, Best& best) {
    // Two groups along the line on which the colors spread most
    const Line line = fitLine(colors, 16, 3);
    f32 length = 0.0f, places[16];
    for (u32 k = 0; k < 3; ++k) length += squareOf(line.b.c[k] - line.a.c[k]);
    if (length < 1.0f) return;
    for (u32 i = 0; i < 16; ++i) {
        places[i] = 0.0f;
        for (u32 k = 0; k < 3; ++k) places[i] += (colors[i].c[k] - line.a.c[k]) * (line.b.c[k] - line.a.c[k]) / length;
    }
    f32 border = 0.5f;
    Rgb stored[2];
    for (u32 pass = 0; pass < 3; ++pass) {
        f32 sums[2][3] = {}, along[2] = {};
        u32 counts[2] = {};
        for (u32 i = 0; i < 16; ++i) {
            const u32 group = places[i] > border;
            ++counts[group];
            along[group] += places[i];
            for (u32 k = 0; k < 3; ++k) sums[group][k] += colors[i].c[k];
        }
        if (counts[0] == 0 || counts[1] == 0) return;
        for (u32 g = 0; g < 2; ++g) {
            for (u32 k = 0; k < 3; ++k) stored[g].c[k] = clamp(static_cast<i32>(sums[g][k] / static_cast<f32>(counts[g]) / 17.0f + 0.5f), 0, 15);
        }
        border = (along[0] / static_cast<f32>(counts[0]) + along[1] / static_cast<f32>(counts[1])) * 0.5f;
    }
    const auto numberOf = [](const Rgb& c) { return c.c[0] << 8 | c.c[1] << 4 | c.c[2]; };
    for (u32 kind = 0; kind < 3; ++kind) { // T, T with the groups exchanged, H
        const bool h = kind == 2;
        for (u32 d = 0; d < 8; ++d) {
            Rgb a = stored[kind == 1], b = stored[kind == 1 ? 0 : 1];
            if (h) { // which one is first is a part of the distance
                if ((numberOf(a) >= numberOf(b)) != ((d & 1) != 0)) swap(a, b);
                if ((numberOf(a) >= numberOf(b)) != ((d & 1) != 0)) continue; // the same
            }
            Rgb palette[4];
            for (u32 k = 0; k < 3; ++k) {
                const i32 x = from4(a.c[k]), y = from4(b.c[k]);
                palette[0].c[k] = h ? toByte(x + kDistances[d]) : x;
                palette[1].c[k] = h ? toByte(x - kDistances[d]) : toByte(y + kDistances[d]);
                palette[2].c[k] = h ? toByte(y + kDistances[d]) : y;
                palette[3].c[k] = toByte(y - kDistances[d]);
            }
            i64 error = 0;
            u64 indices = 0;
            for (u32 p = 0; p < 16 && error < best.error; ++p) {
                i32 nearest = 0x7FFFFFFF;
                u32 index = 0;
                for (u32 i = 0; i < 4; ++i) {
                    const i32 off = squared(pixels.p[p].c[0] - palette[i].c[0]) + squared(pixels.p[p].c[1] - palette[i].c[1]) + squared(pixels.p[p].c[2] - palette[i].c[2]);
                    if (off < nearest) nearest = off, index = i;
                }
                error += nearest;
                indices |= static_cast<u64>(index & 1) << placeOf(p) | static_cast<u64>(index >> 1) << (placeOf(p) + 16);
            }
            if (error >= best.error) continue;
            const auto u = [](i32 value) { return static_cast<u32>(value); };
            u64 v = indices | 1ull << 33;
            if (h) {
                const u32 g = u(a.c[1]), bl = u(a.c[2]);
                v |= staying(u(a.c[0]), g >> 1, 56) | overflowing((g & 1) << 1 | bl >> 3, bl >> 1 & 3, 48) | static_cast<u64>(bl & 1) << 47;
                v |= static_cast<u64>(b.c[0]) << 43 | static_cast<u64>(b.c[1]) << 39 | static_cast<u64>(b.c[2]) << 35 | static_cast<u64>(d >> 2) << 34 | static_cast<u64>(d >> 1 & 1) << 32;
            } else {
                v |= overflowing(u(a.c[0]) >> 2, u(a.c[0]) & 3, 56) | static_cast<u64>(a.c[1]) << 52 | static_cast<u64>(a.c[2]) << 48;
                v |= static_cast<u64>(b.c[0]) << 44 | static_cast<u64>(b.c[1]) << 40 | static_cast<u64>(b.c[2]) << 36 | static_cast<u64>(d >> 1) << 34 | static_cast<u64>(d & 1) << 32;
            }
            best = {error, v};
        }
    }
}

i32 planeAt(i32 o, i32 h, i32 v, i32 x, i32 y) { return toByte((x * (h - o) + y * (v - o) + 4 * o + 2) >> 2); }

void encodePlanar(const Pixels& pixels, const Color* colors, BlockQuality quality, Best& best) {
    i32 stored[3][3] = {}; // by channel: origin, right, below
    i64 total = 0;
    for (u32 k = 0; k < 3; ++k) {
        f32 mean = 0.0f, across = 0.0f, down = 0.0f;
        for (u32 i = 0; i < 16; ++i) {
            const f32 c = colors[i].c[k];
            mean += c / 16.0f;
            across += c * (static_cast<f32>(i % 4) - 1.5f) / 20.0f;
            down += c * (static_cast<f32>(i / 4) - 1.5f) / 20.0f;
        }
        const f32 origin = mean - 1.5f * (across + down), top = k == 1 ? 127.0f : 63.0f;
        const f32 ends[3] = {origin, origin + 4.0f * across, origin + 4.0f * down};
        const auto expand = [&](i32 v) { return k == 1 ? from7(v) : from6(v); };
        i32 base[3];
        for (u32 e = 0; e < 3; ++e) base[e] = clamp(static_cast<i32>(ends[e] * top / 255.0f + 0.5f), 0, static_cast<i32>(top));
        i32 nearest = 0x7FFFFFFF;
        const u32 tries = quality == BlockQuality::Fast ? 1 : 27;
        for (u32 t = 0; t < tries; ++t) {
            const i32 change[3] = {static_cast<i32>(t % 3), static_cast<i32>(t / 3 % 3), static_cast<i32>(t / 9)};
            i32 attempt[3];
            for (u32 e = 0; e < 3; ++e) attempt[e] = clamp(base[e] + (change[e] == 2 ? -1 : change[e]), 0, static_cast<i32>(top)); // no change first
            i32 error = 0;
            for (u32 i = 0; i < 16; ++i) error += squared(planeAt(expand(attempt[0]), expand(attempt[1]), expand(attempt[2]), static_cast<i32>(i % 4), static_cast<i32>(i / 4)) - pixels.p[i].c[k]);
            if (error >= nearest) continue;
            nearest = error;
            for (u32 e = 0; e < 3; ++e) stored[k][e] = attempt[e];
        }
        total += nearest;
    }
    if (total >= best.error) return;
    const auto u = [&](u32 k, u32 e) { return static_cast<u32>(stored[k][e]); };
    const u32 r = u(0, 0), g = u(1, 0), b = u(2, 0);
    u64 v = staying(r >> 2, (r & 3) << 1 | g >> 6, 56) | staying(g >> 2 & 15, (g & 3) << 1 | b >> 5, 48) | overflowing(b >> 3 & 3, b >> 1 & 3, 40) | static_cast<u64>(b & 1) << 39;
    v |= static_cast<u64>(u(0, 1) >> 1) << 34 | 1ull << 33 | static_cast<u64>(u(0, 1) & 1) << 32 | static_cast<u64>(u(1, 1)) << 25 | static_cast<u64>(u(2, 1)) << 19;
    v |= static_cast<u64>(u(0, 2)) << 13 | static_cast<u64>(u(1, 2)) << 6 | u(2, 2);
    best = {total, v};
}

// One channel: `fine` with 11 bits.
void encodeValues(const Color* colors, u32 channel, bool fine, BlockQuality quality, u8* out) {
    i32 values[16], low = 0x7FFFFFFF, high = 0;
    for (u32 i = 0; i < 16; ++i) {
        const f32 c = clamp(colors[i].c[channel], 0.0f, 255.0f);
        values[i] = static_cast<i32>(fine ? c * 2047.0f / 255.0f + 0.5f : c + 0.5f);
        low = min(low, values[i]);
        high = max(high, values[i]);
    }
    const i32 unit = fine ? 8 : 1, offset = fine ? 4 : 0, top = fine ? 2047 : 255;
    i64 best = 1ll << 60;
    u64 block = 0;
    const i32 reach = quality == BlockQuality::High ? 2 : quality == BlockQuality::Normal ? 1 : 0;
    for (u32 table = 0; table < 16 && best > 0; ++table) {
        const i32* const steps = kAlphas[table];
        const i32 span = steps[7] - steps[3];
        const i32 wanted = (high - low + span * unit / 2) / (span * unit);
        for (i32 m = max(wanted - reach, 1); m <= min(max(wanted, 1) + reach, 15) && best > 0; ++m) {
            const i32 middle = clamp(((low + high) / 2 - offset - m * unit * (steps[7] + steps[3]) / 2 + unit / 2) / unit, 0, 255);
            for (i32 b = max(middle - reach, 0); b <= min(middle + reach, 255); ++b) {
                i64 error = 0;
                u64 indices = 0;
                for (u32 i = 0; i < 16 && error < best; ++i) {
                    i32 nearest = 0x7FFFFFFF;
                    u32 index = 0;
                    for (u32 s = 0; s < 8; ++s) {
                        const i32 d = squared(clamp(b * unit + offset + steps[s] * m * unit, 0, top) - values[i]);
                        if (d < nearest) nearest = d, index = s;
                    }
                    error += nearest;
                    indices |= static_cast<u64>(index) << (45 - placeOf(i) * 3);
                }
                if (error >= best) continue;
                best = error;
                block = static_cast<u64>(b) << 56 | static_cast<u64>(m) << 52 | static_cast<u64>(table) << 48 | indices;
            }
        }
    }
    writeBig(block, out);
}

} // namespace

void decodeEtc2(const u8* data, bool alpha, u8 (&out)[16][4]) {
    const u64 v = readBig(alpha ? data + 8 : data);
    const Etc2Mode mode = modeOf(v);
    const bool flip = bits(v, 32, 1) != 0;
    for (u32 i = 0; i < 16; ++i) {
        const u32 x = i % 4, y = i / 4, place = placeOf(i), index = bits(v, place, 1) | bits(v, place + 16, 1) << 1;
        const bool second = flip ? y >= 2 : x >= 2;
        const i32 change = brightness(bits(v, second ? 34 : 37, 3), index);
        for (u32 k = 0; k < 3; ++k) {
            switch (mode.kind) {
            case Etc2Mode::Kind::Halves: out[i][k] = toByte((second ? mode.b : mode.a).c[k] + change); break;
            case Etc2Mode::Kind::T:
            case Etc2Mode::Kind::H: out[i][k] = static_cast<u8>(mode.palette[index].c[k]); break;
            case Etc2Mode::Kind::Planar: out[i][k] = static_cast<u8>(planeAt(mode.a.c[k], mode.b.c[k], mode.c.c[k], static_cast<i32>(x), static_cast<i32>(y))); break;
            }
        }
        out[i][3] = 255;
    }
    if (!alpha) return;
    const u64 a = readBig(data);
    const i32 base = static_cast<i32>(bits(a, 56, 8)), scale = static_cast<i32>(bits(a, 52, 4));
    for (u32 i = 0; i < 16; ++i) out[i][3] = toByte(base + kAlphas[bits(a, 48, 4)][bits(a, 45 - placeOf(i) * 3, 3)] * scale);
}

void decodeEac(const u8* data, u32 channel, u8 (&out)[16][4]) {
    const u64 a = readBig(data);
    const i32 base = static_cast<i32>(bits(a, 56, 8)) * 8 + 4, scale = static_cast<i32>(bits(a, 52, 4));
    for (u32 i = 0; i < 16; ++i) {
        const i32 step = kAlphas[bits(a, 48, 4)][bits(a, 45 - placeOf(i) * 3, 3)];
        out[i][channel] = static_cast<u8>((clamp(base + (scale ? step * scale * 8 : step), 0, 2047) * 255 + 1023) / 2047);
    }
}

void encodeEtc2(const Color* colors, bool alpha, BlockQuality quality, u8* out) {
    if (alpha) {
        encodeValues(colors, 3, false, quality, out);
        out += 8;
    }
    Pixels pixels;
    for (u32 i = 0; i < 16; ++i) {
        for (u32 k = 0; k < 3; ++k) pixels.p[i].c[k] = clamp(static_cast<i32>(colors[i].c[k] + 0.5f), 0, 255);
    }
    Best best;
    encodePlanar(pixels, colors, quality, best);
    if (best.error > 0) encodeHalves(pixels, quality, best);
    // The quick way tries this only for blocks that are bad without it: edges between two colors.
    if (best.error > (quality == BlockQuality::Fast ? 1500 : 0)) encodeTwoColors(pixels, colors, best);
    writeBig(best.block, out);
}

void encodeEac(const Color* colors, u32 channel, BlockQuality quality, u8* out) { encodeValues(colors, channel, true, quality, out); }

} // namespace nt::asset::detail
