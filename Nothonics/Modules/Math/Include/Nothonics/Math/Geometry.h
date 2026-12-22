#pragma once

#include <Nothonics/Math/Matrix.h>

// Geometric primitives. Intersection, overlap and distance queries live in Intersection.h.
namespace nt {

struct Ray {
    Vec3 origin{};
    Vec3 direction{0, 0, -1}; // unit length

    constexpr Vec3 at(f32 t) const { return origin + direction * t; }
};

struct Segment {
    Vec3 a{};
    Vec3 b{};

    constexpr Vec3 at(f32 t) const { return a + (b - a) * t; }
};

// The points p with dot(normal, p) == distance; normal is unit length and points to the front.
struct Plane {
    Vec3 normal{0, 1, 0};
    f32 distance = 0.0f;

    static constexpr Plane fromPointNormal(Vec3 point, Vec3 unitNormal) { return {unitNormal, dot(unitNormal, point)}; }
    // Counter-clockwise a, b, c (seen from the front) give a front-facing normal.
    static Plane fromPoints(Vec3 a, Vec3 b, Vec3 c) { return fromPointNormal(a, normalize(cross(b - a, c - a))); }

    // Positive in front, negative behind.
    constexpr f32 signedDistance(Vec3 p) const { return dot(normal, p) - distance; }
    constexpr Vec3 project(Vec3 p) const { return p - normal * signedDistance(p); }
    constexpr Plane flipped() const { return {-normal, -distance}; }
};

struct Sphere {
    Vec3 center{};
    f32 radius = 0.0f;

    constexpr bool contains(Vec3 p) const { return distanceSquared(center, p) <= radius * radius; }
};

// Axis-aligned bounding box. empty() has min > max so that the first expand() sets it.
struct Aabb {
    Vec3 min{};
    Vec3 max{};

    static constexpr Aabb empty() { return {Vec3{kMaxF32}, Vec3{-kMaxF32}}; }
    static constexpr Aabb fromCenterExtents(Vec3 center, Vec3 halfExtents) { return {center - halfExtents, center + halfExtents}; }
    static Aabb fromPoints(const Vec3* points, usize count) {
        Aabb box = empty();
        for (usize i = 0; i < count; ++i) {
            box.expand(points[i]);
        }
        return box;
    }

    constexpr bool isEmpty() const { return min.x > max.x || min.y > max.y || min.z > max.z; }
    constexpr Vec3 center() const { return (min + max) * 0.5f; }
    constexpr Vec3 halfExtents() const { return (max - min) * 0.5f; }
    constexpr Vec3 size() const { return max - min; }
    constexpr f32 volume() const {
        const Vec3 s = size();
        return s.x * s.y * s.z;
    }
    constexpr f32 surfaceArea() const {
        const Vec3 s = size();
        return 2.0f * (s.x * s.y + s.y * s.z + s.z * s.x);
    }

    constexpr void expand(Vec3 p) {
        min = nt::min(min, p);
        max = nt::max(max, p);
    }
    constexpr void expand(const Aabb& b) {
        min = nt::min(min, b.min);
        max = nt::max(max, b.max);
    }
    constexpr Aabb merged(const Aabb& b) const { return {nt::min(min, b.min), nt::max(max, b.max)}; }
    constexpr Aabb inflated(f32 amount) const { return {min - Vec3{amount}, max + Vec3{amount}}; }

    constexpr bool contains(Vec3 p) const {
        return p.x >= min.x && p.x <= max.x && p.y >= min.y && p.y <= max.y && p.z >= min.z && p.z <= max.z;
    }
    constexpr bool contains(const Aabb& b) const {
        return b.min.x >= min.x && b.max.x <= max.x && b.min.y >= min.y && b.max.y <= max.y && b.min.z >= min.z &&
               b.max.z <= max.z;
    }

    // The box enclosing this box after an affine transform (Arvo's method).
    Aabb transformed(const Mat3x4& m) const;
};

// Oriented bounding box: `axes` columns are the box's orthonormal local axes.
struct Obb {
    Vec3 center{};
    Vec3 halfExtents{};
    Mat3 axes{};

    static Obb fromAabb(const Aabb& box) { return {box.center(), box.halfExtents(), Mat3{}}; }
    static Obb fromAabb(const Aabb& box, const Mat3x4& rigid) {
        return {rigid.transformPoint(box.center()), box.halfExtents(), rigid.linear()};
    }

    constexpr Vec3 toLocal(Vec3 p) const {
        const Vec3 d = p - center;
        return {dot(d, axes.columns[0]), dot(d, axes.columns[1]), dot(d, axes.columns[2])};
    }
    constexpr Vec3 toWorld(Vec3 local) const {
        return center + axes.columns[0] * local.x + axes.columns[1] * local.y + axes.columns[2] * local.z;
    }
    constexpr bool contains(Vec3 p) const {
        const Vec3 l = toLocal(p);
        return abs(l.x) <= halfExtents.x && abs(l.y) <= halfExtents.y && abs(l.z) <= halfExtents.z;
    }
    constexpr Obb inflated(f32 amount) const { return {center, halfExtents + Vec3{amount}, axes}; }
    Aabb bounds() const;
};

// All points within `radius` of the segment a-b.
struct Capsule {
    Vec3 a{};
    Vec3 b{};
    f32 radius = 0.0f;

    constexpr Segment segment() const { return {a, b}; }
};

struct Triangle {
    Vec3 a{};
    Vec3 b{};
    Vec3 c{};

    // Not normalized; length is twice the area. Counter-clockwise winding faces the viewer.
    constexpr Vec3 scaledNormal() const { return cross(b - a, c - a); }
    Vec3 normal() const { return normalize(scaledNormal()); }
    f32 area() const { return 0.5f * length(scaledNormal()); }
    constexpr Vec3 centroid() const { return (a + b + c) * (1.0f / 3.0f); }
    // Barycentric coordinates (u, v, w) of p with p = u*a + v*b + w*c, for p in the plane.
    Vec3 barycentric(Vec3 p) const;
};

// Six inward-facing planes; a point is inside when it is in front of all of them.
struct Frustum {
    enum PlaneIndex : u32 { Left, Right, Bottom, Top, Near, Far, PlaneCount };

    Plane planes[PlaneCount];

    // From a view-projection matrix using this engine's clip space (reversed-Z, depth in [0, 1],
    // near maps to 1). With an infinite far plane the Far plane accepts everything.
    static Frustum fromMatrix(const Mat4& viewProjection);

    bool contains(Vec3 p) const {
        for (const Plane& plane : planes) {
            if (plane.signedDistance(p) < 0.0f) {
                return false;
            }
        }
        return true;
    }
};

} // namespace nt
