// The Quite OK Audio format (qoaformat.org): frames of 5120 samples a channel, in slices of 20 samples in 64 bits.
// A sign-LMS filter predicts each sample from the last four; three bits store how far off that is, on a scale
// that each slice chooses. After the reference implementation, copyright (c) 2023 Dominic Szablewski, MIT License: see
// THIRD_PARTY_NOTICES.txt.

#include "SoundData.h"

#include <Nothonics/Core/Memory.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::audio {

namespace {

struct Lms {
    i32 history[4], weights[4];

    i32 predict() const {
        // Damaged files can make the weights huge
        u32 sum = 0;
        for (u32 i = 0; i < 4; ++i) sum += static_cast<u32>(weights[i]) * static_cast<u32>(history[i]);
        return static_cast<i32>(sum) >> 13;
    }
    void update(i32 sample, i32 residual) {
        const i32 delta = residual >> 4;
        for (u32 i = 0; i < 4; ++i) weights[i] = static_cast<i32>(static_cast<u32>(weights[i]) + static_cast<u32>(history[i] < 0 ? -delta : delta));
        history[0] = history[1];
        history[1] = history[2];
        history[2] = history[3];
        history[3] = sample;
    }
};

constexpr i32 kScales[16] = {1, 7, 21, 45, 84, 138, 211, 304, 421, 562, 731, 928, 1157, 1419, 1715, 2048};

// Steps of 0.75, 2.5, 4.5 and 7 scales, rounded away from zero
struct Tables {
    i32 dequantized[16][8];
    i32 reciprocal[16];
    constexpr Tables() : dequantized(), reciprocal() {
        constexpr i32 kSteps[4] = {3, 10, 18, 28}; // quarters
        for (u32 s = 0; s < 16; ++s) {
            for (u32 q = 0; q < 8; ++q) {
                const i32 value = (kScales[s] * kSteps[q / 2] + 2) / 4;
                dequantized[s][q] = q % 2 ? -value : value;
            }
            reciprocal[s] = ((1 << 16) + kScales[s] - 1) / kScales[s];
        }
    }
};
constexpr Tables kTables;
constexpr i32 kQuantize[17] = {7, 7, 7, 5, 5, 3, 3, 1, 0, 0, 2, 2, 4, 4, 6, 6, 6};

constexpr i32 clamp16(i32 v) { return v < -32768 ? -32768 : v > 32767 ? 32767 : v; }

// value / scale, rounded away from zero
i32 divide(i32 value, u32 scale) {
    const i32 n = static_cast<i32>((static_cast<i64>(value) * kTables.reciprocal[scale] + (1 << 15)) >> 16);
    return n + ((value > 0) - (value < 0)) - ((n > 0) - (n < 0));
}

u64 read64(const u8* p) {
    u64 v = 0;
    for (u32 i = 0; i < 8; ++i) v = v << 8 | p[i];
    return v;
}
void write64(Array<u8>& out, u64 v) {
    for (u32 i = 0; i < 8; ++i) out.push(static_cast<u8>(v >> (56 - 8 * i)));
}

} // namespace

namespace qoa {

bool readFrameHeader(const u8* data, usize size, FrameHeader& header) {
    if (size < 8) return false;
    const u64 v = read64(data);
    header.channels = static_cast<u32>(v >> 56);
    header.sampleRate = static_cast<u32>(v >> 32 & 0xFFFFFF);
    header.frames = static_cast<u32>(v >> 16 & 0xFFFF);
    header.bytes = static_cast<u32>(v & 0xFFFF);
    return header.channels >= 1 && header.channels <= 8 && header.sampleRate > 0 && header.frames >= 1 && header.frames <= kBlockFrames &&
           size >= frameBytes(header.channels, header.frames);
}

void decodeFrame(const u8* data, const FrameHeader& header, i16* out) {
    const u8* p = data + 8;
    Lms lms[8];
    for (u32 c = 0; c < header.channels; ++c) {
        const u64 history = read64(p), weights = read64(p + 8);
        p += 16;
        for (u32 i = 0; i < 4; ++i) {
            lms[c].history[i] = static_cast<i16>(history >> (48 - 16 * i));
            lms[c].weights[i] = static_cast<i16>(weights >> (48 - 16 * i));
        }
    }
    for (u32 start = 0; start < header.frames; start += kSliceFrames) {
        const u32 count = min(kSliceFrames, header.frames - start);
        for (u32 c = 0; c < header.channels; ++c) {
            u64 slice = read64(p);
            p += 8;
            const i32* values = kTables.dequantized[slice >> 60];
            slice <<= 4;
            Lms& l = lms[c];
            i16* to = out + start * header.channels + c;
            for (u32 i = 0; i < count; ++i, slice <<= 3, to += header.channels) {
                const i32 residual = values[slice >> 61], sample = clamp16(static_cast<i32>(static_cast<u32>(l.predict()) + static_cast<u32>(residual)));
                *to = static_cast<i16>(sample);
                l.update(sample, residual);
            }
        }
    }
}

} // namespace qoa

void encodeQoa(Span<const i16> samples, u32 channels, u32 sampleRate, Array<u8>& file) {
    file.clear();
    NT_ASSERT(channels >= 1 && channels <= 8 && sampleRate > 0 && sampleRate < (1u << 24));
    const u32 total = static_cast<u32>(samples.size() / channels);
    file.reserve(8 + total / qoa::kSliceFrames * 8 * channels + total / kBlockFrames * 160 + 256);
    write64(file, static_cast<u64>(0x716F6166u) << 32 | total); // "qoaf"
    Lms lms[8];
    u32 lastScale[8] = {};
    for (Lms& l : lms) l = {{0, 0, 0, 0}, {0, 0, -(1 << 13), 1 << 14}};
    for (u32 begin = 0; begin < total; begin += kBlockFrames) {
        const u32 frames = min(kBlockFrames, total - begin);
        write64(file, static_cast<u64>(channels) << 56 | static_cast<u64>(sampleRate) << 32 | static_cast<u64>(frames) << 16 | qoa::frameBytes(channels, frames));
        for (u32 c = 0; c < channels; ++c) {
            u64 history = 0, weights = 0;
            for (u32 i = 0; i < 4; ++i) {
                history = history << 16 | static_cast<u16>(lms[c].history[i]);
                weights = weights << 16 | static_cast<u16>(lms[c].weights[i]);
            }
            write64(file, history);
            write64(file, weights);
        }
        for (u32 start = 0; start < frames; start += qoa::kSliceFrames) {
            const u32 count = min(qoa::kSliceFrames, frames - start);
            for (u32 c = 0; c < channels; ++c) {
                const i16* from = samples.data() + (begin + start) * channels + c;
                u64 bestError = ~0ull, bestSlice = 0;
                Lms bestLms = lms[c];
                u32 bestScale = 0;
                // All scales, the last one first: it is often right, and lets the others stop early
                for (u32 attempt = 0; attempt < 16; ++attempt) {
                    const u32 scale = (lastScale[c] + attempt) % 16;
                    Lms l = lms[c];
                    u64 slice = scale, error = 0;
                    for (u32 i = 0; i < count && error < bestError; ++i) {
                        const i32 sample = from[i * channels], predicted = l.predict();
                        const i32 scaled = divide(sample - predicted, scale);
                        const i32 code = kQuantize[(scaled < -8 ? -8 : scaled > 8 ? 8 : scaled) + 8];
                        const i32 residual = kTables.dequantized[scale][code], got = clamp16(predicted + residual);
                        const i64 off = sample - got;
                        // Weights that grow too large would overflow in the decoder's 16 bits
                        i64 size = 0;
                        for (const i32 w : l.weights) size += static_cast<i64>(w) * w;
                        const i64 penalty = max((size >> 18) - 0x8FF, static_cast<i64>(0));
                        error += static_cast<u64>(off * off) + static_cast<u64>(penalty * penalty);
                        l.update(got, residual);
                        slice = slice << 3 | static_cast<u64>(code);
                    }
                    if (error >= bestError) continue;
                    bestError = error;
                    bestSlice = slice;
                    bestLms = l;
                    bestScale = scale;
                }
                lms[c] = bestLms;
                lastScale[c] = bestScale;
                write64(file, bestSlice << (3 * (qoa::kSliceFrames - count)));
            }
        }
    }
}

} // namespace nt::audio
