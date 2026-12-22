#pragma once

#include <Nothonics/Math/Vector.h>

// Seen from above: x to the right, z down.
namespace nt::navigation {

// Twice the area of a triangle; positive if c is to the left of the way from a to b.
constexpr f32 turn(Vec3 a, Vec3 b, Vec3 c) { return (b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z); }
constexpr Vec3 flat(Vec3 v) { return {v.x, 0.0f, v.z}; }
// At a right angle, on the right side of a direction. The inside of a polygon is on the left of its edges.
constexpr Vec3 rightOf(Vec3 direction) { return {-direction.z, 0.0f, direction.x}; }
constexpr f32 dotFlat(Vec3 a, Vec3 b) { return a.x * b.x + a.z * b.z; }
inline f32 lengthFlat(Vec3 v) { return length(Vec2{v.x, v.z}); }

} // namespace nt::navigation
