#pragma once

#include <Nothonics/Core/Types.h>

namespace nt {

inline constexpr f32 kPi = 3.14159265358979323846f;
inline constexpr f32 kTwoPi = 2.0f * kPi;
inline constexpr f32 kHalfPi = 0.5f * kPi;
inline constexpr f32 kDegreesToRadians = kPi / 180.0f;
inline constexpr f32 kRadiansToDegrees = 180.0f / kPi;

template <typename T>
constexpr T min(T a, T b) {
    return b < a ? b : a;
}

template <typename T>
constexpr T max(T a, T b) {
    return a < b ? b : a;
}

template <typename T>
constexpr T clamp(T value, T low, T high) {
    return value < low ? low : (high < value ? high : value);
}

template <typename T>
constexpr T abs(T value) {
    return value < T(0) ? -value : value;
}

template <typename T>
constexpr T square(T value) {
    return value * value;
}

constexpr f32 lerp(f32 a, f32 b, f32 t) { return a + (b - a) * t; }
constexpr f64 lerp(f64 a, f64 b, f64 t) { return a + (b - a) * t; }

constexpr f32 sign(f32 value) { return value < 0.0f ? -1.0f : 1.0f; }

// These map to single instructions on every target (SSE4.1/AVX, WebAssembly).
NT_FORCEINLINE f32 sqrt(f32 value) { return __builtin_sqrtf(value); }
NT_FORCEINLINE f64 sqrt(f64 value) { return __builtin_sqrt(value); }
NT_FORCEINLINE f32 floor(f32 value) { return __builtin_floorf(value); }
NT_FORCEINLINE f64 floor(f64 value) { return __builtin_floor(value); }
NT_FORCEINLINE f32 ceil(f32 value) { return __builtin_ceilf(value); }
NT_FORCEINLINE f64 ceil(f64 value) { return __builtin_ceil(value); }

NT_FORCEINLINE f32 trunc(f32 value) { return __builtin_truncf(value); }
NT_FORCEINLINE f64 trunc(f64 value) { return __builtin_trunc(value); }
// Round to nearest, ties to even (one instruction everywhere).
NT_FORCEINLINE f32 roundEven(f32 value) { return __builtin_rintf(value); }
NT_FORCEINLINE f64 roundEven(f64 value) { return __builtin_rint(value); }

NT_FORCEINLINE bool isNan(f32 value) { return __builtin_isnan(value); }
NT_FORCEINLINE bool isNan(f64 value) { return __builtin_isnan(value); }
NT_FORCEINLINE bool isInfinite(f32 value) { return __builtin_isinf(value); }
NT_FORCEINLINE bool isInfinite(f64 value) { return __builtin_isinf(value); }
NT_FORCEINLINE bool isFinite(f32 value) { return __builtin_isfinite(value); }
NT_FORCEINLINE bool isFinite(f64 value) { return __builtin_isfinite(value); }

inline constexpr f64 kPiF64 = 3.14159265358979323846;
inline constexpr f64 kTwoPiF64 = 2.0 * kPiF64;
inline constexpr f64 kHalfPiF64 = 0.5 * kPiF64;

// Fractional part, always in [0, 1).
NT_FORCEINLINE f32 fract(f32 value) { return value - floor(value); }
// Floored modulo: the result has the sign of `divisor` (unlike C's fmod).
NT_FORCEINLINE f32 modulo(f32 value, f32 divisor) { return value - divisor * floor(value / divisor); }
constexpr f32 saturate(f32 value) { return clamp(value, 0.0f, 1.0f); }
constexpr f32 smoothstep(f32 edge0, f32 edge1, f32 x) {
    const f32 t = saturate((x - edge0) / (edge1 - edge0));
    return t * t * (3.0f - 2.0f * t);
}
// Maps x from [inLow, inHigh] to [outLow, outHigh] (no clamping).
constexpr f32 remap(f32 x, f32 inLow, f32 inHigh, f32 outLow, f32 outHigh) {
    return outLow + (x - inLow) * (outHigh - outLow) / (inHigh - inLow);
}
// Angle wrapped to [-pi, pi).
NT_FORCEINLINE f32 wrapAngle(f32 radians) { return modulo(radians + kPi, kTwoPi) - kPi; }

// Transcendental functions implemented in the engine (no C math library), so results are
// identical on every platform. Double precision, accurate to within a few ulps; trigonometric
// arguments should be below about 1e6 in magnitude for full accuracy.
f64 exp(f64 x);
f64 ln(f64 x);   // natural logarithm
f64 log2(f64 x); // exact for powers of two
f64 pow(f64 base, f64 exponent);
f64 sin(f64 x);
f64 cos(f64 x);
f64 tan(f64 x);
void sinCos(f64 x, f64& sine, f64& cosine); // one argument reduction for both
f64 asin(f64 x);
f64 acos(f64 x);
f64 atan(f64 x);
f64 atan2(f64 y, f64 x);

inline f32 exp(f32 x) { return static_cast<f32>(exp(static_cast<f64>(x))); }
inline f32 ln(f32 x) { return static_cast<f32>(ln(static_cast<f64>(x))); }
inline f32 log2(f32 x) { return static_cast<f32>(log2(static_cast<f64>(x))); }
inline f32 pow(f32 base, f32 exponent) { return static_cast<f32>(pow(static_cast<f64>(base), static_cast<f64>(exponent))); }
inline f32 sin(f32 x) { return static_cast<f32>(sin(static_cast<f64>(x))); }
inline f32 cos(f32 x) { return static_cast<f32>(cos(static_cast<f64>(x))); }
inline f32 tan(f32 x) { return static_cast<f32>(tan(static_cast<f64>(x))); }
inline void sinCos(f32 x, f32& sine, f32& cosine) {
    f64 s, c;
    sinCos(static_cast<f64>(x), s, c);
    sine = static_cast<f32>(s);
    cosine = static_cast<f32>(c);
}
inline f32 asin(f32 x) { return static_cast<f32>(asin(static_cast<f64>(x))); }
inline f32 acos(f32 x) { return static_cast<f32>(acos(static_cast<f64>(x))); }
inline f32 atan(f32 x) { return static_cast<f32>(atan(static_cast<f64>(x))); }
inline f32 atan2(f32 y, f32 x) { return static_cast<f32>(atan2(static_cast<f64>(y), static_cast<f64>(x))); }

constexpr bool approxEqual(f32 a, f32 b, f32 tolerance = 1e-5f) { return abs(a - b) <= tolerance; }

} // namespace nt
