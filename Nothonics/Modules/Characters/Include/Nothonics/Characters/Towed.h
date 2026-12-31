#pragma once

#include <Nothonics/Core/Function.h>
#include <Nothonics/Math/Transform.h>

namespace nt::characters {

// Something on wheels behind an animal: a cart, a wagon, a sledge. It goes where it is pulled and turns only as that makes it
// turn, as things on an axle do: in a bend it cuts the corner. It stands on the ground as the ground is.
//
//   Towed wagon;
//   each frame: Transform at = wagon.follow(behindTheHorse, ahead, ground);   // its front looks to +z
class Towed {
public:
    f32 reach = 2.2f; // m from where it is hitched to its middle
    f32 half = 1.4f;  // m from its middle to its axles: over so much ground it lies

    // hitch: where the animal pulls. ahead: where that looks, for the first time and after a jump. ground: the point below or above
    Transform follow(Vec3 hitch, Vec3 ahead, FunctionRef<Vec3(Vec3)> ground);
    void reset() { m_known = false; }
    Vec3 middle() const { return m_middle; }
    f32 rolled() const { return m_rolled; } // m, for wheels and their sounds

private:
    Vec3 m_middle{};
    f32 m_rolled = 0.0f;
    bool m_known = false;
};

} // namespace nt::characters
