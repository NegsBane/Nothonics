#pragma once

#include <Nothonics/Math/Quaternion.h>

namespace nt {

// A rigid transform (rotation then translation) as a unit dual quaternion real + e*dual, with
// dual = 0.5 * (t, 0) * real. Blending dual quaternions (skinning) keeps volume where blending
// matrices collapses joints into the "candy wrapper" artifact.
struct DualQuat {
    Quat real{};
    Quat dual{0.0f, 0.0f, 0.0f, 0.0f};

    static constexpr DualQuat identity() { return {}; }
    static constexpr DualQuat fromRotationTranslation(Quat rotation, Vec3 translation) {
        return {rotation, Quat{translation.x, translation.y, translation.z, 0.0f} * rotation * 0.5f};
    }
    static constexpr DualQuat fromTranslation(Vec3 translation) { return fromRotationTranslation({}, translation); }

    constexpr Quat rotation() const { return real; }
    constexpr Vec3 translation() const {
        const Quat t = dual * conjugate(real) * 2.0f;
        return t.vector();
    }

    constexpr Vec3 transformPoint(Vec3 p) const { return real.rotate(p) + translation(); }
    constexpr Vec3 transformVector(Vec3 v) const { return real.rotate(v); }

    // a * b applies b first, then a.
    constexpr DualQuat operator*(const DualQuat& b) const { return {real * b.real, real * b.dual + dual * b.real}; }
    constexpr DualQuat operator*(f32 s) const { return {real * s, dual * s}; }
    constexpr DualQuat operator+(const DualQuat& b) const { return {real + b.real, dual + b.dual}; }

    Mat4 toMat4() const { return Mat4::fromMat3(real.toMat3(), translation()); }
};

constexpr DualQuat conjugate(const DualQuat& d) { return {conjugate(d.real), conjugate(d.dual)}; }

inline DualQuat normalize(const DualQuat& d) {
    const f32 len = length(d.real);
    if (len <= 0.0f) {
        return {};
    }
    const f32 inv = 1.0f / len;
    const Quat real = d.real * inv;
    Quat dual = d.dual * inv;
    dual = dual - real * dot(real, dual); // make the dual part orthogonal to the real part
    return {real, dual};
}

// For a unit dual quaternion the inverse is the quaternion conjugate of both parts.
constexpr DualQuat inverse(const DualQuat& d) { return conjugate(d); }

// Dual-quaternion linear blending (Kavan et al.): weights need not sum to 1.
inline DualQuat blend(const DualQuat* transforms, const f32* weights, u32 count) {
    DualQuat sum{Quat{0, 0, 0, 0}, Quat{0, 0, 0, 0}};
    if (count == 0) {
        return {};
    }
    const Quat pivot = transforms[0].real;
    for (u32 i = 0; i < count; ++i) {
        // Keep every rotation in the same hemisphere as the first, or blends take the long way.
        const f32 w = dot(transforms[i].real, pivot) < 0.0f ? -weights[i] : weights[i];
        sum = sum + transforms[i] * w;
    }
    return normalize(sum);
}

// Screw-linear-ish interpolation by normalized blending; exact endpoints, good for small steps.
inline DualQuat lerp(const DualQuat& a, const DualQuat& b, f32 t) {
    const DualQuat items[2] = {a, b};
    const f32 weights[2] = {1.0f - t, t};
    return blend(items, weights, 2);
}

} // namespace nt
