#pragma once

#include <Nothonics/Core/TypeTraits.h>
#include <Nothonics/Math/Scalar.h>

// Portable scalar implementation of the SIMD API (see Simd.h). Always compiled, so tests can
// check every native backend against it; it is the active backend on targets without SIMD.
namespace nt::simdscalar {

struct mask4 {
    u32 lanes[4];
};

struct f32x4 {
    f32 lanes[4];

    static f32x4 zero() { return {{0, 0, 0, 0}}; }
    static f32x4 splat(f32 v) { return {{v, v, v, v}}; }
    static f32x4 set(f32 x, f32 y, f32 z, f32 w) { return {{x, y, z, w}}; }
    static f32x4 load(const f32* p) { return {{p[0], p[1], p[2], p[3]}}; }
    static f32x4 loadUnaligned(const f32* p) { return load(p); }
    void store(f32* p) const {
        for (int i = 0; i < 4; ++i) p[i] = lanes[i];
    }
    void storeUnaligned(f32* p) const { store(p); }
    f32 get(u32 i) const { return lanes[i]; }
};

struct i32x4 {
    i32 lanes[4];

    static i32x4 zero() { return {{0, 0, 0, 0}}; }
    static i32x4 splat(i32 v) { return {{v, v, v, v}}; }
    static i32x4 set(i32 x, i32 y, i32 z, i32 w) { return {{x, y, z, w}}; }
    static i32x4 load(const i32* p) { return {{p[0], p[1], p[2], p[3]}}; }
    void store(i32* p) const {
        for (int i = 0; i < 4; ++i) p[i] = lanes[i];
    }
    i32 get(u32 i) const { return lanes[i]; }
};

#define NT_SIMD_SCALAR_MAP(Type, op)            \
    Type result;                                \
    for (int i = 0; i < 4; ++i) {               \
        result.lanes[i] = op;                   \
    }                                           \
    return result;

inline f32x4 operator+(f32x4 a, f32x4 b) { NT_SIMD_SCALAR_MAP(f32x4, a.lanes[i] + b.lanes[i]) }
inline f32x4 operator-(f32x4 a, f32x4 b) { NT_SIMD_SCALAR_MAP(f32x4, a.lanes[i] - b.lanes[i]) }
inline f32x4 operator*(f32x4 a, f32x4 b) { NT_SIMD_SCALAR_MAP(f32x4, a.lanes[i] * b.lanes[i]) }
inline f32x4 operator/(f32x4 a, f32x4 b) { NT_SIMD_SCALAR_MAP(f32x4, a.lanes[i] / b.lanes[i]) }
inline f32x4 operator-(f32x4 a) { NT_SIMD_SCALAR_MAP(f32x4, -a.lanes[i]) }
inline f32x4 madd(f32x4 a, f32x4 b, f32x4 c) { NT_SIMD_SCALAR_MAP(f32x4, a.lanes[i] * b.lanes[i] + c.lanes[i]) }
inline f32x4 min(f32x4 a, f32x4 b) { NT_SIMD_SCALAR_MAP(f32x4, a.lanes[i] < b.lanes[i] ? a.lanes[i] : b.lanes[i]) }
inline f32x4 max(f32x4 a, f32x4 b) { NT_SIMD_SCALAR_MAP(f32x4, a.lanes[i] > b.lanes[i] ? a.lanes[i] : b.lanes[i]) }
inline f32x4 abs(f32x4 a) { NT_SIMD_SCALAR_MAP(f32x4, __builtin_fabsf(a.lanes[i])) }
inline f32x4 sqrt(f32x4 a) { NT_SIMD_SCALAR_MAP(f32x4, __builtin_sqrtf(a.lanes[i])) }
inline f32x4 floor(f32x4 a) { NT_SIMD_SCALAR_MAP(f32x4, __builtin_floorf(a.lanes[i])) }
inline f32x4 ceil(f32x4 a) { NT_SIMD_SCALAR_MAP(f32x4, __builtin_ceilf(a.lanes[i])) }
inline f32x4 roundEven(f32x4 a) { NT_SIMD_SCALAR_MAP(f32x4, __builtin_rintf(a.lanes[i])) }

inline f32 dot(f32x4 a, f32x4 b) {
    return a.lanes[0] * b.lanes[0] + a.lanes[1] * b.lanes[1] + a.lanes[2] * b.lanes[2] + a.lanes[3] * b.lanes[3];
}
inline f32 sum(f32x4 a) { return (a.lanes[0] + a.lanes[1]) + (a.lanes[2] + a.lanes[3]); }

#define NT_SIMD_SCALAR_COMPARE(name, op)                                         \
    inline mask4 name(f32x4 a, f32x4 b) {                                        \
        mask4 m;                                                                 \
        for (int i = 0; i < 4; ++i) m.lanes[i] = (a.lanes[i] op b.lanes[i]) ? ~0u : 0u; \
        return m;                                                                \
    }                                                                            \
    inline mask4 name(i32x4 a, i32x4 b) {                                        \
        mask4 m;                                                                 \
        for (int i = 0; i < 4; ++i) m.lanes[i] = (a.lanes[i] op b.lanes[i]) ? ~0u : 0u; \
        return m;                                                                \
    }
NT_SIMD_SCALAR_COMPARE(cmpEq, ==)
NT_SIMD_SCALAR_COMPARE(cmpLt, <)
NT_SIMD_SCALAR_COMPARE(cmpLe, <=)
NT_SIMD_SCALAR_COMPARE(cmpGt, >)
NT_SIMD_SCALAR_COMPARE(cmpGe, >=)
#undef NT_SIMD_SCALAR_COMPARE

inline f32x4 select(mask4 m, f32x4 a, f32x4 b) { NT_SIMD_SCALAR_MAP(f32x4, m.lanes[i] ? a.lanes[i] : b.lanes[i]) }
inline i32x4 select(mask4 m, i32x4 a, i32x4 b) { NT_SIMD_SCALAR_MAP(i32x4, m.lanes[i] ? a.lanes[i] : b.lanes[i]) }
inline mask4 operator&(mask4 a, mask4 b) { NT_SIMD_SCALAR_MAP(mask4, a.lanes[i] & b.lanes[i]) }
inline mask4 operator|(mask4 a, mask4 b) { NT_SIMD_SCALAR_MAP(mask4, a.lanes[i] | b.lanes[i]) }
inline mask4 operator~(mask4 a) { NT_SIMD_SCALAR_MAP(mask4, ~a.lanes[i]) }
inline u32 bitmask(mask4 m) {
    return (m.lanes[0] >> 31) | ((m.lanes[1] >> 31) << 1) | ((m.lanes[2] >> 31) << 2) | ((m.lanes[3] >> 31) << 3);
}
inline bool any(mask4 m) { return bitmask(m) != 0; }
inline bool all(mask4 m) { return bitmask(m) == 0xF; }

template <u32 A, u32 B, u32 C, u32 D>
f32x4 shuffle(f32x4 v) {
    return {{v.lanes[A], v.lanes[B], v.lanes[C], v.lanes[D]}};
}

inline i32x4 operator+(i32x4 a, i32x4 b) { NT_SIMD_SCALAR_MAP(i32x4, static_cast<i32>(static_cast<u32>(a.lanes[i]) + static_cast<u32>(b.lanes[i]))) }
inline i32x4 operator-(i32x4 a, i32x4 b) { NT_SIMD_SCALAR_MAP(i32x4, static_cast<i32>(static_cast<u32>(a.lanes[i]) - static_cast<u32>(b.lanes[i]))) }
inline i32x4 operator*(i32x4 a, i32x4 b) { NT_SIMD_SCALAR_MAP(i32x4, static_cast<i32>(static_cast<u32>(a.lanes[i]) * static_cast<u32>(b.lanes[i]))) }
inline i32x4 operator&(i32x4 a, i32x4 b) { NT_SIMD_SCALAR_MAP(i32x4, a.lanes[i] & b.lanes[i]) }
inline i32x4 operator|(i32x4 a, i32x4 b) { NT_SIMD_SCALAR_MAP(i32x4, a.lanes[i] | b.lanes[i]) }
inline i32x4 operator^(i32x4 a, i32x4 b) { NT_SIMD_SCALAR_MAP(i32x4, a.lanes[i] ^ b.lanes[i]) }
inline i32x4 min(i32x4 a, i32x4 b) { NT_SIMD_SCALAR_MAP(i32x4, a.lanes[i] < b.lanes[i] ? a.lanes[i] : b.lanes[i]) }
inline i32x4 max(i32x4 a, i32x4 b) { NT_SIMD_SCALAR_MAP(i32x4, a.lanes[i] > b.lanes[i] ? a.lanes[i] : b.lanes[i]) }
template <int N>
i32x4 shiftLeft(i32x4 a) { NT_SIMD_SCALAR_MAP(i32x4, static_cast<i32>(static_cast<u32>(a.lanes[i]) << N)) }
template <int N>
i32x4 shiftRightArithmetic(i32x4 a) { NT_SIMD_SCALAR_MAP(i32x4, a.lanes[i] >> N) }
template <int N>
i32x4 shiftRightLogical(i32x4 a) { NT_SIMD_SCALAR_MAP(i32x4, static_cast<i32>(static_cast<u32>(a.lanes[i]) >> N)) }

// Truncates toward zero (out-of-range lanes are unspecified).
inline i32x4 convertToInt(f32x4 a) { NT_SIMD_SCALAR_MAP(i32x4, static_cast<i32>(a.lanes[i])) }
inline f32x4 convertToFloat(i32x4 a) { NT_SIMD_SCALAR_MAP(f32x4, static_cast<f32>(a.lanes[i])) }
inline i32x4 bitcastToInt(f32x4 a) { NT_SIMD_SCALAR_MAP(i32x4, bitCast<i32>(a.lanes[i])) }
inline f32x4 bitcastToFloat(i32x4 a) { NT_SIMD_SCALAR_MAP(f32x4, bitCast<f32>(a.lanes[i])) }

#undef NT_SIMD_SCALAR_MAP

} // namespace nt::simdscalar
