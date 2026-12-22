#pragma once

#include <Nothonics/Animation/Skeleton.h>
#include <Nothonics/Geometry/Model.h>

// Mesh deformation on the CPU: for picking, collision, exporting, or platforms without compute. For
// drawing, render::SkinningSystem does the same on the GPU.
namespace nt::animation {

// Outputs: one entry per vertex. normals and tangents may be empty.
struct SkinnedVertices {
    Span<Vec3> positions;
    Span<Vec3> normals;
    Span<Vec4> tangents;
};

// Linear blend skinning: fast and handles scale, but joints that twist far lose volume.
void skinLinear(const geometry::Mesh& mesh, Span<const Mat4> joints, const SkinnedVertices& out);
// Dual quaternion skinning keeps the volume; joints cannot scale.
void skinDualQuat(const geometry::Mesh& mesh, Span<const DualQuat> joints, const SkinnedVertices& out);

// Adds the weighted morph targets to the rest vertices. Skin the result: morph first.
void applyMorphs(const geometry::MeshMorphs& morphs, Span<const f32> weights, Span<Vec3> positions, Span<Vec3> normals);

} // namespace nt::animation
