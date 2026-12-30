#pragma once

#include <Nothonics/Core/Types.h>

// How plants share the country, for Land: the same answers wherever they are asked for, so that trees and what grows under
// them agree.
namespace nt::packs::places {

// Trees stand in groves with open ground between them: how many of the usual number grow around this point, 0.12 to 2.3
f32 groveAt(f32 x, f32 z);
// Kinds stand together: a number from 0 to 11 that is mostly the same for neighbors, and now and then anything
u32 standAt(f32 x, f32 z, u32 luck);

// A river's cut through the country, for Land. Its water stands so far below the level of its tile, its bed so far below the
// water, and its banks begin so far above it; the water's edge is kRiverBank from its middle, and nothing farther away than
// kRiverKnows knows of it.
inline constexpr f32 kRiverWater = 0.5f, kRiverBed = 0.95f, kRiverLip = 0.3f, kRiverBank = 3.3f, kRiverKnows = 11.0f;
inline constexpr f32 kSeaLevel = -0.1f;
inline constexpr i32 kWays[8][2] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}}; // of a tile's bits: from north on, clockwise
// A number that looks like chance, always the same for the same tile
inline u32 luckAt(i32 x, i32 y, u32 seed) {
    u32 h = static_cast<u32>(x) * 73856093u ^ static_cast<u32>(y) * 19349663u ^ seed * 83492791u;
    h ^= h >> 13, h *= 0x5BD1E995u, h ^= h >> 15;
    return h;
}

} // namespace nt::packs::places
