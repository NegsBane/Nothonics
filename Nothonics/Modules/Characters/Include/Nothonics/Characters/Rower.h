#pragma once

#include <Nothonics/Characters/Humanoid.h>

namespace nt::characters {

// Somebody who sits on a bench and pulls at an oar in each hand, or at one paddle with both: the feet stand on the bottom, the trunk
// goes forward with the hands and back again, and the hands stay on what they hold. For a Person that sits (Person::sitOn).
//
//   person.rower.grips = {...}, person.rower.on = true;   // each frame, from where the oars are
class Rower {
public:
    struct Grips {              // from the body, which is a grown human's with the feet at the origin and the hips at the seat
        Vec3 hands[2]{};        // the middles of the fists, left and right
        Vec3 along[2]{{1, 0, 0}, {1, 0, 0}}; // what each of them holds: from the little finger to the thumb
        Vec3 feet{};            // between both, on the bottom of the boat
        f32 twist = 0.0f;       // of the trunk, radians to the left: a paddle is held at one side
    } grips;
    bool on = false;            // false: they only sit there, their hands in the lap

    Lengths built; // whose arms and legs they are
    void reset() {
        const Lengths whose = built;
        *this = {}, built = whose;
    }
    void update(f32 dt); // each frame, while they sit in a boat
    f32 holds() const { return m_holds; } // 0 to 1: how much the hands are on it
    void pose(const animation::Skeleton& skeleton, animation::Pose& pose, Span<Transform> model) const; // the whole body
    void holdOn(const animation::Skeleton& skeleton, animation::Pose& pose, Span<Transform> model) const; // arms and legs again

private:
    f32 m_holds = 0.0f;
};

} // namespace nt::characters
