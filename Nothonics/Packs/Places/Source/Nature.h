#pragma once

#include <Nothonics/Core/Types.h>

// How plants share the country, for Land: the same answers wherever they are asked for, so that trees and what grows under
// them agree.
namespace nt::packs::places {

// Trees stand in groves with open ground between them: how many of the usual number grow around this point, 0.12 to 2.3
f32 groveAt(f32 x, f32 z);
// Kinds stand together: a number from 0 to 11 that is mostly the same for neighbors, and now and then anything
u32 standAt(f32 x, f32 z, u32 luck);

} // namespace nt::packs::places
