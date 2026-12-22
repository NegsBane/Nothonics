#pragma once

#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/TypeTraits.h>

namespace nt {

// FNV-1a, 64-bit. Usable at compile time; for short keys such as names and type names.
constexpr u64 kFnv1aOffset = 14695981039346656037ull;
constexpr u64 fnv1a64(const char* data, usize length, u64 hash = kFnv1aOffset) {
    for (usize i = 0; i < length; ++i) {
        hash ^= static_cast<u8>(data[i]);
        hash *= 1099511628211ull;
    }
    return hash;
}

constexpr u64 fnv1a64(const char* text) {
    usize length = 0;
    while (text[length] != '\0') {
        ++length;
    }
    return fnv1a64(text, length);
}

// Compile-time hash of a string literal: NT_HASH("name").
consteval u64 hashLiteral(const char* text) { return fnv1a64(text); }
#define NT_HASH(literal) (::nt::hashLiteral(literal))

// Fast non-cryptographic 64-bit hash of arbitrary bytes (the xxHash64 algorithm).
u64 hash64(const void* data, usize length, u64 seed = 0);

// CRC-32 (IEEE 802.3, as used by zlib and PNG). Pass the previous result to continue a running CRC.
u32 crc32(const void* data, usize length, u32 previous = 0);

// Avalanching finalizer for 64-bit integers (SplitMix64).
constexpr u64 hashMix(u64 value) {
    value ^= value >> 30;
    value *= 0xBF58476D1CE4E5B9ull;
    value ^= value >> 27;
    value *= 0x94D049BB133111EBull;
    value ^= value >> 31;
    return value;
}

constexpr u64 hashCombine(u64 seed, u64 value) { return hashMix(seed ^ (value + 0x9E3779B97F4A7C15ull + (seed << 6) + (seed >> 2))); }

// Hash function object used by HashMap and HashSet. Specialize for your own key types.
template <typename T>
struct Hasher;

template <typename T>
    requires(kIsIntegral<T> || kIsEnum<T>)
struct Hasher<T> {
    constexpr u64 operator()(T value) const { return hashMix(static_cast<u64>(value)); }
};

template <typename T>
struct Hasher<T*> {
    u64 operator()(const T* pointer) const { return hashMix(reinterpret_cast<uptr>(pointer)); }
};

} // namespace nt
