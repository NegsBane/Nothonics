#pragma once

#include <Nothonics/Math/Geometry.h>

// Intersection, overlap and distance queries between primitives.
//
//   raycast(ray, shape, t)   first hit at distance t >= 0 along the ray (direction unit length);
//                            a ray starting inside a solid shape hits at t = 0
//   overlaps(a, b)           true when the shapes share at least one point (touching counts)
//   closestPoint(shape, p)   the point of the shape nearest p
//   distanceSquared(...)     squared distance between a shape and a point (0 inside)
namespace nt {

enum class PlaneSide : u8 { Front, Back, Straddling };
enum class Containment : u8 { Outside, Intersects, Inside };

// --- Raycasts ------------------------------------------------------------------------------------
// Front or back side; fails when the ray is parallel to the plane or points away from it.
bool raycast(const Ray& ray, const Plane& plane, f32& t);
bool raycast(const Ray& ray, const Sphere& sphere, f32& t);
bool raycast(const Ray& ray, const Aabb& box, f32& t);
bool raycast(const Ray& ray, const Obb& box, f32& t);
bool raycast(const Ray& ray, const Capsule& capsule, f32& t);
// Moller-Trumbore, both faces. u and v are the barycentric weights of b and c at the hit.
bool raycast(const Ray& ray, const Triangle& triangle, f32& t, f32& u, f32& v);
inline bool raycast(const Ray& ray, const Triangle& triangle, f32& t) {
    f32 u, v;
    return raycast(ray, triangle, t, u, v);
}
// Slab test with a precomputed 1/direction, for testing one ray against many boxes (inline and
// branch-light so loops over many boxes stay fast). A zero direction component gives +-infinity,
// which the min/max handle (an origin exactly on that slab's boundary gives 0 * inf = NaN, and
// either answer may result). Unlike raycast, it writes t even on a miss.
NT_FORCEINLINE bool raycastInverse(Vec3 origin, Vec3 inverseDirection, const Aabb& box, f32 maxT, f32& t) {
    const Vec3 t1 = (box.min - origin) * inverseDirection;
    const Vec3 t2 = (box.max - origin) * inverseDirection;
    const f32 tNear = max(maxComponent(min(t1, t2)), 0.0f);
    const f32 tFar = minComponent(max(t1, t2));
    t = tNear;
    return tNear <= tFar && tNear <= maxT;
}

// --- Overlaps ------------------------------------------------------------------------------------
bool overlaps(const Sphere& a, const Sphere& b);
bool overlaps(const Aabb& a, const Aabb& b);
bool overlaps(const Sphere& sphere, const Aabb& box);
bool overlaps(const Sphere& sphere, const Obb& box);
bool overlaps(const Sphere& sphere, const Plane& plane);
bool overlaps(const Sphere& sphere, const Capsule& capsule);
bool overlaps(const Sphere& sphere, const Triangle& triangle);
bool overlaps(const Aabb& box, const Plane& plane);
bool overlaps(const Aabb& box, const Triangle& triangle);
bool overlaps(const Obb& a, const Obb& b);
bool overlaps(const Capsule& a, const Capsule& b);
inline bool overlaps(const Aabb& box, const Sphere& sphere) { return overlaps(sphere, box); }
inline bool overlaps(const Obb& box, const Sphere& sphere) { return overlaps(sphere, box); }
inline bool overlaps(const Capsule& capsule, const Sphere& sphere) { return overlaps(sphere, capsule); }

PlaneSide classify(const Plane& plane, Vec3 point);
PlaneSide classify(const Plane& plane, const Sphere& sphere);
PlaneSide classify(const Plane& plane, const Aabb& box);

Containment classify(const Frustum& frustum, const Sphere& sphere);
Containment classify(const Frustum& frustum, const Aabb& box);
// Conservative culling tests: may report true for shapes just outside a frustum corner. Inline
// and branch-free over the planes, for culling loops.
NT_FORCEINLINE bool overlaps(const Frustum& frustum, const Sphere& sphere) {
    bool outside = false;
    for (const Plane& plane : frustum.planes) {
        outside |= plane.signedDistance(sphere.center) < -sphere.radius;
    }
    return !outside;
}
NT_FORCEINLINE bool overlaps(const Frustum& frustum, const Aabb& box) {
    const Vec3 center = box.center();
    const Vec3 extents = box.halfExtents();
    bool outside = false;
    for (const Plane& plane : frustum.planes) {
        outside |= plane.signedDistance(center) < -dot(extents, abs(plane.normal));
    }
    return !outside;
}

// --- Closest points and distances --------------------------------------------------------------
Vec3 closestPoint(const Plane& plane, Vec3 p);
Vec3 closestPoint(const Segment& segment, Vec3 p);
Vec3 closestPoint(const Sphere& sphere, Vec3 p);
Vec3 closestPoint(const Aabb& box, Vec3 p);
Vec3 closestPoint(const Obb& box, Vec3 p);
Vec3 closestPoint(const Triangle& triangle, Vec3 p);
// Parameter of the closest point on segment a-b (0 at a, 1 at b).
f32 closestParameter(const Segment& segment, Vec3 p);
// Closest points between two segments; returns their squared distance. s and t are the
// parameters of c1 on a and c2 on b.
f32 closestPoints(const Segment& a, const Segment& b, f32& s, f32& t, Vec3& c1, Vec3& c2);

f32 distanceSquared(const Segment& segment, Vec3 p);
f32 distanceSquared(const Aabb& box, Vec3 p);
f32 distanceSquared(const Obb& box, Vec3 p);
f32 distanceSquared(const Triangle& triangle, Vec3 p);
f32 distanceSquared(const Segment& a, const Segment& b);
inline f32 distance(const Plane& plane, Vec3 p) { return plane.signedDistance(p); }
// Signed: negative inside the sphere.
inline f32 distance(const Sphere& sphere, Vec3 p) { return length(p - sphere.center) - sphere.radius; }

} // namespace nt
