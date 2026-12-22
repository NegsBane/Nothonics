#include <Nothonics/Core/TypeTraits.h>
#include <Nothonics/Math/Half.h>

#if defined(__F16C__)
    #include <immintrin.h>
#endif

// Bit-exact conversions after Fabian Giesen's float_to_half_fast3_rtne and half_to_float.
namespace nt {

u16 floatToHalf(f32 value) {
    constexpr u32 kInfinity = 255u << 23;
    constexpr u32 kHalfOverflow = (127u + 16u) << 23;               // 65536.0f: rounds to inf
    constexpr u32 kDenormMagic = ((127u - 15u) + (23u - 10u) + 1u) << 23; // 0.5f
    constexpr u32 kMinNormal = 113u << 23;                          // 2^-14, smallest normal half

    u32 bits = bitCast<u32>(value);
    const u32 sign = bits & 0x80000000u;
    bits ^= sign;

    u32 result;
    if (bits >= kHalfOverflow) {
        result = bits > kInfinity ? 0x7E00u : 0x7C00u; // NaN -> quiet NaN, else infinity
    } else if (bits < kMinNormal) {
        // Subnormal or zero: adding 0.5 lines the 10 mantissa bits up at the bottom of the float,
        // and the hardware's round-to-nearest-even does the rounding.
        const f32 aligned = bitCast<f32>(bits) + bitCast<f32>(kDenormMagic);
        result = bitCast<u32>(aligned) - kDenormMagic;
    } else {
        const u32 mantissaOdd = (bits >> 13) & 1u;
        bits += (static_cast<u32>(15 - 127) << 23) + 0xFFFu; // rebias exponent, round half down
        bits += mantissaOdd;                                 // ...and ties to even
        result = bits >> 13;
    }
    return static_cast<u16>(result | (sign >> 16));
}

f32 halfToFloat(u16 half) {
    constexpr u32 kShiftedExponent = 0x7C00u << 13;
    constexpr f32 kMagic = bitCast<f32>(113u << 23);

    u32 bits = (static_cast<u32>(half) & 0x7FFFu) << 13;
    const u32 exponent = bits & kShiftedExponent;
    bits += (127u - 15u) << 23;
    if (exponent == kShiftedExponent) {
        bits += (128u - 16u) << 23; // infinity or NaN
    } else if (exponent == 0) {
        bits += 1u << 23; // zero or subnormal: renormalize through a float subtraction
        bits = bitCast<u32>(bitCast<f32>(bits) - kMagic);
    }
    bits |= (static_cast<u32>(half) & 0x8000u) << 16;
    return bitCast<f32>(bits);
}

void floatToHalf(const f32* source, u16* destination, usize count) {
    usize i = 0;
#if defined(__F16C__)
    for (; i + 8 <= count; i += 8) {
        const __m128i packed = _mm256_cvtps_ph(_mm256_loadu_ps(source + i), _MM_FROUND_TO_NEAREST_INT);
        _mm_storeu_si128(reinterpret_cast<__m128i*>(destination + i), packed);
    }
#endif
    for (; i < count; ++i) {
        destination[i] = floatToHalf(source[i]);
    }
}

void halfToFloat(const u16* source, f32* destination, usize count) {
    usize i = 0;
#if defined(__F16C__)
    for (; i + 8 <= count; i += 8) {
        const __m128i packed = _mm_loadu_si128(reinterpret_cast<const __m128i*>(source + i));
        _mm256_storeu_ps(destination + i, _mm256_cvtph_ps(packed));
    }
#endif
    for (; i < count; ++i) {
        destination[i] = halfToFloat(source[i]);
    }
}

} // namespace nt
