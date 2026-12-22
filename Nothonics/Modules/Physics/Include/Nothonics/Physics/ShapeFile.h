#pragma once

#include <Nothonics/Core/AssetText.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Physics/Shape.h>

// Collision shapes as assets, from a short text:
//
//   Rock.collider    {"model": "@Models/Rock.glb", "shape": "hull"}
//   Barrel.collider  {"shape": "capsule", "halfHeight": 0.3, "radius": 0.4}
//   Table.collider   {"parts": [{"shape": "box", "halfExtents": [1, 0.05, 0.5], "position": [0, 0.7, 0]}, ...]}
//
// Shapes: "sphere" (radius), "box" (halfExtents), "capsule" (halfHeight, radius); and of a model "hull", "hulls" (one for
// each of its meshes, for things with hollows) and "mesh" (all triangles, for what does not move). With a model: "node", to
// take only the part of that name and what is below it, "scale", and "vertices", the most a hull may have (32). Parts have a
// "position" and a "rotation" (x, y, z, w) too.
// The cooker makes binary files of them, with everything computed; loadShape reads both.
namespace nt::physics {

// A shape together with the data it refers to: must outlive the bodies.
class ShapeData {
public:
    const Shape& shape() const { return m_shape; }
    u64 sizeInBytes() const;

    void set(const Shape& simple); // sphere, box or capsule
    bool setHull(Span<const Vec3> points, u32 maxVertices = 32);
    bool setMesh(Span<const Vec3> positions, Span<const u32> indices);
    // Takes the parts, none of which has parts itself.
    void setParts(Array<UniquePtr<ShapeData>>&& parts, Span<const Pose> poses);

private:
    friend struct ShapeFile;
    Shape m_shape;
    UniquePtr<ConvexHullData> m_hull;
    UniquePtr<TriangleMeshData> m_mesh;
    UniquePtr<CompoundData> m_compound;
    Array<UniquePtr<ShapeData>> m_parts; // of the compound
    Array<Pose> m_poses;
};

bool loadShape(Span<const u8> file, FileLoader load, ShapeData& out, String* error = nullptr);
void encodeShape(const ShapeData& shape, Array<u8>& out);

} // namespace nt::physics
