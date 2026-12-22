#pragma once

#include <Nothonics/Math/Matrix.h>
#include <Nothonics/Math/Quaternion.h>
#include <Nothonics/Physics/Joint.h>

// Sequential impulses: every constraint (contact or joint) in turn corrects the velocities of its two
// bodies, over and over, until all agree. Accumulated impulses are clamped, not the corrections, and
// are kept for the next step (warm starting).
namespace nt::physics {

inline constexpr f32 kContactMargin = 0.01f;  // contacts are tracked from this far apart
inline constexpr f32 kPenetrationSlop = 5e-4f; // penetration left alone, so that resting contacts persist

// The solver's view of a body.
struct SolverBody {
    Vec3 velocity;
    Vec3 angularVelocity;
    Vec3 center;
    Quat rotation;
    f32 inverseMass = 0.0f;
    Mat3 inverseInertia; // world space
    bool dynamic = false; // others are never written to: islands share them

    void applyImpulse(Vec3 impulse, Vec3 r) {
        if (!dynamic) return;
        velocity += impulse * inverseMass;
        angularVelocity += inverseInertia * cross(r, impulse);
    }
};

// q turned by the rotation vector `turn` (axis times angle, world space).
Quat rotated(Quat q, Vec3 turn);

struct ManifoldPointState {
    Vec3 localA, localB; // the point on each surface, relative to the centers of mass, in the bodies' axes
    f32 separation = 0.0f;
    f32 normalImpulse = 0.0f;
    Vec3 frictionImpulse{};
    // Set up every step:
    Vec3 rA, rB;
    Vec3 turnA, turnB; // angular velocity change per unit of normal impulse
    f32 tangentMass[2] = {};
    f32 tangentImpulse[2] = {};
    f32 targetVelocity = 0.0f; // along the normal
};

// A contact between two bodies: up to four points with a common normal.
struct Manifold {
    u32 a = 0, b = 0; // body indices
    Vec3 normal;      // a toward b
    f32 friction = 0.0f, restitution = 0.0f, rollingFriction = 0.0f;
    u32 count = 0;
    ManifoldPointState points[4];
    Vec3 rollingImpulse{};
    // Set up every step:
    Vec3 tangents[2];
    f32 coupling[4][4]; // normal velocity change at point i per unit of normal impulse at point j
    f32 rollingMass = 0.0f;
    f32 approachSpeed = 0.0f;
    bool active = false;
};

// restingSpeed: slower impacts do not bounce.
void prepareContact(Manifold& m, SolverBody* bodies, f32 dt, f32 restingSpeed);
void warmStartContact(Manifold& m, SolverBody* bodies);
void solveContactVelocity(Manifold& m, SolverBody* bodies);
void finishContact(Manifold& m); // keeps the impulses for the next step
void solveContactPosition(const Manifold& m, SolverBody* bodies);

struct JointRow {
    Vec3 linear, angularA, angularB; // the Jacobian: linear on b (and -linear on a)
    f32 error = 0.0f;
    f32 bias = 0.0f, softness = 0.0f;
    f32 frequency = 0.0f, dampingRatio = 0.0f; // springs
    f32 lower = 0.0f, upper = 0.0f; // impulse limits
    f32 impulse = 0.0f;
    u32 slot = 0;
};
struct JointRows {
    JointRow rows[kJointRows];
    u32 count = 0;
    // The factorized system of all rows:
    u32 lockedCount = 0;
    u8 order[kJointRows] = {}; // locked rows first
    f32 k[kJointRows][kJointRows], l[kJointRows][kJointRows], d[kJointRows];
};

// The coordinates of frame B in frame A, as JointDesc measures them.
void jointCoordinates(const Pose& frameA, const Pose& frameB, Vec3& linear, Vec3& angular);

void prepareJoint(const Joint& joint, u32 a, u32 b, SolverBody* bodies, f32 dt, JointRows& out);
void warmStartJoint(JointRows& rows, SolverBody& a, SolverBody& b);
void solveJointVelocity(JointRows& rows, SolverBody& a, SolverBody& b);
void solveJointPosition(const Joint& joint, SolverBody& a, SolverBody& b);

} // namespace nt::physics
