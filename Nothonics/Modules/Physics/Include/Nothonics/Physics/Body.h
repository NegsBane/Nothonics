#pragma once

#include <Nothonics/Math/Matrix.h>
#include <Nothonics/Physics/Shape.h>

namespace nt::physics {

enum class BodyType : u8 {
    Static,    // never moves; infinite mass
    Kinematic, // moves by its velocity only; ignores gravity and contacts; infinite mass
    Dynamic,   // moved by gravity, forces, contacts and joints
};

struct BodyId {
    static constexpr u32 kInvalid = 0xFFFFFFFFu;

    u32 index = kInvalid;
    u32 generation = 0;

    bool valid() const { return index != kInvalid; }
    bool operator==(const BodyId&) const = default;
};

// Two bodies collide when each one's mask contains a layer of the other.
struct CollisionFilter {
    u32 layers = 1;           // the layers the body is on (bits)
    u32 mask = 0xFFFFFFFFu;   // the layers it collides with
    u32 group = 0;            // bodies with the same nonzero group never collide (the parts of a ragdoll)

    bool accepts(const CollisionFilter& other) const {
        return (layers & other.mask) != 0 && (other.layers & mask) != 0 && (group == 0 || group != other.group);
    }
};

struct BodyDesc {
    BodyType type = BodyType::Dynamic;
    Shape shape;
    Vec3 position{};
    Quat rotation{};
    Vec3 velocity{};        // of the center of mass
    Vec3 angularVelocity{}; // radians per second, world space
    f32 mass = 1.0f;        // kg, distributed evenly over the shape; ignored for static and kinematic bodies
    Material material;
    CollisionFilter filter;
    f32 gravityScale = 1.0f;   // multiplies the world's gravity for this body
    f32 linearDamping = 0.0f;  // fraction of the velocity lost per second (approximately)
    f32 angularDamping = 0.05f;
    bool trigger = false;      // detects overlaps (contact events) but does not collide
    bool continuous = false;   // swept collision detection: fast bodies cannot pass through others
    bool allowSleeping = true;
    bool fixedRotation = false; // contacts and joints do not turn it (characters)
    u64 userData = 0;
};

struct Body {
    BodyType type = BodyType::Dynamic;
    bool trigger = false;
    bool continuous = false;
    bool allowSleeping = true;
    bool fixedRotation = false;
    bool alive = false;
    bool awake = true;     // dynamic bodies that have come to rest sleep until something touches them
    bool supported = false; // held by a contact or a joint during the last step
    bool floats = true;    // false: water and wind of ForceFields leave it alone, because something else does that for it, such as a Vessel
    Shape shape;
    Vec3 position{};       // of the shape's origin
    Quat rotation{};
    Vec3 velocity{};       // of the center of mass
    Vec3 angularVelocity{};
    Vec3 force{};          // accumulated for the next step
    Vec3 torque{};
    f32 inverseMass = 0.0f;
    f32 gravityScale = 1.0f;
    f32 linearDamping = 0.0f;
    f32 angularDamping = 0.0f;
    Vec3 localCenter{};    // center of mass in the body's space
    Mat3 inertia{};        // about the center of mass, body space
    Mat3 inverseInertia{};
    Material material;
    CollisionFilter filter;
    u64 userData = 0;
    // Internal
    u32 generation = 0;
    u32 proxy = 0xFFFFFFFFu;
    u32 sleepNext = 0xFFFFFFFFu; // ring of bodies that fell asleep together
    f32 stillTime = 0.0f;
    Vec3 stayPosition{};     // where it was when it last went anywhere, and for how long it has been about there since
    Quat stayRotation{};
    f32 stayTime = 0.0f;
    f32 innerRadius = 0.0f; // the shape cannot pass through anything thinner in one step below this
    Vec3 previousPosition{};
    Quat previousRotation{};
    Aabb bounds;             // of the shape, in world space
    bool teleported = false; // placed by hand since the last step

    Pose pose() const { return {position, rotation}; }
    Vec3 centerOfMass() const { return position + rotation.rotate(localCenter); }
    Vec3 velocityAt(Vec3 worldPoint) const { return velocity + cross(angularVelocity, worldPoint - centerOfMass()); }
    f32 mass() const { return inverseMass > 0.0f ? 1.0f / inverseMass : 0.0f; }
};

} // namespace nt::physics
