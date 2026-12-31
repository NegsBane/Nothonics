#pragma once

// Ways to look at a game. They know nothing of input devices or entities: give them what the player wants and where things
// are, and put the pose they answer into the camera.
//
//   FollowCamera camera;
//   camera.rotate({look.x, look.y});                     // radians
//   camera.update(dt, playerPosition, [&](Vec3 from, Vec3 to, f32 radius) { return ...; });   // see CameraBlocked
//   shake.update(dt);
//   world.getMut<LocalTransform>(cameraEntity)->value = shake.apply(camera.pose()).transform();
//
// A yaw of 0 looks along -z, and more turns to the left; a pitch above 0 looks up. Mice that go right and down turn both down.

#include <Nothonics/Core/Function.h>
#include <Nothonics/Math/Ease.h>
#include <Nothonics/Math/Geometry.h>
#include <Nothonics/Math/Transform.h>

namespace nt::gameplay {

struct CameraPose {
    Vec3 position{};
    Quat rotation{};
    Transform transform() const { return {position, rotation, Vec3{1.0f}}; }
    Vec3 forward() const { return rotation.rotate({0, 0, -1}); }
};
CameraPose mix(const CameraPose& a, const CameraPose& b, f32 t);

// How far a ball can go from one place to another before it touches something: 0 to 1 of the way.
using CameraBlocked = FunctionRef<f32(Vec3 from, Vec3 to, f32 radius)>;
// The same with the direction away from what it touches, for cameras that slide along things. runtime::Engine has both:
//   [&](Vec3 from, Vec3 to, f32 radius) { return engine.cameraTouches(from, to, radius); }
struct CameraHit {
    f32 part = 1.0f;
    Vec3 normal{}; // unit vector; not needed for a part of 1
};
using CameraTouches = FunctionRef<CameraHit(Vec3 from, Vec3 to, f32 radius)>;

// Where a camera looks, for all kinds.
struct CameraAngles {
    f32 yaw = 0.0f, pitch = 0.0f;
    f32 lowest = -1.5f, highest = 1.5f; // of the pitch
    void rotate(Vec2 radians);          // x: yaw, y: pitch
    void lookAlong(Vec3 direction);
    Quat rotation() const;
};

// Follows something smoothly: exact whatever the frame rate is, without going beyond it.
struct SmoothVec3 {
    Vec3 value{}, velocity{};
    // seconds: about how long it takes; 0: at once.
    void update(Vec3 target, f32 seconds, f32 dt);
    void reset(Vec3 to) { value = to, velocity = {}; }
};

// Flies: editors, spectators.
class FreeCamera {
public:
    CameraAngles angles;
    Vec3 position{};
    f32 speed = 5.0f;   // meters per second
    f32 inertia = 0.1f; // seconds to start and stop
    f32 radius = 0.25f; // keeps this far from things: more than the camera's near plane

    void place(Vec3 at, Vec3 lookAt);
    void rotate(Vec2 radians) { angles.rotate(radians); }
    // move: right, up and back, up to 1 each.
    void update(f32 dt, Vec3 move);
    void update(f32 dt, Vec3 move, CameraTouches touches);
    // By this much, or as far as things let it, along them.
    void shift(Vec3 offset, CameraTouches touches);
    CameraPose pose() const { return {position, angles.rotation()}; }

private:
    Vec3 m_velocity{};
};

// Goes around a point: model viewers, strategy games.
class OrbitCamera {
public:
    CameraAngles angles{.pitch = -0.5f};
    Vec3 target{};
    f32 distance = 10.0f, nearest = 1.0f, farthest = 100.0f;
    f32 lag = 0.08f; // seconds until it is where it should be
    f32 radius = 0.2f; // of the camera: keeps this far from walls

    void rotate(Vec2 radians) { angles.rotate(radians); }
    void zoom(f32 factor); // of the distance
    // With the ground under the pointer: to the right and up on the screen, as parts of its height.
    void pan(Vec2 screens, f32 fovY, bool alongGround = false);
    // So that all of it can be seen.
    void frame(const Aabb& bounds, f32 fovY, f32 aspect);
    void update(f32 dt);
    void update(f32 dt, CameraBlocked blocked); // comes nearer when something is between it and the target
    void jump(); // is there at once
    CameraPose pose() const;

private:
    SmoothVec3 m_target;
    f32 m_distance = -1.0f, m_yaw = 0.0f, m_pitch = 0.0f, m_part = 1.0f;
};

// Over the shoulder of a character. A wall never comes between them, and yet it does not jump: it feels ahead to the sides and
// upwards for what is about to come between, goes in before that, stays there for a while and glides out again. So a row of
// pillars holds it near instead of pumping it in and out. Only when something is there from one frame to the next is it in at once.
class FollowCamera {
public:
    CameraAngles angles{.pitch = -0.25f, .lowest = -1.3f, .highest = 1.0f};
    Vec3 pivot{0, 1.6f, 0};    // from the target's position to where it looks
    Vec3 shoulder{0.5f, 0, 0}; // from there, in the camera's directions
    f32 distance = 4.0f;
    f32 lag = 0.12f;           // seconds
    f32 radius = 0.2f;         // of the camera: keeps this far from walls
    f32 returnTime = 0.5f;     // seconds to go back out when nothing is in the way any more
    f32 holdTime = 0.0f;       // and seconds before it begins to
    f32 feel = 0.45f;          // radians: so far to the sides it feels for what will be in the way. 0: not at all
    // Turns behind a target that walks, this long after the player has last turned it. 0: never.
    f32 alignAfter = 0.0f, alignSpeed = 1.5f; // seconds, radians per second

    void rotate(Vec2 radians);
    void update(f32 dt, Vec3 targetPosition);
    void update(f32 dt, Vec3 targetPosition, CameraBlocked blocked);
    void jump(Vec3 targetPosition); // after teleporting: at once
    // For whoever arrives somewhere: the yaw nearest to `wanted` from which the camera has room behind them, and which does not
    // look at a wall
    f32 clearYaw(Vec3 targetPosition, f32 wanted, CameraBlocked blocked) const;
    CameraPose pose() const { return m_pose; }
    // For walking: what is ahead and to the right, along the ground.
    Vec3 ahead() const { return Quat::fromAxisAngle({0, 1, 0}, angles.yaw).rotate({0, 0, -1}); }
    Vec3 right() const { return Quat::fromAxisAngle({0, 1, 0}, angles.yaw).rotate({1, 0, 0}); }

private:
    SmoothVec3 m_target;
    CameraPose m_pose;
    Vec3 m_before{};
    // Part of a way that is free, and how fast it changes
    struct Glide {
        f32 part = 1.0f, speed = 0.0f, free = 1e9f; // free: seconds since something was in the way
        void update(f32 most, f32 soon, f32 hold, f32 out, f32 dt); // most: no further than this; soon: what it will be
    };
    Glide m_side, m_back; // to the shoulder, and from there to the camera
    f32 m_yaw = 0.0f, m_turning = 0.0f; // as it was, and radians per second
    f32 m_sinceTurned = 1e9f;
    bool m_started = false;
};

// Through the eyes of a character.
class FirstPersonCamera {
public:
    CameraAngles angles;
    f32 eyeHeight = 1.7f;     // above the feet; changes smoothly, for crouching
    f32 stepTime = 0.08f;     // seconds in which the eyes follow steps up and down
    f32 bobHeight = 0.0f;     // meters that the head moves with every step: 0.03 is a lot. Some players get sick of it
    f32 stride = 1.6f;        // meters between two steps
    f32 leanAngle = 0.0f;     // radians to the side, for peeking around corners; the head moves too
    f32 recoilTime = 0.15f;   // seconds until a kick is over

    void rotate(Vec2 radians) { angles.rotate(radians); }
    void kick(Vec2 radians) { m_kick = m_kick + radians; } // recoil
    // speed: along the ground, 0 in the air.
    void update(f32 dt, Vec3 feet, f32 speed = 0.0f);
    void jump(Vec3 feet);
    CameraPose pose() const { return m_pose; }

private:
    CameraPose m_pose;
    f32 m_height = 0.0f, m_heightSpeed = 0.0f, m_eyes = 0.0f, m_walked = 0.0f, m_bob = 0.0f, m_lean = 0.0f;
    Vec2 m_kick{};
    bool m_started = false;
};

// 2D: follows with some room to move in, and stays inside of the level.
class FollowCamera2D {
public:
    Vec2 room{1.0f, 0.5f};   // it stays while the target is within this distance
    f32 lag = 0.15f;         // seconds
    // Shows more of where the target goes: seconds of its movement, across and up. It stays when the target stops, and
    // changes only when the target leaves its room on the other side, so that short steps do not move the picture.
    // Platformers want none upwards, or it would swing with every jump.
    Vec2 lookAhead{};
    f32 lookAheadTime = 0.5f; // seconds for half of the way to there
    Vec2 lowest{-1e9f, -1e9f}, highest{1e9f, 1e9f}; // of what can be seen
    f32 pixelSize = 0.0f;    // world units: stops between pixels are avoided. 0: no

    // view: width and height in world units.
    void update(f32 dt, Vec2 target, Vec2 view);
    void jump(Vec2 target, Vec2 view);
    Vec2 position() const;

private:
    Vec2 inside(Vec2 center, Vec2 view) const;
    SmoothVec3 m_center;
    Vec2 m_aim{}, m_before{}, m_ahead{};
    bool m_started = false;
};

// Explosions, hits, engines.
class CameraShake {
public:
    Vec3 distance{0.15f, 0.15f, 0.05f}; // meters, at full strength
    Vec3 angles{0.03f, 0.03f, 0.05f};   // radians: pitch, yaw, roll
    f32 frequency = 12.0f;              // times per second
    f32 calmTime = 0.8f;                // seconds from full strength to nothing
    f32 scale = 1.0f;                   // the player's choice: some want none

    // 0 to 1; several add up, to at most 1. Small ones shake much less than large ones.
    void add(f32 strength);
    // The same, weaker with the distance: none beyond `radius`.
    void add(f32 strength, Vec3 at, Vec3 camera, f32 radius);
    void update(f32 dt);
    CameraPose apply(const CameraPose& pose) const;
    f32 strength() const { return m_strength; }

private:
    f32 m_strength = 0.0f, m_time = 0.0f;
};

// From one camera to another: getting into a car, aiming.
class CameraBlend {
public:
    void start(const CameraPose& from, f32 seconds, Ease ease = Ease::SineInOut);
    CameraPose update(f32 dt, const CameraPose& to);
    bool active() const { return m_time < m_seconds; }

private:
    CameraPose m_from;
    f32 m_time = 0.0f, m_seconds = 0.0f;
    Ease m_ease = Ease::SineInOut;
};

} // namespace nt::gameplay
