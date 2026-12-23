#pragma once

// UV unwrapping and packing for editable meshes (the UVs are per face corner).
//   unwrapUvs: splits the surface into charts of similar normal direction, flattens each with
//              least-squares conformal maps (angle-preserving, solved by conjugate gradients),
//              then packs them.
//   packUvs:   arranges existing charts (faces connected through edges whose UVs match) in the
//              unit square at one scale, with padding between charts, rotating them to fit.

#include <Nothonics/Geometry/EditableMesh.h>

namespace nt::geometry {

struct UnwrapSettings {
    f32 maxChartAngle = 1.15f;  // radians a face may deviate from its chart's mean normal (66 degrees)
    u32 solverIterations = 400; // conjugate-gradient iterations per chart
};

struct PackSettings {
    u32 resolution = 1024; // texture size the padding refers to
    f32 padding = 2.0f;    // texels between charts
    bool rotate = true;    // align charts to their principal axis and turn tall ones sideways
};

// Returns the number of charts.
u32 unwrapUvs(EditableMesh& mesh, const UnwrapSettings& unwrap = {}, const PackSettings& pack = {});
// Returns the fraction of the unit square the charts cover.
f32 packUvs(EditableMesh& mesh, const PackSettings& settings = {});
// Fills `uvs2` for lightmaps: every part of the surface gets a place of its own, some texels away from the others in a
// texture of `resolution`. Vertices on the seams are split. False if there are no triangles.
bool generateLightmapUvs(Mesh& mesh, u32 resolution = 256, const UnwrapSettings& unwrap = {});
// UV charts: chart index per face; returns the chart count.
u32 findUvCharts(const EditableMesh& mesh, Array<u32>& chartOfFace);

// Lays a texture flat onto every face, from the side that the face looks to, with `up` upwards. For what is built of flat parts
// and repeats its texture: walls, planks (`up` along the grain). `repeats`: per meter.
void projectUvs(EditableMesh& mesh, f32 repeats, Vec3 up = {0, 1, 0});

} // namespace nt::geometry
