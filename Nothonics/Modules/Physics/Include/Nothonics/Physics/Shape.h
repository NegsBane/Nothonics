#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Geometry/Bvh.h>
#include <Nothonics/Math/Geometry.h>
#include <Nothonics/Math/Quaternion.h>

// Collision shapes. A Shape is a small value; convex hulls, triangle meshes, heightfields and
// compounds refer to data that is built once, shared by any number of bodies, and must outlive them.
namespace nt::physics {

// A position and an orientation (no scale).
struct Pose {
    Vec3 position{};
    Quat rotation{};

    constexpr Vec3 toWorld(Vec3 local) const { return position + rotation.rotate(local); }
    constexpr Vec3 toLocal(Vec3 world) const { return conjugate(rotation).rotate(world - position); }
    // this * child: the child pose expressed in this pose's space.
    constexpr Pose operator*(const Pose& child) const { return {toWorld(child.position), rotation * child.rotation}; }
};
constexpr Pose inverse(const Pose& p) {
    const Quat q = conjugate(p.rotation);
    return {q.rotate(-p.position), q};
}

struct SphereShape {
    f32 radius;
};

struct BoxShape {
    Vec3 halfExtents;
};

// All points within `radius` of the segment from (0, -halfHeight, 0) to (0, halfHeight, 0).
struct CapsuleShape {
    f32 halfHeight;
    f32 radius;
};

// A heightfield (terrain) for static bodies: heights on a grid in the body's XZ plane, sample
// (0, 0) at the body's position, rows along +z. Each cell is two triangles split from (x, z) to
// (x+1, z+1), like terrain::Heightfield. The data is not copied: it must outlive the body.
struct HeightfieldShape {
    const f32* heights; // columns * rows, meters above the body's position
    const u8* holes;    // (columns - 1) * (rows - 1) cells, nonzero: no collision; may be null
    u32 columns;
    u32 rows;
    f32 spacing;
    f32 minHeight; // over all samples (filled in by Shape::makeHeightfield)
    f32 maxHeight;
};

class ConvexHullData;
class TriangleMeshData;
class CompoundData;

struct Shape {
    enum class Type : u8 { Sphere, Box, Capsule, ConvexHull, TriangleMesh, Heightfield, Compound };

    Type type = Type::Sphere;
    union {
        SphereShape sphere;
        BoxShape box;
        CapsuleShape capsule;
        HeightfieldShape heightfield;
        const ConvexHullData* hull;
        const TriangleMeshData* mesh;
        const CompoundData* compound;
    };

    Shape() : sphere{0.5f} {}

    static Shape makeSphere(f32 radius);
    static Shape makeBox(Vec3 halfExtents);
    static Shape makeCapsule(f32 halfHeight, f32 radius);
    static Shape makeConvexHull(const ConvexHullData& hull);
    static Shape makeTriangleMesh(const TriangleMeshData& mesh); // static and kinematic bodies only
    static Shape makeHeightfield(const f32* heights, u32 columns, u32 rows, f32 spacing, const u8* holes = nullptr); // static bodies only
    static Shape makeCompound(const CompoundData& compound);

    // Sphere, box, capsule or convex hull.
    bool convex() const { return type <= Type::ConvexHull; }

    // The box around the shape at a pose.
    Aabb bounds(const Pose& pose = {}) const;
};

struct MassProperties {
    f32 mass = 0.0f;
    Vec3 center{};  // center of mass in the shape's space
    Mat3 inertia{}; // about the center of mass, kg m^2
};
// Mass properties of a solid shape of uniform density. Meshes and heightfields have none (mass 0).
MassProperties computeMassProperties(const Shape& shape, f32 density = 1000.0f);

// --- Shared shape data ----------------------------------------------------------------------------------

struct HullFace {
    Vec3 normal;
    f32 offset;     // dot(normal, p) == offset on the face
    u32 firstIndex; // into indices(): the face's vertices, counter-clockwise from outside
    u32 count;
};
struct HullEdge {
    u8 v0, v1;       // vertices
    u8 face0, face1; // the faces on both sides
};

class ConvexHullData {
public:
    static constexpr u32 kMaxVertices = 64;

    // The convex hull of the points. Hulls with more than maxVertices (at most kMaxVertices) are
    // simplified. False when the points do not span a volume.
    bool build(Span<const Vec3> points, u32 maxVertices = 32);
    // Upright, around the middle: drums, columns, pedestals. `sides` from 3 to 32; the edges between them are at the radius.
    bool buildCylinder(f32 radius, f32 halfHeight, u32 sides = 16);

    Span<const Vec3> vertices() const { return m_vertices.span(); }
    Span<const HullFace> faces() const { return m_faces.span(); }
    Span<const u8> indices() const { return m_indices.span(); }
    Span<const HullEdge> edges() const { return m_edges.span(); }
    const Aabb& bounds() const { return m_bounds; }
    // Of the solid at density 1.
    const MassProperties& unitMass() const { return m_unitMass; }

private:
    friend struct ShapeFile;
    Array<Vec3> m_vertices;
    Array<HullFace> m_faces;
    Array<u8> m_indices;
    Array<HullEdge> m_edges;
    Aabb m_bounds;
    MassProperties m_unitMass;
};

// Triangles collide on their front (counter-clockwise) side only.
class TriangleMeshData {
public:
    // Copies the triangles; degenerate ones are dropped. False when none are left.
    bool build(Span<const Vec3> positions, Span<const u32> indices);

    u32 triangleCount() const { return m_indices.size() / 3; }
    void triangle(u32 index, Vec3 (&corners)[3]) const {
        for (u32 k = 0; k < 3; ++k) corners[k] = m_positions[m_indices[index * 3 + k]];
    }
    // Bit k: the edge from corner k to k + 1 is convex or open, so shapes can catch on it. Contacts
    // on other edges use the face normal, so that bodies slide smoothly over flat triangulated floors.
    u8 activeEdges(u32 index) const { return m_activeEdges[index]; }
    const geometry::Bvh& bvh() const { return m_bvh; }
    const Aabb& bounds() const { return m_bounds; }

private:
    friend struct ShapeFile;
    Array<Vec3> m_positions;
    Array<u32> m_indices;
    Array<u8> m_activeEdges;
    geometry::Bvh m_bvh;
    Aabb m_bounds;
};

// How the materials of two touching bodies combine. When they disagree, the later one in this list wins.
enum class CombineMode : u8 { GeometricMean, Average, Minimum, Multiply, Maximum };

struct Material {
    f32 friction = 0.5f;        // Coulomb coefficient
    f32 restitution = 0.0f;     // bounciness in [0, 1]
    f32 rollingFriction = 0.0f; // resistance to rolling and spinning, meters (torque per unit of normal force)
    CombineMode frictionCombine = CombineMode::GeometricMean;
    CombineMode restitutionCombine = CombineMode::Maximum;
};

// Several shapes moving as one.
class CompoundData {
public:
    struct Child {
        Shape shape;
        Pose pose;
        Aabb bounds; // in the compound's space
        f32 density = 1.0f;
    };

    // Any shape except another compound. Dynamic bodies need every child to be convex.
    // Density: against that of the other children. The empty cabin of a car weighs less than what is below it, and so
    // the car does not tip over.
    void add(const Shape& shape, const Pose& pose = {}, f32 density = 1.0f);
    // Call after the last add().
    void finish();

    Span<const Child> children() const { return m_children.span(); }
    const geometry::Bvh& bvh() const { return m_bvh; }
    const Aabb& bounds() const { return m_bounds; }

private:
    Array<Child> m_children;
    geometry::Bvh m_bvh;
    Aabb m_bounds = Aabb::empty();
};

} // namespace nt::physics
