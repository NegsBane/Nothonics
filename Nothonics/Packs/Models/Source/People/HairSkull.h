#pragma once

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Math/Vector.h>

// The skin that hair lies on, as a field: how far a point is from the head, the neck and the trunk that all people are modeled with.
namespace nt::packs::models::hair {

struct Near {
    f32 away;    // meters; below 0: inside
    Vec3 normal; // outwards
};

class Skull {
public:
    static constexpr Vec3 kMiddle{0.0f, 1.68f, 0.012f};

    static constexpr u32 kAround = 48, kLevels = 28;

    explicit Skull(bool female);
    f32 room = 0.0f; // how much farther from the trunk everything stays
    // The neck and the trunk of one person, with all that they wear, instead of the modeled ones: points of it, as the head sees them,
    // which is the space that hair is made in. Between begin() and end()
    void begin();
    void add(Vec3 p);
    void end();
    f32 shoulder() const { return m_shoulder; } // how high they begin, meters
    f32 away(Vec3 p) const;
    Near near(Vec3 p) const;
    f32 radius(Vec3 direction) const;        // of the head, from its middle; the direction has a length of 1
    Vec3 on(Vec3 direction, f32 lift) const; // a point on the head
    Vec3 normal(Vec3 direction) const;       // of the skin there

private:
    f32 trunk(f32 around, f32 y) const;
    const u16 (*m_head)[kAround];
    const u16 (*m_trunk)[kAround];
    bool m_own = false;
    f32 m_shoulder = 1.49f;
    f32 m_columns[kLevels][kAround];
};

// Directions from the middle of the head: around from the front (0) to their right (90), up from level
Vec3 toward(f32 around, f32 up); // radians
f32 aroundOf(Vec3 direction);    // -pi to pi

} // namespace nt::packs::models::hair
