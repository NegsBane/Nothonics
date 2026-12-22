#pragma once

// Foliage and object scattering: rules place instances by density with a minimum spacing
// (Poisson-disk style dart throwing), filtered by height, slope, holes and splat-map layers, with
// random rotation and scale and optional alignment to the ground normal. Deterministic per seed.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Math/Quaternion.h>
#include <Nothonics/Terrain/Materials.h>

namespace nt::terrain {

struct ScatterRule {
    f32 density = 0.1f;      // instances per square meter (before filtering)
    f32 minSpacing = 1.0f;   // meters between instances of this rule
    f32 minHeight = -1e30f;
    f32 maxHeight = 1e30f;
    f32 minSlope = 0.0f;     // radians
    f32 maxSlope = 0.6f;
    i32 layer = -1;          // splat layer the instance needs (-1: any)
    f32 minLayerWeight = 0.5f;
    f32 minScale = 0.8f;
    f32 maxScale = 1.2f;
    bool alignToNormal = false;
    f32 sink = 0.0f;         // meters below the surface
    u64 seed = 1;
};

struct ScatterInstance {
    Vec3 position;
    Quat rotation;
    f32 scale = 1.0f;
    u32 rule = 0;
};

// Scatters every rule over the terrain (or a world rectangle min..max in x, z).
void scatter(const Heightfield& field, const SplatMap* splat, Span<const ScatterRule> rules, Array<ScatterInstance>& out, Vec2 min = {},
             Vec2 max = {});

} // namespace nt::terrain
