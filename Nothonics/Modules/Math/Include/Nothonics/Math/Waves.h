#pragma once

#include <Nothonics/Core/Span.h>
#include <Nothonics/Math/Vector.h>

// Waves on water: the same ones for what is seen (render::WaterRenderer) and for what swims (physics::ForceFields).
//
//   WaterWave waves[kMaxWaves];
//   makeSea(waves, {.wind = {1, 0.3f}, .height = 0.4f, .length = 18.0f});
//   const WaveField now(waves, seconds);
//   const f32 y = level + now.heightAt({x, z});
namespace nt {

struct WaterWave {
    Vec2 direction{1, 0};  // it travels in, along x and z
    f32 height = 0.0f;     // from the middle to the crest, m; 0: no wave
    f32 length = 10.0f;    // from crest to crest, m
    f32 speed = 0.0f;      // m/s; 0: that of deep water waves of this length
    f32 steepness = 0.0f;  // 0 to 1: how pointed the crests are (Gerstner waves: points move back and forth too)
    f32 phase = 0.0f;      // radians, where it begins
    f32 variation = 0.0f;  // 0 to 1: how much its height comes and goes, in half a minute or more
    f32 rhythm = 0.0f;     // radians: waves with about the same one are high together
};
inline constexpr u32 kMaxWaves = 16;

// What the wind has made of the water.
struct SeaState {
    Vec2 wind{1.0f, 0.25f}; // the direction that it blows in, along x and z
    f32 height = 0.35f;     // how far the larger waves rise above the level, m
    f32 length = 16.0f;     // of the largest waves, m
    f32 spread = 0.7f;      // 0: all waves go with the wind; 1: they come from everywhere
    f32 steepness = 0.7f;   // 0 to 1
    f32 variation = 0.0f;   // 0: always like this; 1: calm for a while, then a row of waves up to twice as high. Nobody knows when
    u32 seed = 1;

    bool operator==(const SeaState&) const = default;
};
// Waves of many lengths and directions that together never look the same twice. Fills all of `out`; 16 look natural.
void makeSea(Span<WaterWave> out, const SeaState& state);

// Waves at one moment, ready to be evaluated often. `x` and `z` are where the origin of the coordinates is, for worlds that
// shift theirs: far out and after hours the waves are still exact.
struct WaveField {
    struct Part {
        Vec2 direction;
        f32 number;  // radians per meter
        f32 height;
        f32 phase;   // radians, at the origin and now
        f32 swing;   // how far points move back and forth, m
        f32 length;
    };
    Part parts[kMaxWaves];
    u32 count = 0;

    WaveField() = default;
    WaveField(Span<const WaterWave> waves, f64 seconds, f64 x = 0.0, f64 z = 0.0);

    // Where the point of the surface that rests at (x, z) is now, relative to there.
    Vec3 offset(Vec2 rest) const;
    // Of the surface above (x, z), relative to the level at rest.
    f32 heightAt(Vec2 at) const;
    f32 highest() const; // no crest is above this
};

} // namespace nt
