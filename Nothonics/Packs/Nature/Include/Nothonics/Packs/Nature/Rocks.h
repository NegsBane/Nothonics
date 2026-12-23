#pragma once

#include <Nothonics/Geometry/Mesh.h>

namespace nt::packs::nature {

// An island that floats in the air: flat on top, a cone of rock below. Its middle is at the origin. Every seed is another one.
struct FloatingIsland {
    geometry::Mesh grass; // the top, and a little of the rim
    geometry::Mesh rock;
};
void makeFloatingIsland(f32 radius, u32 seed, FloatingIsland& island);

// Six sides and two points, around the origin.
geometry::Mesh makeCrystal(f32 radius = 0.2f, f32 halfHeight = 0.42f);

} // namespace nt::packs::nature
