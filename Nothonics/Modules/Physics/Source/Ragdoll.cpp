#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Physics/Ragdoll.h>

#include "Solver.h"

namespace nt::physics {

void Ragdoll::create(Span<const RagdollBone> bones, Span<const Pose> poses, const Material& material, const CollisionFilter& filter) {
    NT_ASSERT(bones.size() == poses.size(), "One pose per bone");
    destroy();
    for (u32 i = 0; i < bones.size(); ++i) {
        const RagdollBone& bone = bones[i];
        NT_ASSERT(bone.parent < static_cast<i32>(i), "Parents come first");
        const Pose pose = poses[i] * bone.shapeOffset;
        BodyDesc desc;
        desc.shape = bone.shape;
        desc.position = pose.position;
        desc.rotation = pose.rotation;
        desc.mass = bone.mass;
        desc.material = material;
        desc.filter = filter;
        desc.angularDamping = 0.5f; // flesh
        Bone created{m_world.createBody(desc), {}, bone.parent, bone.shapeOffset};
        if (bone.parent >= 0) {
            const BodyId parent = m_bones[static_cast<u32>(bone.parent)].body;
            JointDesc joint;
            if (bone.hinge) {
                joint = JointDesc::hinge(parent, created.body, poses[i].position, poses[i].rotation.rotate(bone.hingeAxis));
                joint.angular[0].limit(bone.hingeLower, bone.hingeUpper);
            } else {
                joint = JointDesc::coneTwist(parent, created.body, poses[i].position, poses[i].rotation.rotate(bone.twistAxis), bone.swingY, bone.swingZ,
                                             bone.twistLower, bone.twistUpper);
            }
            created.joint = m_world.createJoint(joint);
        }
        m_bones.push(created);
    }
}

void Ragdoll::destroy() {
    for (const Bone& bone : m_bones) m_world.destroyBody(bone.body);
    m_bones.clear();
}

Pose Ragdoll::bonePose(u32 bone) const { return m_world.pose(m_bones[bone].body) * inverse(m_bones[bone].offset); }

void Ragdoll::bonePoses(Span<Pose> out) const {
    for (u32 i = 0; i < m_bones.size(); ++i) out[i] = bonePose(i);
}

void Ragdoll::setPoses(Span<const Pose> poses, Span<const Pose> previous, f32 dt) {
    for (u32 i = 0; i < m_bones.size(); ++i) {
        const Pose pose = poses[i] * m_bones[i].offset;
        m_world.setPose(m_bones[i].body, pose);
        if (previous.empty() || dt <= 0.0f) continue;
        const Pose before = previous[i] * m_bones[i].offset;
        const Vec3 center = m_world.body(m_bones[i].body).localCenter;
        Quat turn = pose.rotation * conjugate(before.rotation);
        if (turn.w < 0.0f) turn = -turn;
        Vec3 axis;
        f32 angle;
        turn.toAxisAngle(axis, angle);
        m_world.setVelocity(m_bones[i].body, (pose.toWorld(center) - before.toWorld(center)) / dt);
        m_world.setAngularVelocity(m_bones[i].body, axis * (angle / dt));
    }
}

void Ragdoll::drive(Span<const Pose> poses, f32 frequency, f32 dampingRatio, f32 maxTorque) {
    for (u32 i = 0; i < m_bones.size(); ++i) {
        const Bone& bone = m_bones[i];
        if (bone.parent < 0) continue;
        Joint& joint = m_world.joint(bone.joint);
        const Pose a = poses[static_cast<u32>(bone.parent)] * m_bones[static_cast<u32>(bone.parent)].offset, b = poses[i] * bone.offset;
        Vec3 linear, angles;
        jointCoordinates(a * joint.localFrameA, b * joint.localFrameB, linear, angles);
        for (u32 k = 0; k < 3; ++k) {
            JointAxis& axis = joint.desc.angular[k];
            if (axis.motion != JointMotion::Locked) axis.spring(angles[k], frequency, dampingRatio, maxTorque);
        }
        m_world.wake(bone.body);
    }
}

void Ragdoll::goLimp() {
    for (const Bone& bone : m_bones) {
        if (bone.parent < 0) continue;
        for (JointAxis& axis : m_world.joint(bone.joint).desc.angular) axis.motor = false;
        m_world.wake(bone.body);
    }
}

void makeHumanRagdoll(f32 height, f32 mass, Array<RagdollBone>& bones, Array<Pose>& poses) {
    bones.clear();
    poses.clear();
    const f32 h = height;
    // Bones point along +y of their own space, away from the parent. `radius` and `length` as fractions
    // of the height, `share` of the mass.
    auto add = [&](i32 parent, Vec3 origin, Vec3 direction, f32 length, f32 radius, f32 share) -> RagdollBone& {
        RagdollBone bone;
        bone.parent = parent;
        bone.shape = Shape::makeCapsule(max(0.5f * length - radius, 0.0f) * h, radius * h);
        bone.shapeOffset = Pose{Vec3{0, 0.5f * length * h, 0}, {}};
        bone.mass = share * mass;
        bones.push(bone);
        // Facing -z, with the bone's x axis along the world's x axis.
        poses.push(Pose{origin * h, direction.y >= 0.0f ? Quat{} : Quat::fromAxisAngle(Vec3{1, 0, 0}, kPi)});
        return bones.back();
    };
    constexpr Vec3 kUp{0, 1, 0}, kDown{0, -1, 0};
    add(-1, Vec3{0, 0.52f, 0}, kUp, 0.13f, 0.065f, 0.18f);
    RagdollBone& chest = add(0, Vec3{0, 0.64f, 0}, kUp, 0.2f, 0.085f, 0.32f);
    chest.swingY = chest.swingZ = 0.5f;
    RagdollBone& head = add(1, Vec3{0, 0.85f, 0}, kUp, 0.15f, 0.06f, 0.08f);
    head.swingY = head.swingZ = 0.6f;
    head.twistLower = -1.0f;
    head.twistUpper = 1.0f;
    for (u32 side = 0; side < 2; ++side) {
        const f32 x = side == 0 ? -0.12f : 0.12f;
        const i32 upper = static_cast<i32>(bones.size());
        RagdollBone& arm = add(1, Vec3{x, 0.81f, 0}, kDown, 0.17f, 0.028f, 0.03f);
        arm.swingY = arm.swingZ = 1.5f;
        arm.twistLower = -0.8f;
        arm.twistUpper = 0.8f;
        // Bones pointing down are turned by half a turn about x, so x stays: elbows bend forward, knees back.
        RagdollBone& forearm = add(upper, Vec3{x, 0.64f, 0}, kDown, 0.19f, 0.024f, 0.025f);
        forearm.hinge = true;
        forearm.hingeLower = 0.0f;
        forearm.hingeUpper = 2.4f;
    }
    for (u32 side = 0; side < 2; ++side) {
        const f32 x = side == 0 ? -0.055f : 0.055f;
        const i32 upper = static_cast<i32>(bones.size());
        RagdollBone& leg = add(0, Vec3{x, 0.52f, 0}, kDown, 0.25f, 0.045f, 0.1f);
        leg.swingY = leg.swingZ = 1.0f;
        RagdollBone& shin = add(upper, Vec3{x, 0.27f, 0}, kDown, 0.27f, 0.032f, 0.055f);
        shin.hinge = true;
        shin.hingeLower = -2.4f;
        shin.hingeUpper = 0.0f;
    }
}

} // namespace nt::physics
