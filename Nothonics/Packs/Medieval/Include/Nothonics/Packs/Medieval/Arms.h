#pragma once

#include <Nothonics/Characters/Fighter.h>
#include <Nothonics/Characters/Folk.h>
#include <Nothonics/Geometry/Mesh.h>

namespace nt::packs::medieval {

// A straight sword and a round shield with a painted front, for all Fighters who carry them.
characters::Fighter::Gear makeSwordAndShield(runtime::Engine& engine);

// Men in armor. Their colors are those of the cloth and of the shield.
enum class Knight : u8 { Blue, Red, Crimson, Watchman };
void makeKnight(runtime::Engine& engine, Knight who, characters::PersonKit& kit);
u32 knightColor(Knight who); // sRGB
// The same men in the words of a FolkLook, for the Wardrobe of the Models pack: it dresses them in its armor and helmets, with
// cloth of their color over the mail, and gives them recorded motion.
characters::FolkLook knightLook(Knight who);

// An iron ball with spikes all around.
geometry::Mesh makeSpikedBall(f32 radius);

} // namespace nt::packs::medieval
