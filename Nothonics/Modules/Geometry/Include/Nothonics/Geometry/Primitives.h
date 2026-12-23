#pragma once

// Primitive shapes as editable polygon meshes (quads where natural, n-gon caps), centered on the
// origin with Y up, outward-facing and closed (the plane excepted). UVs are per corner, so seams
// do not duplicate vertices. Call toMesh() for a render mesh.

#include <Nothonics/Core/Function.h>
#include <Nothonics/Geometry/EditableMesh.h>

namespace nt::geometry {

EditableMesh makePlane(Vec2 size = {1, 1}, u32 segmentsX = 1, u32 segmentsZ = 1); // in XZ, facing +Y
EditableMesh makeCube(Vec3 size = {1, 1, 1}, u32 segments = 1);
EditableMesh makeUvSphere(f32 radius = 0.5f, u32 segments = 32, u32 rings = 16);
EditableMesh makeIcoSphere(f32 radius = 0.5f, u32 subdivisions = 2);
EditableMesh makeCylinder(f32 radius = 0.5f, f32 height = 1.0f, u32 segments = 32, u32 heightSegments = 1, bool caps = true);
EditableMesh makeCone(f32 radius = 0.5f, f32 height = 1.0f, u32 segments = 32, bool cap = true);
// Turns an outline around the Y axis: vases, cups, columns, balusters. x: the distance from the axis, y: the height, from the
// top down. Ends on the axis (x = 0) or with a flat lid, so it is closed. What is hollow starts inside, on the axis: up the
// inner side, over the rim and down the outer one. How sharp edges stay is up to toMesh().
EditableMesh makeLathe(Span<const Vec2> outline, u32 segments = 32);
// An outline in XY (counter-clockwise, not necessarily convex), drawn out along Z: gears, moldings, arches.
EditableMesh makePrism(Span<const Vec2> outline, f32 depth);
EditableMesh makeTorus(f32 radius = 0.5f, f32 tube = 0.2f, u32 segments = 48, u32 sides = 24);
// height: total, hemispheres included (at least 2 * radius).
EditableMesh makeCapsule(f32 radius = 0.25f, f32 height = 1.0f, u32 segments = 32, u32 hemisphereRings = 8);

// A round one along a line, closed at its ends: branches, ropes, handles. radius: by the part of the points that lies behind,
// 0 to 1. The texture goes from 0 to uvAround around it, and by the length along it.
Mesh makeTube(Span<const Vec3> points, FunctionRef<f32(f32 part)> radius, u32 sides = 12, f32 uvAround = 0.1f);

} // namespace nt::geometry
