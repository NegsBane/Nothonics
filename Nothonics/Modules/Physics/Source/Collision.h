#pragma once

#include <Nothonics/Core/Function.h>
#include <Nothonics/Math/Vector.h>
#include <Nothonics/Physics/Shape.h>

// The narrowphase: contact manifolds between placed shapes.
//
//   spheres and capsules    closed forms, or GJK on their cores (a point or a segment) when apart
//                           and EPA when a core is inside the other shape
//   boxes, hulls, triangles the separating axis test, then clipping of the touching faces
//   meshes, heightfields    their triangles near the other shape, one by one
//   compounds               their children near the other shape
namespace nt::physics::collision {

inline constexpr u32 kMaxPoints = 4;
inline constexpr u32 kMaxManifolds = 8; // per pair of bodies

struct ManifoldPoint {
    Vec3 position;       // halfway between both surfaces
    f32 separation = 0.0f; // negative: penetration depth
};
struct Manifold {
    Vec3 normal; // unit, from the first shape toward the second
    ManifoldPoint points[kMaxPoints];
    u32 count = 0;

    f32 depth() const {
        f32 d = -kMaxF32;
        for (u32 i = 0; i < count; ++i) d = max(d, -points[i].separation);
        return d;
    }
};
struct ManifoldSet {
    Manifold items[kMaxManifolds];
    u32 count = 0;
    // Merges manifolds with nearly the same normal; when full, keeps the deepest.
    void add(const Manifold& manifold);
};

// A convex shape placed in a common space: `count` core points, inflated by `radius`, and the face
// and edge topology of polytopes.
struct Convex {
    enum class Kind : u8 { Sphere, Capsule, Polytope, Triangle };
    static constexpr u32 kMaxFaces = 2 * ConvexHullData::kMaxVertices;

    Kind kind;
    u8 faceCount; // as contact faces; a triangle's back and sides are not
    u8 planeCount;
    u8 edgeCount;
    u32 count;
    f32 radius;
    Vec3 center;
    const HullFace* faces;
    const u8* indices;
    const HullEdge* edges;
    union {
        Vec3 points[ConvexHullData::kMaxVertices];
    };
    union {
        Vec3 normals[kMaxFaces];
    };

    Convex() {} // arrays stay uninitialized
    Convex(const Shape& shape, const Pose& pose);
    Convex(Vec3 a, Vec3 b, Vec3 c); // a triangle

    u32 support(Vec3 direction) const {
        u32 best = 0;
        f32 d = dot(points[0], direction);
        for (u32 i = 1; i < count; ++i) {
            const f32 e = dot(points[i], direction);
            if (e > d) {
                d = e;
                best = i;
            }
        }
        return best;
    }
};

// --- GJK and EPA ------------------------------------------------------------------------------------------

struct SimplexVertex {
    Vec3 w; // a - b
    Vec3 a, b;
};
struct GjkResult {
    f32 distance; // between the cores; 0 when they overlap; kMaxF32 when beyond maxDistance
    Vec3 a, b;    // the closest points of the cores
    SimplexVertex simplex[4];
    u32 count;
    bool overlap;
};
// The distance between the cores of a and of b moved by offsetB.
void gjk(const Convex& a, const Convex& b, Vec3 offsetB, f32 maxDistance, GjkResult& out);

struct EpaResult {
    Vec3 normal; // from a toward b
    f32 depth;
    Vec3 a, b;
};
// Penetration of overlapping cores, starting from GJK's simplex. False for flat (volumeless) pairs.
bool epa(const Convex& a, const Convex& b, Vec3 offsetB, const GjkResult& start, EpaResult& out);

// --- Manifolds --------------------------------------------------------------------------------------------

// Points up to `margin` apart are reported too (with positive separation).
bool collideConvex(const Convex& a, const Convex& b, f32 margin, Manifold& out);
// b is the convex shape; the triangle's normal is the front. activeEdges: see TriangleMeshData.
bool collideTriangle(const Convex& triangle, u8 activeEdges, const Convex& b, f32 margin, Manifold& out);
// Any two shapes (two of mesh and heightfield do not collide with each other).
void collide(const Shape& a, const Pose& poseA, const Shape& b, const Pose& poseB, f32 margin, ManifoldSet& out);

// Height and surface normal of the heightfield under a point of its own space (false outside it or over a hole).
bool heightfieldSurface(const HeightfieldShape& field, f32 x, f32 z, f32& height, Vec3& normal);
// Calls visit(corners, activeEdges) for the triangles whose cells overlap the box (in the field's space).
void heightfieldTriangles(const HeightfieldShape& field, const Aabb& box, FunctionRef<void(const Vec3 (&corners)[3], u8 activeEdges)> visit);

// --- Queries on shapes ------------------------------------------------------------------------------------

struct RayResult {
    f32 t;
    Vec3 normal;
    u32 child; // compound child or mesh triangle
};
// The first hit before maxT; a ray starting inside a solid shape hits at t = 0 with the normal -direction.
bool raycastShape(const Shape& shape, const Pose& pose, Vec3 origin, Vec3 direction, f32 maxT, RayResult& out);

struct CastResult {
    f32 t; // fraction of the displacement
    Vec3 normal; // of the hit shape's surface, toward the moving shape
    Vec3 position;
};
// The first contact of `moving` (convex) on its way along displacement; false when there is none.
// Shapes that overlap at the start hit at t = 0.
bool castShape(const Shape& moving, const Pose& start, Vec3 displacement, const Shape& target, const Pose& targetPose, CastResult& out);

} // namespace nt::physics::collision
