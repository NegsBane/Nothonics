#pragma once

#include <Nothonics/Math/Quaternion.h>

// The space inside a hull that water stays out of, though it lies below the surface: cabins, holds, a diving bell. The
// picture of the water (render::WaterRenderer) leaves it out, and nobody and nothing swims in it (physics::ForceFields).
//
//   DrySpace inside;
//   inside.setHeights(-1.2f, 1.3f), inside.front = -9.0f, inside.back = 9.0f;
//   for (u32 row = 0; row < DrySpace::kUp; ++row)
//       for (u32 i = 0; i < DrySpace::kAlong; ++i) inside.half[row][i] = hullWidth(inside.heights[row], inside.along(i)) - 0.05f;
namespace nt {

// Both sides are the same. -z is ahead, y up. Its walls should lie within those of the hull.
struct DrySpace {
    static constexpr u32 kUp = 6, kAlong = 16;
    f32 heights[kUp] = {};               // y of the rows, from the bottom to the top; two that are close make a step
    f32 front = 0.0f, back = 0.0f;       // z, front < back
    f32 half[kUp][kAlong] = {};          // of its width: a row at each height, each from front to back; 0: none

    // Rows with the same distances between them
    constexpr void setHeights(f32 bottom, f32 top) {
        for (u32 row = 0; row < kUp; ++row) heights[row] = bottom + (top - bottom) * static_cast<f32>(row) / static_cast<f32>(kUp - 1);
    }
    constexpr f32 along(u32 i) const { return front + (back - front) * static_cast<f32>(i) / static_cast<f32>(kAlong - 1); }
    f32 halfAt(f32 y, f32 z) const; // 0 outside
    bool contains(Vec3 p) const;
};

// One that is somewhere in the world.
struct DryPlace {
    DrySpace space;
    Vec3 position{};
    Quat rotation{};
    f32 level = -1e9f; // of the water that has come in, in the world: below it is not dry

    bool contains(Vec3 p) const;
};

} // namespace nt
