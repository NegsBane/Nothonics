#include <Nothonics/Core/TypeTraits.h>
#include <Nothonics/Math/Scalar.h>

namespace nt {
namespace {

// ln(2) split so that k * kLn2High is exact for |k| < 2^11.
constexpr f64 kLn2High = 6.93147180369123816490e-01;
constexpr f64 kLn2Low = 1.90821492927058770002e-10;
constexpr f64 kInverseLn2 = 1.44269504088896338700e+00;
constexpr f64 kSqrt2 = 1.41421356237309504880;
constexpr u64 kMantissaMask = (u64(1) << 52) - 1;

f64 infinity() { return __builtin_inf(); }
f64 notANumber() { return __builtin_nan(""); }

// value * 2^exponent without overflow in the intermediate scale factors.
f64 scaleByPowerOf2(f64 value, int exponent) {
    while (exponent > 1023) {
        value *= 0x1p1023;
        exponent -= 1023;
    }
    while (exponent < -1022) {
        value *= 0x1p-1022;
        exponent += 1022;
    }
    return value * bitCast<f64>(static_cast<u64>(exponent + 1023) << 52);
}

// Splits a finite x > 0 into x = 2^exponent * m with m in [sqrt(1/2), sqrt(2)) and returns ln(m).
f64 reducedLog(f64 x, int& exponent) {
    exponent = 0;
    u64 bits = bitCast<u64>(x);
    if ((bits >> 52) == 0) { // subnormal: normalize first
        x *= 0x1p54;
        bits = bitCast<u64>(x);
        exponent = -54;
    }
    exponent += static_cast<int>((bits >> 52) & 0x7FF) - 1023;
    f64 m = bitCast<f64>((bits & kMantissaMask) | (u64(1023) << 52)); // [1, 2)
    if (m > kSqrt2) {
        m *= 0.5;
        ++exponent;
    }
    // ln(m) = 2 * atanh(s) with s = (m - 1) / (m + 1), |s| <= 0.1716.
    const f64 s = (m - 1.0) / (m + 1.0);
    const f64 s2 = s * s;
    f64 term = s2;
    f64 series = 0.0;
    for (int k = 1; k <= 12; ++k) {
        series += term / (2 * k + 1);
        term *= s2;
    }
    return 2.0 * s + 2.0 * s * series;
}

bool isInteger(f64 value) { return __builtin_floor(value) == value; }

// 1/n! for the Taylor kernels, computed at compile time.
struct InverseFactorials {
    f64 values[20];
    constexpr InverseFactorials() : values{} {
        values[0] = 1.0;
        for (int n = 1; n < 20; ++n) {
            values[n] = values[n - 1] / n;
        }
    }
};
constexpr InverseFactorials kInverseFactorial;

// pi/2 as the sum of four parts (fdlibm's pio2_1, pio2_2, pio2_3, pio2_3t; about 150 bits). The
// first three have 33 significant bits, so k * part is exact for |k| < 2^20 and the first
// subtractions are exact (Cody-Waite reduction). Without the extra parts, results near
// multiples of pi/2 (sin(pi), cos(pi/2)) would lose most of their significant digits.
constexpr f64 kHalfPi1 = 1.57079632673412561417e+00;
constexpr f64 kHalfPi2 = 6.07710050630396597660e-11;
constexpr f64 kHalfPi3 = 2.02226624871116645580e-21;
constexpr f64 kHalfPi3Tail = 8.47842766036889956997e-32;
constexpr f64 kTwoOverPi = 6.36619772367581382433e-01;
constexpr f64 kSqrt3 = 1.73205080756887729353;

// sin(r) and cos(r) for |r| <= pi/4 by Taylor series (errors below 1e-17).
f64 sinKernel(f64 r) {
    const f64 r2 = r * r;
    f64 sum = 0.0;
    for (int n = 17; n >= 3; n -= 2) {
        sum = (sum + ((n / 2) % 2 == 0 ? 1.0 : -1.0) * kInverseFactorial.values[n]) * r2;
    }
    return r + r * sum;
}

f64 cosKernel(f64 r) {
    const f64 r2 = r * r;
    f64 sum = 0.0;
    for (int n = 18; n >= 2; n -= 2) {
        sum = (sum + ((n / 2) % 2 == 0 ? 1.0 : -1.0) * kInverseFactorial.values[n]) * r2;
    }
    return 1.0 + sum;
}

// x = k * pi/2 + r with |r| <= pi/4; returns r and k mod 4.
f64 reduceHalfPi(f64 x, int& quadrant) {
    const f64 k = __builtin_rint(x * kTwoOverPi);
    quadrant = static_cast<int>(static_cast<i64>(k) & 3);
    return (((x - k * kHalfPi1) - k * kHalfPi2) - k * kHalfPi3) - k * kHalfPi3Tail;
}

} // namespace

f64 sin(f64 x) {
    if (!__builtin_isfinite(x)) {
        return notANumber();
    }
    int quadrant = 0;
    const f64 r = reduceHalfPi(x, quadrant);
    switch (quadrant) {
    case 0: return sinKernel(r);
    case 1: return cosKernel(r);
    case 2: return -sinKernel(r);
    default: return -cosKernel(r);
    }
}

f64 cos(f64 x) {
    if (!__builtin_isfinite(x)) {
        return notANumber();
    }
    int quadrant = 0;
    const f64 r = reduceHalfPi(x, quadrant);
    switch (quadrant) {
    case 0: return cosKernel(r);
    case 1: return -sinKernel(r);
    case 2: return -cosKernel(r);
    default: return sinKernel(r);
    }
}

void sinCos(f64 x, f64& sine, f64& cosine) {
    if (!__builtin_isfinite(x)) {
        sine = cosine = notANumber();
        return;
    }
    int quadrant = 0;
    const f64 r = reduceHalfPi(x, quadrant);
    const f64 s = sinKernel(r);
    const f64 c = cosKernel(r);
    switch (quadrant) {
    case 0: sine = s; cosine = c; break;
    case 1: sine = c; cosine = -s; break;
    case 2: sine = -s; cosine = -c; break;
    default: sine = -c; cosine = s; break;
    }
}

f64 tan(f64 x) {
    f64 s, c;
    sinCos(x, s, c);
    return s / c;
}

f64 atan(f64 x) {
    if (__builtin_isnan(x)) {
        return x;
    }
    const bool negative = x < 0.0;
    x = negative ? -x : x;
    const bool inverted = x > 1.0;
    if (inverted) {
        x = 1.0 / x;
    }
    // Beyond tan(pi/12), shift by pi/6: atan(x) = pi/6 + atan((x*sqrt3 - 1) / (sqrt3 + x)).
    f64 offset = 0.0;
    if (x > 0.26794919243112270) {
        x = (x * kSqrt3 - 1.0) / (kSqrt3 + x);
        offset = kPiF64 / 6.0;
    }
    // Series x - x^3/3 + x^5/5 - ... for |x| <= tan(pi/12).
    const f64 x2 = x * x;
    f64 sum = 0.0;
    for (int n = 27; n >= 3; n -= 2) {
        sum = (sum + ((n / 2) % 2 == 0 ? 1.0 : -1.0) / n) * x2;
    }
    f64 result = offset + x + x * sum;
    if (inverted) {
        result = kHalfPiF64 - result;
    }
    return negative ? -result : result;
}

f64 atan2(f64 y, f64 x) {
    if (__builtin_isnan(x) || __builtin_isnan(y)) {
        return notANumber();
    }
    if (x > 0.0) {
        return atan(y / x);
    }
    if (x < 0.0) {
        return y >= 0.0 ? atan(y / x) + kPiF64 : atan(y / x) - kPiF64;
    }
    if (y > 0.0) {
        return kHalfPiF64;
    }
    if (y < 0.0) {
        return -kHalfPiF64;
    }
    return 0.0;
}

f64 asin(f64 x) {
    if (x > 1.0 || x < -1.0) {
        return notANumber();
    }
    return atan2(x, __builtin_sqrt((1.0 - x) * (1.0 + x)));
}

f64 acos(f64 x) {
    if (x > 1.0 || x < -1.0) {
        return notANumber();
    }
    return atan2(__builtin_sqrt((1.0 - x) * (1.0 + x)), x);
}

f64 exp(f64 x) {
    if (__builtin_isnan(x)) {
        return x;
    }
    if (x > 709.782712893384) {
        return infinity();
    }
    if (x < -745.1332191019411) {
        return 0.0;
    }
    // x = k * ln(2) + r with |r| <= ln(2) / 2, so exp(x) = 2^k * exp(r).
    const f64 k = __builtin_floor(x * kInverseLn2 + 0.5);
    const f64 r = (x - k * kLn2High) - k * kLn2Low;
    f64 term = 1.0;
    f64 sum = 1.0;
    for (int i = 1; i <= 13; ++i) { // Taylor series; the next term is below 4e-18
        term *= r / i;
        sum += term;
    }
    return scaleByPowerOf2(sum, static_cast<int>(k));
}

f64 ln(f64 x) {
    if (__builtin_isnan(x) || x < 0.0) {
        return notANumber();
    }
    if (x == 0.0) {
        return -infinity();
    }
    if (__builtin_isinf(x)) {
        return x;
    }
    int exponent = 0;
    const f64 reduced = reducedLog(x, exponent);
    return exponent * kLn2High + (reduced + exponent * kLn2Low);
}

f64 log2(f64 x) {
    if (__builtin_isnan(x) || x < 0.0) {
        return notANumber();
    }
    if (x == 0.0) {
        return -infinity();
    }
    if (__builtin_isinf(x)) {
        return x;
    }
    int exponent = 0;
    const f64 reduced = reducedLog(x, exponent);
    return exponent + reduced * kInverseLn2;
}

f64 pow(f64 base, f64 exponent) {
    if (exponent == 0.0 || base == 1.0) {
        return 1.0;
    }
    if (__builtin_isnan(base) || __builtin_isnan(exponent)) {
        return notANumber();
    }

    const bool integerExponent = isInteger(exponent);
    if (integerExponent && __builtin_fabs(exponent) <= 64.0) {
        // Exact repeated squaring for small integer powers.
        u64 n = static_cast<u64>(__builtin_fabs(exponent));
        f64 result = 1.0;
        f64 factor = base;
        while (n != 0) {
            if (n & 1) {
                result *= factor;
            }
            factor *= factor;
            n >>= 1;
        }
        return exponent < 0.0 ? 1.0 / result : result;
    }

    if (base == 0.0) {
        return exponent > 0.0 ? 0.0 : infinity();
    }
    if (base < 0.0) {
        if (!integerExponent) {
            return notANumber();
        }
        const bool odd = !isInteger(exponent * 0.5);
        const f64 magnitude = exp(exponent * ln(-base));
        return odd ? -magnitude : magnitude;
    }
    return exp(exponent * ln(base));
}

} // namespace nt
