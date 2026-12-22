#pragma once

#include <Nothonics/Math/Vector.h>

// Parametric curves over any type with + and * f32 (f32, Vec2, Vec3, Vec4). t runs over [0, 1].
namespace nt {

template <typename T>
constexpr T bezierQuadratic(T p0, T p1, T p2, f32 t) {
    const f32 s = 1.0f - t;
    return p0 * (s * s) + p1 * (2.0f * s * t) + p2 * (t * t);
}
template <typename T>
constexpr T bezierQuadraticDerivative(T p0, T p1, T p2, f32 t) {
    return (p1 - p0) * (2.0f * (1.0f - t)) + (p2 - p1) * (2.0f * t);
}

template <typename T>
constexpr T bezierCubic(T p0, T p1, T p2, T p3, f32 t) {
    const f32 s = 1.0f - t;
    return p0 * (s * s * s) + p1 * (3.0f * s * s * t) + p2 * (3.0f * s * t * t) + p3 * (t * t * t);
}
template <typename T>
constexpr T bezierCubicDerivative(T p0, T p1, T p2, T p3, f32 t) {
    const f32 s = 1.0f - t;
    return (p1 - p0) * (3.0f * s * s) + (p2 - p1) * (6.0f * s * t) + (p3 - p2) * (3.0f * t * t);
}
template <typename T>
constexpr T bezierCubicSecondDerivative(T p0, T p1, T p2, T p3, f32 t) {
    return (p2 - p1 * 2.0f + p0) * (6.0f * (1.0f - t)) + (p3 - p2 * 2.0f + p1) * (6.0f * t);
}
// Splits a cubic at t (de Casteljau): the first half is (p0, a, b, mid), the second (mid, c, d, p3).
template <typename T>
constexpr void bezierCubicSplit(T p0, T p1, T p2, T p3, f32 t, T (&left)[4], T (&right)[4]) {
    const T p01 = lerp(p0, p1, t), p12 = lerp(p1, p2, t), p23 = lerp(p2, p3, t);
    const T p012 = lerp(p01, p12, t), p123 = lerp(p12, p23, t);
    const T mid = lerp(p012, p123, t);
    left[0] = p0, left[1] = p01, left[2] = p012, left[3] = mid;
    right[0] = mid, right[1] = p123, right[2] = p23, right[3] = p3;
}

// Cubic Hermite: from p0 with tangent m0 to p1 with tangent m1.
template <typename T>
constexpr T hermite(T p0, T m0, T p1, T m1, f32 t) {
    const f32 t2 = t * t;
    const f32 t3 = t2 * t;
    return p0 * (2.0f * t3 - 3.0f * t2 + 1.0f) + m0 * (t3 - 2.0f * t2 + t) + p1 * (-2.0f * t3 + 3.0f * t2) + m1 * (t3 - t2);
}
template <typename T>
constexpr T hermiteDerivative(T p0, T m0, T p1, T m1, f32 t) {
    const f32 t2 = t * t;
    return p0 * (6.0f * t2 - 6.0f * t) + m0 * (3.0f * t2 - 4.0f * t + 1.0f) + p1 * (-6.0f * t2 + 6.0f * t) + m1 * (3.0f * t2 - 2.0f * t);
}

// Uniform Catmull-Rom: passes through p1 (t = 0) and p2 (t = 1); p0 and p3 shape the tangents.
template <typename T>
constexpr T catmullRom(T p0, T p1, T p2, T p3, f32 t) {
    return hermite(p1, (p2 - p0) * 0.5f, p2, (p3 - p1) * 0.5f, t);
}
template <typename T>
constexpr T catmullRomDerivative(T p0, T p1, T p2, T p3, f32 t) {
    return hermiteDerivative(p1, (p2 - p0) * 0.5f, p2, (p3 - p1) * 0.5f, t);
}

namespace curves_detail {
inline f32 span(f32 a, f32 b) { return abs(b - a); }
template <typename V>
inline f32 span(V a, V b) {
    return length(b - a);
}
} // namespace curves_detail

// Catmull-Rom with knot spacing |p(i+1) - p(i)|^alpha (Barry-Goldman evaluation). alpha = 0.5 is
// the centripetal curve: no cusps or self-intersections within a segment. alpha = 0 is uniform,
// alpha = 1 chordal.
template <typename T>
T catmullRomCentripetal(T p0, T p1, T p2, T p3, f32 t, f32 alpha = 0.5f) {
    const auto knot = [alpha](T a, T b) { return max(pow(curves_detail::span(a, b), alpha), 1e-6f); };
    const f32 t0 = 0.0f;
    const f32 t1 = t0 + knot(p0, p1);
    const f32 t2 = t1 + knot(p1, p2);
    const f32 t3 = t2 + knot(p2, p3);
    const f32 u = lerp(t1, t2, t);
    const T a1 = p0 * ((t1 - u) / (t1 - t0)) + p1 * ((u - t0) / (t1 - t0));
    const T a2 = p1 * ((t2 - u) / (t2 - t1)) + p2 * ((u - t1) / (t2 - t1));
    const T a3 = p2 * ((t3 - u) / (t3 - t2)) + p3 * ((u - t2) / (t3 - t2));
    const T b1 = a1 * ((t2 - u) / (t2 - t0)) + a2 * ((u - t0) / (t2 - t0));
    const T b2 = a2 * ((t3 - u) / (t3 - t1)) + a3 * ((u - t1) / (t3 - t1));
    return b1 * ((t2 - u) / (t2 - t1)) + b2 * ((u - t1) / (t2 - t1));
}

} // namespace nt
