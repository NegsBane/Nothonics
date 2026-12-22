#pragma once

#include <Nothonics/Math/Quaternion.h>

namespace nt {

// Translation, rotation and scale, applied to a point in the order scale, rotate, translate.
// Composition of transforms with non-uniform scale and rotation can produce shear, which this
// form cannot hold; operator* is exact for uniform scale and approximate otherwise (use matrices
// when shear matters).
struct Transform {
    Vec3 translation{};
    Quat rotation{};
    Vec3 scale{1.0f, 1.0f, 1.0f};

    static constexpr Transform identity() { return {}; }
    static constexpr Transform fromTranslation(Vec3 t) { return {t, {}, {1, 1, 1}}; }
    static constexpr Transform fromRotation(Quat r) { return {{}, r, {1, 1, 1}}; }

    // Of a matrix without shear; a mirroring one gets a negative x scale.
    static Transform fromMat4(const Mat4& m) {
        Vec3 x = m.columns[0].xyz(), y = m.columns[1].xyz(), z = m.columns[2].xyz();
        Vec3 scale{length(x), length(y), length(z)};
        if (dot(cross(x, y), z) < 0.0f) scale.x = -scale.x;
        x = scale.x != 0.0f ? x / scale.x : Vec3{1, 0, 0};
        y = scale.y != 0.0f ? y / scale.y : Vec3{0, 1, 0};
        z = scale.z != 0.0f ? z / scale.z : Vec3{0, 0, 1};
        return {m.columns[3].xyz(), normalize(Quat::fromMat3(Mat3::fromColumns(x, y, z))), scale};
    }

    constexpr Vec3 transformPoint(Vec3 p) const { return rotation.rotate(p * scale) + translation; }
    constexpr Vec3 transformVector(Vec3 v) const { return rotation.rotate(v * scale); }
    // Rotates a direction without scaling it.
    constexpr Vec3 transformDirection(Vec3 d) const { return rotation.rotate(d); }

    Mat3 linear() const {
        const Mat3 r = rotation.toMat3();
        return Mat3::fromColumns(r.columns[0] * scale.x, r.columns[1] * scale.y, r.columns[2] * scale.z);
    }
    Mat4 toMat4() const { return Mat4::fromMat3(linear(), translation); }
    Mat3x4 toMat3x4() const { return Mat3x4::fromMat3(linear(), translation); }

    // Parent * child: the child transform expressed in the parent's space.
    constexpr Transform operator*(const Transform& child) const {
        return {transformPoint(child.translation), rotation * child.rotation, scale * child.scale};
    }
};

// Exact for uniform scale; with non-uniform scale the true inverse has shear (use a matrix).
inline Transform inverse(const Transform& t) {
    const Quat inverseRotation = conjugate(t.rotation);
    const Vec3 inverseScale{1.0f / t.scale.x, 1.0f / t.scale.y, 1.0f / t.scale.z};
    return {inverseRotation.rotate(-t.translation) * inverseScale, inverseRotation, inverseScale};
}

inline Transform lerp(const Transform& a, const Transform& b, f32 t) {
    return {lerp(a.translation, b.translation, t), slerp(a.rotation, b.rotation, t), lerp(a.scale, b.scale, t)};
}

} // namespace nt
