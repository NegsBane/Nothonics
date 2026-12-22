#pragma once

#include <Nothonics/Math/Vector.h>

// Integer vectors (grid cells, pixel coordinates, voxel indices). Vec2i/Vec3i/Vec4i are signed
// 32-bit; Vec2u/Vec3u/Vec4u are unsigned. Arithmetic wraps like the underlying integer type.
namespace nt {

template <typename T>
struct IntVec2 {
    T x = 0;
    T y = 0;

    constexpr IntVec2() = default;
    constexpr IntVec2(T x_, T y_) : x(x_), y(y_) {}
    constexpr explicit IntVec2(T s) : x(s), y(s) {}
    constexpr explicit IntVec2(Vec2 v) : x(static_cast<T>(v.x)), y(static_cast<T>(v.y)) {} // truncates

    constexpr Vec2 toFloat() const { return {static_cast<f32>(x), static_cast<f32>(y)}; }
    constexpr T operator[](u32 i) const { return i == 0 ? x : y; }
    constexpr T& operator[](u32 i) { return i == 0 ? x : y; }

    constexpr IntVec2 operator+(IntVec2 v) const { return {static_cast<T>(x + v.x), static_cast<T>(y + v.y)}; }
    constexpr IntVec2 operator-(IntVec2 v) const { return {static_cast<T>(x - v.x), static_cast<T>(y - v.y)}; }
    constexpr IntVec2 operator*(IntVec2 v) const { return {static_cast<T>(x * v.x), static_cast<T>(y * v.y)}; }
    constexpr IntVec2 operator/(IntVec2 v) const { return {static_cast<T>(x / v.x), static_cast<T>(y / v.y)}; }
    constexpr IntVec2 operator*(T s) const { return {static_cast<T>(x * s), static_cast<T>(y * s)}; }
    constexpr IntVec2 operator/(T s) const { return {static_cast<T>(x / s), static_cast<T>(y / s)}; }
    constexpr IntVec2& operator+=(IntVec2 v) { return *this = *this + v; }
    constexpr IntVec2& operator-=(IntVec2 v) { return *this = *this - v; }
    constexpr bool operator==(const IntVec2&) const = default;
};

template <typename T>
struct IntVec3 {
    T x = 0;
    T y = 0;
    T z = 0;

    constexpr IntVec3() = default;
    constexpr IntVec3(T x_, T y_, T z_) : x(x_), y(y_), z(z_) {}
    constexpr explicit IntVec3(T s) : x(s), y(s), z(s) {}
    constexpr explicit IntVec3(Vec3 v) : x(static_cast<T>(v.x)), y(static_cast<T>(v.y)), z(static_cast<T>(v.z)) {}

    constexpr Vec3 toFloat() const { return {static_cast<f32>(x), static_cast<f32>(y), static_cast<f32>(z)}; }
    constexpr T operator[](u32 i) const { return i == 0 ? x : (i == 1 ? y : z); }
    constexpr T& operator[](u32 i) { return i == 0 ? x : (i == 1 ? y : z); }

    constexpr IntVec3 operator+(IntVec3 v) const { return {static_cast<T>(x + v.x), static_cast<T>(y + v.y), static_cast<T>(z + v.z)}; }
    constexpr IntVec3 operator-(IntVec3 v) const { return {static_cast<T>(x - v.x), static_cast<T>(y - v.y), static_cast<T>(z - v.z)}; }
    constexpr IntVec3 operator*(IntVec3 v) const { return {static_cast<T>(x * v.x), static_cast<T>(y * v.y), static_cast<T>(z * v.z)}; }
    constexpr IntVec3 operator/(IntVec3 v) const { return {static_cast<T>(x / v.x), static_cast<T>(y / v.y), static_cast<T>(z / v.z)}; }
    constexpr IntVec3 operator*(T s) const { return {static_cast<T>(x * s), static_cast<T>(y * s), static_cast<T>(z * s)}; }
    constexpr IntVec3 operator/(T s) const { return {static_cast<T>(x / s), static_cast<T>(y / s), static_cast<T>(z / s)}; }
    constexpr IntVec3& operator+=(IntVec3 v) { return *this = *this + v; }
    constexpr IntVec3& operator-=(IntVec3 v) { return *this = *this - v; }
    constexpr bool operator==(const IntVec3&) const = default;
};

template <typename T>
struct IntVec4 {
    T x = 0;
    T y = 0;
    T z = 0;
    T w = 0;

    constexpr IntVec4() = default;
    constexpr IntVec4(T x_, T y_, T z_, T w_) : x(x_), y(y_), z(z_), w(w_) {}
    constexpr explicit IntVec4(T s) : x(s), y(s), z(s), w(s) {}

    constexpr Vec4 toFloat() const { return {static_cast<f32>(x), static_cast<f32>(y), static_cast<f32>(z), static_cast<f32>(w)}; }
    constexpr T operator[](u32 i) const { return i == 0 ? x : (i == 1 ? y : (i == 2 ? z : w)); }
    constexpr T& operator[](u32 i) { return i == 0 ? x : (i == 1 ? y : (i == 2 ? z : w)); }

    constexpr IntVec4 operator+(IntVec4 v) const { return {static_cast<T>(x + v.x), static_cast<T>(y + v.y), static_cast<T>(z + v.z), static_cast<T>(w + v.w)}; }
    constexpr IntVec4 operator-(IntVec4 v) const { return {static_cast<T>(x - v.x), static_cast<T>(y - v.y), static_cast<T>(z - v.z), static_cast<T>(w - v.w)}; }
    constexpr IntVec4 operator*(T s) const { return {static_cast<T>(x * s), static_cast<T>(y * s), static_cast<T>(z * s), static_cast<T>(w * s)}; }
    constexpr bool operator==(const IntVec4&) const = default;
};

using Vec2i = IntVec2<i32>;
using Vec3i = IntVec3<i32>;
using Vec4i = IntVec4<i32>;
using Vec2u = IntVec2<u32>;
using Vec3u = IntVec3<u32>;
using Vec4u = IntVec4<u32>;

template <typename T>
constexpr IntVec2<T> min(IntVec2<T> a, IntVec2<T> b) { return {min(a.x, b.x), min(a.y, b.y)}; }
template <typename T>
constexpr IntVec2<T> max(IntVec2<T> a, IntVec2<T> b) { return {max(a.x, b.x), max(a.y, b.y)}; }
template <typename T>
constexpr IntVec3<T> min(IntVec3<T> a, IntVec3<T> b) { return {min(a.x, b.x), min(a.y, b.y), min(a.z, b.z)}; }
template <typename T>
constexpr IntVec3<T> max(IntVec3<T> a, IntVec3<T> b) { return {max(a.x, b.x), max(a.y, b.y), max(a.z, b.z)}; }
template <typename T>
constexpr T dot(IntVec2<T> a, IntVec2<T> b) { return static_cast<T>(a.x * b.x + a.y * b.y); }
template <typename T>
constexpr T dot(IntVec3<T> a, IntVec3<T> b) { return static_cast<T>(a.x * b.x + a.y * b.y + a.z * b.z); }

// The integer grid cell containing a point (rounds toward negative infinity).
inline Vec2i floorToInt(Vec2 v) { return {static_cast<i32>(floor(v.x)), static_cast<i32>(floor(v.y))}; }
inline Vec3i floorToInt(Vec3 v) { return {static_cast<i32>(floor(v.x)), static_cast<i32>(floor(v.y)), static_cast<i32>(floor(v.z))}; }

// Manhattan (taxicab) distance between grid cells.
constexpr i32 manhattanDistance(Vec2i a, Vec2i b) { return abs(a.x - b.x) + abs(a.y - b.y); }
constexpr i32 manhattanDistance(Vec3i a, Vec3i b) { return abs(a.x - b.x) + abs(a.y - b.y) + abs(a.z - b.z); }

} // namespace nt
