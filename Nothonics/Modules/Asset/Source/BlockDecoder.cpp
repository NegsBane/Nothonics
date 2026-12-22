#include "BlockFit.h"
#include "BlockTables.h"

#include <Nothonics/Asset/BlockCompression.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::asset {

using namespace detail;

namespace {

u64 read64(const u8* p) {
    u64 value;
    __builtin_memcpy(&value, p, 8);
    return value;
}

// RGBA of 16 pixels. The mode with three colors and a transparent one exists in BC1 only.
void decodeBc1(u64 bits, bool allowsThree, u8 (&out)[16][4]) {
    const u32 a = bits & 0xFFFF, b = (bits >> 16) & 0xFFFF;
    u8 points[4][4];
    const auto unpack = [](u32 v, u8* to) {
        const u32 r = v >> 11, g = (v >> 5) & 63, blue = v & 31;
        to[0] = static_cast<u8>((r << 3) | (r >> 2));
        to[1] = static_cast<u8>((g << 2) | (g >> 4));
        to[2] = static_cast<u8>((blue << 3) | (blue >> 2));
    };
    unpack(a, points[0]);
    unpack(b, points[1]);
    const bool three = allowsThree && a <= b;
    for (u32 k = 0; k < 3; ++k) {
        const u32 p = points[0][k], q = points[1][k];
        points[2][k] = static_cast<u8>(three ? (p + q + 1) / 2 : (2 * p + q + 1) / 3);
        points[3][k] = static_cast<u8>(three ? 0 : (p + 2 * q + 1) / 3);
    }
    for (u32 p = 0; p < 4; ++p) points[p][3] = three && p == 3 ? 0 : 255;
    for (u32 i = 0; i < 16; ++i) copyMemory(out[i], points[(bits >> (32 + i * 2)) & 3], 4);
}

void decodeBc4(u64 bits, u32 channel, u8 (&out)[16][4]) {
    const u32 a = bits & 0xFF, b = (bits >> 8) & 0xFF;
    u8 points[8] = {static_cast<u8>(a), static_cast<u8>(b), 0, 0, 0, 0, 0, 255};
    const u32 steps = a > b ? 7 : 5;
    for (u32 i = 1; i < steps; ++i) points[i + 1] = static_cast<u8>((a * (steps - i) + b * i + steps / 2) / steps);
    for (u32 i = 0; i < 16; ++i) out[i][channel] = points[(bits >> (16 + i * 3)) & 7];
}

struct BitReader {
    u64 words[2];
    u32 position = 0;
    u32 take(u32 bits) {
        if (bits == 0) return 0;
        const u32 word = position >> 6, shift = position & 63;
        u64 value = words[word] >> shift;
        if (shift + bits > 64) value |= words[1] << (64 - shift);
        position += bits;
        return static_cast<u32>(value & ((1ull << bits) - 1));
    }
};

struct Bc7Mode {
    u8 subsets, partitionBits, rotationBits, selectorBits, colorBits, alphaBits, endBits, lineBits, indexBits, secondBits;
};
constexpr Bc7Mode kBc7Modes[8] = {
    {3, 4, 0, 0, 4, 0, 1, 0, 3, 0}, {2, 6, 0, 0, 6, 0, 0, 1, 3, 0}, {3, 6, 0, 0, 5, 0, 0, 0, 2, 0}, {2, 6, 0, 0, 7, 0, 1, 0, 2, 0},
    {1, 0, 2, 1, 5, 6, 0, 0, 2, 3}, {1, 0, 2, 0, 7, 8, 0, 0, 2, 2}, {1, 0, 0, 0, 7, 7, 1, 0, 4, 0}, {2, 6, 0, 0, 5, 5, 1, 0, 2, 0},
};

void decodeBc7(const u8* data, u8 (&out)[16][4]) {
    if (data[0] == 0) { // no such mode
        zeroMemory(out, sizeof(out));
        return;
    }
    BitReader bits{{read64(data), read64(data + 8)}};
    const u32 number = static_cast<u32>(__builtin_ctz(data[0]));
    const Bc7Mode& mode = kBc7Modes[number];
    bits.take(number + 1);
    const u32 partition = bits.take(mode.partitionBits), rotation = bits.take(mode.rotationBits), selector = bits.take(mode.selectorBits);
    u32 ends[6][4];
    const u32 endCount = mode.subsets * 2u;
    for (u32 k = 0; k < 4; ++k) {
        for (u32 e = 0; e < endCount; ++e) ends[e][k] = bits.take(k < 3 ? mode.colorBits : mode.alphaBits);
    }
    u32 low[6] = {};
    if (mode.endBits) {
        for (u32 e = 0; e < endCount; ++e) low[e] = bits.take(1);
    } else if (mode.lineBits) {
        for (u32 s = 0; s < mode.subsets; ++s) low[s * 2] = low[s * 2 + 1] = bits.take(1);
    }
    const bool shared = mode.endBits || mode.lineBits;
    for (u32 e = 0; e < endCount; ++e) {
        for (u32 k = 0; k < 4; ++k) {
            u32 count = k < 3 ? mode.colorBits : mode.alphaBits;
            if (count == 0) {
                ends[e][k] = 255;
                continue;
            }
            u32 value = ends[e][k];
            if (shared) {
                value = (value << 1) | low[e];
                ++count;
            }
            value <<= 8 - count;
            ends[e][k] = value | (value >> count);
        }
    }
    const auto subsetOf = [&](u32 i) -> u32 {
        return mode.subsets == 1 ? 0u : mode.subsets == 2 ? (kPartitions2[partition] >> i) & 1u : (kPartitions3[partition] >> (i * 2)) & 3u;
    };
    const auto isAnchor = [&](u32 i) {
        return i == 0 || (mode.subsets == 2 && i == kAnchors2[partition]) ||
               (mode.subsets == 3 && (i == kAnchors3[partition][0] || i == kAnchors3[partition][1]));
    };
    const auto weightOf = [](u32 index, u32 count) -> u32 { return count == 2 ? kWeights2[index] : count == 3 ? kWeights3[index] : kWeights4[index]; };
    u32 first[16], second[16];
    for (u32 i = 0; i < 16; ++i) first[i] = weightOf(bits.take(mode.indexBits - (isAnchor(i) ? 1u : 0u)), mode.indexBits);
    for (u32 i = 0; i < 16 && mode.secondBits; ++i) second[i] = weightOf(bits.take(mode.secondBits - (i == 0 ? 1u : 0u)), mode.secondBits);
    for (u32 i = 0; i < 16; ++i) {
        const u32* const a = ends[subsetOf(i) * 2];
        const u32* const b = ends[subsetOf(i) * 2 + 1];
        u32 color = first[i], alpha = mode.secondBits ? second[i] : first[i];
        if (selector) swap(color, alpha);
        for (u32 k = 0; k < 4; ++k) {
            const u32 w = k < 3 ? color : alpha;
            out[i][k] = static_cast<u8>((a[k] * (64 - w) + b[k] * w + 32) >> 6);
        }
        if (rotation) swap(out[i][rotation - 1], out[i][3]);
    }
}

} // namespace

bool decodeBlocks(Span<const u8> data, BlockFormat format, u32 width, u32 height, Image& out) {
    if (format == BlockFormat::BC6H || width == 0 || height == 0 || static_cast<u64>(width) * height > kMaxImagePixels ||
        data.size() < blockDataSize(format, width, height)) {
        return false;
    }
    out = Image{};
    out.width = width;
    out.height = height;
    out.pixels.resize(width * height * 4);
    const u32 across = (width + 3) / 4, size = blockBytes(format);
    jobs::parallelFor((height + 3) / 4, 0, [&](u32 begin, u32 end) {
        for (u32 row = begin; row < end; ++row) {
            for (u32 column = 0; column < across; ++column) {
                const u8* const block = data.data() + (static_cast<usize>(row) * across + column) * size;
                u8 pixels[16][4];
                switch (format) {
                case BlockFormat::BC1: decodeBc1(read64(block), true, pixels); break;
                case BlockFormat::BC3:
                    decodeBc1(read64(block + 8), false, pixels);
                    decodeBc4(read64(block), 3, pixels);
                    break;
                case BlockFormat::BC4:
                case BlockFormat::BC5:
                    for (u8(&p)[4] : pixels) p[0] = p[1] = p[2] = 0, p[3] = 255;
                    decodeBc4(read64(block), 0, pixels);
                    if (format == BlockFormat::BC5) decodeBc4(read64(block + 8), 1, pixels);
                    break;
                case BlockFormat::BC7: decodeBc7(block, pixels); break;
                case BlockFormat::ETC2: decodeEtc2(block, false, pixels); break;
                case BlockFormat::ETC2A: decodeEtc2(block, true, pixels); break;
                case BlockFormat::EACR:
                case BlockFormat::EACRG:
                    for (u8(&p)[4] : pixels) p[0] = p[1] = p[2] = 0, p[3] = 255;
                    decodeEac(block, 0, pixels);
                    if (format == BlockFormat::EACRG) decodeEac(block + 8, 1, pixels);
                    break;
                case BlockFormat::ASTC4x4: decodeAstc(block, pixels); break;
                case BlockFormat::BC6H: break;
                }
                const u32 wide = min(4u, width - column * 4), high = min(4u, height - row * 4);
                for (u32 y = 0; y < high; ++y) copyMemory(out.at(column * 4, row * 4 + y), pixels[y * 4], wide * 4);
            }
        }
    }, jobs::Priority::Low, "decode blocks");
    return true;
}

} // namespace nt::asset
