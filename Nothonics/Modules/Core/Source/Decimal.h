#pragma once

#include <Nothonics/Core/StringView.h>

// Exact decimal arithmetic for converting between binary floating point and decimal text.
// value = 0.d[0]d[1]...d[count-1] * 10^point. 800 digits is enough to represent any double
// exactly (the smallest subnormal has 767 significant digits).
namespace nt::detail {

struct FloatFormat {
    u32 mantissaBits;
    u32 exponentBits;
    i32 bias;
};

inline constexpr FloatFormat kFloat64Format{52, 11, -1023};
inline constexpr FloatFormat kFloat32Format{23, 8, -127};

class Decimal {
public:
    static constexpr i32 kMaxDigits = 800;

    char digits[kMaxDigits]; // '0'..'9', no leading zeros
    i32 count = 0;           // digits in use
    i32 point = 0;           // position of the decimal point
    bool negative = false;
    bool truncated = false;  // nonzero digits were dropped beyond kMaxDigits

    void assign(u64 value);

    // Multiplies by 2^bits (divides for negative bits). Exact unless digits overflow kMaxDigits.
    void shift(i32 bits);

    // Rounding to `digitCount` significant digits (round half to even on exact ties).
    void round(i32 digitCount);
    void roundUp(i32 digitCount);
    void roundDown(i32 digitCount);

    // The integer part, rounded.
    u64 roundedInteger() const;

    // Parses [+-]digits[.digits][(e|E)[+-]digits]. Returns false on any other syntax.
    bool parse(StringView text);

    // Converts to IEEE-754 bits (correctly rounded). Destroys this decimal's value.
    u64 toFloatBits(const FloatFormat& format, bool& overflow);

    // The exact decimal value of finite IEEE-754 bits (sign included).
    void assignFloatBits(u64 bits, const FloatFormat& format);

private:
    bool shouldRoundUp(i32 digitCount) const;
    void leftShift(u32 bits);
    void rightShift(u32 bits);
    void trim();
};

} // namespace nt::detail
