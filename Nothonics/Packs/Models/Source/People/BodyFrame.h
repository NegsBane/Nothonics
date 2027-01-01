#pragma once

#include "Shape.h"

namespace nt::packs::models::shape {

// What the sliders come to: how much larger each measure is than that of the modeled woman or man, and muscles and fat in meters.
// The people of the user's pictures were measured for the races (Body.cpp makes the whole as tall as it has to be afterwards).
struct Frame {
    struct Girth {
        f32 wide = 1.0f, front = 1.0f, back = 1.0f;
        void operator*=(f32 by) { wide *= by, front *= by, back *= by; }
        void deeper(f32 by) { front *= by, back *= by; }
    };
    characters::Proportions built;
    characters::Carriage carriage;
    f32 finger = 1.0f, crown = 0.0f; // crown: meters that the modeled head of this race ends higher than others
    Girth chest, waist, hips;
    f32 neck = 1.0f, shoulder = 1.0f, upperArm = 1.0f, forearm = 1.0f, wrist = 1.0f, thigh = 1.0f, knee = 1.0f, calf = 1.0f, ankle = 1.0f;
    f32 bust = 0.0f, pecs = 0.0f, belly = 0.0f, flanks = 0.0f, seat = 0.0f, traps = 0.0f, lats = 0.0f, delts = 0.0f, biceps = 0.0f, triceps = 0.0f, brachs = 0.0f, quads = 0.0f, hams = 0.0f, calves = 0.0f;
    f32 fat = 0.0f, muscle = 0.0f, side = 0.0f;
    f32 definition[static_cast<u32>(Region::Count)] = {};
};
Frame frameOf(const custom::Traits& traits);

} // namespace nt::packs::models::shape
