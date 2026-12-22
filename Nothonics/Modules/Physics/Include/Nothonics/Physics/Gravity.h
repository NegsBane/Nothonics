#pragma once

#include <Nothonics/Math/Scalar.h>

// Newtonian gravity for celestial bodies. All quantities are SI: kilograms, meters, seconds.
namespace nt::physics {

// Newtonian constant of gravitation, m^3 kg^-1 s^-2 (CODATA 2018).
inline constexpr f64 kGravitationalConstant = 6.67430e-11;

// Standard acceleration due to gravity on Earth, m/s^2 (by definition).
inline constexpr f64 kStandardGravity = 9.80665;

struct CelestialBody {
    const char* name;
    f64 massKg;
    f64 equatorialRadiusM;
};

// Acceleration at distance r from the center of a spherical mass: g = G * M / r^2.
constexpr f64 gravitationalAcceleration(f64 massKg, f64 distanceM) {
    return kGravitationalConstant * massKg / (distanceM * distanceM);
}

// Gravity at the body's equatorial surface (ignores rotation, which reduces it slightly on fast spinners).
constexpr f64 surfaceGravity(const CelestialBody& body) {
    return gravitationalAcceleration(body.massKg, body.equatorialRadiusM);
}

// Time to fall `heightM` from rest under constant gravity `g`, in a vacuum: t = sqrt(2h / g).
inline f64 freeFallTime(f64 heightM, f64 g) { return sqrt(2.0 * heightM / g); }

// Speed after falling `heightM` from rest under constant gravity `g`, in a vacuum: v = sqrt(2gh).
inline f64 freeFallSpeed(f64 heightM, f64 g) { return sqrt(2.0 * g * heightM); }

// Time since a falling body first touched a surface, given how far it has penetrated and its current
// closing speed (both measured at the end of a simulation step). Solves depth = v*t - g*t^2/2 for t,
// which recovers the exact moment of impact between fixed time steps.
inline f64 timeSinceImpact(f64 depthM, f64 closingSpeed, f64 g) {
    if (g <= 1e-12) {
        return closingSpeed > 0.0 ? depthM / closingSpeed : 0.0;
    }
    const f64 discriminant = closingSpeed * closingSpeed - 2.0 * g * depthM;
    return discriminant > 0.0 ? (closingSpeed - sqrt(discriminant)) / g : closingSpeed / g;
}

// Mass and equatorial radius (NASA planetary fact sheets).
namespace bodies {
inline constexpr CelestialBody kSun{"Sun", 1.98847e30, 6.957e8};
inline constexpr CelestialBody kMercury{"Mercury", 3.3011e23, 2.4397e6};
inline constexpr CelestialBody kVenus{"Venus", 4.8675e24, 6.0518e6};
inline constexpr CelestialBody kEarth{"Earth", 5.9722e24, 6.3781e6};
inline constexpr CelestialBody kMoon{"Moon", 7.342e22, 1.7381e6};
inline constexpr CelestialBody kMars{"Mars", 6.4171e23, 3.3962e6};
inline constexpr CelestialBody kJupiter{"Jupiter", 1.89813e27, 7.1492e7};
inline constexpr CelestialBody kSaturn{"Saturn", 5.6834e26, 6.0268e7};
inline constexpr CelestialBody kUranus{"Uranus", 8.6810e25, 2.5559e7};
inline constexpr CelestialBody kNeptune{"Neptune", 1.02413e26, 2.4764e7};
inline constexpr CelestialBody kPluto{"Pluto", 1.303e22, 1.1883e6};
} // namespace bodies

} // namespace nt::physics
