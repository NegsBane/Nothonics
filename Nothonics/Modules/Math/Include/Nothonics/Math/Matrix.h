#pragma once

#include <Nothonics/Math/Vector.h>

// Matrices use column vectors (v' = M * v) and column-major storage; m(row, column) reads an
// element. Coordinate system: right-handed, +Y up, the camera looks down -Z. Angles in radians.
namespace nt {

struct Mat3 {
    Vec3 columns[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};

    static constexpr Mat3 identity() { return {}; }
    static constexpr Mat3 fromColumns(Vec3 c0, Vec3 c1, Vec3 c2) {
        Mat3 m;
        m.columns[0] = c0;
        m.columns[1] = c1;
        m.columns[2] = c2;
        return m;
    }
    static constexpr Mat3 fromRows(Vec3 r0, Vec3 r1, Vec3 r2) {
        return fromColumns({r0.x, r1.x, r2.x}, {r0.y, r1.y, r2.y}, {r0.z, r1.z, r2.z});
    }
    static constexpr Mat3 scale(Vec3 s) { return fromColumns({s.x, 0, 0}, {0, s.y, 0}, {0, 0, s.z}); }
    static Mat3 rotationX(f32 angle);
    static Mat3 rotationY(f32 angle);
    static Mat3 rotationZ(f32 angle);
    // axis must be unit length.
    static Mat3 rotationAxisAngle(Vec3 axis, f32 angle);

    constexpr f32 operator()(u32 row, u32 column) const { return columns[column][row]; }
    constexpr f32& operator()(u32 row, u32 column) { return columns[column][row]; }
    constexpr Vec3 row(u32 r) const { return {columns[0][r], columns[1][r], columns[2][r]}; }

    constexpr Vec3 operator*(Vec3 v) const { return columns[0] * v.x + columns[1] * v.y + columns[2] * v.z; }
    constexpr Mat3 operator*(const Mat3& b) const { return fromColumns(*this * b.columns[0], *this * b.columns[1], *this * b.columns[2]); }
    constexpr Mat3 operator*(f32 s) const { return fromColumns(columns[0] * s, columns[1] * s, columns[2] * s); }
    constexpr bool operator==(const Mat3&) const = default;
};

constexpr Mat3 transpose(const Mat3& m) { return Mat3::fromRows(m.columns[0], m.columns[1], m.columns[2]); }
constexpr f32 determinant(const Mat3& m) { return dot(m.columns[0], cross(m.columns[1], m.columns[2])); }
// The inverse of a non-singular matrix (a singular one yields non-finite values).
Mat3 inverse(const Mat3& m);

struct Mat4 {
    Vec4 columns[4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};

    static constexpr Mat4 identity() { return {}; }
    static constexpr Mat4 fromColumns(Vec4 c0, Vec4 c1, Vec4 c2, Vec4 c3) {
        Mat4 m;
        m.columns[0] = c0;
        m.columns[1] = c1;
        m.columns[2] = c2;
        m.columns[3] = c3;
        return m;
    }
    static constexpr Mat4 fromRows(Vec4 r0, Vec4 r1, Vec4 r2, Vec4 r3) {
        return fromColumns({r0.x, r1.x, r2.x, r3.x}, {r0.y, r1.y, r2.y, r3.y}, {r0.z, r1.z, r2.z, r3.z},
                           {r0.w, r1.w, r2.w, r3.w});
    }
    // Rotation/scale part plus translation.
    static constexpr Mat4 fromMat3(const Mat3& m, Vec3 translation = {}) {
        return fromColumns({m.columns[0], 0}, {m.columns[1], 0}, {m.columns[2], 0}, {translation, 1});
    }
    static constexpr Mat4 translation(Vec3 t) { return fromColumns({1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {t, 1}); }
    static constexpr Mat4 scale(Vec3 s) { return fromMat3(Mat3::scale(s)); }

    constexpr f32 operator()(u32 row, u32 column) const { return columns[column][row]; }
    constexpr f32& operator()(u32 row, u32 column) { return columns[column][row]; }
    constexpr Vec4 row(u32 r) const { return {columns[0][r], columns[1][r], columns[2][r], columns[3][r]}; }
    constexpr Mat3 upperLeft() const { return Mat3::fromColumns(columns[0].xyz(), columns[1].xyz(), columns[2].xyz()); }
    constexpr Vec3 translationPart() const { return columns[3].xyz(); }

    constexpr Vec4 operator*(Vec4 v) const {
        return columns[0] * v.x + columns[1] * v.y + columns[2] * v.z + columns[3] * v.w;
    }
    constexpr Mat4 operator*(const Mat4& b) const {
        return fromColumns(*this * b.columns[0], *this * b.columns[1], *this * b.columns[2], *this * b.columns[3]);
    }
    constexpr bool operator==(const Mat4&) const = default;

    // A point (w = 1), without the perspective divide: for affine matrices.
    constexpr Vec3 transformPoint(Vec3 p) const { return (*this * Vec4{p, 1.0f}).xyz(); }
    // A point (w = 1), divided by the resulting w: for projections.
    constexpr Vec3 projectPoint(Vec3 p) const {
        const Vec4 h = *this * Vec4{p, 1.0f};
        return h.xyz() / h.w;
    }
    // A direction (w = 0): unaffected by translation.
    constexpr Vec3 transformVector(Vec3 v) const { return (*this * Vec4{v, 0.0f}).xyz(); }
};

Mat4 transpose(const Mat4& m);
f32 determinant(const Mat4& m);
// General 4x4 inverse (cofactor expansion).
Mat4 inverse(const Mat4& m);
// Faster inverse for matrices whose last row is (0, 0, 0, 1).
Mat4 affineInverse(const Mat4& m);

// An affine transform stored as 3 rows x 4 columns [linear | translation]; the implied fourth
// row is (0, 0, 0, 1). 48 bytes: the compact form for GPU instance data and scene graphs.
struct Mat3x4 {
    Vec4 rows[3] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};

    static constexpr Mat3x4 identity() { return {}; }
    static constexpr Mat3x4 fromMat4(const Mat4& m) {
        Mat3x4 result;
        result.rows[0] = m.row(0);
        result.rows[1] = m.row(1);
        result.rows[2] = m.row(2);
        return result;
    }
    static constexpr Mat3x4 fromMat3(const Mat3& m, Vec3 translation = {}) {
        Mat3x4 result;
        for (u32 r = 0; r < 3; ++r) {
            result.rows[r] = Vec4{m.row(r), translation[r]};
        }
        return result;
    }

    constexpr Mat4 toMat4() const { return Mat4::fromRows(rows[0], rows[1], rows[2], {0, 0, 0, 1}); }
    constexpr Mat3 linear() const { return Mat3::fromRows(rows[0].xyz(), rows[1].xyz(), rows[2].xyz()); }
    constexpr Vec3 translation() const { return {rows[0].w, rows[1].w, rows[2].w}; }

    constexpr Vec3 transformPoint(Vec3 p) const {
        const Vec4 h{p, 1.0f};
        return {dot(rows[0], h), dot(rows[1], h), dot(rows[2], h)};
    }
    constexpr Vec3 transformVector(Vec3 v) const { return {dot(rows[0].xyz(), v), dot(rows[1].xyz(), v), dot(rows[2].xyz(), v)}; }

    // Composition: (a * b) applies b first, then a.
    constexpr Mat3x4 operator*(const Mat3x4& b) const { return fromMat3(linear() * b.linear(), transformPoint(b.translation())); }
    constexpr bool operator==(const Mat3x4&) const = default;
};

Mat3x4 inverse(const Mat3x4& m);

} // namespace nt
