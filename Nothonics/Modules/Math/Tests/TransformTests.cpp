#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/DualQuaternion.h>
#include <Nothonics/Math/Euler.h>
#include <Nothonics/Math/Projection.h>
#include <Nothonics/Math/Transform.h>
#include <Nothonics/Test/Test.h>

using namespace nt;

namespace {

Vec3 randomVec3(Random& rng, f32 range) {
    return {rng.nextFloat(-range, range), rng.nextFloat(-range, range), rng.nextFloat(-range, range)};
}
Vec3 randomUnit(Random& rng) {
    for (;;) {
        const Vec3 v = randomVec3(rng, 1.0f);
        const f32 l = lengthSquared(v);
        if (l > 0.01f && l <= 1.0f) {
            return v / sqrt(l);
        }
    }
}
Quat randomRotation(Random& rng) { return Quat::fromAxisAngle(randomUnit(rng), rng.nextFloat(-kPi, kPi)); }

f32 maxDifference(const Mat3& a, const Mat3& b) {
    f32 worst = 0.0f;
    for (u32 c = 0; c < 3; ++c) {
        for (u32 r = 0; r < 3; ++r) {
            worst = max(worst, abs(a(r, c) - b(r, c)));
        }
    }
    return worst;
}
f32 maxDifference(const Mat4& a, const Mat4& b) {
    f32 worst = 0.0f;
    for (u32 c = 0; c < 4; ++c) {
        for (u32 r = 0; r < 4; ++r) {
            worst = max(worst, abs(a(r, c) - b(r, c)));
        }
    }
    return worst;
}
f32 difference(Vec3 a, Vec3 b) { return length(a - b); }

} // namespace

// --- Matrices ------------------------------------------------------------------------------------

NT_TEST(Matrix, RotationsFollowRightHandRule) {
    // +90 degrees about Z takes +X to +Y; about X takes +Y to +Z; about Y takes +Z to +X.
    NT_EXPECT(difference(Mat3::rotationZ(kHalfPi) * Vec3{1, 0, 0}, {0, 1, 0}) < 1e-6f);
    NT_EXPECT(difference(Mat3::rotationX(kHalfPi) * Vec3{0, 1, 0}, {0, 0, 1}) < 1e-6f);
    NT_EXPECT(difference(Mat3::rotationY(kHalfPi) * Vec3{0, 0, 1}, {1, 0, 0}) < 1e-6f);
    NT_EXPECT(maxDifference(Mat3::rotationAxisAngle({0, 0, 1}, 0.4f), Mat3::rotationZ(0.4f)) < 1e-6f);
    NT_EXPECT_NEAR(determinant(Mat3::rotationAxisAngle(normalize(Vec3{1, 2, 3}), 1.1f)), 1.0, 1e-6);
    // Column-major storage, m(row, column) access.
    const Mat4 t = Mat4::translation({1, 2, 3});
    NT_EXPECT_EQ(t(0, 3), 1.0f);
    NT_EXPECT_EQ(t.columns[3].y, 2.0f);
    NT_EXPECT(t.transformPoint({1, 1, 1}) == (Vec3{2, 3, 4}));
    NT_EXPECT(t.transformVector({1, 1, 1}) == (Vec3{1, 1, 1}));
}

NT_TEST(Matrix, Inverses) {
    Random rng(5);
    for (int i = 0; i < 200; ++i) {
        Mat3 m3;
        Mat4 m4;
        for (u32 c = 0; c < 3; ++c) {
            m3.columns[c] = randomVec3(rng, 2.0f);
        }
        for (u32 c = 0; c < 4; ++c) {
            m4.columns[c] = Vec4{randomVec3(rng, 2.0f), rng.nextFloat(-2.0f, 2.0f)};
        }
        if (abs(determinant(m3)) > 0.1f) {
            NT_EXPECT(maxDifference(m3 * inverse(m3), Mat3{}) < 1e-4f);
        }
        if (abs(determinant(m4)) > 0.1f) {
            NT_EXPECT(maxDifference(m4 * inverse(m4), Mat4{}) < 1e-4f);
            NT_EXPECT(maxDifference(transpose(transpose(m4)), m4) == 0.0f);
            NT_EXPECT_NEAR(determinant(m4) * determinant(inverse(m4)), 1.0, 1e-3);
        }

        // Affine forms agree with the general inverse.
        const Mat3 linear = randomRotation(rng).toMat3() * Mat3::scale({1.5f, 0.5f, 2.0f});
        const Vec3 translation = randomVec3(rng, 10.0f);
        const Mat4 affine = Mat4::fromMat3(linear, translation);
        NT_EXPECT(maxDifference(affineInverse(affine), inverse(affine)) < 1e-4f);
        const Mat3x4 compact = Mat3x4::fromMat3(linear, translation);
        NT_EXPECT(maxDifference(inverse(compact).toMat4(), inverse(affine)) < 1e-4f);
        NT_EXPECT(maxDifference(compact.toMat4(), affine) == 0.0f);
    }
}

NT_TEST(Matrix, Mat3x4Composition) {
    Random rng(6);
    for (int i = 0; i < 100; ++i) {
        const Mat3x4 a = Mat3x4::fromMat3(randomRotation(rng).toMat3() * 1.5f, randomVec3(rng, 5.0f));
        const Mat3x4 b = Mat3x4::fromMat3(randomRotation(rng).toMat3() * 0.5f, randomVec3(rng, 5.0f));
        NT_EXPECT(maxDifference((a * b).toMat4(), a.toMat4() * b.toMat4()) < 1e-5f);
        const Vec3 p = randomVec3(rng, 3.0f);
        NT_EXPECT(difference((a * b).transformPoint(p), a.transformPoint(b.transformPoint(p))) < 1e-4f);
    }
}

// --- Projection ----------------------------------------------------------------------------------

NT_TEST(Projection, ReversedZDepth) {
    const f32 nearPlane = 0.1f;
    const f32 farPlane = 100.0f;
    const f32 fovY = 60.0f * kDegreesToRadians;
    const f32 aspect = 16.0f / 9.0f;
    const Mat4 p = perspectiveReversedZ(fovY, aspect, nearPlane, farPlane);
    NT_EXPECT_NEAR(p.projectPoint({0, 0, -nearPlane}).z, 1.0, 1e-6);
    NT_EXPECT_NEAR(p.projectPoint({0, 0, -farPlane}).z, 0.0, 1e-6);
    // Depth decreases monotonically with distance.
    NT_EXPECT(p.projectPoint({0, 0, -1.0f}).z > p.projectPoint({0, 0, -2.0f}).z);
    // The frustum edges land on clip-space +-1 (y up).
    const f32 halfHeight = tan(fovY * 0.5f) * 5.0f;
    NT_EXPECT_NEAR(p.projectPoint({0, halfHeight, -5.0f}).y, 1.0, 1e-5);
    NT_EXPECT_NEAR(p.projectPoint({halfHeight * aspect, 0, -5.0f}).x, 1.0, 1e-5);

    const Mat4 infinite = perspectiveInfiniteReversedZ(fovY, aspect, nearPlane);
    NT_EXPECT_NEAR(infinite.projectPoint({0, 0, -nearPlane}).z, 1.0, 1e-6);
    NT_EXPECT_NEAR(infinite.projectPoint({0, 0, -2.0f * nearPlane}).z, 0.5, 1e-6);
    NT_EXPECT(infinite.projectPoint({0, 0, -1e7f}).z > 0.0f);
    NT_EXPECT(infinite.projectPoint({0, 0, -1e7f}).z < 1e-7f);

    const Mat4 ortho = orthographicReversedZ(-4.0f, 4.0f, -2.0f, 2.0f, 1.0f, 11.0f);
    NT_EXPECT_NEAR(ortho.projectPoint({0, 0, -1.0f}).z, 1.0, 1e-6);
    NT_EXPECT_NEAR(ortho.projectPoint({0, 0, -11.0f}).z, 0.0, 1e-6);
    NT_EXPECT_NEAR(ortho.projectPoint({4.0f, -2.0f, -5.0f}).x, 1.0, 1e-6);
    NT_EXPECT_NEAR(ortho.projectPoint({4.0f, -2.0f, -5.0f}).y, -1.0, 1e-6);
}

NT_TEST(Projection, LookAt) {
    const Vec3 eye{3, 4, 5};
    const Vec3 target{-1, 0, 2};
    const Mat4 view = lookAt(eye, target);
    NT_EXPECT(difference(view.transformPoint(eye), {}) < 1e-5f);
    // The target lies straight ahead, down -Z.
    const Vec3 t = view.transformPoint(target);
    NT_EXPECT(abs(t.x) < 1e-5f && abs(t.y) < 1e-5f);
    NT_EXPECT_NEAR(t.z, -length(target - eye), 1e-5);
    // World up stays up in the view.
    NT_EXPECT(view.transformVector({0, 1, 0}).y > 0.0f);
}

// --- Quaternions ---------------------------------------------------------------------------------

NT_TEST(Quaternion, MatchesMatrices) {
    Random rng(11);
    for (int i = 0; i < 200; ++i) {
        const Vec3 axis = randomUnit(rng);
        const f32 angle = rng.nextFloat(-kPi, kPi);
        const Quat q = Quat::fromAxisAngle(axis, angle);
        const Mat3 m = Mat3::rotationAxisAngle(axis, angle);
        NT_EXPECT(maxDifference(q.toMat3(), m) < 1e-5f);
        const Vec3 v = randomVec3(rng, 4.0f);
        NT_EXPECT(difference(q.rotate(v), m * v) < 1e-5f);

        // fromMat3 recovers q up to sign.
        const Quat back = Quat::fromMat3(m);
        NT_EXPECT_NEAR(abs(dot(back, q)), 1.0, 1e-5);

        // Composition order matches matrices: (a * b) applies b first.
        const Quat a = randomRotation(rng);
        NT_EXPECT(difference((a * q).rotate(v), a.rotate(q.rotate(v))) < 1e-4f);
        NT_EXPECT(maxDifference((a * q).toMat3(), a.toMat3() * m) < 1e-5f);
        NT_EXPECT(difference(inverse(q).rotate(q.rotate(v)), v) < 1e-4f);

        Vec3 outAxis;
        f32 outAngle;
        q.toAxisAngle(outAxis, outAngle);
        NT_EXPECT_NEAR(outAngle, abs(angle), 1e-4);
        if (abs(angle) > 1e-3f) {
            NT_EXPECT(difference(outAxis * sign(angle), axis) < 1e-3f);
        }
    }
}

NT_TEST(Quaternion, FromToAndLookRotation) {
    Random rng(12);
    for (int i = 0; i < 200; ++i) {
        const Vec3 from = randomUnit(rng);
        const Vec3 to = randomUnit(rng);
        NT_EXPECT(difference(Quat::fromTo(from, to).rotate(from), to) < 1e-5f);
        NT_EXPECT(difference(Quat::fromTo(from, -from).rotate(from), -from) < 1e-5f);
        NT_EXPECT(difference(Quat::fromTo(from, from).rotate(from), from) < 1e-6f);

        const Quat look = Quat::lookRotation(to);
        NT_EXPECT(difference(look.rotate({0, 0, -1}), to) < 1e-5f);
        if (abs(to.y) < 0.99f) {
            NT_EXPECT(look.rotate({0, 1, 0}).y > 0.0f); // up stays up
            NT_EXPECT(abs(look.rotate({1, 0, 0}).y) < 1e-5f); // no roll
        }
    }
}

NT_TEST(Quaternion, Interpolation) {
    const Quat a = Quat::fromAxisAngle({0, 1, 0}, 0.0f);
    const Quat b = Quat::fromAxisAngle({0, 1, 0}, 2.0f);
    NT_EXPECT_NEAR(dot(slerp(a, b, 0.0f), a), 1.0, 1e-6);
    NT_EXPECT_NEAR(dot(slerp(a, b, 1.0f), b), 1.0, 1e-6);
    // Constant angular speed: a quarter of the way is a quarter of the angle.
    NT_EXPECT_NEAR(angleBetween(a, slerp(a, b, 0.25f)), 0.5, 1e-5);
    NT_EXPECT_NEAR(angleBetween(a, slerp(a, b, 0.5f)), 1.0, 1e-5);
    NT_EXPECT_NEAR(length(nlerp(a, b, 0.3f)), 1.0, 1e-6);
    // The shorter arc is taken even when the inputs are in opposite hemispheres.
    NT_EXPECT_NEAR(angleBetween(a, slerp(a, -b, 0.5f)), 1.0, 1e-5);
    NT_EXPECT_NEAR(angleBetween(a, b), 2.0, 1e-5);
}

// --- Euler angles --------------------------------------------------------------------------------

NT_TEST(Euler, OrderSemantics) {
    // XYZ: X first, then Y, then Z about the fixed axes, so R = Rz * Ry * Rx.
    const Vec3 angles{0.3f, -0.5f, 0.9f};
    const Mat3 expected = Mat3::rotationZ(angles.z) * Mat3::rotationY(angles.y) * Mat3::rotationX(angles.x);
    NT_EXPECT(maxDifference(mat3FromEuler(angles, EulerOrder::XYZ), expected) < 1e-5f);
    const Mat3 zyx = Mat3::rotationX(angles.x) * Mat3::rotationY(angles.y) * Mat3::rotationZ(angles.z);
    NT_EXPECT(maxDifference(mat3FromEuler(angles, EulerOrder::ZYX), zyx) < 1e-5f);
    const Mat3 yxz = Mat3::rotationZ(angles.z) * Mat3::rotationX(angles.x) * Mat3::rotationY(angles.y);
    NT_EXPECT(maxDifference(mat3FromEuler(angles, EulerOrder::YXZ), yxz) < 1e-5f);
}

NT_TEST(Euler, RoundTripsInEveryOrder) {
    Random rng(13);
    const EulerOrder orders[] = {EulerOrder::XYZ, EulerOrder::XZY, EulerOrder::YXZ,
                                 EulerOrder::YZX, EulerOrder::ZXY, EulerOrder::ZYX};
    const u32 middleAxis[] = {1, 2, 0, 2, 0, 1};
    for (u32 o = 0; o < 6; ++o) {
        for (int i = 0; i < 200; ++i) {
            Vec3 angles{rng.nextFloat(-3.0f, 3.0f), rng.nextFloat(-3.0f, 3.0f), rng.nextFloat(-3.0f, 3.0f)};
            angles[middleAxis[o]] = rng.nextFloat(-1.5f, 1.5f);
            const Vec3 back = eulerFromMat3(mat3FromEuler(angles, orders[o]), orders[o]);
            if (!NT_EXPECT(difference(back, angles) < 1e-3f)) {
                return;
            }
            const Vec3 viaQuat = eulerFromQuat(quatFromEuler(angles, orders[o]), orders[o]);
            NT_EXPECT(difference(viaQuat, angles) < 1e-3f);
        }
    }
}

NT_TEST(Euler, GimbalLockReproducesRotation) {
    const EulerOrder orders[] = {EulerOrder::XYZ, EulerOrder::XZY, EulerOrder::YXZ,
                                 EulerOrder::YZX, EulerOrder::ZXY, EulerOrder::ZYX};
    const u32 middleAxis[] = {1, 2, 0, 2, 0, 1};
    for (u32 o = 0; o < 6; ++o) {
        Vec3 angles{0.4f, 0.4f, 0.4f};
        angles[middleAxis[o]] = kHalfPi;
        const Mat3 m = mat3FromEuler(angles, orders[o]);
        const Mat3 rebuilt = mat3FromEuler(eulerFromMat3(m, orders[o]), orders[o]);
        NT_EXPECT(maxDifference(m, rebuilt) < 1e-3f);
    }
}

// --- Transform and dual quaternions -----------------------------------------------------------

NT_TEST(Transform, MatchesMatrices) {
    Random rng(14);
    for (int i = 0; i < 100; ++i) {
        const Transform t{randomVec3(rng, 10.0f), randomRotation(rng), {1.5f, 0.5f, 2.0f}};
        const Vec3 p = randomVec3(rng, 3.0f);
        NT_EXPECT(difference(t.transformPoint(p), t.toMat4().transformPoint(p)) < 1e-4f);
        NT_EXPECT(difference(t.transformVector(p), t.toMat3x4().transformVector(p)) < 1e-4f);

        // Uniform scale: inverse and composition are exact.
        const Transform u{randomVec3(rng, 10.0f), randomRotation(rng), Vec3{1.7f}};
        const Transform child{randomVec3(rng, 2.0f), randomRotation(rng), Vec3{0.6f}};
        NT_EXPECT(difference(inverse(u).transformPoint(u.transformPoint(p)), p) < 1e-4f);
        NT_EXPECT(maxDifference((u * child).toMat4(), u.toMat4() * child.toMat4()) < 1e-4f);
    }
    const Transform a = Transform::fromTranslation({0, 0, 0});
    const Transform b = Transform::fromTranslation({10, 0, 0});
    NT_EXPECT(difference(lerp(a, b, 0.25f).translation, {2.5f, 0, 0}) < 1e-6f);
}

NT_TEST(DualQuaternion, RigidTransforms) {
    Random rng(15);
    for (int i = 0; i < 100; ++i) {
        const Quat r = randomRotation(rng);
        const Vec3 t = randomVec3(rng, 10.0f);
        const DualQuat d = DualQuat::fromRotationTranslation(r, t);
        const Vec3 p = randomVec3(rng, 3.0f);
        NT_EXPECT(difference(d.translation(), t) < 1e-4f);
        NT_EXPECT(difference(d.transformPoint(p), r.rotate(p) + t) < 1e-4f);
        NT_EXPECT(maxDifference(d.toMat4(), Mat4::fromMat3(r.toMat3(), t)) < 1e-4f);

        const DualQuat e = DualQuat::fromRotationTranslation(randomRotation(rng), randomVec3(rng, 5.0f));
        NT_EXPECT(difference((d * e).transformPoint(p), d.transformPoint(e.transformPoint(p))) < 1e-3f);
        NT_EXPECT(difference(inverse(d).transformPoint(d.transformPoint(p)), p) < 1e-3f);

        // Blending a transform with itself (in either sign) changes nothing.
        const DualQuat same[2] = {d, d * -1.0f};
        const f32 weights[2] = {0.3f, 0.7f};
        NT_EXPECT(difference(blend(same, weights, 2).transformPoint(p), d.transformPoint(p)) < 1e-3f);
    }
    // Halfway between two pure translations is the midpoint.
    const DualQuat mid = lerp(DualQuat::fromTranslation({0, 0, 0}), DualQuat::fromTranslation({4, 2, 0}), 0.5f);
    NT_EXPECT(difference(mid.translation(), {2, 1, 0}) < 1e-5f);
}
