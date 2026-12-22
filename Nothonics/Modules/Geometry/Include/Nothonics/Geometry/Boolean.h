#pragma once

// Constructive solid geometry on closed meshes: BSP trees clip each mesh's polygons against the
// other's, then the pieces are welded and T-junctions repaired so the result is closed again.
// UVs, materials and smoothing flags carry over (UVs interpolated on cut edges).

#include <Nothonics/Geometry/EditableMesh.h>

namespace nt::geometry {

enum class BooleanOp : u8 { Union, Subtract, Intersect };

// a op b; both should be closed and outward-facing. `epsilon`: plane thickness for classifying
// points (relative scale: about 1e-5 of the meshes' size works).
EditableMesh booleanOp(const EditableMesh& a, const EditableMesh& b, BooleanOp op, f32 epsilon = 1e-5f);

} // namespace nt::geometry
