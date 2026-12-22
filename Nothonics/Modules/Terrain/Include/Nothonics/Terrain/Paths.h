#pragma once

// Roads, rivers and lakes.
//   Spline: a centripetal Catmull-Rom curve through control points, sampled by arc length.
//   Roads: carve a level bed with sloped shoulders along a spline, paint it into a splat layer,
//          and build a ribbon mesh lying on the carved terrain.
//   Rivers: carve a channel with a depth profile and build the water surface ribbon.
//   Lakes: find basins by priority-flood depression filling; each lake has a water level and the
//          samples it covers.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Geometry/Mesh.h>
#include <Nothonics/Terrain/Materials.h>

namespace nt::terrain {

struct Spline {
    Array<Vec3> points;
    bool closed = false;

    u32 segments() const;
    // Position and tangent at t in [0, segments()].
    Vec3 evaluate(f32 t) const;
    Vec3 tangent(f32 t) const;
    f32 length(u32 steps = 16) const; // per segment
    // Points (and unit tangents) every `step` meters along the curve.
    void sample(f32 step, Array<Vec3>& points, Array<Vec3>* tangents = nullptr) const;
};

struct RoadSettings {
    f32 width = 6.0f;     // meters of level road bed
    f32 shoulder = 6.0f;  // meters over which the bed blends into the terrain
    bool followTerrain = true; // bed height from the terrain under the spline (smoothed); else the points' y
    f32 smoothing = 20.0f; // meters of averaging along the road when following the terrain
    f32 step = 1.0f;       // sampling distance along the spline
};

// Flattens the road bed; returns the changed rectangle.
Rect carveRoad(Heightfield& field, const Spline& spline, const RoadSettings& settings);
// A ribbon `width` wide lying `lift` meters above the terrain (u across, v along in meters / uvLength).
geometry::Mesh roadMesh(const Heightfield& field, const Spline& spline, f32 width, f32 lift = 0.05f, f32 uvLength = 4.0f, f32 step = 1.0f);
// Paints a splat layer along the spline.
Rect paintPath(SplatMap& splat, const Heightfield& field, const Spline& spline, f32 width, u32 layer, f32 step = 1.0f);

struct RiverSettings {
    f32 width = 8.0f;     // water width
    f32 depth = 2.0f;     // channel depth below the water surface
    f32 bank = 4.0f;      // meters of bank blending into the terrain
    f32 step = 1.0f;
};

// Carves a channel whose water surface descends monotonically along the spline.
Rect carveRiver(Heightfield& field, const Spline& spline, const RiverSettings& settings);
// The water surface of a river carved by carveRiver with the same settings (flow along +v).
geometry::Mesh riverMesh(const Heightfield& field, const Spline& spline, const RiverSettings& settings);

struct Lake {
    f32 level = 0.0f;      // world water height
    Array<u32> samples;    // z * columns + x of the flooded samples
    Vec2 min, max;         // world xz bounds
    f32 maxDepth = 0.0f;
    f32 area = 0.0f;       // square meters
};

// Basins deeper than minDepth and covering at least minSamples.
void findLakes(const Heightfield& field, f32 minDepth, u32 minSamples, Array<Lake>& lakes);
// The heightfield with every depression filled to its spill height (the "dry" terrain water would
// see), into `filled`.
void fillDepressions(const Heightfield& field, Array<f32>& filled);

} // namespace nt::terrain
