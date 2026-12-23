#pragma once

#include <Nothonics/Geometry/Mesh.h>

namespace nt::packs::nature {

enum class Tree : u8 { Pine, Oak };
// About 9 and 6 m high, standing on the ground. Materials: 0 trunk, 1 leaves.
geometry::Mesh makeTree(Tree kind);

} // namespace nt::packs::nature
