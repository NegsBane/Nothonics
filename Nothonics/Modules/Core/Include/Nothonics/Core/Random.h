#pragma once

#include <Nothonics/Core/Types.h>

// Small, fast, high-quality pseudo-random generators. Not for cryptography.
namespace nt {

// Shared helpers built on nextU32() / nextU64().
template <typename Derived>
class RandomBase {
public:
    // Uniform in [0, bound) without modulo bias (Lemire's method).
    u32 nextBelow(u32 bound) {
        u64 product = static_cast<u64>(self().nextU32()) * bound;
        u32 low = static_cast<u32>(product);
        if (low < bound) {
            const u32 threshold = (0u - bound) % bound;
            while (low < threshold) {
                product = static_cast<u64>(self().nextU32()) * bound;
                low = static_cast<u32>(product);
            }
        }
        return static_cast<u32>(product >> 32);
    }

    // Uniform in [low, high], inclusive.
    i32 nextInt(i32 low, i32 high) {
        const u32 span = static_cast<u32>(static_cast<i64>(high) - static_cast<i64>(low)) + 1;
        return span == 0 ? static_cast<i32>(self().nextU32()) : low + static_cast<i32>(nextBelow(span));
    }

    // Uniform in [0, 1).
    f32 nextFloat() { return static_cast<f32>(self().nextU32() >> 8) * 0x1p-24f; }
    f64 nextDouble() { return static_cast<f64>(self().nextU64() >> 11) * 0x1p-53; }

    // Uniform in [low, high).
    f32 nextFloat(f32 low, f32 high) { return low + (high - low) * nextFloat(); }
    f64 nextDouble(f64 low, f64 high) { return low + (high - low) * nextDouble(); }

    bool nextBool() { return (self().nextU32() >> 31) != 0; }

private:
    Derived& self() { return static_cast<Derived&>(*this); }
};

// SplitMix64: a 64-bit generator mostly used to expand one seed into others.
class SplitMix64 : public RandomBase<SplitMix64> {
public:
    explicit constexpr SplitMix64(u64 seed = 0) : m_state(seed) {}

    constexpr u64 nextU64() {
        u64 z = (m_state += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    constexpr u32 nextU32() { return static_cast<u32>(nextU64() >> 32); }

private:
    u64 m_state;
};

// PCG32 (PCG-XSH-RR, O'Neill 2014): 64-bit state, 32-bit output, selectable stream. After the
// library of the PCG project, MIT License: see THIRD_PARTY_NOTICES.txt.
class Pcg32 : public RandomBase<Pcg32> {
public:
    explicit constexpr Pcg32(u64 seed = 0x853C49E6748FEA9Bull, u64 stream = 0xDA3E39CB94B95BDBull)
        : m_increment((stream << 1) | 1) {
        nextU32();
        m_state += seed;
        nextU32();
    }

    constexpr u32 nextU32() {
        const u64 old = m_state;
        m_state = old * 6364136223846793005ull + m_increment;
        const u32 xorShifted = static_cast<u32>(((old >> 18) ^ old) >> 27);
        const u32 rotation = static_cast<u32>(old >> 59);
        return (xorShifted >> rotation) | (xorShifted << ((0u - rotation) & 31));
    }
    constexpr u64 nextU64() { return (static_cast<u64>(nextU32()) << 32) | nextU32(); }

private:
    u64 m_state = 0;
    u64 m_increment;
};

// xoshiro256** (Blackman & Vigna 2018): 256-bit state, 64-bit output. The default generator.
class Xoshiro256 : public RandomBase<Xoshiro256> {
public:
    explicit constexpr Xoshiro256(u64 seed = 0x2545F4914F6CDD1Dull) {
        SplitMix64 expander(seed);
        for (u64& word : m_state) {
            word = expander.nextU64();
        }
    }

    constexpr u64 nextU64() {
        const u64 result = rotateLeft(m_state[1] * 5, 7) * 9;
        const u64 t = m_state[1] << 17;
        m_state[2] ^= m_state[0];
        m_state[3] ^= m_state[1];
        m_state[1] ^= m_state[2];
        m_state[0] ^= m_state[3];
        m_state[2] ^= t;
        m_state[3] = rotateLeft(m_state[3], 45);
        return result;
    }
    constexpr u32 nextU32() { return static_cast<u32>(nextU64() >> 32); }

private:
    static constexpr u64 rotateLeft(u64 x, int k) { return (x << k) | (x >> (64 - k)); }

    u64 m_state[4] = {};
};

using Random = Xoshiro256;

} // namespace nt
