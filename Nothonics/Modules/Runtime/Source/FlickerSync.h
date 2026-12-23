#pragma once

#include <Nothonics/Runtime/Flicker.h>

namespace nt::runtime {

// All LightFlickers. seconds: of the game's time.
void updateFlickers(ecs::World& world, f32 seconds, f32 dt);

} // namespace nt::runtime
