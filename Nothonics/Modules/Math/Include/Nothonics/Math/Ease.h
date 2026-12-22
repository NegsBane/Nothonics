#pragma once

#include <Nothonics/Math/Vector.h>

// Curves for movements that start and end softly.
namespace nt {

enum class Ease : u8 {
    Linear,
    SineIn, SineOut, SineInOut,
    QuadIn, QuadOut, QuadInOut,
    CubicIn, CubicOut, CubicInOut,
    QuartIn, QuartOut, QuartInOut,
    QuintIn, QuintOut, QuintInOut,
    ExpoIn, ExpoOut, ExpoInOut,
    CircIn, CircOut, CircInOut,
    BackIn, BackOut, BackInOut,          // overshoots
    ElasticIn, ElasticOut, ElasticInOut, // rings
    BounceIn, BounceOut, BounceInOut,
};
// 0 to 1 for t from 0 to 1.
f32 ease(Ease kind, f32 t);
// The timing curve of CSS and most design tools: a cubic Bezier from (0, 0) to (1, 1).
f32 easeBezier(Vec2 p1, Vec2 p2, f32 t);

} // namespace nt
