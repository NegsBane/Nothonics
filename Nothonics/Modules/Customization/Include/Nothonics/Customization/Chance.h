#pragma once

#include <Nothonics/Core/StringView.h>

// Chance that comes out the same here and on web pages (Web/chance.ts): only whole numbers of 32 bits and the four basic
// operations, since JavaScript has no whole numbers of 64.
namespace nt::custom {

// FNV-1a, 32 bits
constexpr u32 hash32(StringView text) {
    u32 hash = 0x811C9DC5u;
    for (usize i = 0; i < text.size(); ++i) hash = (hash ^ static_cast<u8>(text[i])) * 0x01000193u;
    return hash;
}

class Chance {
public:
    // The same seed gives other numbers for each name, so that what happens to one thing does not change with the others
    explicit Chance(u32 seed, StringView name = {}) : m_state((hash32(name) ^ seed * 0x9E3779B1u) * 0x85EBCA6Bu) {}

    // 0 to just below 1 (mulberry32)
    f64 next() {
        u32 z = m_state += 0x6D2B79F5u;
        z = (z ^ z >> 15) * (z | 1u);
        z ^= z + (z ^ z >> 7) * (z | 61u);
        return static_cast<f64>(z ^ z >> 14) / 4294967296.0;
    }
    // -1 to 1, mostly near 0
    f64 bell() {
        const f64 a = next(), b = next(), c = next();
        return (a + b + c) / 1.5 - 1.0;
    }
    // 0 to count - 1
    u32 below(u32 count) { return static_cast<u32>(next() * static_cast<f64>(count)); }

private:
    u32 m_state;
};

} // namespace nt::custom
