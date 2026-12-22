#include <Nothonics/Core/Hash.h>

namespace nt {
namespace {

constexpr u64 kPrime1 = 11400714785074694791ull;
constexpr u64 kPrime2 = 14029467366897019727ull;
constexpr u64 kPrime3 = 1609587929392839161ull;
constexpr u64 kPrime4 = 9650029242287828579ull;
constexpr u64 kPrime5 = 2870177450012600261ull;

constexpr u64 rotateLeft(u64 value, int bits) { return (value << bits) | (value >> (64 - bits)); }

u64 read64(const u8* p) {
    u64 value;
    copyMemory(&value, p, sizeof(value));
    return value;
}

u32 read32(const u8* p) {
    u32 value;
    copyMemory(&value, p, sizeof(value));
    return value;
}

constexpr u64 round(u64 accumulator, u64 input) {
    accumulator += input * kPrime2;
    accumulator = rotateLeft(accumulator, 31);
    return accumulator * kPrime1;
}

constexpr u64 mergeRound(u64 accumulator, u64 value) {
    accumulator ^= round(0, value);
    return accumulator * kPrime1 + kPrime4;
}

struct Crc32Table {
    u32 entries[256];
    constexpr Crc32Table() : entries{} {
        for (u32 i = 0; i < 256; ++i) {
            u32 c = i;
            for (int k = 0; k < 8; ++k) {
                c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            }
            entries[i] = c;
        }
    }
};

constexpr Crc32Table kCrc32Table;

} // namespace

u64 hash64(const void* data, usize length, u64 seed) {
    const u8* p = static_cast<const u8*>(data);
    const u8* const end = p + length;
    u64 hash;

    if (length >= 32) {
        u64 v1 = seed + kPrime1 + kPrime2;
        u64 v2 = seed + kPrime2;
        u64 v3 = seed;
        u64 v4 = seed - kPrime1;
        const u8* const limit = end - 32;
        do {
            v1 = round(v1, read64(p));
            v2 = round(v2, read64(p + 8));
            v3 = round(v3, read64(p + 16));
            v4 = round(v4, read64(p + 24));
            p += 32;
        } while (p <= limit);
        hash = rotateLeft(v1, 1) + rotateLeft(v2, 7) + rotateLeft(v3, 12) + rotateLeft(v4, 18);
        hash = mergeRound(hash, v1);
        hash = mergeRound(hash, v2);
        hash = mergeRound(hash, v3);
        hash = mergeRound(hash, v4);
    } else {
        hash = seed + kPrime5;
    }

    hash += static_cast<u64>(length);

    while (end - p >= 8) {
        hash ^= round(0, read64(p));
        hash = rotateLeft(hash, 27) * kPrime1 + kPrime4;
        p += 8;
    }
    if (end - p >= 4) {
        hash ^= static_cast<u64>(read32(p)) * kPrime1;
        hash = rotateLeft(hash, 23) * kPrime2 + kPrime3;
        p += 4;
    }
    while (p < end) {
        hash ^= static_cast<u64>(*p) * kPrime5;
        hash = rotateLeft(hash, 11) * kPrime1;
        ++p;
    }

    hash ^= hash >> 33;
    hash *= kPrime2;
    hash ^= hash >> 29;
    hash *= kPrime3;
    hash ^= hash >> 32;
    return hash;
}

u32 crc32(const void* data, usize length, u32 previous) {
    const u8* p = static_cast<const u8*>(data);
    u32 crc = ~previous;
    for (usize i = 0; i < length; ++i) {
        crc = kCrc32Table.entries[(crc ^ p[i]) & 0xFF] ^ (crc >> 8);
    }
    return ~crc;
}

} // namespace nt
