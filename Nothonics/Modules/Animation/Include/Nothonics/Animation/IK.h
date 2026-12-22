#pragma once

#include <Nothonics/Animation/Skeleton.h>
#include <Nothonics/Core/Function.h>

// Inverse kinematics: bends chains of joints so that hands, feet and heads reach goals. The apply
// functions change the pose's local rotations and keep `model` (from localToModel()) up to date;
// targets are in model space. weight fades between the animation (0) and the goal (1).
namespace nt::animation {

// --- Solvers on positions ---------------------------------------------------------------------------------

// An arm or leg from a over b to c: where the middle joint goes for c to reach `target`, bending towards
// `pole` (a point). Out of reach: stretches towards it. Returns the end's position.
Vec3 solveTwoBone(Vec3 a, Vec3 b, Vec3 c, Vec3 target, Vec3 pole, Vec3& middle);

// Chains of any length (FABRIK): positions[0] stays, the last one approaches the target. Returns the
// remaining distance.
f32 solveFabrik(Span<Vec3> positions, Vec3 target, u32 iterations = 16, f32 tolerance = 1e-4f);

// --- On poses ---------------------------------------------------------------------------------------------

// `end` is the hand or foot; its parent and grandparent bend. The end keeps its model-space rotation,
// or takes endRotation.
void applyTwoBone(const Skeleton& skeleton, Pose& pose, Span<Transform> model, u32 end, Vec3 target, Vec3 pole, f32 weight = 1.0f, const Quat* endRotation = nullptr);

// From `root` down to `end`: tails, spines, tentacles, ropes. With maxAngle no joint bends more than
// that away from the animated pose.
void applyFabrik(const Skeleton& skeleton, Pose& pose, Span<Transform> model, u32 root, u32 end, Vec3 target, f32 weight = 1.0f, f32 maxAngle = kPi);

// Turns a joint (a head, an eye, a gun) so that its `forward` axis (joint space) points at the target,
// at most maxAngle away from the animated direction. The turn is shared with up to `spread` joints
// above it: spine and neck.
void applyLookAt(const Skeleton& skeleton, Pose& pose, Span<Transform> model, u32 joint, Vec3 forward, Vec3 target, f32 weight = 1.0f, f32 maxAngle = 1.4f, u32 spread = 0);

// --- Feet -------------------------------------------------------------------------------------------------

// Puts the feet on uneven ground: raises or lowers each foot by the height of the ground under it,
// tilts it to the slope, and lowers the pelvis so that the lower leg can reach. Movements are smoothed.
class FootPlacement {
public:
    struct Leg {
        u32 foot;             // the ankle; its parent and grandparent bend
        Vec3 kneeForward{0, 0, -1}; // model space: the way the knee bends
    };
    struct Settings {
        f32 maxRaise = 0.5f, maxLower = 0.5f; // the ground is looked for in this range
        f32 maxTilt = 0.7f;   // radians
        f32 smoothTime = 0.08f; // seconds; 0: at once
    };
    // Height (y) and normal of the ground below or above a point, in model space. False: none.
    using Ground = FunctionRef<bool(Vec3 point, f32& height, Vec3& normal)>;

    Settings settings;

    void setup(u32 pelvis, Span<const Leg> legs);
    void apply(const Skeleton& skeleton, Pose& pose, Span<Transform> model, f32 dt, f32 weight, Ground ground);
    f32 pelvisOffset() const { return m_pelvisOffset; }

private:
    struct State {
        Leg leg;
        f32 offset = 0.0f;
        Vec3 normal{0, 1, 0};
    };
    u32 m_pelvis = 0;
    Array<State> m_legs;
    f32 m_pelvisOffset = 0.0f;
    bool m_started = false;
};

} // namespace nt::animation
