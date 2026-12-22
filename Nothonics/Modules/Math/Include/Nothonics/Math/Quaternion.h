#pragma once

#include <Nothonics/Math/Matrix.h>

namespace nt {

// A rotation as a unit quaternion (x, y, z, w) = (axis * sin(angle/2), cos(angle/2)).
// q1 * q2 rotates by q2 first, then q1 (the same order as matrices).
struct Quat {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 z = 0.0f;
    f32 w = 1.0f;

    constexpr Quat() = default;
    constexpr Quat(f32 x_, f32 y_, f32 z_, f32 w_) : x(x_), y(y_), z(z_), w(w_) {}

    static constexpr Quat identity() { return {}; }
    // axis must be unit length.
    static Quat fromAxisAngle(Vec3 axis, f32 angle);
    // The shortest rotation taking unit vector `from` onto unit vector `to`.
    static Quat fromTo(Vec3 from, Vec3 to);
    // From a pure rotation matrix.
    static Quat fromMat3(const Mat3& m);
    // Rotation whose -Z axis points along `forward` and whose +Y is as close to `up` as possible
    // (the orientation of a camera looking along `forward`).
    static Quat lookRotation(Vec3 forward, Vec3 up = {0, 1, 0});

    constexpr Vec3 vector() const { return {x, y, z}; }

    constexpr Quat operator*(Quat b) const {
        return {w * b.x + x * b.w + y * b.z - z * b.y, w * b.y - x * b.z + y * b.w + z * b.x,
                w * b.z + x * b.y - y * b.x + z * b.w, w * b.w - x * b.x - y * b.y - z * b.z};
    }
    constexpr Quat operator*(f32 s) const { return {x * s, y * s, z * s, w * s}; }
    constexpr Quat operator+(Quat b) const { return {x + b.x, y + b.y, z + b.z, w + b.w}; }
    constexpr Quat operator-(Quat b) const { return {x - b.x, y - b.y, z - b.z, w - b.w}; }
    constexpr Quat operator-() const { return {-x, -y, -z, -w}; }
    constexpr bool operator==(const Quat&) const = default;

    // Rotates a vector: v + 2w(q x v) + 2 q x (q x v).
    constexpr Vec3 rotate(Vec3 v) const {
        const Vec3 q = vector();
        const Vec3 t = cross(q, v) * 2.0f;
        return v + t * w + cross(q, t);
    }

    Mat3 toMat3() const;
    Mat4 toMat4() const { return Mat4::fromMat3(toMat3()); }
    // Rotation angle (radians, [0, pi]) and unit axis (+X for the identity).
    void toAxisAngle(Vec3& axis, f32& angle) const;
};

constexpr f32 dot(Quat a, Quat b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
constexpr Quat conjugate(Quat q) { return {-q.x, -q.y, -q.z, q.w}; }
inline f32 length(Quat q) { return sqrt(dot(q, q)); }
inline Quat normalize(Quat q) {
    const f32 len = length(q);
    return len > 0.0f ? q * (1.0f / len) : Quat{};
}
// For unit quaternions the inverse is the conjugate.
inline Quat inverse(Quat q) { return conjugate(q) * (1.0f / dot(q, q)); }

// Spherical interpolation along the shortest arc; constant angular speed.
Quat slerp(Quat a, Quat b, f32 t);
// Normalized linear interpolation along the shortest arc: cheaper, slightly non-uniform speed.
Quat nlerp(Quat a, Quat b, f32 t);
// The angle between two orientations, radians in [0, pi].
f32 angleBetween(Quat a, Quat b);

} // namespace nt
