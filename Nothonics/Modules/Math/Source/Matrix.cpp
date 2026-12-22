#include <Nothonics/Math/Matrix.h>

namespace nt {

Mat3 Mat3::rotationX(f32 angle) {
    f32 s, c;
    sinCos(angle, s, c);
    return fromColumns({1, 0, 0}, {0, c, s}, {0, -s, c});
}

Mat3 Mat3::rotationY(f32 angle) {
    f32 s, c;
    sinCos(angle, s, c);
    return fromColumns({c, 0, -s}, {0, 1, 0}, {s, 0, c});
}

Mat3 Mat3::rotationZ(f32 angle) {
    f32 s, c;
    sinCos(angle, s, c);
    return fromColumns({c, s, 0}, {-s, c, 0}, {0, 0, 1});
}

Mat3 Mat3::rotationAxisAngle(Vec3 axis, f32 angle) {
    f32 s, c;
    sinCos(angle, s, c);
    const f32 t = 1.0f - c;
    const Vec3 a = axis;
    return fromColumns({t * a.x * a.x + c, t * a.x * a.y + s * a.z, t * a.x * a.z - s * a.y},
                       {t * a.x * a.y - s * a.z, t * a.y * a.y + c, t * a.y * a.z + s * a.x},
                       {t * a.x * a.z + s * a.y, t * a.y * a.z - s * a.x, t * a.z * a.z + c});
}

Mat3 inverse(const Mat3& m) {
    // The inverse is the transposed matrix of cofactors divided by the determinant; with columns
    // a, b, c the cofactor rows are b x c, c x a, a x b.
    const Vec3& a = m.columns[0];
    const Vec3& b = m.columns[1];
    const Vec3& c = m.columns[2];
    const Vec3 r0 = cross(b, c);
    const Vec3 r1 = cross(c, a);
    const Vec3 r2 = cross(a, b);
    const f32 inverseDeterminant = 1.0f / dot(a, r0);
    return Mat3::fromRows(r0 * inverseDeterminant, r1 * inverseDeterminant, r2 * inverseDeterminant);
}

Mat4 transpose(const Mat4& m) { return Mat4::fromRows(m.columns[0], m.columns[1], m.columns[2], m.columns[3]); }

namespace {

// 2x2 sub-determinants of the top two rows (s) and bottom two rows (c), shared by the
// determinant and the inverse (Laplace expansion by complementary minors).
struct Minors {
    f32 s0, s1, s2, s3, s4, s5;
    f32 c0, c1, c2, c3, c4, c5;
};

Minors minors(const Mat4& m) {
    Minors r;
    r.s0 = m(0, 0) * m(1, 1) - m(1, 0) * m(0, 1);
    r.s1 = m(0, 0) * m(1, 2) - m(1, 0) * m(0, 2);
    r.s2 = m(0, 0) * m(1, 3) - m(1, 0) * m(0, 3);
    r.s3 = m(0, 1) * m(1, 2) - m(1, 1) * m(0, 2);
    r.s4 = m(0, 1) * m(1, 3) - m(1, 1) * m(0, 3);
    r.s5 = m(0, 2) * m(1, 3) - m(1, 2) * m(0, 3);
    r.c5 = m(2, 2) * m(3, 3) - m(3, 2) * m(2, 3);
    r.c4 = m(2, 1) * m(3, 3) - m(3, 1) * m(2, 3);
    r.c3 = m(2, 1) * m(3, 2) - m(3, 1) * m(2, 2);
    r.c2 = m(2, 0) * m(3, 3) - m(3, 0) * m(2, 3);
    r.c1 = m(2, 0) * m(3, 2) - m(3, 0) * m(2, 2);
    r.c0 = m(2, 0) * m(3, 1) - m(3, 0) * m(2, 1);
    return r;
}

f32 determinantOf(const Minors& r) {
    return r.s0 * r.c5 - r.s1 * r.c4 + r.s2 * r.c3 + r.s3 * r.c2 - r.s4 * r.c1 + r.s5 * r.c0;
}

} // namespace

f32 determinant(const Mat4& m) { return determinantOf(minors(m)); }

Mat4 inverse(const Mat4& m) {
    const Minors r = minors(m);
    const f32 k = 1.0f / determinantOf(r);
    Mat4 b;
    b(0, 0) = (m(1, 1) * r.c5 - m(1, 2) * r.c4 + m(1, 3) * r.c3) * k;
    b(0, 1) = (-m(0, 1) * r.c5 + m(0, 2) * r.c4 - m(0, 3) * r.c3) * k;
    b(0, 2) = (m(3, 1) * r.s5 - m(3, 2) * r.s4 + m(3, 3) * r.s3) * k;
    b(0, 3) = (-m(2, 1) * r.s5 + m(2, 2) * r.s4 - m(2, 3) * r.s3) * k;
    b(1, 0) = (-m(1, 0) * r.c5 + m(1, 2) * r.c2 - m(1, 3) * r.c1) * k;
    b(1, 1) = (m(0, 0) * r.c5 - m(0, 2) * r.c2 + m(0, 3) * r.c1) * k;
    b(1, 2) = (-m(3, 0) * r.s5 + m(3, 2) * r.s2 - m(3, 3) * r.s1) * k;
    b(1, 3) = (m(2, 0) * r.s5 - m(2, 2) * r.s2 + m(2, 3) * r.s1) * k;
    b(2, 0) = (m(1, 0) * r.c4 - m(1, 1) * r.c2 + m(1, 3) * r.c0) * k;
    b(2, 1) = (-m(0, 0) * r.c4 + m(0, 1) * r.c2 - m(0, 3) * r.c0) * k;
    b(2, 2) = (m(3, 0) * r.s4 - m(3, 1) * r.s2 + m(3, 3) * r.s0) * k;
    b(2, 3) = (-m(2, 0) * r.s4 + m(2, 1) * r.s2 - m(2, 3) * r.s0) * k;
    b(3, 0) = (-m(1, 0) * r.c3 + m(1, 1) * r.c1 - m(1, 2) * r.c0) * k;
    b(3, 1) = (m(0, 0) * r.c3 - m(0, 1) * r.c1 + m(0, 2) * r.c0) * k;
    b(3, 2) = (-m(3, 0) * r.s3 + m(3, 1) * r.s1 - m(3, 2) * r.s0) * k;
    b(3, 3) = (m(2, 0) * r.s3 - m(2, 1) * r.s1 + m(2, 2) * r.s0) * k;
    return b;
}

Mat4 affineInverse(const Mat4& m) {
    const Mat3 linearInverse = inverse(m.upperLeft());
    return Mat4::fromMat3(linearInverse, -(linearInverse * m.translationPart()));
}

Mat3x4 inverse(const Mat3x4& m) {
    const Mat3 linearInverse = inverse(m.linear());
    return Mat3x4::fromMat3(linearInverse, -(linearInverse * m.translation()));
}

} // namespace nt
