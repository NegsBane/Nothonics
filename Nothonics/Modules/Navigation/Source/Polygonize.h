#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Math/Vector.h>

// From the outlines of a flat piece of ground to convex polygons. Places are on a grid, so that all decisions are exact.
namespace nt::navigation {

struct OutlinePoint {
    i32 x = 0, z = 0;
    f32 y = 0.0f;
    u32 behind = 0;    // what is on the other side of the edge from here to the next point
    bool keep = false; // several things meet here
};
using ConvexPolygon = Array<OutlinePoint>;

// Leaves out points that are not needed. Both pieces at an edge come to the same result. errors: in cells, and in meters.
void simplify(const Array<OutlinePoint>& outline, f32 error, f32 heightError, Array<OutlinePoint>& out);

// The outer outline is counterclockwise seen from above, holes are clockwise. False if outlines cross each other.
bool polygonize(const Array<Array<OutlinePoint>>& outlines, u32 maxCorners, Array<ConvexPolygon>& out);

} // namespace nt::navigation
