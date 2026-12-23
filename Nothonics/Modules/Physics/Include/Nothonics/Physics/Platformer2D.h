#pragma once

#include <Nothonics/Physics/Physics2D.h>

namespace nt::physics {

// The hero of a jump and run game: a dynamic body of a World2D with fixedRotation and without friction, usually a capsule.
// Forgives as players expect it: one can still jump a moment after the edge, and press the key a moment before the ground.
// The longer the key is held, the higher the jump. Planks that move (kinematic bodies) take the hero along.
//
//   when the key goes down:  hero.wantJump();
//   each fixed step:         const auto now = hero.update(world, body, stick, keyIsDown, dt);
//                            if (now.jumped) play(jumpSound);
//                            if (touches(spring)) hero.bounce(world, body, 20.0f);
class Platformer2D {
public:
    struct Settings {
        f32 speed = 7.0f;                         // m/s
        f32 acceleration = 70.0f, inAir = 42.0f;  // m/s^2
        f32 jump = 14.6f;                         // m/s upwards
        f32 released = 5.0f;                      // m/s that are left of it when the key is let go
        f32 fastestFall = 18.0f;                  // m/s
        f32 afterEdge = 0.09f, beforeGround = 0.12f; // seconds
        f32 footRadius = 0.29f;                   // of the circle that feels for the ground, a little less than the body's
        Vec2 foot{0.0f, -0.34f};                  // where it is on the body
        f32 depth = 0.12f;                        // how far below it feels
        f32 steepest = 0.6f;                      // of the ground's normal, upwards: less is a wall
    } settings;

    struct Happened {
        bool jumped = false, landed = false;
    };
    // run: -1 to 1.
    Happened update(World2D& world, BodyId body, f32 run, bool held, f32 dt);
    void wantJump() { m_wanted = 0.0f; }
    void forgetJump() { m_wanted = 1e6f; }        // after a menu
    void bounce(World2D& world, BodyId body, f32 up); // off springs and heads
    void reset();                                 // somewhere else

    bool grounded() const { return m_grounded; }
    BodyId ground() const { return m_ground; }    // what they stand on
    bool standsOn(const World2D& world, BodyId body, RayHit2D* hit = nullptr) const;

private:
    f32 m_since = 1e6f, m_wanted = 1e6f; // seconds since they stood on something, and since they wanted to jump
    bool m_grounded = false, m_rising = false;
    BodyId m_ground;
};

} // namespace nt::physics
