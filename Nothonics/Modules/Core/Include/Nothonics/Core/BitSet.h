#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Assert.h>

namespace nt {

namespace detail {
constexpr u32 popCount(u64 word) { return static_cast<u32>(__builtin_popcountll(word)); }
constexpr u32 lowestBit(u64 word) { return static_cast<u32>(__builtin_ctzll(word)); }
} // namespace detail

// A fixed-size set of Bits bits, stored inline.
template <u32 Bits>
class BitSet {
    static_assert(Bits > 0, "BitSet must have at least one bit");

public:
    static constexpr u32 kNone = kMaxU32;

    constexpr BitSet() = default;

    static constexpr u32 size() { return Bits; }

    constexpr bool test(u32 bit) const {
        NT_ASSERT(bit < Bits, "BitSet index out of range");
        return (m_words[bit / 64] >> (bit % 64)) & 1;
    }
    constexpr void set(u32 bit) {
        NT_ASSERT(bit < Bits, "BitSet index out of range");
        m_words[bit / 64] |= u64(1) << (bit % 64);
    }
    constexpr void set(u32 bit, bool value) { value ? set(bit) : reset(bit); }
    constexpr void reset(u32 bit) {
        NT_ASSERT(bit < Bits, "BitSet index out of range");
        m_words[bit / 64] &= ~(u64(1) << (bit % 64));
    }
    constexpr void flip(u32 bit) {
        NT_ASSERT(bit < Bits, "BitSet index out of range");
        m_words[bit / 64] ^= u64(1) << (bit % 64);
    }

    constexpr void setAll() {
        for (u64& word : m_words) {
            word = ~u64(0);
        }
        clearUnusedBits();
    }
    constexpr void resetAll() {
        for (u64& word : m_words) {
            word = 0;
        }
    }

    constexpr u32 count() const {
        u32 total = 0;
        for (u64 word : m_words) {
            total += detail::popCount(word);
        }
        return total;
    }
    constexpr bool any() const {
        for (u64 word : m_words) {
            if (word) {
                return true;
            }
        }
        return false;
    }
    constexpr bool none() const { return !any(); }
    constexpr bool all() const { return count() == Bits; }

    // Index of the first set bit at or after `from`, or kNone.
    constexpr u32 findNext(u32 from = 0) const {
        for (u32 w = from / 64; w < kWords && from < Bits; ++w) {
            u64 word = m_words[w];
            if (w == from / 64) {
                word &= ~u64(0) << (from % 64);
            }
            if (word) {
                return w * 64 + detail::lowestBit(word);
            }
        }
        return kNone;
    }

    constexpr BitSet operator&(const BitSet& other) const { return combine(other, [](u64 a, u64 b) { return a & b; }); }
    constexpr BitSet operator|(const BitSet& other) const { return combine(other, [](u64 a, u64 b) { return a | b; }); }
    constexpr BitSet operator^(const BitSet& other) const { return combine(other, [](u64 a, u64 b) { return a ^ b; }); }
    constexpr BitSet operator~() const {
        BitSet result;
        for (u32 i = 0; i < kWords; ++i) {
            result.m_words[i] = ~m_words[i];
        }
        result.clearUnusedBits();
        return result;
    }
    constexpr bool operator==(const BitSet& other) const {
        for (u32 i = 0; i < kWords; ++i) {
            if (m_words[i] != other.m_words[i]) {
                return false;
            }
        }
        return true;
    }

private:
    static constexpr u32 kWords = (Bits + 63) / 64;

    template <typename Op>
    constexpr BitSet combine(const BitSet& other, Op op) const {
        BitSet result;
        for (u32 i = 0; i < kWords; ++i) {
            result.m_words[i] = op(m_words[i], other.m_words[i]);
        }
        return result;
    }

    constexpr void clearUnusedBits() {
        if constexpr (Bits % 64 != 0) {
            m_words[kWords - 1] &= (u64(1) << (Bits % 64)) - 1;
        }
    }

    u64 m_words[kWords] = {};
};

// A growable set of bits, stored in an Array of 64-bit words.
class DynamicBitSet {
public:
    static constexpr u32 kNone = kMaxU32;

    DynamicBitSet() : DynamicBitSet(heapAllocator()) {}
    explicit DynamicBitSet(Allocator& allocator) : m_words(allocator) {}

    u32 size() const { return m_bits; }

    // New bits are cleared.
    void resize(u32 bits) {
        m_words.resize((bits + 63) / 64);
        m_bits = bits;
        clearUnusedBits();
    }

    bool test(u32 bit) const {
        NT_ASSERT(bit < m_bits, "DynamicBitSet index out of range");
        return (m_words[bit / 64] >> (bit % 64)) & 1;
    }
    void set(u32 bit) {
        NT_ASSERT(bit < m_bits, "DynamicBitSet index out of range");
        m_words[bit / 64] |= u64(1) << (bit % 64);
    }
    void set(u32 bit, bool value) { value ? set(bit) : reset(bit); }
    void reset(u32 bit) {
        NT_ASSERT(bit < m_bits, "DynamicBitSet index out of range");
        m_words[bit / 64] &= ~(u64(1) << (bit % 64));
    }

    void setAll() {
        for (u64& word : m_words) {
            word = ~u64(0);
        }
        clearUnusedBits();
    }
    void resetAll() {
        for (u64& word : m_words) {
            word = 0;
        }
    }

    u32 count() const {
        u32 total = 0;
        for (u64 word : m_words) {
            total += detail::popCount(word);
        }
        return total;
    }
    bool any() const { return count() != 0; }

    u32 findNext(u32 from = 0) const {
        for (u32 w = from / 64; w < m_words.size() && from < m_bits; ++w) {
            u64 word = m_words[w];
            if (w == from / 64) {
                word &= ~u64(0) << (from % 64);
            }
            if (word) {
                return w * 64 + detail::lowestBit(word);
            }
        }
        return kNone;
    }

private:
    void clearUnusedBits() {
        if (m_bits % 64 != 0) {
            m_words.back() &= (u64(1) << (m_bits % 64)) - 1;
        }
    }

    Array<u64> m_words;
    u32 m_bits = 0;
};

} // namespace nt
