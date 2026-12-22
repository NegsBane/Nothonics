#pragma once

#include <Nothonics/Math/Vector.h>

// Coherent noise for terrain, textures and procedural motion. Deterministic for a given seed on
// every platform.
//
//   Noise noise(1234);
//   f32 height = fbm(Vec2{x, z} * 0.01f, {}, [&](Vec2 p) { return noise.simplex(p); });
namespace nt {

struct WorleyResult {
    f32 f1; // distance to the nearest feature point
    f32 f2; // distance to the second nearest
};

class Noise {
public:
    explicit Noise(u64 seed = 0);

    // Improved gradient noise (Perlin 2002), approximately [-1, 1]; zero at integer lattice points.
    // Repeats every 256 units.
    f32 perlin(Vec2 p) const;
    f32 perlin(Vec3 p) const;

    // Simplex noise (Perlin 2001, after Gustavson), approximately [-1, 1]. Cheaper than Perlin in
    // 3D and without its axis-aligned artifacts. Repeats every 256 units (in skewed space).
    f32 simplex(Vec2 p) const;
    f32 simplex(Vec3 p) const;

    // Cellular noise (Worley 1996): one jittered feature point per unit cell; Euclidean distances.
    // Searches the 3x3(x3) neighbouring cells, the usual trade-off: exact for almost every point.
    WorleyResult worley(Vec2 p) const;
    WorleyResult worley(Vec3 p) const;

private:
    u32 hashCell(i32 x, i32 y, i32 z) const;

    u8 m_permutation[512];
    u32 m_seed;
};

struct FractalSettings {
    u32 octaves = 5;
    f32 frequency = 1.0f;  // of the first octave
    f32 lacunarity = 2.0f; // frequency multiplier per octave
    f32 gain = 0.5f;       // amplitude multiplier per octave
};

// Fractal Brownian motion: octaves of `noise` summed and normalized to the noise's own range.
template <typename P, typename NoiseFn>
f32 fbm(P p, const FractalSettings& settings, NoiseFn&& noise) {
    f32 sum = 0.0f;
    f32 amplitude = 1.0f;
    f32 total = 0.0f;
    P q = p * settings.frequency;
    for (u32 i = 0; i < settings.octaves; ++i) {
        sum += amplitude * noise(q);
        total += amplitude;
        amplitude *= settings.gain;
        q = q * settings.lacunarity;
    }
    return total > 0.0f ? sum / total : 0.0f;
}

// Ridged multifractal (sharp crests, like mountain ridges), in [0, 1] for noise in [-1, 1].
// Each octave is weighted by the previous one so detail gathers on the ridges.
template <typename P, typename NoiseFn>
f32 ridged(P p, const FractalSettings& settings, NoiseFn&& noise) {
    f32 sum = 0.0f;
    f32 amplitude = 1.0f;
    f32 total = 0.0f;
    f32 weight = 1.0f;
    P q = p * settings.frequency;
    for (u32 i = 0; i < settings.octaves; ++i) {
        f32 signal = 1.0f - abs(noise(q));
        signal *= signal * weight;
        weight = saturate(signal * 2.0f);
        sum += amplitude * signal;
        total += amplitude;
        amplitude *= settings.gain;
        q = q * settings.lacunarity;
    }
    return total > 0.0f ? sum / total : 0.0f;
}

// Sum of absolute octaves (billowy, like smoke or clouds), in [0, 1] for noise in [-1, 1].
template <typename P, typename NoiseFn>
f32 turbulence(P p, const FractalSettings& settings, NoiseFn&& noise) {
    return fbm(p, settings, [&](P q) { return abs(noise(q)); });
}

} // namespace nt
