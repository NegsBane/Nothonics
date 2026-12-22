#pragma once

#include <Nothonics/Physics/World.h>

namespace nt::physics {

struct RagdollBone {
    i32 parent = -1;     // an earlier bone, or -1
    Shape shape;
    Pose shapeOffset;    // of the shape (the body) in the bone's space
    f32 mass = 1.0f;
    // The joint to the parent, at the bone's origin. The twist axis is in the bone's space, usually
    // along the limb.
    Vec3 twistAxis{0, 1, 0};
    f32 swingY = 0.6f, swingZ = 0.6f; // cone radii
    f32 twistLower = -0.3f, twistUpper = 0.3f;
    // A knee or elbow instead: bends about hingeAxis only, from hingeLower to hingeUpper.
    bool hinge = false;
    Vec3 hingeAxis{1, 0, 0};
    f32 hingeLower = 0.0f, hingeUpper = 2.4f;
};

// The physical body of an animated character: a rigid body per bone, joined with limits. Limp, or
// driven towards an animated pose by its joints (a powered ragdoll).
class Ragdoll {
public:
    explicit Ragdoll(World& world) : m_world(world) {}
    ~Ragdoll() { destroy(); }
    Ragdoll(const Ragdoll&) = delete;
    Ragdoll& operator=(const Ragdoll&) = delete;

    // `poses`: the bones' world poses now, which must be the pose the joint limits refer to (the bind
    // pose); call setPoses() for another start. `filter.group` keeps the bones from colliding with each
    // other: give each ragdoll its own.
    void create(Span<const RagdollBone> bones, Span<const Pose> poses, const Material& material = {}, const CollisionFilter& filter = {});
    void destroy();

    u32 boneCount() const { return m_bones.size(); }
    BodyId body(u32 bone) const { return m_bones[bone].body; }
    JointId joint(u32 bone) const { return m_bones[bone].joint; }
    Pose bonePose(u32 bone) const;
    void bonePoses(Span<Pose> out) const;

    // Moves the bodies to a pose. With `dt` > 0 they get the velocities that lead there from
    // `previous`, so that a character falls over in the direction it was moving.
    void setPoses(Span<const Pose> poses, Span<const Pose> previous = {}, f32 dt = 0.0f);
    // Drives the joints towards the pose (only the bones' rotations relative to their parents count),
    // like springs of this frequency with at most this torque.
    void drive(Span<const Pose> poses, f32 frequency = 8.0f, f32 dampingRatio = 1.0f, f32 maxTorque = 200.0f);
    void goLimp();

private:
    struct Bone {
        BodyId body;
        JointId joint;
        i32 parent;
        Pose offset; // body in bone space
    };
    World& m_world;
    Array<Bone> m_bones;
};

// Bones and bind pose (standing, arms down, feet at the origin) of a simple human figure: pelvis,
// chest, head, and upper and lower arms and legs.
enum class HumanBone : u8 { Pelvis, Chest, Head, UpperArmL, LowerArmL, UpperArmR, LowerArmR, UpperLegL, LowerLegL, UpperLegR, LowerLegR, Count };
void makeHumanRagdoll(f32 height, f32 mass, Array<RagdollBone>& bones, Array<Pose>& poses);

} // namespace nt::physics
