#pragma once

#include <Nothonics/Physics/Body.h>

// Joints connect two bodies, or one body and the world (an invalid id for `a`).
//
// Every joint is described by a frame (position and axes) fixed in each body. The three positions
// of frame B in frame A and the three rotations about its axes are each free, limited or locked, and
// can have a motor. The named joints are presets of this; the distance joint is the exception.
//
//   JointDesc door = JointDesc::hinge(frame, panel, hingePosition, Vec3{0, 1, 0});
//   door.angular[0].limit(0.0f, 2.0f);
//   JointId id = world.createJoint(door);
namespace nt::physics {

enum class JointType : u8 { Fixed, Hinge, BallAndSocket, Slider, Distance, ConeTwist, SixDof };

enum class JointMotion : u8 { Locked, Limited, Free };

struct JointAxis {
    JointMotion motion = JointMotion::Locked;
    f32 lower = 0.0f; // meters or radians
    f32 upper = 0.0f;
    // Motor: drives towards targetVelocity, or like a damped spring towards targetPosition when
    // frequency > 0. It never pushes harder than maxForce (newtons, or newton meters).
    bool motor = false;
    f32 targetVelocity = 0.0f;
    f32 targetPosition = 0.0f;
    f32 frequency = 0.0f;    // Hz
    f32 dampingRatio = 1.0f; // 1: critically damped
    f32 maxForce = kMaxF32;

    JointAxis& free() {
        motion = JointMotion::Free;
        return *this;
    }
    JointAxis& limit(f32 low, f32 high) {
        motion = JointMotion::Limited;
        lower = low;
        upper = high;
        return *this;
    }
    JointAxis& drive(f32 velocity, f32 force) {
        motor = true;
        targetVelocity = velocity;
        frequency = 0.0f;
        maxForce = force;
        return *this;
    }
    JointAxis& spring(f32 position, f32 hertz, f32 damping = 1.0f, f32 force = kMaxF32) {
        motor = true;
        targetVelocity = 0.0f;
        targetPosition = position;
        frequency = hertz;
        dampingRatio = damping;
        maxForce = force;
        return *this;
    }
};

struct JointDesc {
    JointType type = JointType::Fixed;
    BodyId a; // invalid: the world
    BodyId b;
    // The joint's frames at creation, in world space. The x axis is the main one: the hinge's or
    // slider's axis, or the twist axis. They usually coincide.
    Pose frameA;
    Pose frameB;
    JointAxis linear[3];
    // Rotations of B relative to A: [0] about the x axis (hinge angle, twist; -pi to pi), [1] and
    // [2] swings of the x axis about y and z.
    JointAxis angular[3];
    bool cone = false; // the swing limits (angular[1].upper and [2].upper) are the radii of an elliptic cone
    // Distance joints: the allowed distance between both frame origins; a spring if frequency > 0.
    f32 minDistance = 0.0f;
    f32 maxDistance = 0.0f;
    f32 frequency = 0.0f;
    f32 dampingRatio = 1.0f;
    bool collideConnected = false; // whether the two bodies still collide with each other
    // The joint breaks when it has to hold more: newtons and newton meters.
    f32 breakForce = kMaxF32;
    f32 breakTorque = kMaxF32;

    // World-space anchors and axes; the bodies' current poses are the rest state.
    static JointDesc fixed(BodyId a, BodyId b, Vec3 anchor);
    static JointDesc hinge(BodyId a, BodyId b, Vec3 anchor, Vec3 axis);
    static JointDesc ballAndSocket(BodyId a, BodyId b, Vec3 anchor);
    static JointDesc slider(BodyId a, BodyId b, Vec3 anchor, Vec3 axis);
    // Keeps the anchors at their current distance; set minDistance and maxDistance for a rope or a range.
    static JointDesc distance(BodyId a, BodyId b, Vec3 anchorA, Vec3 anchorB);
    // twistAxis: along the limb of b. The swing angles are measured about axes perpendicular to it.
    static JointDesc coneTwist(BodyId a, BodyId b, Vec3 anchor, Vec3 twistAxis, f32 swingY, f32 swingZ, f32 twistLower, f32 twistUpper);
    // Everything locked: free, limit or drive the axes as needed.
    static JointDesc sixDof(BodyId a, BodyId b, const Pose& frame);
};

struct JointId {
    static constexpr u32 kInvalid = 0xFFFFFFFFu;

    u32 index = kInvalid;
    u32 generation = 0;

    bool valid() const { return index != kInvalid; }
    bool operator==(const JointId&) const = default;
};

// A joint that gave way during the last step. It no longer exists.
struct JointBreak {
    JointId joint;
    BodyId a, b;
    f32 force = 0.0f, torque = 0.0f; // that broke it
};

inline constexpr u32 kJointRows = 12; // 6 limits, 6 motors

struct Joint {
    JointDesc desc;   // axes, motors and limits may be changed at any time
    Pose localFrameA; // in the bodies' spaces, relative to their centers of mass (world space without a body)
    Pose localFrameB;
    f32 impulses[kJointRows] = {}; // of the last step (newton seconds)
    u32 generation = 0;
    bool alive = false;
};

} // namespace nt::physics
