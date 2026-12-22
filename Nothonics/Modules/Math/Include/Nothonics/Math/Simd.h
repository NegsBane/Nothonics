#pragma once

#include <Nothonics/Math/SimdPair.h>
#include <Nothonics/Math/SimdScalar.h>

// Portable SIMD: 4-wide float and int vectors, 8-wide float vectors and lane masks.
//
//   nt::simd::f32x4 a = f32x4::load(p), b = f32x4::splat(2.0f);
//   f32x4 c = madd(a, b, a);             // a * b + a
//   mask4 m = cmpLt(c, f32x4::zero());
//   c = select(m, -c, c);                // abs
//
// Backends: SSE4.2/AVX2 (x64), SIMD128 (WebAssembly), and the scalar fallback
// in nt::simdscalar (also used when NT_SIMD_FORCE_SCALAR is defined). Results match across
// backends except where noted (madd may be fused; min/max with NaN inputs is unspecified).
// load/store need 16-byte alignment (32 for f32x8); the Unaligned variants do not.

#if defined(NT_SIMD_FORCE_SCALAR)
    #define NT_SIMD_SCALAR 1
#elif NT_ARCH_X64
    #define NT_SIMD_SSE 1
    #include <immintrin.h>
#elif (NT_ARCH_WASM32 || NT_ARCH_WASM64) && defined(__wasm_simd128__)
    #define NT_SIMD_WASM 1
    #include <wasm_simd128.h>
#else
    #define NT_SIMD_SCALAR 1
#endif

#ifndef NT_SIMD_SSE
    #define NT_SIMD_SSE 0
#endif
#ifndef NT_SIMD_WASM
    #define NT_SIMD_WASM 0
#endif
#ifndef NT_SIMD_SCALAR
    #define NT_SIMD_SCALAR 0
#endif
#if NT_SIMD_SSE && defined(__AVX2__)
    #define NT_SIMD_AVX 1
#else
    #define NT_SIMD_AVX 0
#endif

#if NT_SIMD_SCALAR

namespace nt {
namespace simd = simdscalar;
}

#else

namespace nt::simd {

// --- Native register types ----------------------------------------------------------------------
    #if NT_SIMD_SSE
using NativeF4 = __m128;
using NativeI4 = __m128i;
using NativeM4 = __m128;
    #else
using NativeF4 = v128_t;
using NativeI4 = v128_t;
using NativeM4 = v128_t;
    #endif

struct mask4 {
    NativeM4 v;
};

struct f32x4 {
    NativeF4 v;

    static f32x4 zero();
    static f32x4 splat(f32 value);
    static f32x4 set(f32 x, f32 y, f32 z, f32 w);
    static f32x4 load(const f32* p);
    static f32x4 loadUnaligned(const f32* p);
    void store(f32* p) const;
    void storeUnaligned(f32* p) const;
    f32 get(u32 i) const {
        alignas(16) f32 lanes[4];
        store(lanes);
        return lanes[i];
    }
};

struct i32x4 {
    NativeI4 v;

    static i32x4 zero();
    static i32x4 splat(i32 value);
    static i32x4 set(i32 x, i32 y, i32 z, i32 w);
    static i32x4 load(const i32* p);
    void store(i32* p) const;
    i32 get(u32 i) const {
        alignas(16) i32 lanes[4];
        store(lanes);
        return lanes[i];
    }
};

    #if NT_SIMD_SSE
// --- SSE4.2 / AVX2 ------------------------------------------------------------------------------
NT_FORCEINLINE f32x4 f32x4::zero() { return {_mm_setzero_ps()}; }
NT_FORCEINLINE f32x4 f32x4::splat(f32 value) { return {_mm_set1_ps(value)}; }
NT_FORCEINLINE f32x4 f32x4::set(f32 x, f32 y, f32 z, f32 w) { return {_mm_setr_ps(x, y, z, w)}; }
NT_FORCEINLINE f32x4 f32x4::load(const f32* p) { return {_mm_load_ps(p)}; }
NT_FORCEINLINE f32x4 f32x4::loadUnaligned(const f32* p) { return {_mm_loadu_ps(p)}; }
NT_FORCEINLINE void f32x4::store(f32* p) const { _mm_store_ps(p, v); }
NT_FORCEINLINE void f32x4::storeUnaligned(f32* p) const { _mm_storeu_ps(p, v); }
NT_FORCEINLINE i32x4 i32x4::zero() { return {_mm_setzero_si128()}; }
NT_FORCEINLINE i32x4 i32x4::splat(i32 value) { return {_mm_set1_epi32(value)}; }
NT_FORCEINLINE i32x4 i32x4::set(i32 x, i32 y, i32 z, i32 w) { return {_mm_setr_epi32(x, y, z, w)}; }
NT_FORCEINLINE i32x4 i32x4::load(const i32* p) { return {_mm_load_si128(reinterpret_cast<const __m128i*>(p))}; }
NT_FORCEINLINE void i32x4::store(i32* p) const { _mm_store_si128(reinterpret_cast<__m128i*>(p), v); }

NT_FORCEINLINE f32x4 operator+(f32x4 a, f32x4 b) { return {_mm_add_ps(a.v, b.v)}; }
NT_FORCEINLINE f32x4 operator-(f32x4 a, f32x4 b) { return {_mm_sub_ps(a.v, b.v)}; }
NT_FORCEINLINE f32x4 operator*(f32x4 a, f32x4 b) { return {_mm_mul_ps(a.v, b.v)}; }
NT_FORCEINLINE f32x4 operator/(f32x4 a, f32x4 b) { return {_mm_div_ps(a.v, b.v)}; }
NT_FORCEINLINE f32x4 operator-(f32x4 a) { return {_mm_xor_ps(a.v, _mm_set1_ps(-0.0f))}; }
        #if defined(__FMA__)
NT_FORCEINLINE f32x4 madd(f32x4 a, f32x4 b, f32x4 c) { return {_mm_fmadd_ps(a.v, b.v, c.v)}; }
        #else
NT_FORCEINLINE f32x4 madd(f32x4 a, f32x4 b, f32x4 c) { return {_mm_add_ps(_mm_mul_ps(a.v, b.v), c.v)}; }
        #endif
NT_FORCEINLINE f32x4 min(f32x4 a, f32x4 b) { return {_mm_min_ps(a.v, b.v)}; }
NT_FORCEINLINE f32x4 max(f32x4 a, f32x4 b) { return {_mm_max_ps(a.v, b.v)}; }
NT_FORCEINLINE f32x4 abs(f32x4 a) { return {_mm_andnot_ps(_mm_set1_ps(-0.0f), a.v)}; }
NT_FORCEINLINE f32x4 sqrt(f32x4 a) { return {_mm_sqrt_ps(a.v)}; }
NT_FORCEINLINE f32x4 floor(f32x4 a) { return {_mm_floor_ps(a.v)}; }
NT_FORCEINLINE f32x4 ceil(f32x4 a) { return {_mm_ceil_ps(a.v)}; }
NT_FORCEINLINE f32x4 roundEven(f32x4 a) { return {_mm_round_ps(a.v, _MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC)}; }
NT_FORCEINLINE f32 sum(f32x4 a) {
    const __m128 pairs = _mm_add_ps(a.v, _mm_movehl_ps(a.v, a.v)); // (0+2, 1+3, ...)
    return _mm_cvtss_f32(_mm_add_ss(pairs, _mm_shuffle_ps(pairs, pairs, 1)));
}
NT_FORCEINLINE f32 dot(f32x4 a, f32x4 b) { return sum(a * b); }

NT_FORCEINLINE mask4 cmpEq(f32x4 a, f32x4 b) { return {_mm_cmpeq_ps(a.v, b.v)}; }
NT_FORCEINLINE mask4 cmpLt(f32x4 a, f32x4 b) { return {_mm_cmplt_ps(a.v, b.v)}; }
NT_FORCEINLINE mask4 cmpLe(f32x4 a, f32x4 b) { return {_mm_cmple_ps(a.v, b.v)}; }
NT_FORCEINLINE mask4 cmpGt(f32x4 a, f32x4 b) { return {_mm_cmpgt_ps(a.v, b.v)}; }
NT_FORCEINLINE mask4 cmpGe(f32x4 a, f32x4 b) { return {_mm_cmpge_ps(a.v, b.v)}; }
NT_FORCEINLINE mask4 cmpEq(i32x4 a, i32x4 b) { return {_mm_castsi128_ps(_mm_cmpeq_epi32(a.v, b.v))}; }
NT_FORCEINLINE mask4 cmpLt(i32x4 a, i32x4 b) { return {_mm_castsi128_ps(_mm_cmplt_epi32(a.v, b.v))}; }
NT_FORCEINLINE mask4 cmpGt(i32x4 a, i32x4 b) { return {_mm_castsi128_ps(_mm_cmpgt_epi32(a.v, b.v))}; }
NT_FORCEINLINE mask4 cmpLe(i32x4 a, i32x4 b) { return {_mm_castsi128_ps(_mm_xor_si128(_mm_cmpgt_epi32(a.v, b.v), _mm_set1_epi32(-1)))}; }
NT_FORCEINLINE mask4 cmpGe(i32x4 a, i32x4 b) { return {_mm_castsi128_ps(_mm_xor_si128(_mm_cmplt_epi32(a.v, b.v), _mm_set1_epi32(-1)))}; }

NT_FORCEINLINE f32x4 select(mask4 m, f32x4 a, f32x4 b) { return {_mm_blendv_ps(b.v, a.v, m.v)}; }
NT_FORCEINLINE i32x4 select(mask4 m, i32x4 a, i32x4 b) {
    return {_mm_castps_si128(_mm_blendv_ps(_mm_castsi128_ps(b.v), _mm_castsi128_ps(a.v), m.v))};
}
NT_FORCEINLINE mask4 operator&(mask4 a, mask4 b) { return {_mm_and_ps(a.v, b.v)}; }
NT_FORCEINLINE mask4 operator|(mask4 a, mask4 b) { return {_mm_or_ps(a.v, b.v)}; }
NT_FORCEINLINE mask4 operator~(mask4 a) { return {_mm_xor_ps(a.v, _mm_castsi128_ps(_mm_set1_epi32(-1)))}; }
NT_FORCEINLINE u32 bitmask(mask4 m) { return static_cast<u32>(_mm_movemask_ps(m.v)); }

template <u32 A, u32 B, u32 C, u32 D>
NT_FORCEINLINE f32x4 shuffle(f32x4 a) {
    return {_mm_shuffle_ps(a.v, a.v, static_cast<int>(A | (B << 2) | (C << 4) | (D << 6)))};
}

NT_FORCEINLINE i32x4 operator+(i32x4 a, i32x4 b) { return {_mm_add_epi32(a.v, b.v)}; }
NT_FORCEINLINE i32x4 operator-(i32x4 a, i32x4 b) { return {_mm_sub_epi32(a.v, b.v)}; }
NT_FORCEINLINE i32x4 operator*(i32x4 a, i32x4 b) { return {_mm_mullo_epi32(a.v, b.v)}; }
NT_FORCEINLINE i32x4 operator&(i32x4 a, i32x4 b) { return {_mm_and_si128(a.v, b.v)}; }
NT_FORCEINLINE i32x4 operator|(i32x4 a, i32x4 b) { return {_mm_or_si128(a.v, b.v)}; }
NT_FORCEINLINE i32x4 operator^(i32x4 a, i32x4 b) { return {_mm_xor_si128(a.v, b.v)}; }
NT_FORCEINLINE i32x4 min(i32x4 a, i32x4 b) { return {_mm_min_epi32(a.v, b.v)}; }
NT_FORCEINLINE i32x4 max(i32x4 a, i32x4 b) { return {_mm_max_epi32(a.v, b.v)}; }
template <int N>
NT_FORCEINLINE i32x4 shiftLeft(i32x4 a) { return {_mm_slli_epi32(a.v, N)}; }
template <int N>
NT_FORCEINLINE i32x4 shiftRightArithmetic(i32x4 a) { return {_mm_srai_epi32(a.v, N)}; }
template <int N>
NT_FORCEINLINE i32x4 shiftRightLogical(i32x4 a) { return {_mm_srli_epi32(a.v, N)}; }

NT_FORCEINLINE i32x4 convertToInt(f32x4 a) { return {_mm_cvttps_epi32(a.v)}; }
NT_FORCEINLINE f32x4 convertToFloat(i32x4 a) { return {_mm_cvtepi32_ps(a.v)}; }
NT_FORCEINLINE i32x4 bitcastToInt(f32x4 a) { return {_mm_castps_si128(a.v)}; }
NT_FORCEINLINE f32x4 bitcastToFloat(i32x4 a) { return {_mm_castsi128_ps(a.v)}; }

    #else
// --- WebAssembly SIMD128 ------------------------------------------------------------------------
NT_FORCEINLINE f32x4 f32x4::zero() { return {wasm_f32x4_splat(0.0f)}; }
NT_FORCEINLINE f32x4 f32x4::splat(f32 value) { return {wasm_f32x4_splat(value)}; }
NT_FORCEINLINE f32x4 f32x4::set(f32 x, f32 y, f32 z, f32 w) { return {wasm_f32x4_make(x, y, z, w)}; }
NT_FORCEINLINE f32x4 f32x4::load(const f32* p) { return {wasm_v128_load(p)}; }
NT_FORCEINLINE f32x4 f32x4::loadUnaligned(const f32* p) { return {wasm_v128_load(p)}; }
NT_FORCEINLINE void f32x4::store(f32* p) const { wasm_v128_store(p, v); }
NT_FORCEINLINE void f32x4::storeUnaligned(f32* p) const { wasm_v128_store(p, v); }
NT_FORCEINLINE i32x4 i32x4::zero() { return {wasm_i32x4_splat(0)}; }
NT_FORCEINLINE i32x4 i32x4::splat(i32 value) { return {wasm_i32x4_splat(value)}; }
NT_FORCEINLINE i32x4 i32x4::set(i32 x, i32 y, i32 z, i32 w) { return {wasm_i32x4_make(x, y, z, w)}; }
NT_FORCEINLINE i32x4 i32x4::load(const i32* p) { return {wasm_v128_load(p)}; }
NT_FORCEINLINE void i32x4::store(i32* p) const { wasm_v128_store(p, v); }

NT_FORCEINLINE f32x4 operator+(f32x4 a, f32x4 b) { return {wasm_f32x4_add(a.v, b.v)}; }
NT_FORCEINLINE f32x4 operator-(f32x4 a, f32x4 b) { return {wasm_f32x4_sub(a.v, b.v)}; }
NT_FORCEINLINE f32x4 operator*(f32x4 a, f32x4 b) { return {wasm_f32x4_mul(a.v, b.v)}; }
NT_FORCEINLINE f32x4 operator/(f32x4 a, f32x4 b) { return {wasm_f32x4_div(a.v, b.v)}; }
NT_FORCEINLINE f32x4 operator-(f32x4 a) { return {wasm_f32x4_neg(a.v)}; }
NT_FORCEINLINE f32x4 madd(f32x4 a, f32x4 b, f32x4 c) { return {wasm_f32x4_add(wasm_f32x4_mul(a.v, b.v), c.v)}; }
NT_FORCEINLINE f32x4 min(f32x4 a, f32x4 b) { return {wasm_f32x4_pmin(a.v, b.v)}; }
NT_FORCEINLINE f32x4 max(f32x4 a, f32x4 b) { return {wasm_f32x4_pmax(a.v, b.v)}; }
NT_FORCEINLINE f32x4 abs(f32x4 a) { return {wasm_f32x4_abs(a.v)}; }
NT_FORCEINLINE f32x4 sqrt(f32x4 a) { return {wasm_f32x4_sqrt(a.v)}; }
NT_FORCEINLINE f32x4 floor(f32x4 a) { return {wasm_f32x4_floor(a.v)}; }
NT_FORCEINLINE f32x4 ceil(f32x4 a) { return {wasm_f32x4_ceil(a.v)}; }
NT_FORCEINLINE f32x4 roundEven(f32x4 a) { return {wasm_f32x4_nearest(a.v)}; }
NT_FORCEINLINE f32 sum(f32x4 a) {
    return (wasm_f32x4_extract_lane(a.v, 0) + wasm_f32x4_extract_lane(a.v, 1)) +
           (wasm_f32x4_extract_lane(a.v, 2) + wasm_f32x4_extract_lane(a.v, 3));
}
NT_FORCEINLINE f32 dot(f32x4 a, f32x4 b) { return sum(a * b); }

NT_FORCEINLINE mask4 cmpEq(f32x4 a, f32x4 b) { return {wasm_f32x4_eq(a.v, b.v)}; }
NT_FORCEINLINE mask4 cmpLt(f32x4 a, f32x4 b) { return {wasm_f32x4_lt(a.v, b.v)}; }
NT_FORCEINLINE mask4 cmpLe(f32x4 a, f32x4 b) { return {wasm_f32x4_le(a.v, b.v)}; }
NT_FORCEINLINE mask4 cmpGt(f32x4 a, f32x4 b) { return {wasm_f32x4_gt(a.v, b.v)}; }
NT_FORCEINLINE mask4 cmpGe(f32x4 a, f32x4 b) { return {wasm_f32x4_ge(a.v, b.v)}; }
NT_FORCEINLINE mask4 cmpEq(i32x4 a, i32x4 b) { return {wasm_i32x4_eq(a.v, b.v)}; }
NT_FORCEINLINE mask4 cmpLt(i32x4 a, i32x4 b) { return {wasm_i32x4_lt(a.v, b.v)}; }
NT_FORCEINLINE mask4 cmpLe(i32x4 a, i32x4 b) { return {wasm_i32x4_le(a.v, b.v)}; }
NT_FORCEINLINE mask4 cmpGt(i32x4 a, i32x4 b) { return {wasm_i32x4_gt(a.v, b.v)}; }
NT_FORCEINLINE mask4 cmpGe(i32x4 a, i32x4 b) { return {wasm_i32x4_ge(a.v, b.v)}; }

NT_FORCEINLINE f32x4 select(mask4 m, f32x4 a, f32x4 b) { return {wasm_v128_bitselect(a.v, b.v, m.v)}; }
NT_FORCEINLINE i32x4 select(mask4 m, i32x4 a, i32x4 b) { return {wasm_v128_bitselect(a.v, b.v, m.v)}; }
NT_FORCEINLINE mask4 operator&(mask4 a, mask4 b) { return {wasm_v128_and(a.v, b.v)}; }
NT_FORCEINLINE mask4 operator|(mask4 a, mask4 b) { return {wasm_v128_or(a.v, b.v)}; }
NT_FORCEINLINE mask4 operator~(mask4 a) { return {wasm_v128_not(a.v)}; }
NT_FORCEINLINE u32 bitmask(mask4 m) { return static_cast<u32>(wasm_i32x4_bitmask(m.v)); }

template <u32 A, u32 B, u32 C, u32 D>
NT_FORCEINLINE f32x4 shuffle(f32x4 a) {
    return {wasm_i32x4_shuffle(a.v, a.v, A, B, C, D)};
}

NT_FORCEINLINE i32x4 operator+(i32x4 a, i32x4 b) { return {wasm_i32x4_add(a.v, b.v)}; }
NT_FORCEINLINE i32x4 operator-(i32x4 a, i32x4 b) { return {wasm_i32x4_sub(a.v, b.v)}; }
NT_FORCEINLINE i32x4 operator*(i32x4 a, i32x4 b) { return {wasm_i32x4_mul(a.v, b.v)}; }
NT_FORCEINLINE i32x4 operator&(i32x4 a, i32x4 b) { return {wasm_v128_and(a.v, b.v)}; }
NT_FORCEINLINE i32x4 operator|(i32x4 a, i32x4 b) { return {wasm_v128_or(a.v, b.v)}; }
NT_FORCEINLINE i32x4 operator^(i32x4 a, i32x4 b) { return {wasm_v128_xor(a.v, b.v)}; }
NT_FORCEINLINE i32x4 min(i32x4 a, i32x4 b) { return {wasm_i32x4_min(a.v, b.v)}; }
NT_FORCEINLINE i32x4 max(i32x4 a, i32x4 b) { return {wasm_i32x4_max(a.v, b.v)}; }
template <int N>
NT_FORCEINLINE i32x4 shiftLeft(i32x4 a) { return {wasm_i32x4_shl(a.v, N)}; }
template <int N>
NT_FORCEINLINE i32x4 shiftRightArithmetic(i32x4 a) { return {wasm_i32x4_shr(a.v, N)}; }
template <int N>
NT_FORCEINLINE i32x4 shiftRightLogical(i32x4 a) { return {wasm_u32x4_shr(a.v, N)}; }

NT_FORCEINLINE i32x4 convertToInt(f32x4 a) { return {wasm_i32x4_trunc_sat_f32x4(a.v)}; }
NT_FORCEINLINE f32x4 convertToFloat(i32x4 a) { return {wasm_f32x4_convert_i32x4(a.v)}; }
NT_FORCEINLINE i32x4 bitcastToInt(f32x4 a) { return {a.v}; }
NT_FORCEINLINE f32x4 bitcastToFloat(i32x4 a) { return {a.v}; }
    #endif

NT_FORCEINLINE bool any(mask4 m) { return bitmask(m) != 0; }
NT_FORCEINLINE bool all(mask4 m) { return bitmask(m) == 0xF; }

// --- 8-wide -------------------------------------------------------------------------------------
    #if NT_SIMD_AVX
struct mask8 {
    __m256 v;
};

struct f32x8 {
    __m256 v;

    static f32x8 zero() { return {_mm256_setzero_ps()}; }
    static f32x8 splat(f32 value) { return {_mm256_set1_ps(value)}; }
    static f32x8 load(const f32* p) { return {_mm256_load_ps(p)}; }
    static f32x8 loadUnaligned(const f32* p) { return {_mm256_loadu_ps(p)}; }
    void store(f32* p) const { _mm256_store_ps(p, v); }
    void storeUnaligned(f32* p) const { _mm256_storeu_ps(p, v); }
    f32 get(u32 i) const {
        alignas(32) f32 lanes[8];
        store(lanes);
        return lanes[i];
    }
};

NT_FORCEINLINE f32x8 operator+(f32x8 a, f32x8 b) { return {_mm256_add_ps(a.v, b.v)}; }
NT_FORCEINLINE f32x8 operator-(f32x8 a, f32x8 b) { return {_mm256_sub_ps(a.v, b.v)}; }
NT_FORCEINLINE f32x8 operator*(f32x8 a, f32x8 b) { return {_mm256_mul_ps(a.v, b.v)}; }
NT_FORCEINLINE f32x8 operator/(f32x8 a, f32x8 b) { return {_mm256_div_ps(a.v, b.v)}; }
NT_FORCEINLINE f32x8 operator-(f32x8 a) { return {_mm256_xor_ps(a.v, _mm256_set1_ps(-0.0f))}; }
NT_FORCEINLINE f32x8 madd(f32x8 a, f32x8 b, f32x8 c) { return {_mm256_fmadd_ps(a.v, b.v, c.v)}; }
NT_FORCEINLINE f32x8 min(f32x8 a, f32x8 b) { return {_mm256_min_ps(a.v, b.v)}; }
NT_FORCEINLINE f32x8 max(f32x8 a, f32x8 b) { return {_mm256_max_ps(a.v, b.v)}; }
NT_FORCEINLINE f32x8 abs(f32x8 a) { return {_mm256_andnot_ps(_mm256_set1_ps(-0.0f), a.v)}; }
NT_FORCEINLINE f32x8 sqrt(f32x8 a) { return {_mm256_sqrt_ps(a.v)}; }
NT_FORCEINLINE f32x8 floor(f32x8 a) { return {_mm256_floor_ps(a.v)}; }
NT_FORCEINLINE f32x8 ceil(f32x8 a) { return {_mm256_ceil_ps(a.v)}; }
NT_FORCEINLINE f32x8 roundEven(f32x8 a) { return {_mm256_round_ps(a.v, _MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC)}; }
NT_FORCEINLINE f32 sum(f32x8 a) {
    return sum(f32x4{_mm_add_ps(_mm256_castps256_ps128(a.v), _mm256_extractf128_ps(a.v, 1))});
}
NT_FORCEINLINE mask8 cmpEq(f32x8 a, f32x8 b) { return {_mm256_cmp_ps(a.v, b.v, _CMP_EQ_OQ)}; }
NT_FORCEINLINE mask8 cmpLt(f32x8 a, f32x8 b) { return {_mm256_cmp_ps(a.v, b.v, _CMP_LT_OQ)}; }
NT_FORCEINLINE mask8 cmpLe(f32x8 a, f32x8 b) { return {_mm256_cmp_ps(a.v, b.v, _CMP_LE_OQ)}; }
NT_FORCEINLINE mask8 cmpGt(f32x8 a, f32x8 b) { return {_mm256_cmp_ps(a.v, b.v, _CMP_GT_OQ)}; }
NT_FORCEINLINE mask8 cmpGe(f32x8 a, f32x8 b) { return {_mm256_cmp_ps(a.v, b.v, _CMP_GE_OQ)}; }
NT_FORCEINLINE f32x8 select(mask8 m, f32x8 a, f32x8 b) { return {_mm256_blendv_ps(b.v, a.v, m.v)}; }
NT_FORCEINLINE mask8 operator&(mask8 a, mask8 b) { return {_mm256_and_ps(a.v, b.v)}; }
NT_FORCEINLINE mask8 operator|(mask8 a, mask8 b) { return {_mm256_or_ps(a.v, b.v)}; }
NT_FORCEINLINE mask8 operator~(mask8 a) { return {_mm256_xor_ps(a.v, _mm256_castsi256_ps(_mm256_set1_epi32(-1)))}; }
NT_FORCEINLINE u32 bitmask(mask8 m) { return static_cast<u32>(_mm256_movemask_ps(m.v)); }
NT_FORCEINLINE bool any(mask8 m) { return bitmask(m) != 0; }
NT_FORCEINLINE bool all(mask8 m) { return bitmask(m) == 0xFF; }
    #else
using f32x8 = simdpair::F32x8<f32x4, mask4>;
using mask8 = simdpair::Mask8<mask4>;
    #endif

} // namespace nt::simd

#endif
