#pragma once

#include <Nothonics/Asset/BlockCompression.h>
#include <Nothonics/Math/Scalar.h>

// What the block encoders have in common: pixels as numbers, and lines through them. Pixel i is at (i % 4, i / 4).

namespace nt::asset::detail {

inline constexpr f32 kNothing = 1e30f; // the error of no attempt yet

struct Color {
    f32 c[4] = {};
};

struct Line {
    Color a, b;
};

struct BitWriter {
    u64 words[2] = {};
    u32 position = 0;
    void put(u32 value, u32 bits) {
        const u32 word = position >> 6, shift = position & 63;
        words[word] |= static_cast<u64>(value) << shift;
        if (shift + bits > 64) words[1] |= static_cast<u64>(value) >> (64 - shift);
        position += bits;
    }
};

// The line through the colors along which they spread most, cut off where they end.
inline Line fitLine(const Color* colors, u32 count, u32 channels) {
    Color mean, low = colors[0], high = colors[0];
    for (u32 i = 0; i < count; ++i) {
        for (u32 k = 0; k < channels; ++k) {
            mean.c[k] += colors[i].c[k];
            low.c[k] = min(low.c[k], colors[i].c[k]);
            high.c[k] = max(high.c[k], colors[i].c[k]);
        }
    }
    f32 covariance[4][4] = {};
    for (u32 k = 0; k < channels; ++k) mean.c[k] /= static_cast<f32>(count);
    for (u32 i = 0; i < count; ++i) {
        for (u32 j = 0; j < channels; ++j) {
            for (u32 k = j; k < channels; ++k) covariance[j][k] += (colors[i].c[j] - mean.c[j]) * (colors[i].c[k] - mean.c[k]);
        }
    }
    // Power iteration, from the row with the largest variance: unlike the box's diagonal it is never at a
    // right angle to the axis.
    u32 widest = 0;
    for (u32 j = 0; j < channels; ++j) {
        for (u32 k = 0; k < j; ++k) covariance[j][k] = covariance[k][j];
        if (covariance[j][j] > covariance[widest][widest]) widest = j;
    }
    Color axis;
    for (u32 k = 0; k < channels; ++k) axis.c[k] = covariance[widest][k];
    f32 squared = 0.0f;
    for (u32 pass = 0; pass < 6; ++pass) {
        Color next;
        f32 largest = 0.0f;
        for (u32 j = 0; j < channels; ++j) {
            for (u32 k = 0; k < channels; ++k) next.c[j] += covariance[j][k] * axis.c[k];
            largest = max(largest, abs(next.c[j]));
        }
        if (largest < 1e-10f) return Line{mean, mean};
        squared = 0.0f;
        for (u32 k = 0; k < channels; ++k) {
            axis.c[k] = next.c[k] / largest;
            squared += axis.c[k] * axis.c[k];
        }
    }
    f32 first = 0.0f, last = 0.0f;
    for (u32 i = 0; i < count; ++i) {
        f32 t = 0.0f;
        for (u32 k = 0; k < channels; ++k) t += (colors[i].c[k] - mean.c[k]) * axis.c[k];
        first = min(first, t);
        last = max(last, t);
    }
    Line line;
    for (u32 k = 0; k < channels; ++k) {
        line.a.c[k] = clamp(mean.c[k] + axis.c[k] * first / squared, low.c[k], high.c[k]);
        line.b.c[k] = clamp(mean.c[k] + axis.c[k] * last / squared, low.c[k], high.c[k]);
    }
    return line;
}

// The ends that fit best when pixel i is at weights[i] (0 to 1) between them. False if any would do.
inline bool refit(const Color* colors, const f32* weights, u32 count, u32 channels, f32 highest, Line& line) {
    f32 aa = 0.0f, ab = 0.0f, bb = 0.0f;
    Color a, b;
    for (u32 i = 0; i < count; ++i) {
        const f32 w = weights[i], v = 1.0f - w;
        aa += v * v;
        ab += v * w;
        bb += w * w;
        for (u32 k = 0; k < channels; ++k) {
            a.c[k] += colors[i].c[k] * v;
            b.c[k] += colors[i].c[k] * w;
        }
    }
    const f32 determinant = aa * bb - ab * ab;
    if (determinant < 1e-4f) return false;
    for (u32 k = 0; k < channels; ++k) {
        line.a.c[k] = clamp((a.c[k] * bb - b.c[k] * ab) / determinant, 0.0f, highest);
        line.b.c[k] = clamp((b.c[k] * aa - a.c[k] * ab) / determinant, 0.0f, highest);
    }
    return true;
}

// The formats of phones, in files of their own. Colors from 0 to 255, blocks as they are in memory.
void encodeEtc2(const Color* colors, bool alpha, BlockQuality quality, u8* out); // 8 bytes, with alpha 16
void encodeEac(const Color* colors, u32 channel, BlockQuality quality, u8* out); // 8 bytes, one channel with 11 bits
void encodeAstc(const Color* colors, BlockQuality quality, u8* out);             // 16 bytes
void decodeEtc2(const u8* data, bool alpha, u8 (&out)[16][4]);
void decodeEac(const u8* data, u32 channel, u8 (&out)[16][4]);
// False for blocks that are not allowed and for groups of pixels with floating point colors: these become magenta.
bool decodeAstc(const u8* data, u8 (&out)[16][4]);

} // namespace nt::asset::detail
