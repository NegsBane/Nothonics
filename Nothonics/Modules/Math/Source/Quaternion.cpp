#include <Nothonics/Math/Quaternion.h>

namespace nt {

Quat Quat::fromAxisAngle(Vec3 axis, f32 angle) {
    f32 s, c;
    sinCos(angle * 0.5f, s, c);
    return {axis.x * s, axis.y * s, axis.z * s, c};
}

Quat Quat::fromTo(Vec3 from, Vec3 to) {
    const f32 d = dot(from, to);
    if (d < -0.999999f) {
        // Opposite vectors: rotate 180 degrees about any axis perpendicular to `from`.
        Vec3 axis = cross(Vec3{1, 0, 0}, from);
        if (lengthSquared(axis) < 1e-6f) {
            axis = cross(Vec3{0, 1, 0}, from);
        }
        return fromAxisAngle(normalize(axis), kPi);
    }
    const Vec3 c = cross(from, to);
    return normalize(Quat{c.x, c.y, c.z, 1.0f + d});
}

Quat Quat::fromMat3(const Mat3& m) {
    // Shepperd's method: pivot on the largest of the diagonal-derived terms for stability.
    const f32 trace = m(0, 0) + m(1, 1) + m(2, 2);
    Quat q;
    if (trace > 0.0f) {
        const f32 s = sqrt(trace + 1.0f) * 2.0f;
        q = {(m(2, 1) - m(1, 2)) / s, (m(0, 2) - m(2, 0)) / s, (m(1, 0) - m(0, 1)) / s, 0.25f * s};
    } else if (m(0, 0) > m(1, 1) && m(0, 0) > m(2, 2)) {
        const f32 s = sqrt(1.0f + m(0, 0) - m(1, 1) - m(2, 2)) * 2.0f;
        q = {0.25f * s, (m(0, 1) + m(1, 0)) / s, (m(0, 2) + m(2, 0)) / s, (m(2, 1) - m(1, 2)) / s};
    } else if (m(1, 1) > m(2, 2)) {
        const f32 s = sqrt(1.0f + m(1, 1) - m(0, 0) - m(2, 2)) * 2.0f;
        q = {(m(0, 1) + m(1, 0)) / s, 0.25f * s, (m(1, 2) + m(2, 1)) / s, (m(0, 2) - m(2, 0)) / s};
    } else {
        const f32 s = sqrt(1.0f + m(2, 2) - m(0, 0) - m(1, 1)) * 2.0f;
        q = {(m(0, 2) + m(2, 0)) / s, (m(1, 2) + m(2, 1)) / s, 0.25f * s, (m(1, 0) - m(0, 1)) / s};
    }
    return normalize(q);
}

Quat Quat::lookRotation(Vec3 forward, Vec3 up) {
    const Vec3 back = -normalize(forward);
    const Vec3 right = normalize(cross(up, back));
    const Vec3 trueUp = cross(back, right);
    return fromMat3(Mat3::fromColumns(right, trueUp, back));
}

Mat3 Quat::toMat3() const {
    const f32 xx = x * x, yy = y * y, zz = z * z;
    const f32 xy = x * y, xz = x * z, yz = y * z;
    const f32 wx = w * x, wy = w * y, wz = w * z;
    return Mat3::fromColumns({1.0f - 2.0f * (yy + zz), 2.0f * (xy + wz), 2.0f * (xz - wy)},
                             {2.0f * (xy - wz), 1.0f - 2.0f * (xx + zz), 2.0f * (yz + wx)},
                             {2.0f * (xz + wy), 2.0f * (yz - wx), 1.0f - 2.0f * (xx + yy)});
}

void Quat::toAxisAngle(Vec3& axis, f32& angle) const {
    const Quat q = w < 0.0f ? -*this : *this; // the shorter of the two equivalent rotations
    const f32 sinHalf = length(q.vector());
    angle = 2.0f * atan2(sinHalf, q.w);
    axis = sinHalf > 1e-7f ? q.vector() / sinHalf : Vec3{1, 0, 0};
}

Quat nlerp(Quat a, Quat b, f32 t) {
    if (dot(a, b) < 0.0f) {
        b = -b;
    }
    return normalize(a + (b - a) * t);
}

Quat slerp(Quat a, Quat b, f32 t) {
    f32 cosTheta = dot(a, b);
    if (cosTheta < 0.0f) {
        b = -b;
        cosTheta = -cosTheta;
    }
    if (cosTheta > 0.9995f) {
        return nlerp(a, b, t); // nearly parallel: avoid dividing by sin(theta) ~ 0
    }
    const f32 theta = acos(cosTheta);
    const f32 sinTheta = sin(theta);
    const f32 wa = sin((1.0f - t) * theta) / sinTheta;
    const f32 wb = sin(t * theta) / sinTheta;
    return a * wa + b * wb;
}

f32 angleBetween(Quat a, Quat b) {
    const f32 d = min(abs(dot(a, b)), 1.0f);
    return 2.0f * acos(d);
}

} // namespace nt
