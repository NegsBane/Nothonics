#pragma once

#include <Nothonics/Runtime/Components.h>

namespace nt::runtime {

// Goes back and forth between two places by itself, in fixed steps: ferries, lifts, turntables. With a RigidBody (or
// RigidBody2D) that is Kinematic it takes along whoever stands on it. Slows down before both ends.
struct Mover {
    Vec3 from{}, to{};    // of the LocalTransform
    f32 seconds = 6.0f;   // there and back
    f32 rest = 0.0f;      // 0 to 0.4: how much of the way it leaves out at each end, to wait there
    f32 turn = 0.0f;      // radians per second around the y axis
    f32 time = 0.0f;      // so far; other starts for several of them
    bool moves = true;
};

} // namespace nt::runtime
