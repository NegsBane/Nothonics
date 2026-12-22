#include <Nothonics/Math/Euler.h>

namespace nt {
namespace {

struct Axes {
    u32 first, second, third;
    bool odd; // (first, second, third) is an odd permutation of (0, 1, 2)
};

Axes axesOf(EulerOrder order) {
    switch (order) {
    case EulerOrder::XYZ: return {0, 1, 2, false};
    case EulerOrder::YZX: return {1, 2, 0, false};
    case EulerOrder::ZXY: return {2, 0, 1, false};
    case EulerOrder::XZY: return {0, 2, 1, true};
    case EulerOrder::YXZ: return {1, 0, 2, true};
    case EulerOrder::ZYX: return {2, 1, 0, true};
    }
    return {0, 1, 2, false};
}

Quat axisRotation(u32 axis, f32 angle) {
    Vec3 unit{};
    unit[axis] = 1.0f;
    return Quat::fromAxisAngle(unit, angle);
}

} // namespace

Quat quatFromEuler(Vec3 angles, EulerOrder order) {
    const Axes a = axesOf(order);
    return axisRotation(a.third, angles[a.third]) * axisRotation(a.second, angles[a.second]) *
           axisRotation(a.first, angles[a.first]);
}

Mat3 mat3FromEuler(Vec3 angles, EulerOrder order) { return quatFromEuler(angles, order).toMat3(); }

Vec3 eulerFromMat3(const Mat3& m, EulerOrder order) {
    // Shoemake, "Euler Angle Conversion" (Graphics Gems IV), static-frame form. Reading the
    // matrix with its axes relabelled (i, j, k) -> (0, 1, 2) turns every order into XYZ. For an odd
    // relabelling that is a reflection, which negates every rotation angle, so negate them back.
    const Axes a = axesOf(order);
    const u32 i = a.first;
    const u32 j = a.second;
    const u32 k = a.third;
    const f32 sign = a.odd ? -1.0f : 1.0f;

    // R = Rz(c) Ry(b) Rx(a) in the relabelled frame:
    //   R(2,0) = -sin b,  R(2,1) = sin a cos b,  R(2,2) = cos a cos b,
    //   R(1,0) = cos b sin c,  R(0,0) = cos b cos c.
    f32 first, second, third;
    const f32 cosSecond = sqrt(m(i, i) * m(i, i) + m(j, i) * m(j, i));
    if (cosSecond > 1e-6f) {
        first = atan2(m(k, j), m(k, k));
        second = atan2(-m(k, i), cosSecond);
        third = atan2(m(j, i), m(i, i));
    } else { // gimbal lock: the first and third axes coincide; put all of it in the first angle
        first = atan2(-m(j, k), m(j, j));
        second = atan2(-m(k, i), cosSecond);
        third = 0.0f;
    }

    Vec3 angles{};
    angles[i] = first * sign;
    angles[j] = second * sign;
    angles[k] = third * sign;
    return angles;
}

Vec3 eulerFromQuat(Quat rotation, EulerOrder order) { return eulerFromMat3(rotation.toMat3(), order); }

} // namespace nt
