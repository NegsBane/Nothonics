#pragma once

#include <Nothonics/Characters/Fighter.h>
#include <Nothonics/Geometry/Mesh.h>

namespace nt::packs::medieval {

// A straight sword and a round shield with a painted front, for all Fighters who carry them.
characters::Fighter::Gear makeSwordAndShield(runtime::Engine& engine);

// Men in armor. Their colors are those of the cloth and of the shield.
enum class Knight : u8 { Blue, Red, Crimson, Watchman };
void makeKnight(runtime::Engine& engine, Knight who, characters::PersonKit& kit);
u32 knightColor(Knight who); // sRGB

// An iron ball with spikes all around.
geometry::Mesh makeSpikedBall(f32 radius);

} // namespace nt::packs::medieval
