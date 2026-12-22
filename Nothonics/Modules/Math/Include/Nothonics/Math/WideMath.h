#pragma once

#include <Nothonics/Math/Matrix.h>
#include <Nothonics/Math/Simd.h>

// Structure-of-arrays math: one Vec3Wide holds 4 (or 8) vectors as separate x, y and z registers,
// so every operation processes all lanes at once with no shuffles. Use for batches: culling,
// particles, broad-phase tests, skinning.
namespace nt {

template <typename F>
inline constexpr u32 kWideLanes = static_cast<u32>(sizeof(F) / sizeof(f32));

template <typename F>
using WideMask = decltype(cmpLt(F{}, F{}));

template <typename F>
struct Vec3Wide {
    F x, y, z;

    static Vec3Wide zero() { return {F::zero(), F::zero(), F::zero()}; }
    static Vec3Wide splat(Vec3 v) { return {F::splat(v.x), F::splat(v.y), F::splat(v.z)}; }
    // Loads lanes from three separate arrays (SoA storage), each holding kWideLanes<F> floats.
    static Vec3Wide loadUnaligned(const f32* xs, const f32* ys, const f32* zs) {
        return {F::loadUnaligned(xs), F::loadUnaligned(ys), F::loadUnaligned(zs)};
    }
    // Gathers lanes from an array of Vec3 (AoS storage).
    static Vec3Wide gather(const Vec3* points) {
        alignas(32) f32 xs[kWideLanes<F>];
        alignas(32) f32 ys[kWideLanes<F>];
        alignas(32) f32 zs[kWideLanes<F>];
        for (u32 i = 0; i < kWideLanes<F>; ++i) {
            xs[i] = points[i].x;
            ys[i] = points[i].y;
            zs[i] = points[i].z;
        }
        return {F::load(xs), F::load(ys), F::load(zs)};
    }

    void storeUnaligned(f32* xs, f32* ys, f32* zs) const {
        x.storeUnaligned(xs);
        y.storeUnaligned(ys);
        z.storeUnaligned(zs);
    }
    Vec3 lane(u32 i) const { return {x.get(i), y.get(i), z.get(i)}; }

    Vec3Wide operator+(const Vec3Wide& b) const { return {x + b.x, y + b.y, z + b.z}; }
    Vec3Wide operator-(const Vec3Wide& b) const { return {x - b.x, y - b.y, z - b.z}; }
    Vec3Wide operator*(const Vec3Wide& b) const { return {x * b.x, y * b.y, z * b.z}; }
    Vec3Wide operator*(F s) const { return {x * s, y * s, z * s}; }
    Vec3Wide operator-() const { return {-x, -y, -z}; }
};

using Vec3x4 = Vec3Wide<simd::f32x4>;
using Vec3x8 = Vec3Wide<simd::f32x8>;

template <typename F>
inline F dot(const Vec3Wide<F>& a, const Vec3Wide<F>& b) {
    return madd(a.x, b.x, madd(a.y, b.y, a.z * b.z));
}
template <typename F>
inline Vec3Wide<F> cross(const Vec3Wide<F>& a, const Vec3Wide<F>& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
template <typename F>
inline F lengthSquared(const Vec3Wide<F>& v) {
    return dot(v, v);
}
template <typename F>
inline F length(const Vec3Wide<F>& v) {
    return sqrt(dot(v, v));
}
// Lanes of zero length become zero.
template <typename F>
inline Vec3Wide<F> normalize(const Vec3Wide<F>& v) {
    const F len = length(v);
    const auto nonZero = cmpGt(len, F::zero());
    const F inv = select(nonZero, F::splat(1.0f) / len, F::zero());
    return v * inv;
}
template <typename F>
inline Vec3Wide<F> min(const Vec3Wide<F>& a, const Vec3Wide<F>& b) {
    return {min(a.x, b.x), min(a.y, b.y), min(a.z, b.z)};
}
template <typename F>
inline Vec3Wide<F> max(const Vec3Wide<F>& a, const Vec3Wide<F>& b) {
    return {max(a.x, b.x), max(a.y, b.y), max(a.z, b.z)};
}
template <typename F>
inline Vec3Wide<F> lerp(const Vec3Wide<F>& a, const Vec3Wide<F>& b, F t) {
    return {madd(b.x - a.x, t, a.x), madd(b.y - a.y, t, a.y), madd(b.z - a.z, t, a.z)};
}
template <typename F>
inline Vec3Wide<F> select(WideMask<F> m, const Vec3Wide<F>& a, const Vec3Wide<F>& b) {
    return {select(m, a.x, b.x), select(m, a.y, b.y), select(m, a.z, b.z)};
}

template <typename F>
inline Vec3Wide<F> transformPoint(const Mat3x4& m, const Vec3Wide<F>& p) {
    Vec3Wide<F> result;
    F* out[3] = {&result.x, &result.y, &result.z};
    for (u32 r = 0; r < 3; ++r) {
        const Vec4 row = m.rows[r];
        *out[r] = madd(p.x, F::splat(row.x), madd(p.y, F::splat(row.y), madd(p.z, F::splat(row.z), F::splat(row.w))));
    }
    return result;
}
template <typename F>
inline Vec3Wide<F> transformVector(const Mat3x4& m, const Vec3Wide<F>& v) {
    Vec3Wide<F> result;
    F* out[3] = {&result.x, &result.y, &result.z};
    for (u32 r = 0; r < 3; ++r) {
        const Vec4 row = m.rows[r];
        *out[r] = madd(v.x, F::splat(row.x), madd(v.y, F::splat(row.y), v.z * F::splat(row.z)));
    }
    return result;
}

// One ray against kWideLanes<F> spheres. direction must be unit length. Returns the lanes that
// hit (with t >= 0); `t` receives the entry distance (0 when the origin is inside).
template <typename F>
inline WideMask<F> intersectRaySpheres(Vec3 origin, Vec3 direction, const Vec3Wide<F>& centers, F radii, F& t) {
    const Vec3Wide<F> m = Vec3Wide<F>::splat(origin) - centers;
    const F b = dot(m, Vec3Wide<F>::splat(direction));
    const F c = dot(m, m) - radii * radii;
    const F discriminant = b * b - c;
    const F root = sqrt(max(discriminant, F::zero()));
    const F entry = max(-b - root, F::zero());
    // Hit when the discriminant is non-negative and the sphere is not entirely behind the ray.
    const auto hit = cmpGe(discriminant, F::zero()) & (cmpLe(c, F::zero()) | cmpLt(b, F::zero()));
    t = select(hit, entry, F::zero());
    return hit;
}

// Lanes of `points` inside the axis-aligned box [boxMin, boxMax].
template <typename F>
inline WideMask<F> pointsInBox(const Vec3Wide<F>& points, Vec3 boxMin, Vec3 boxMax) {
    const Vec3Wide<F> lo = Vec3Wide<F>::splat(boxMin);
    const Vec3Wide<F> hi = Vec3Wide<F>::splat(boxMax);
    return cmpGe(points.x, lo.x) & cmpLe(points.x, hi.x) & cmpGe(points.y, lo.y) &
           cmpLe(points.y, hi.y) & cmpGe(points.z, lo.z) & cmpLe(points.z, hi.z);
}

} // namespace nt
