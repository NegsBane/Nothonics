#pragma once

#include <Nothonics/Math/Vector.h>

// Signs to paint on cloth, wood and shields: sails, flags, capes. Computed for each pixel, so sharp at any size.
namespace nt::packs::basics {

enum class Emblem : u32 { None, Sun, Eagle, Star, Skull, Anchor, Compass, Kraken };

// How much of a point is painted, 0 to 1. The emblem fills a circle of radius 1 around the origin; y is down.
// pixel: the size of one there, to smooth the edges over.
f32 emblemAt(Emblem emblem, Vec2 at, f32 pixel);

// Distances to simple shapes, below 0 inside; those of ovals are about right near the edge.
f32 toSegment(Vec2 p, Vec2 a, Vec2 b);
f32 toOval(Vec2 p, Vec2 middle, Vec2 radii, f32 turned = 0.0f);

} // namespace nt::packs::basics
