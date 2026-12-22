#pragma once

// Catmull-Clark subdivision: every face becomes quads (one per corner); positions follow the
// Catmull-Clark rules, with the cubic B-spline rule along open boundaries (kept as curves). UVs
// are interpolated linearly per face; materials and smoothing flags carry over.

#include <Nothonics/Geometry/EditableMesh.h>

namespace nt::geometry {

EditableMesh subdivideCatmullClark(const EditableMesh& mesh, u32 levels = 1);

} // namespace nt::geometry
