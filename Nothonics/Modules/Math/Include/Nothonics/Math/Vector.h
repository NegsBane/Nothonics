#pragma once

#include <Nothonics/Math/Scalar.h>

namespace nt {

struct Vec2 {
    f32 x = 0.0f;
    f32 y = 0.0f;

    constexpr Vec2() = default;
    constexpr Vec2(f32 x_, f32 y_) : x(x_), y(y_) {}
    constexpr explicit Vec2(f32 s) : x(s), y(s) {}

    constexpr f32 operator[](u32 i) const { return i == 0 ? x : y; }
    constexpr f32& operator[](u32 i) { return i == 0 ? x : y; }

    constexpr Vec2 operator-() const { return {-x, -y}; }
    constexpr Vec2 operator+(Vec2 v) const { return {x + v.x, y + v.y}; }
    constexpr Vec2 operator-(Vec2 v) const { return {x - v.x, y - v.y}; }
    constexpr Vec2 operator*(Vec2 v) const { return {x * v.x, y * v.y}; }
    constexpr Vec2 operator/(Vec2 v) const { return {x / v.x, y / v.y}; }
    constexpr Vec2 operator*(f32 s) const { return {x * s, y * s}; }
    constexpr Vec2 operator/(f32 s) const { return {x / s, y / s}; }
    constexpr Vec2& operator+=(Vec2 v) { return *this = *this + v; }
    constexpr Vec2& operator-=(Vec2 v) { return *this = *this - v; }
    constexpr Vec2& operator*=(f32 s) { return *this = *this * s; }
    constexpr bool operator==(const Vec2&) const = default;
};

struct Vec3 {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 z = 0.0f;

    constexpr Vec3() = default;
    constexpr Vec3(f32 x_, f32 y_, f32 z_) : x(x_), y(y_), z(z_) {}
    constexpr explicit Vec3(f32 s) : x(s), y(s), z(s) {}
    constexpr Vec3(Vec2 xy, f32 z_) : x(xy.x), y(xy.y), z(z_) {}

    constexpr Vec2 xy() const { return {x, y}; }
    constexpr f32 operator[](u32 i) const { return i == 0 ? x : (i == 1 ? y : z); }
    constexpr f32& operator[](u32 i) { return i == 0 ? x : (i == 1 ? y : z); }

    constexpr Vec3 operator-() const { return {-x, -y, -z}; }
    constexpr Vec3 operator+(Vec3 v) const { return {x + v.x, y + v.y, z + v.z}; }
    constexpr Vec3 operator-(Vec3 v) const { return {x - v.x, y - v.y, z - v.z}; }
    constexpr Vec3 operator*(Vec3 v) const { return {x * v.x, y * v.y, z * v.z}; }
    constexpr Vec3 operator/(Vec3 v) const { return {x / v.x, y / v.y, z / v.z}; }
    constexpr Vec3 operator*(f32 s) const { return {x * s, y * s, z * s}; }
    constexpr Vec3 operator/(f32 s) const { return {x / s, y / s, z / s}; }
    constexpr Vec3& operator+=(Vec3 v) { return *this = *this + v; }
    constexpr Vec3& operator-=(Vec3 v) { return *this = *this - v; }
    constexpr Vec3& operator*=(f32 s) { return *this = *this * s; }
    constexpr bool operator==(const Vec3&) const = default;
};

struct Vec4 {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 z = 0.0f;
    f32 w = 0.0f;

    constexpr Vec4() = default;
    constexpr Vec4(f32 x_, f32 y_, f32 z_, f32 w_) : x(x_), y(y_), z(z_), w(w_) {}
    constexpr explicit Vec4(f32 s) : x(s), y(s), z(s), w(s) {}
    constexpr Vec4(Vec3 xyz, f32 w_) : x(xyz.x), y(xyz.y), z(xyz.z), w(w_) {}

    constexpr Vec3 xyz() const { return {x, y, z}; }
    constexpr f32 operator[](u32 i) const { return i == 0 ? x : (i == 1 ? y : (i == 2 ? z : w)); }
    constexpr f32& operator[](u32 i) { return i == 0 ? x : (i == 1 ? y : (i == 2 ? z : w)); }

    constexpr Vec4 operator-() const { return {-x, -y, -z, -w}; }
    constexpr Vec4 operator+(Vec4 v) const { return {x + v.x, y + v.y, z + v.z, w + v.w}; }
    constexpr Vec4 operator-(Vec4 v) const { return {x - v.x, y - v.y, z - v.z, w - v.w}; }
    constexpr Vec4 operator*(Vec4 v) const { return {x * v.x, y * v.y, z * v.z, w * v.w}; }
    constexpr Vec4 operator*(f32 s) const { return {x * s, y * s, z * s, w * s}; }
    constexpr Vec4 operator/(f32 s) const { return {x / s, y / s, z / s, w / s}; }
    constexpr Vec4& operator+=(Vec4 v) { return *this = *this + v; }
    constexpr Vec4& operator-=(Vec4 v) { return *this = *this - v; }
    constexpr bool operator==(const Vec4&) const = default;
};

constexpr Vec2 operator*(f32 s, Vec2 v) { return v * s; }
constexpr Vec3 operator*(f32 s, Vec3 v) { return v * s; }
constexpr Vec4 operator*(f32 s, Vec4 v) { return v * s; }

constexpr f32 dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
constexpr f32 dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr f32 dot(Vec4 a, Vec4 b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }

constexpr Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

constexpr f32 lengthSquared(Vec2 v) { return dot(v, v); }
constexpr f32 lengthSquared(Vec3 v) { return dot(v, v); }
constexpr f32 lengthSquared(Vec4 v) { return dot(v, v); }
inline f32 length(Vec2 v) { return sqrt(dot(v, v)); }
inline f32 length(Vec3 v) { return sqrt(dot(v, v)); }
inline f32 length(Vec4 v) { return sqrt(dot(v, v)); }

// Returns the zero vector for zero-length input.
inline Vec2 normalize(Vec2 v) {
    const f32 len = length(v);
    return len > 0.0f ? v / len : Vec2{};
}
inline Vec3 normalize(Vec3 v) {
    const f32 len = length(v);
    return len > 0.0f ? v / len : Vec3{};
}
inline Vec4 normalize(Vec4 v) {
    const f32 len = length(v);
    return len > 0.0f ? v / len : Vec4{};
}

constexpr Vec2 min(Vec2 a, Vec2 b) { return {min(a.x, b.x), min(a.y, b.y)}; }
constexpr Vec3 min(Vec3 a, Vec3 b) { return {min(a.x, b.x), min(a.y, b.y), min(a.z, b.z)}; }
constexpr Vec2 max(Vec2 a, Vec2 b) { return {max(a.x, b.x), max(a.y, b.y)}; }
constexpr Vec3 max(Vec3 a, Vec3 b) { return {max(a.x, b.x), max(a.y, b.y), max(a.z, b.z)}; }
constexpr Vec2 clamp(Vec2 v, Vec2 low, Vec2 high) { return min(max(v, low), high); }
constexpr Vec3 clamp(Vec3 v, Vec3 low, Vec3 high) { return min(max(v, low), high); }
constexpr Vec2 abs(Vec2 v) { return {abs(v.x), abs(v.y)}; }
constexpr Vec3 abs(Vec3 v) { return {abs(v.x), abs(v.y), abs(v.z)}; }

constexpr f32 minComponent(Vec3 v) { return min(v.x, min(v.y, v.z)); }
constexpr f32 maxComponent(Vec3 v) { return max(v.x, max(v.y, v.z)); }
constexpr Vec4 min(Vec4 a, Vec4 b) { return {min(a.x, b.x), min(a.y, b.y), min(a.z, b.z), min(a.w, b.w)}; }
constexpr Vec4 max(Vec4 a, Vec4 b) { return {max(a.x, b.x), max(a.y, b.y), max(a.z, b.z), max(a.w, b.w)}; }
inline f32 distance(Vec3 a, Vec3 b) { return length(b - a); }
constexpr f32 distanceSquared(Vec2 a, Vec2 b) { return lengthSquared(b - a); }
constexpr f32 distanceSquared(Vec3 a, Vec3 b) { return lengthSquared(b - a); }
// Reflects v about a plane with unit normal n.
constexpr Vec3 reflect(Vec3 v, Vec3 n) { return v - n * (2.0f * dot(v, n)); }
// Two unit vectors completing unit n to a right-handed orthonormal basis (tangent, bitangent, n)
// with no branches on the hot path (Duff et al., "Building an Orthonormal Basis, Revisited").
constexpr void orthonormalBasis(Vec3 n, Vec3& tangent, Vec3& bitangent) {
    const f32 sign = n.z >= 0.0f ? 1.0f : -1.0f;
    const f32 a = -1.0f / (sign + n.z);
    const f32 b = n.x * n.y * a;
    tangent = {1.0f + sign * n.x * n.x * a, sign * b, -sign * n.x};
    bitangent = {b, sign + n.y * n.y * a, -n.y};
}

constexpr Vec2 lerp(Vec2 a, Vec2 b, f32 t) { return a + (b - a) * t; }
constexpr Vec3 lerp(Vec3 a, Vec3 b, f32 t) { return a + (b - a) * t; }
constexpr Vec4 lerp(Vec4 a, Vec4 b, f32 t) { return a + (b - a) * t; }

} // namespace nt
