#pragma once

// Boats and ships as entities, and what they leave on the water.
//
//   world.create(LocalTransform{...}, Breakable{&hull, desc}, SailingVessel{.desc = &vessel, .skin = &planks});
//   each fixed step:  if (physics::Vessel* ship = engine.vesselOf(entity)) ship->rudder = 0.5f;
//
// The body is that of the entity's RigidBody or Breakable. Where a Breakable loses planks of its skin, water comes in.

#include <Nothonics/Physics/Vessel.h>
#include <Nothonics/Runtime/Components.h>

namespace nt::runtime {

struct SailingVessel {
    const physics::VesselDesc* desc = nullptr; // must outlive the entity
    // For Breakables, by the parts of the model (geometry::FracturePiece::part): how thick those are that keep the water out,
    // in meters; 0 for all others. A piece that is lost leaves a hole of its volume by this. Must outlive the entity.
    const Array<f32>* skin = nullptr;
    // Its cabins and holds, in its space: no water is seen in there and nobody swims, until it comes in. Must outlive the entity.
    const DrySpace* dry = nullptr;
};

// Foam behind something that swims, where this entity is: put it on a child at the stern. It lies on WaterSurfaces.
struct Wake {
    f32 width = 1.5f;     // half of it, where it begins
    f32 spreads = 0.25f;  // m/s, to each side
    f32 strength = 1.0f;  // at `speed` and above
    f32 speed = 4.0f;     // m/s
    f32 seconds = 20.0f;  // until it is gone
    bool hollow = false;  // only the edges: a wave at the bow
};

// Foam that is there for a while: splashes. See Engine::foam.
struct FoamRing {
    Vec3 at{};
    f32 radius = 1.0f, spreads = 1.2f; // m and m/s
    f32 strength = 1.0f, seconds = 5.0f;
    bool hollow = false;
};

// A ring on still or running water, around who wades or where something fell in. See Engine::ripple.
struct WaterRipple {
    Vec3 at{};
    f32 radius = 0.25f, spreads = 0.7f; // m and m/s
    f32 strength = 1.0f, seconds = 1.6f;
    Vec3 drift{}; // with the current, m/s
};

} // namespace nt::runtime
