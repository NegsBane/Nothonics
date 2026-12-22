#pragma once

// Sculpting brushes. Each works on the samples under a world-space circle, scaled by a falloff
// from the center, and returns the rectangle it changed (also marked dirty on the heightfield).

#include <Nothonics/Core/Span.h>
#include <Nothonics/Terrain/Heightfield.h>

namespace nt::terrain {

enum class Falloff : u8 { Smooth, Linear, Constant, Sphere };

struct Brush {
    Vec2 center{};    // world x, z
    f32 radius = 8.0f;
    f32 strength = 1.0f; // per application (meters for raise/lower, 0..1 blend for the others)
    Falloff falloff = Falloff::Smooth;
};

// The brush's weight at a world position (0 outside).
f32 brushWeight(const Brush& brush, Vec2 world);

Rect raise(Heightfield& field, const Brush& brush);              // strength < 0 lowers
Rect smooth(Heightfield& field, const Brush& brush);             // toward the local average
Rect flatten(Heightfield& field, const Brush& brush, f32 height); // toward a world height
Rect addNoise(Heightfield& field, const Brush& brush, f32 frequency, u64 seed);

enum class StampBlend : u8 { Add, Max, Min, Replace };
// Stamps a height image (width x height values in [0, 1], times `heightScale` meters) onto the
// brush's square, rotated by `rotation` radians and faded by the brush falloff.
Rect stamp(Heightfield& field, const Brush& brush, Span<const f32> image, u32 width, u32 height, f32 heightScale, f32 rotation,
           StampBlend blend);

} // namespace nt::terrain
