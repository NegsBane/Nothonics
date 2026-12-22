#include "BlockFit.h"
#include "BlockTables.h"

#include <Nothonics/Asset/BlockCompression.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Math/Half.h>
#include <Nothonics/Math/Scalar.h>

// Each block's colors are approximated by points on a line (or two): the encoder finds the line along
// which the colors spread most, rounds its ends to what the format can store, picks the nearest point for
// every pixel, and then moves the ends to where they fit those choices best.

namespace nt::asset {

using namespace detail;

namespace {

// The nearest of `size` points for each pixel; returns the sum of squared distances.
f32 choose(const Color* colors, u32 count, const Color* points, u32 size, u32 channels, u8* indices) {
    f32 total = 0.0f;
    for (u32 i = 0; i < count; ++i) {
        f32 best = kNothing;
        for (u32 p = 0; p < size; ++p) {
            f32 distance = 0.0f;
            for (u32 k = 0; k < channels; ++k) {
                const f32 d = colors[i].c[k] - points[p].c[k];
                distance += d * d;
            }
            if (distance < best) {
                best = distance;
                indices[i] = static_cast<u8>(p);
            }
        }
        total += best;
    }
    return total;
}

// The same for points that lie on a line at `weights` (of 64), found by their place along it.
f32 chooseOnLine(const Color* colors, u32 count, const Color* points, const u8* weights, u32 size, u32 channels, u8* indices) {
    f32 direction[4] = {}, squared = 0.0f;
    for (u32 k = 0; k < channels; ++k) {
        direction[k] = points[size - 1].c[k] - points[0].c[k];
        squared += direction[k] * direction[k];
    }
    const f32 scale = squared > 0.0f ? 64.0f / squared : 0.0f, perWeight = static_cast<f32>(size - 1) / 64.0f;
    f32 total = 0.0f;
    for (u32 i = 0; i < count; ++i) {
        f32 t = 0.0f;
        for (u32 k = 0; k < channels; ++k) t += (colors[i].c[k] - points[0].c[k]) * direction[k];
        t = clamp(t * scale, 0.0f, 64.0f);
        // The weights are almost evenly spaced: this is the index or the one before.
        u32 p = min(static_cast<u32>(t * perWeight + 1.0f), size - 1);
        while (p > 0 && t * 2.0f < static_cast<f32>(weights[p] + weights[p - 1])) --p;
        indices[i] = static_cast<u8>(p);
        for (u32 k = 0; k < channels; ++k) {
            const f32 d = colors[i].c[k] - points[p].c[k];
            total += d * d;
        }
    }
    return total;
}

u32 passesOf(BlockQuality quality) { return quality == BlockQuality::Fast ? 1 : quality == BlockQuality::Normal ? 2 : 6; }

// --- BC1 -------------------------------------------------------------------------------------------

u16 pack565(const Color& color) {
    const u32 r = static_cast<u32>(color.c[0] * (31.0f / 255.0f) + 0.5f), g = static_cast<u32>(color.c[1] * (63.0f / 255.0f) + 0.5f),
              b = static_cast<u32>(color.c[2] * (31.0f / 255.0f) + 0.5f);
    return static_cast<u16>((r << 11) | (g << 5) | b);
}

struct Bc1Block {
    u16 a = 0, b = 0;
    u8 indices[16] = {};
    f32 error = kNothing;
};

// Tries a pair of ends in the mode with four colors.
void tryBc1(const Color* colors, u16 a, u16 b, Bc1Block& best) {
    if (a < b) swap(a, b);
    Color points[4];
    const auto unpack = [](u16 v, Color& out) {
        const u32 r = v >> 11, g = (v >> 5) & 63, blue = v & 31;
        out.c[0] = static_cast<f32>((r << 3) | (r >> 2));
        out.c[1] = static_cast<f32>((g << 2) | (g >> 4));
        out.c[2] = static_cast<f32>((blue << 3) | (blue >> 2));
    };
    unpack(a, points[0]);
    unpack(b, points[1]);
    for (u32 k = 0; k < 3; ++k) {
        points[2].c[k] = (points[0].c[k] * 2.0f + points[1].c[k]) / 3.0f;
        points[3].c[k] = (points[0].c[k] + points[1].c[k] * 2.0f) / 3.0f;
    }
    Bc1Block block;
    block.a = a;
    block.b = b;
    block.error = choose(colors, 16, points, a == b ? 1 : 4, 3, block.indices); // equal: the mode with a transparent fourth color
    if (block.error < best.error) best = block;
}

u64 encodeBc1(const Color* colors, BlockQuality quality) {
    Line line = fitLine(colors, 16, 3);
    Bc1Block best;
    tryBc1(colors, pack565(line.a), pack565(line.b), best);
    constexpr f32 kPlace[4] = {0.0f, 1.0f, 1.0f / 3.0f, 2.0f / 3.0f};
    for (u32 pass = 0; pass < passesOf(quality); ++pass) {
        f32 weights[16];
        for (u32 i = 0; i < 16; ++i) weights[i] = kPlace[best.indices[i]];
        const f32 before = best.error;
        if (before == 0.0f || !refit(colors, weights, 16, 3, 255.0f, line)) break;
        tryBc1(colors, pack565(line.a), pack565(line.b), best);
        if (best.error >= before) break;
    }
    // Rounding to so few bits is coarse: neighbors of the rounded ends can fit better.
    const u32 rounds = quality == BlockQuality::Fast ? 0 : quality == BlockQuality::Normal ? 1 : 8;
    for (u32 round = 0; round < rounds && best.error > 0.0f; ++round) {
        const f32 before = best.error;
        constexpr i32 kSteps[6] = {1 << 11, -(1 << 11), 1 << 5, -(1 << 5), 1, -1};
        constexpr u16 kFields[6] = {0xF800, 0xF800, 0x07E0, 0x07E0, 0x001F, 0x001F};
        for (u32 end = 0; end < 3; ++end) { // one, the other, both
            for (u32 s = 0; s < 6; ++s) {
                const auto step = [&](u16 v) {
                    const i32 field = v & kFields[s], moved = field + kSteps[s];
                    return moved < 0 || (moved & ~static_cast<i32>(kFields[s])) ? v : static_cast<u16>((v & ~kFields[s]) | moved);
                };
                const u16 a = best.a, b = best.b;
                tryBc1(colors, end != 1 ? step(a) : a, end != 0 ? step(b) : b, best);
            }
        }
        if (best.error >= before) break;
    }
    u64 bits = best.a | (static_cast<u64>(best.b) << 16);
    for (u32 i = 0; i < 16; ++i) bits |= static_cast<u64>(best.indices[i]) << (32 + i * 2);
    return bits;
}

// --- BC4 -------------------------------------------------------------------------------------------

struct Bc4Block {
    u8 a = 0, b = 0;
    u8 indices[16] = {};
    f32 error = kNothing;
};

// With a > b there are eight values between them; otherwise six, and 0 and 255.
void tryBc4(const f32* values, u8 a, u8 b, Bc4Block& best) {
    f32 points[8] = {static_cast<f32>(a), static_cast<f32>(b)};
    const u32 steps = a > b ? 7 : 5;
    for (u32 i = 1; i < steps; ++i) points[i + 1] = (points[0] * static_cast<f32>(steps - i) + points[1] * static_cast<f32>(i)) / static_cast<f32>(steps);
    if (a <= b) {
        points[6] = 0.0f;
        points[7] = 255.0f;
    }
    Bc4Block block;
    block.a = a;
    block.b = b;
    block.error = 0.0f;
    for (u32 i = 0; i < 16; ++i) {
        f32 nearest = kNothing;
        for (u32 p = 0; p < 8; ++p) {
            const f32 d = abs(values[i] - points[p]);
            if (d < nearest) {
                nearest = d;
                block.indices[i] = static_cast<u8>(p);
            }
        }
        block.error += nearest * nearest;
    }
    if (block.error < best.error) best = block;
}

u64 encodeBc4(const Color* colors, u32 channel, BlockQuality quality) {
    f32 values[16], low = 255.0f, high = 0.0f, innerLow = 255.0f, innerHigh = 0.0f;
    for (u32 i = 0; i < 16; ++i) {
        const f32 v = values[i] = colors[i].c[channel];
        low = min(low, v);
        high = max(high, v);
        if (v > 0.0f && v < 255.0f) {
            innerLow = min(innerLow, v);
            innerHigh = max(innerHigh, v);
        }
    }
    const auto byte = [](f32 v) { return static_cast<u8>(clamp(v, 0.0f, 255.0f) + 0.5f); };
    Bc4Block best;
    tryBc4(values, byte(high), byte(low), best);
    if (best.error > 0.0f && (low == 0.0f || high == 255.0f) && innerLow <= innerHigh) tryBc4(values, byte(innerLow), byte(innerHigh), best);
    const i32 reach = quality == BlockQuality::Fast ? 0 : quality == BlockQuality::Normal ? 1 : 3;
    for (u32 round = 0; round < static_cast<u32>(reach) && best.error > 0.0f; ++round) {
        const Bc4Block from = best;
        for (i32 i = -reach; i <= reach; ++i) {
            for (i32 j = -reach; j <= reach; ++j) {
                const i32 a = from.a + i, b = from.b + j;
                if (a < 0 || a > 255 || b < 0 || b > 255 || (a > b) != (from.a > from.b)) continue;
                tryBc4(values, static_cast<u8>(a), static_cast<u8>(b), best);
            }
        }
        if (best.error >= from.error) break;
    }
    u64 bits = best.a | (static_cast<u64>(best.b) << 8);
    for (u32 i = 0; i < 16; ++i) bits |= static_cast<u64>(best.indices[i]) << (16 + i * 3);
    return bits;
}

// --- BC7 -------------------------------------------------------------------------------------------

// The points of a BC7 or BC6H line, as the decoder computes them.
i32 mix(i32 a, i32 b, u32 weight) { return (a * static_cast<i32>(64 - weight) + b * static_cast<i32>(weight) + 32) >> 6; }

// One line of a block: its ends as stored, and as 8 bit values.
struct Ends {
    u8 stored[2][4] = {};
    u8 low[2] = {}; // the bit shared by the channels of an end
    u8 value[2][4] = {};
};

// How the ends of a mode are rounded.
struct EndFormat {
    u32 bits;       // per channel, without the shared bit
    u32 channels;
    enum : u8 { None, PerEnd, PerLine } shared;
};

u8 roundEnd(f32 value, const EndFormat& format, u32 low, u8& stored) {
    const bool has = format.shared != EndFormat::None;
    const u32 bits = format.bits + (has ? 1 : 0), highest = (1u << format.bits) - 1;
    const f32 scaled = value * static_cast<f32>((1u << bits) - 1) / 255.0f;
    const u32 q = min(static_cast<u32>(max(has ? (scaled - static_cast<f32>(low)) * 0.5f : scaled, 0.0f) + 0.5f), highest);
    stored = static_cast<u8>(q);
    const u32 all = has ? (q << 1) | low : q;
    return static_cast<u8>((all << (8 - bits)) | (all >> (2 * bits - 8)));
}

Ends roundLine(const Line& line, const EndFormat& format, u32 low0, u32 low1) {
    Ends ends;
    ends.low[0] = static_cast<u8>(low0);
    ends.low[1] = static_cast<u8>(low1);
    for (u32 k = 0; k < format.channels; ++k) {
        ends.value[0][k] = roundEnd(line.a.c[k], format, low0, ends.stored[0][k]);
        ends.value[1][k] = roundEnd(line.b.c[k], format, low1, ends.stored[1][k]);
    }
    return ends;
}

struct FittedLine {
    Ends ends;
    u8 indices[16] = {};
    f32 error = kNothing;
};

void tryLine(const Color* colors, u32 count, const Line& line, const EndFormat& format, const u8* weights, u32 size, FittedLine& best) {
    const u32 variants = format.shared == EndFormat::None ? 1 : format.shared == EndFormat::PerLine ? 2 : 4;
    for (u32 v = 0; v < variants; ++v) {
        FittedLine fitted;
        fitted.ends = roundLine(line, format, v & 1, format.shared == EndFormat::PerLine ? v & 1 : v >> 1);
        Color points[16];
        for (u32 p = 0; p < size; ++p) {
            for (u32 k = 0; k < format.channels; ++k) points[p].c[k] = static_cast<f32>(mix(fitted.ends.value[0][k], fitted.ends.value[1][k], weights[p]));
        }
        fitted.error = chooseOnLine(colors, count, points, weights, size, format.channels, fitted.indices);
        if (fitted.error < best.error) best = fitted;
    }
}

FittedLine fit(const Color* colors, u32 count, const EndFormat& format, const u8* weights, u32 size, u32 passes) {
    Line line = fitLine(colors, count, format.channels);
    FittedLine best;
    tryLine(colors, count, line, format, weights, size, best);
    for (u32 pass = 0; pass < passes; ++pass) {
        f32 places[16];
        for (u32 i = 0; i < count; ++i) places[i] = static_cast<f32>(weights[best.indices[i]]) / 64.0f;
        const f32 before = best.error;
        if (before == 0.0f || !refit(colors, places, count, format.channels, 255.0f, line)) break;
        tryLine(colors, count, line, format, weights, size, best);
        if (best.error >= before) break;
    }
    return best;
}

// The first index of a line is stored without its highest bit, which has to be 0: turns the line around if not.
void turn(FittedLine& line, u32 count, u32 anchor, u32 size) {
    if (line.indices[anchor] < size / 2) return;
    for (u32 i = 0; i < count; ++i) line.indices[i] = static_cast<u8>(size - 1 - line.indices[i]);
    for (u32 k = 0; k < 4; ++k) {
        swap(line.ends.stored[0][k], line.ends.stored[1][k]);
        swap(line.ends.value[0][k], line.ends.value[1][k]);
    }
    swap(line.ends.low[0], line.ends.low[1]);
}

constexpr EndFormat kMode1{6, 3, EndFormat::PerLine};
constexpr EndFormat kMode5Color{7, 3, EndFormat::None}, kMode5Alpha{8, 1, EndFormat::None};
constexpr EndFormat kMode6{7, 4, EndFormat::PerEnd};

void encodeBc7(const Color* colors, BlockQuality quality, u8* out) {
    const u32 passes = passesOf(quality);
    BitWriter bits;
    FittedLine whole = fit(colors, 16, kMode6, kWeights4, 16, passes);
    f32 best = whole.error;

    bool opaque = true;
    for (u32 i = 0; i < 16; ++i) opaque &= colors[i].c[3] == 255.0f;

    // Two lines, where two kinds of color meet. Fits a few of the 64 ways to divide the block, those whose
    // halves are closest to lines of their own.
    FittedLine halves[2];
    u32 partition = 64;
    const u32 candidates = quality == BlockQuality::Fast ? 0 : quality == BlockQuality::Normal ? 2 : 12;
    if (opaque && best > 16.0f && candidates > 0) {
        f32 estimates[64];
        for (u32 p = 0; p < 64; ++p) {
            // What is left of the variance besides its largest direction, which the trace of the squared matrix approximates.
            f32 left = 0.0f;
            for (u32 half = 0; half < 2; ++half) {
                f32 n = 0.0f, sum[3] = {}, products[6] = {};
                for (u32 i = 0; i < 16; ++i) {
                    if (((kPartitions2[p] >> i) & 1u) != half) continue;
                    const f32* c = colors[i].c;
                    n += 1.0f;
                    for (u32 k = 0; k < 3; ++k) sum[k] += c[k];
                    products[0] += c[0] * c[0];
                    products[1] += c[1] * c[1];
                    products[2] += c[2] * c[2];
                    products[3] += c[0] * c[1];
                    products[4] += c[0] * c[2];
                    products[5] += c[1] * c[2];
                }
                const f32 xx = products[0] - sum[0] * sum[0] / n, yy = products[1] - sum[1] * sum[1] / n, zz = products[2] - sum[2] * sum[2] / n;
                const f32 xy = products[3] - sum[0] * sum[1] / n, xz = products[4] - sum[0] * sum[2] / n, yz = products[5] - sum[1] * sum[2] / n;
                left += xx + yy + zz - sqrt(max(xx * xx + yy * yy + zz * zz + 2.0f * (xy * xy + xz * xz + yz * yz), 0.0f));
            }
            estimates[p] = left;
        }
        for (u32 c = 0; c < candidates; ++c) {
            u32 p = 0;
            for (u32 q = 1; q < 64; ++q) {
                if (estimates[q] < estimates[p]) p = q;
            }
            if (estimates[p] >= best) break;
            estimates[p] = kNothing;
            FittedLine fitted[2];
            f32 error = 0.0f;
            for (u32 half = 0; half < 2 && error < best; ++half) {
                Color part[16];
                u32 count = 0;
                for (u32 i = 0; i < 16; ++i) {
                    if (((kPartitions2[p] >> i) & 1u) == half) part[count++] = colors[i];
                }
                fitted[half] = fit(part, count, kMode1, kWeights3, 8, passes);
                error += fitted[half].error;
            }
            if (error >= best) continue;
            best = error;
            partition = p;
            halves[0] = fitted[0];
            halves[1] = fitted[1];
        }
    }

    // One channel apart from the others: alpha, or with a rotation a color.
    FittedLine three, one;
    u32 rotation = 4;
    const u32 rotations = quality == BlockQuality::Fast ? 0 : quality == BlockQuality::Normal ? (opaque ? 0 : 1) : 4;
    for (u32 r = 0; r < rotations && best > 0.0f; ++r) {
        Color rest[16], apart[16];
        for (u32 i = 0; i < 16; ++i) {
            rest[i] = colors[i];
            if (r > 0) swap(rest[i].c[r - 1], rest[i].c[3]);
            apart[i].c[0] = rest[i].c[3];
        }
        const FittedLine a = fit(rest, 16, kMode5Color, kWeights2, 4, passes);
        if (a.error >= best) continue;
        const FittedLine b = fit(apart, 16, kMode5Alpha, kWeights2, 4, passes);
        if (a.error + b.error >= best) continue;
        best = a.error + b.error;
        three = a;
        one = b;
        rotation = r;
    }

    if (rotation < 4) {
        turn(three, 16, 0, 4);
        turn(one, 16, 0, 4);
        bits.put(1u << 5, 6);
        bits.put(rotation, 2);
        for (u32 k = 0; k < 3; ++k) {
            for (u32 e = 0; e < 2; ++e) bits.put(three.ends.stored[e][k], 7);
        }
        for (u32 e = 0; e < 2; ++e) bits.put(one.ends.stored[e][0], 8);
        for (u32 i = 0; i < 16; ++i) bits.put(three.indices[i], i == 0 ? 1 : 2);
        for (u32 i = 0; i < 16; ++i) bits.put(one.indices[i], i == 0 ? 1 : 2);
    } else if (partition < 64) {
        const u32 mask = kPartitions2[partition], anchor = kAnchors2[partition];
        u32 counts[2] = {}, places[16], anchorPlace = 0;
        for (u32 i = 0; i < 16; ++i) {
            if (i == anchor) anchorPlace = counts[1];
            places[i] = counts[(mask >> i) & 1u]++;
        }
        turn(halves[0], counts[0], 0, 8);
        turn(halves[1], counts[1], anchorPlace, 8);
        bits.put(1u << 1, 2);
        bits.put(partition, 6);
        for (u32 k = 0; k < 3; ++k) {
            for (const FittedLine& half : halves) {
                for (u32 e = 0; e < 2; ++e) bits.put(half.ends.stored[e][k], 6);
            }
        }
        for (const FittedLine& half : halves) bits.put(half.ends.low[0], 1);
        for (u32 i = 0; i < 16; ++i) bits.put(halves[(mask >> i) & 1u].indices[places[i]], i == 0 || i == anchor ? 2 : 3);
    } else {
        turn(whole, 16, 0, 16);
        bits.put(1u << 6, 7);
        for (u32 k = 0; k < 4; ++k) {
            for (u32 e = 0; e < 2; ++e) bits.put(whole.ends.stored[e][k], 7);
        }
        for (u32 e = 0; e < 2; ++e) bits.put(whole.ends.low[e], 1);
        for (u32 i = 0; i < 16; ++i) bits.put(whole.indices[i], i == 0 ? 3 : 4);
    }
    copyMemory(out, bits.words, 16);
}

// --- BC6H ------------------------------------------------------------------------------------------

// Works on the bits of half floats, whose steps are about even to the eye: v = bits * 64 / 31 runs from 0 to 65535.
constexpr f32 kHalfToLine = 64.0f / 31.0f;

i32 expandEnd(i32 q, u32 bits) {
    if (bits >= 15 || q == 0) return q;
    return q == (1 << bits) - 1 ? 0xFFFF : ((q << 16) + 0x8000) >> bits;
}
i32 roundEnd(f32 v, u32 bits) {
    if (bits >= 15) return static_cast<i32>(clamp(v + 0.5f, 0.0f, 65535.0f));
    const i32 highest = (1 << bits) - 1, q = clamp(static_cast<i32>(v * static_cast<f32>(1 << bits) / 65536.0f), 0, highest);
    i32 best = q;
    for (i32 c = max(q - 1, 0); c <= min(q + 1, highest); ++c) {
        if (abs(static_cast<f32>(expandEnd(c, bits)) - v) < abs(static_cast<f32>(expandEnd(best, bits)) - v)) best = c;
    }
    return best;
}

// The four modes with one line. More bits for the ends leave fewer for the distance between them.
struct Bc6Mode {
    u32 code, bits, deltaBits;
};
constexpr Bc6Mode kBc6Modes[4] = {{0x03, 10, 10}, {0x07, 11, 9}, {0x0B, 12, 8}, {0x0F, 16, 4}};

struct Bc6Block {
    const Bc6Mode* mode = nullptr;
    i32 ends[2][3] = {};
    u8 indices[16] = {};
    f32 error = kNothing;
};

void tryBc6(const Color* colors, const Line& line, const Bc6Mode& mode, Bc6Block& best) {
    Bc6Block block;
    block.mode = &mode;
    for (u32 k = 0; k < 3; ++k) {
        block.ends[0][k] = roundEnd(line.a.c[k], mode.bits);
        block.ends[1][k] = roundEnd(line.b.c[k], mode.bits);
        const i32 delta = block.ends[1][k] - block.ends[0][k], reach = 1 << (mode.deltaBits - 1);
        // Either end can come first in the end, so the largest distance down is not used.
        if (mode.deltaBits != mode.bits && (delta >= reach || delta <= -reach)) return;
    }
    Color points[16];
    for (u32 k = 0; k < 3; ++k) {
        const i32 a = expandEnd(block.ends[0][k], mode.bits), b = expandEnd(block.ends[1][k], mode.bits);
        for (u32 p = 0; p < 16; ++p) points[p].c[k] = static_cast<f32>((mix(a, b, kWeights4[p]) * 31) >> 6) * kHalfToLine;
    }
    block.error = chooseOnLine(colors, 16, points, kWeights4, 16, 3, block.indices);
    if (block.error < best.error) best = block;
}

void encodeBc6(const Color* colors, BlockQuality quality, u8* out) {
    Bc6Block best;
    const Line start = fitLine(colors, 16, 3);
    for (const Bc6Mode& mode : kBc6Modes) {
        Line line = start;
        Bc6Block own;
        tryBc6(colors, line, mode, own);
        for (u32 pass = 0; pass < passesOf(quality) && own.mode && own.error > 0.0f; ++pass) {
            f32 places[16];
            for (u32 i = 0; i < 16; ++i) places[i] = static_cast<f32>(kWeights4[own.indices[i]]) / 64.0f;
            const f32 before = own.error;
            if (!refit(colors, places, 16, 3, 65535.0f, line)) break;
            tryBc6(colors, line, mode, own);
            if (own.error >= before) break;
        }
        if (own.error < best.error) best = own;
    }
    if (best.indices[0] >= 8) {
        for (u8& index : best.indices) index = static_cast<u8>(15 - index);
        for (u32 k = 0; k < 3; ++k) swap(best.ends[0][k], best.ends[1][k]);
    }
    const Bc6Mode& mode = *best.mode;
    BitWriter bits;
    bits.put(mode.code, 5);
    for (u32 k = 0; k < 3; ++k) bits.put(static_cast<u32>(best.ends[0][k]) & 1023u, 10);
    for (u32 k = 0; k < 3; ++k) {
        const u32 second = static_cast<u32>(mode.deltaBits == mode.bits ? best.ends[1][k] : best.ends[1][k] - best.ends[0][k]);
        bits.put(second & ((1u << mode.deltaBits) - 1), mode.deltaBits);
        for (u32 b = mode.bits; b-- > 10;) bits.put((static_cast<u32>(best.ends[0][k]) >> b) & 1u, 1); // the highest first
    }
    for (u32 i = 0; i < 16; ++i) bits.put(best.indices[i], i == 0 ? 3 : 4);
    copyMemory(out, bits.words, 16);
}

} // namespace

void encodeBlocks(const Image& source, BlockFormat format, BlockQuality quality, Array<u8>& out) {
    const bool isFloat = format == BlockFormat::BC6H;
    NT_ASSERT(source.type == (isFloat ? SampleType::F32 : SampleType::U8), "encodeBlocks: BC6H takes F32 images, the others U8");
    NT_ASSERT(source.width > 0 && source.height > 0, "encodeBlocks: an empty image");
    const u32 across = (source.width + 3) / 4, down = (source.height + 3) / 4, size = blockBytes(format);
    const u32 start = out.size();
    out.resize(start + across * down * size);
    u8* const target = out.data() + start;
    // Which channel becomes which; as in convertImage, but one and two channels stay what they are for BC4, BC5 and the like.
    const bool gray = source.channels <= 2 && format != BlockFormat::BC5 && format != BlockFormat::EACRG;
    const u32 channels = source.channels, alpha = channels == 2 || channels == 4 ? channels - 1 : channels;
    jobs::parallelFor(down, 0, [&](u32 begin, u32 end) {
        for (u32 row = begin; row < end; ++row) {
            for (u32 column = 0; column < across; ++column) {
                Color colors[16];
                for (u32 i = 0; i < 16; ++i) {
                    // Blocks at the edges repeat the last pixels.
                    const u8* const pixel = source.at(min(column * 4 + i % 4, source.width - 1), min(row * 4 + i / 4, source.height - 1));
                    colors[i].c[3] = 255.0f;
                    for (u32 k = 0; k < 4; ++k) {
                        const u32 from = k == 3 ? alpha : gray ? 0 : k;
                        if (from >= channels) continue;
                        if (isFloat) {
                            f32 value;
                            __builtin_memcpy(&value, pixel + from * 4, 4);
                            value = value > 0.0f ? min(value, 65504.0f) : 0.0f; // also for NaN
                            colors[i].c[k] = static_cast<f32>(floatToHalf(value)) * kHalfToLine;
                        } else {
                            colors[i].c[k] = static_cast<f32>(pixel[from]);
                        }
                    }
                }
                u8* const block = target + (static_cast<usize>(row) * across + column) * size;
                u64 words[2];
                switch (format) {
                case BlockFormat::BC1: words[0] = encodeBc1(colors, quality); break;
                case BlockFormat::BC3:
                    words[0] = encodeBc4(colors, 3, quality);
                    words[1] = encodeBc1(colors, quality);
                    break;
                case BlockFormat::BC4: words[0] = encodeBc4(colors, 0, quality); break;
                case BlockFormat::BC5:
                    words[0] = encodeBc4(colors, 0, quality);
                    words[1] = encodeBc4(colors, 1, quality);
                    break;
                case BlockFormat::BC6H: encodeBc6(colors, quality, block); continue;
                case BlockFormat::BC7: encodeBc7(colors, quality, block); continue;
                case BlockFormat::ETC2: encodeEtc2(colors, false, quality, block); continue;
                case BlockFormat::ETC2A: encodeEtc2(colors, true, quality, block); continue;
                case BlockFormat::EACR: encodeEac(colors, 0, quality, block); continue;
                case BlockFormat::EACRG:
                    encodeEac(colors, 0, quality, block);
                    encodeEac(colors, 1, quality, block + 8);
                    continue;
                case BlockFormat::ASTC4x4: encodeAstc(colors, quality, block); continue;
                }
                copyMemory(block, words, size);
            }
        }
    }, jobs::Priority::Low, "encode blocks");
}

} // namespace nt::asset
