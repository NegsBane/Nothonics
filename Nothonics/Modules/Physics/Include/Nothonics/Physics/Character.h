#pragma once

#include <Nothonics/Physics/World.h>

namespace nt::physics {

struct CharacterDesc {
    f32 radius = 0.3f;
    f32 halfHeight = 0.6f;     // of the capsule's straight part: the character is 2 (halfHeight + radius) tall
    Vec3 position{};           // of the capsule's center
    f32 maxSlope = 0.87f;      // steepest walkable slope, radians (50 degrees)
    f32 stepHeight = 0.35f;    // steps up to this high are climbed, and drops as deep are followed
    f32 skin = 0.02f;          // distance kept from everything
    f32 pushForce = 500.0f;    // strongest push on dynamic bodies in the way, newtons
    f32 mass = 80.0f;          // its weight rests on dynamic bodies it stands on, kg
    bool keepsMomentum = true; // of a moving platform it jumps or falls off (moveWithGravity)
    CollisionFilter filter;    // of the character's own body, and for what blocks it
    u32 kickLayers = 0;        // bodies on these layers do not stop it: it walks through, and kicks them out of its way. For debris
};

// A capsule moved by hand: it slides along walls, climbs steps, stays on slopes, rides on moving
// platforms (kinematic bodies, or anything loose), is pushed by them, and pushes loose bodies. It is not simulated: call move() with the displacement wanted
// for the step (including gravity, see fallSpeed()), then World::step().
//
//   velocity = grounded() ? input * speed : velocity;
//   character.move(velocity * dt + Vec3{0, character.fallSpeed() * dt, 0}, dt);
//
// Its kinematic body follows along, so that other bodies collide with it.
class CharacterController {
public:
    CharacterController(World& world, const CharacterDesc& desc);
    ~CharacterController();
    CharacterController(const CharacterController&) = delete;
    CharacterController& operator=(const CharacterController&) = delete;

    // The displacement during dt. Upward movement (a jump) leaves the ground.
    void move(Vec3 displacement, f32 dt);
    // Adds gravity to the vertical speed while in the air, and resets it on the ground. jump() sets it.
    // moveWithGravity() combines this with move().
    void moveWithGravity(Vec3 horizontalVelocity, f32 dt);
    void jump(f32 speed); // only from the ground
    // Instead of moveWithGravity: without weight, and the vertical speed goes smoothly to what is wanted.
    // `response`: how fast it does, per second.
    void swim(Vec3 velocity, f32 dt, f32 response = 4.0f);
    void teleport(Vec3 position);

    Vec3 position() const { return m_position; }
    Vec3 velocity() const { return m_velocity; } // achieved by the last move()
    f32 fallSpeed() const { return m_verticalSpeed; }
    bool grounded() const { return m_grounded; }
    Vec3 groundNormal() const { return m_groundNormal; }
    BodyId groundBody() const { return m_groundBody; }
    // The movement of the ground under its feet during the last move(), and how far that turned about the vertical
    // axis (radians): turn the character by it.
    Vec3 groundVelocity() const { return m_groundVelocity; }
    f32 groundTurn() const { return m_groundTurn; }
    // No room was left between something that moves and something else: it is inside of that, and can walk out of it.
    bool crushed() const { return m_crushed; }
    BodyId body() const { return m_body; }
    // Changes the capsule (crouching), keeping the feet in place. False if there is no room to grow.
    bool setHalfHeight(f32 halfHeight);
    void shiftOrigin(Vec3 offset) { m_position -= offset; } // along with World::shiftOrigin

private:
    Shape capsule() const { return Shape::makeCapsule(m_desc.halfHeight, m_desc.radius); }
    bool walkable(Vec3 normal) const { return normal.y >= m_walkableY; }
    bool cast(Vec3 from, Vec3 displacement, ShapeHit& hit) const;
    // Moves along displacement, sliding along what is in the way. Returns the new position.
    Vec3 slide(Vec3 from, Vec3 displacement, f32 dt, bool push, bool& blockedBySteep);
    void push(const ShapeHit& hit, Vec3 displacement, f32 dt);
    void kick(Vec3 displacement, f32 dt);
    void resolveOverlaps(f32 dt);
    void leaveThrough(f32 dt);
    bool feelGround(f32 dt); // false: it falls away
    void ride(f32 dt);
    void findGround(f32 distance);

    World& m_world;
    CharacterDesc m_desc;
    QueryFilter m_filter;
    BodyId m_body;
    Vec3 m_position;
    Vec3 m_velocity{};
    f32 m_verticalSpeed = 0.0f;
    f32 m_walkableY;
    bool m_grounded = false;
    Vec3 m_groundNormal{0, 1, 0};
    BodyId m_groundBody;
    Vec3 m_groundVelocity{};
    f32 m_groundTurn = 0.0f;
    Vec3 m_inherited{}; // horizontal speed kept in the air
    bool m_crushed = false;
    Array<BodyId> m_through; // what has crushed it does not hold it, until it is out
};

} // namespace nt::physics
