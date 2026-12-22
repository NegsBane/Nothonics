#pragma once

#include <Nothonics/Core/StringView.h>

// Conversions between numbers and text. Parsing accepts the whole string or fails (no partial
// matches, no surrounding spaces).
namespace nt {

// Decimal by default; base 16 also accepts an optional "0x"/"0X" prefix. A leading '+' or '-'
// is accepted for signed types. Fails on overflow.
bool parseI64(StringView text, i64& value, u32 base = 10);
bool parseU64(StringView text, u64& value, u32 base = 10);
bool parseI32(StringView text, i32& value, u32 base = 10);
bool parseU32(StringView text, u32& value, u32 base = 10);

// Correctly rounded (the nearest representable value; ties to even). Accepts decimal and
// scientific notation, plus "inf", "infinity" and "nan" in any case. Values too large for the
// type become infinity.
bool parseF64(StringView text, f64& value);
bool parseF32(StringView text, f32& value);

// Writes the shortest decimal text that parses back to exactly `value`, in the style of
// JavaScript's Number.toString: "0.1", "100", "1.5e+300", "1e-7". Non-finite values are
// written as "inf", "-inf" and "nan". Returns the length; `buffer` needs kShortestBufferSize.
inline constexpr usize kShortestBufferSize = 32;
usize printShortest(f64 value, char* buffer, usize capacity);
usize printShortest(f32 value, char* buffer, usize capacity);

} // namespace nt
