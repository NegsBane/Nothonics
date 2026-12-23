#pragma once

// Procedural terrain: stacked noise layers (fractal simplex or Perlin, ridged, billowed, cellular),
// each with its own frequency, amplitude, domain warp, redistribution curve, blend mode and an
// optional height mask, plus hydraulic and thermal erosion. Deterministic for a given seed.

#include <Nothonics/Core/Span.h>
#include <Nothonics/Terrain/Heightfield.h>

namespace nt::terrain {

enum class NoiseType : u8 { Simplex, Perlin, Ridged, Billow, Cellular };
enum class LayerBlend : u8 { Add, Subtract, Multiply, Max, Min, Replace };

struct NoiseLayer {
    NoiseType type = NoiseType::Simplex;
    LayerBlend blend = LayerBlend::Add;
    f32 frequency = 1.0f / 256.0f; // cycles per meter of the first octave
    f32 amplitude = 50.0f;         // meters (the layer's value spans [0, amplitude] before blending)
    u32 octaves = 6;
    f32 lacunarity = 2.0f;
    f32 gain = 0.5f;
    f32 exponent = 1.0f;  // redistribution: value^exponent on the normalized [0, 1] layer (sharper peaks > 1)
    f32 offset = 0.0f;    // meters added to the layer
    f32 warp = 0.0f;      // domain warp distance (meters)
    f32 maskMin = -1e30f; // the layer applies where the current height is in [maskMin, maskMax],
    f32 maskMax = 1e30f;  //   fading over maskFade meters at the ends
    f32 maskFade = 1.0f;
    u64 seed = 1;
    bool enabled = true;
};

// Evaluates the layers into the heightfield (in order; `clear` starts from zero).
void generate(Heightfield& field, Span<const NoiseLayer> layers, bool clear = true);
// One layer's normalized value [0, 1] at a world position (before amplitude and blending).
f32 evaluateLayer(const NoiseLayer& layer, Vec2 world);
// Lowers the terrain toward `floor` outside a circle (islands): full height within `radius`,
// fading over `falloff` meters.
void radialFalloff(Heightfield& field, Vec2 center, f32 radius, f32 falloff, f32 floor = 0.0f);

struct HydraulicErosion {
    u32 droplets = 50000;       // about one for each sample
    u32 maxSteps = 64;          // droplet lifetime
    f32 inertia = 0.05f;        // how much a droplet keeps its direction
    f32 capacity = 4.0f;        // sediment capacity factor
    f32 minCapacity = 0.01f;
    f32 erosion = 0.3f;
    f32 deposition = 0.3f;
    f32 evaporation = 0.01f;
    f32 gravity = 4.0f;
    u32 radius = 3;             // erosion brush radius (samples)
    u64 seed = 1;
};

// Particle-based hydraulic erosion: droplets run downhill, carving and carrying sediment and
// depositing it where they slow down. Returns the changed region.
Rect erodeHydraulic(Heightfield& field, const HydraulicErosion& settings);

struct ThermalErosion {
    u32 iterations = 50;
    f32 talusAngle = 0.6f; // radians: steeper slopes shed material
    f32 rate = 0.5f;       // fraction of the excess moved per iteration
};

// Thermal weathering: material slides from slopes steeper than the talus angle to lower neighbors.
void erodeThermal(Heightfield& field, const ThermalErosion& settings);

} // namespace nt::terrain
