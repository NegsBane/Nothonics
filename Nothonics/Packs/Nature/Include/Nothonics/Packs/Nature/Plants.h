#pragma once

#include <Nothonics/Geometry/Mesh.h>

namespace nt::packs::nature {

enum class Tree : u8 { Pine, Oak };
// About 9 and 6 m high, standing on the ground. Materials: 0 trunk, 1 leaves.
geometry::Mesh makeTree(Tree kind);
// A palm that leans, with fronds that hang down; `seed`: each is another one. Material 0 is the trunk, 1 the fronds (double
// sided), 2 the nuts.
geometry::Mesh makePalm(u32 seed);

} // namespace nt::packs::nature
