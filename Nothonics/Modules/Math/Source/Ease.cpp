#include <Nothonics/Math/Ease.h>
#include <Nothonics/Math/Scalar.h>

namespace nt {

namespace {

// The "in" forms; the others follow from them.
f32 easeIn(u32 family, f32 t) {
    switch (family) {
    case 0: return 1.0f - cos(t * kPi * 0.5f);
    case 1: return t * t;
    case 2: return t * t * t;
    case 3: return t * t * t * t;
    case 4: return t * t * t * t * t;
    case 5: return t <= 0.0f ? 0.0f : t >= 1.0f ? 1.0f : pow(2.0f, 10.0f * t - 10.0f);
    case 6: return 1.0f - sqrt(max(1.0f - t * t, 0.0f));
    case 7: return t * t * (2.70158f * t - 1.70158f);
    case 8: return t <= 0.0f ? 0.0f : t >= 1.0f ? 1.0f : -pow(2.0f, 10.0f * t - 10.0f) * sin((t * 10.0f - 10.75f) * kTwoPi / 3.0f);
    default: {
        f32 u = 1.0f - t; // a ball that bounces, seen from the end
        f32 v;
        if (u < 1.0f / 2.75f) v = 7.5625f * u * u;
        else if (u < 2.0f / 2.75f) u -= 1.5f / 2.75f, v = 7.5625f * u * u + 0.75f;
        else if (u < 2.5f / 2.75f) u -= 2.25f / 2.75f, v = 7.5625f * u * u + 0.9375f;
        else u -= 2.625f / 2.75f, v = 7.5625f * u * u + 0.984375f;
        return 1.0f - v;
    }
    }
}

} // namespace

f32 ease(Ease kind, f32 t) {
    t = clamp(t, 0.0f, 1.0f);
    if (kind == Ease::Linear) return t;
    const u32 index = static_cast<u32>(kind) - 1, family = index / 3;
    switch (index % 3) {
    case 0: return easeIn(family, t);
    case 1: return 1.0f - easeIn(family, 1.0f - t);
    default: return t < 0.5f ? 0.5f * easeIn(family, 2.0f * t) : 1.0f - 0.5f * easeIn(family, 2.0f - 2.0f * t);
    }
}

f32 easeBezier(Vec2 p1, Vec2 p2, f32 t) {
    t = clamp(t, 0.0f, 1.0f);
    // x(s) = t, by bisection: x grows steadily while p1.x and p2.x are in [0, 1].
    auto at = [](f32 a, f32 b, f32 s) { return 3.0f * a * s * (1.0f - s) * (1.0f - s) + 3.0f * b * s * s * (1.0f - s) + s * s * s; };
    f32 low = 0.0f, high = 1.0f;
    for (u32 i = 0; i < 24; ++i) {
        const f32 middle = 0.5f * (low + high);
        (at(p1.x, p2.x, middle) < t ? low : high) = middle;
    }
    return at(p1.y, p2.y, 0.5f * (low + high));
}

} // namespace nt
