#pragma once

#include <Nothonics/Core/Types.h>
#include <Nothonics/Math/SimdScalar.h>

// An 8-wide float vector built from two 4-wide halves: the f32x8 of backends without native
// 8-wide registers (WebAssembly, scalar). All operations forward to the 4-wide ones.
namespace nt::simdpair {

template <typename M4>
struct Mask8 {
    M4 lo, hi;
};

template <typename F4, typename M4>
struct F32x8 {
    F4 lo, hi;

    static F32x8 zero() { return {F4::zero(), F4::zero()}; }
    static F32x8 splat(f32 v) { return {F4::splat(v), F4::splat(v)}; }
    static F32x8 load(const f32* p) { return {F4::load(p), F4::load(p + 4)}; }
    static F32x8 loadUnaligned(const f32* p) { return {F4::loadUnaligned(p), F4::loadUnaligned(p + 4)}; }
    void store(f32* p) const {
        lo.store(p);
        hi.store(p + 4);
    }
    void storeUnaligned(f32* p) const {
        lo.storeUnaligned(p);
        hi.storeUnaligned(p + 4);
    }
    f32 get(u32 i) const { return i < 4 ? lo.get(i) : hi.get(i - 4); }
};

#define NT_SIMD_PAIR_BINARY(name, expression)                                     \
    template <typename F4, typename M4>                                           \
    F32x8<F4, M4> name(F32x8<F4, M4> a, F32x8<F4, M4> b) {                        \
        return {expression(a.lo, b.lo), expression(a.hi, b.hi)};                  \
    }
#define NT_SIMD_PAIR_UNARY(name)                                                  \
    template <typename F4, typename M4>                                           \
    F32x8<F4, M4> name(F32x8<F4, M4> a) {                                         \
        return {name(a.lo), name(a.hi)};                                          \
    }
#define NT_SIMD_PAIR_COMPARE(name)                                                \
    template <typename F4, typename M4>                                           \
    Mask8<M4> name(F32x8<F4, M4> a, F32x8<F4, M4> b) {                            \
        return {name(a.lo, b.lo), name(a.hi, b.hi)};                              \
    }

template <typename F4, typename M4>
F32x8<F4, M4> operator+(F32x8<F4, M4> a, F32x8<F4, M4> b) { return {a.lo + b.lo, a.hi + b.hi}; }
template <typename F4, typename M4>
F32x8<F4, M4> operator-(F32x8<F4, M4> a, F32x8<F4, M4> b) { return {a.lo - b.lo, a.hi - b.hi}; }
template <typename F4, typename M4>
F32x8<F4, M4> operator*(F32x8<F4, M4> a, F32x8<F4, M4> b) { return {a.lo * b.lo, a.hi * b.hi}; }
template <typename F4, typename M4>
F32x8<F4, M4> operator/(F32x8<F4, M4> a, F32x8<F4, M4> b) { return {a.lo / b.lo, a.hi / b.hi}; }
template <typename F4, typename M4>
F32x8<F4, M4> operator-(F32x8<F4, M4> a) { return {-a.lo, -a.hi}; }
template <typename F4, typename M4>
F32x8<F4, M4> madd(F32x8<F4, M4> a, F32x8<F4, M4> b, F32x8<F4, M4> c) { return {madd(a.lo, b.lo, c.lo), madd(a.hi, b.hi, c.hi)}; }
NT_SIMD_PAIR_BINARY(min, min)
NT_SIMD_PAIR_BINARY(max, max)
NT_SIMD_PAIR_UNARY(abs)
NT_SIMD_PAIR_UNARY(sqrt)
NT_SIMD_PAIR_UNARY(floor)
NT_SIMD_PAIR_UNARY(ceil)
NT_SIMD_PAIR_UNARY(roundEven)
NT_SIMD_PAIR_COMPARE(cmpEq)
NT_SIMD_PAIR_COMPARE(cmpLt)
NT_SIMD_PAIR_COMPARE(cmpLe)
NT_SIMD_PAIR_COMPARE(cmpGt)
NT_SIMD_PAIR_COMPARE(cmpGe)

template <typename F4, typename M4>
f32 sum(F32x8<F4, M4> a) { return sum(a.lo + a.hi); }
template <typename F4, typename M4>
F32x8<F4, M4> select(Mask8<M4> m, F32x8<F4, M4> a, F32x8<F4, M4> b) {
    return {select(m.lo, a.lo, b.lo), select(m.hi, a.hi, b.hi)};
}
template <typename M4>
Mask8<M4> operator&(Mask8<M4> a, Mask8<M4> b) { return {a.lo & b.lo, a.hi & b.hi}; }
template <typename M4>
Mask8<M4> operator|(Mask8<M4> a, Mask8<M4> b) { return {a.lo | b.lo, a.hi | b.hi}; }
template <typename M4>
Mask8<M4> operator~(Mask8<M4> a) { return {~a.lo, ~a.hi}; }
template <typename M4>
u32 bitmask(Mask8<M4> m) { return bitmask(m.lo) | (bitmask(m.hi) << 4); }
template <typename M4>
bool any(Mask8<M4> m) { return any(m.lo) || any(m.hi); }
template <typename M4>
bool all(Mask8<M4> m) { return all(m.lo) && all(m.hi); }

#undef NT_SIMD_PAIR_BINARY
#undef NT_SIMD_PAIR_UNARY
#undef NT_SIMD_PAIR_COMPARE

} // namespace nt::simdpair

namespace nt::simdscalar {
using f32x8 = simdpair::F32x8<f32x4, mask4>;
using mask8 = simdpair::Mask8<mask4>;
} // namespace nt::simdscalar
