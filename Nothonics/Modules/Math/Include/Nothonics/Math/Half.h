#pragma once

#include <Nothonics/Core/Types.h>

// IEEE 754 binary16 ("half") conversion. float -> half rounds to nearest even, keeps signed zero,
// produces subnormals, overflows to infinity and maps any NaN to a quiet NaN.
namespace nt {

u16 floatToHalf(f32 value);
f32 halfToFloat(u16 bits);

// Bulk conversion (uses the F16C instructions where available).
void floatToHalf(const f32* source, u16* destination, usize count);
void halfToFloat(const u16* source, f32* destination, usize count);

struct Half {
    u16 bits = 0;

    constexpr Half() = default;
    explicit Half(f32 value) : bits(floatToHalf(value)) {}
    static constexpr Half fromBits(u16 bits) {
        Half h;
        h.bits = bits;
        return h;
    }

    explicit operator f32() const { return halfToFloat(bits); }
    constexpr bool operator==(const Half&) const = default; // bitwise: +0 != -0, NaN == same NaN
};

} // namespace nt
