#pragma once

#include <Nothonics/Geometry/Mesh.h>

// What grows in an old forest, for looking at from close by. Every seed is another one. They stand on the ground at the origin,
// and go a little below it. Texture coordinates of wood are in meters.
namespace nt::packs::nature {

// 12 to 16 m high, with roots, branches and leaves one by one. Materials: 0 bark, 1 leaves (double sided).
geometry::Mesh makeOldTree(u32 seed);
constexpr f32 kOldTreeRadius = 0.42f; // of its trunk, for colliders
// A trunk that lies on the ground along x, 4 m long, with moss on top. Materials: 0 bark, 1 cut wood, 2 moss.
geometry::Mesh makeLog(u32 seed);
// Fronds around the middle, 0.6 m high. One material, double sided.
geometry::Mesh makeFern(u32 seed);
// Three to seven of them, 0.08 to 0.3 m high. Materials: 0 stems, 1 caps.
geometry::Mesh makeMushrooms(u32 seed);
// Round, with dents. radius: about.
geometry::Mesh makeBoulder(f32 radius, u32 seed);

} // namespace nt::packs::nature
