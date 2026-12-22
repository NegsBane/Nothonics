#pragma once

#include <Nothonics/Math/Vector.h>

// Random samples from common distributions. Rng is any generator with nextFloat() returning a
// uniform value in [0, 1), such as nt::Random, nt::Pcg32 or nt::SplitMix64.
namespace nt {

namespace distributions_detail {
// Uniform in (0, 1]: safe for logarithms.
template <typename Rng>
f32 openUnit(Rng& rng) {
    return 1.0f - rng.nextFloat();
}
} // namespace distributions_detail

template <typename Rng>
Vec2 uniformOnCircle(Rng& rng) {
    f32 s, c;
    sinCos(kTwoPi * rng.nextFloat(), s, c);
    return {c, s};
}

// Uniform over the unit disk (area-preserving: radius = sqrt(u)).
template <typename Rng>
Vec2 uniformInDisk(Rng& rng) {
    const f32 r = sqrt(rng.nextFloat());
    return uniformOnCircle(rng) * r;
}

// A uniformly distributed unit vector.
template <typename Rng>
Vec3 uniformOnSphere(Rng& rng) {
    const f32 z = 1.0f - 2.0f * rng.nextFloat();
    const f32 r = sqrt(max(0.0f, 1.0f - z * z));
    const Vec2 xy = uniformOnCircle(rng) * r;
    return {xy.x, xy.y, z};
}

// Uniform over the unit ball (rejection sampling: on average 1.91 tries).
template <typename Rng>
Vec3 uniformInSphere(Rng& rng) {
    for (;;) {
        const Vec3 p{rng.nextFloat() * 2.0f - 1.0f, rng.nextFloat() * 2.0f - 1.0f, rng.nextFloat() * 2.0f - 1.0f};
        if (lengthSquared(p) <= 1.0f) {
            return p;
        }
    }
}

// Uniform unit vector in the hemisphere around unit vector `normal`.
template <typename Rng>
Vec3 uniformOnHemisphere(Rng& rng, Vec3 normal) {
    const Vec3 v = uniformOnSphere(rng);
    return dot(v, normal) < 0.0f ? -v : v;
}

// Unit vector around unit `normal` with density proportional to cos(angle to normal)
// (Malley's method): the ideal sampling for diffuse lighting.
template <typename Rng>
Vec3 cosineHemisphere(Rng& rng, Vec3 normal) {
    const Vec2 d = uniformInDisk(rng);
    const f32 z = sqrt(max(0.0f, 1.0f - lengthSquared(d)));
    Vec3 tangent, bitangent;
    orthonormalBasis(normal, tangent, bitangent);
    return tangent * d.x + bitangent * d.y + normal * z;
}

// Uniform unit vector within `halfAngle` radians of unit vector `axis`.
template <typename Rng>
Vec3 uniformInCone(Rng& rng, Vec3 axis, f32 halfAngle) {
    const f32 z = lerp(cos(halfAngle), 1.0f, rng.nextFloat());
    const f32 r = sqrt(max(0.0f, 1.0f - z * z));
    const Vec2 xy = uniformOnCircle(rng) * r;
    Vec3 tangent, bitangent;
    orthonormalBasis(axis, tangent, bitangent);
    return tangent * xy.x + bitangent * xy.y + axis * z;
}

// Uniform over the triangle a, b, c.
template <typename Rng>
Vec3 uniformInTriangle(Rng& rng, Vec3 a, Vec3 b, Vec3 c) {
    f32 u = rng.nextFloat();
    f32 v = rng.nextFloat();
    if (u + v > 1.0f) { // fold the far half of the parallelogram back
        u = 1.0f - u;
        v = 1.0f - v;
    }
    return a + (b - a) * u + (c - a) * v;
}

// Gaussian (Box-Muller).
template <typename Rng>
f32 normalDistribution(Rng& rng, f32 mean = 0.0f, f32 standardDeviation = 1.0f) {
    const f64 radius = sqrt(-2.0 * ln(static_cast<f64>(distributions_detail::openUnit(rng))));
    const f64 angle = kTwoPiF64 * static_cast<f64>(rng.nextFloat());
    return mean + standardDeviation * static_cast<f32>(radius * cos(angle));
}

// Exponential with rate lambda (mean 1 / lambda): e.g. the time between random events.
template <typename Rng>
f32 exponentialDistribution(Rng& rng, f32 lambda) {
    return static_cast<f32>(-ln(static_cast<f64>(distributions_detail::openUnit(rng)))) / lambda;
}

} // namespace nt
