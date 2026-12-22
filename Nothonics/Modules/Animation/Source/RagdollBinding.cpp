#include <Nothonics/Animation/RagdollBinding.h>

namespace nt::animation {

void RagdollBinding::setup(const Skeleton& skeleton, Span<const u32> joints, Span<const physics::Pose> bonePoses) {
    Array<Transform> rest;
    rest.resize(skeleton.jointCount());
    localToModel(skeleton, skeleton.rest.span(), rest.span());
    m_joints.clear();
    m_offsets.clear();
    for (u32 i = 0; i < joints.size(); ++i) {
        const Transform& j = rest[joints[i]];
        m_joints.push(joints[i]);
        m_offsets.push(physics::inverse(physics::Pose{j.translation, j.rotation}) * bonePoses[i]);
    }
}

void RagdollBinding::toBones(Span<const Transform> model, const Transform& character, Span<physics::Pose> bones) const {
    for (u32 i = 0; i < m_joints.size(); ++i) {
        const Transform t = character * model[m_joints[i]];
        bones[i] = physics::Pose{t.translation, t.rotation} * m_offsets[i];
    }
}

void RagdollBinding::toPose(const Skeleton& skeleton, Span<const physics::Pose> bones, const Transform& character, Pose& pose, Span<Transform> model) const {
    Array<u32> boneOf;
    boneOf.resize(skeleton.jointCount());
    for (u32& b : boneOf) b = kNoJoint;
    for (u32 i = 0; i < m_joints.size(); ++i) boneOf[m_joints[i]] = i;
    const Transform toModel = inverse(character);
    for (u32 j = 0; j < skeleton.jointCount(); ++j) {
        const i32 parent = skeleton.parents[j];
        if (boneOf[j] != kNoJoint) {
            const physics::Pose joint = bones[boneOf[j]] * physics::inverse(m_offsets[boneOf[j]]);
            Transform placed = toModel * Transform{joint.position, joint.rotation, {1, 1, 1}};
            placed.scale = parent >= 0 ? model[static_cast<u32>(parent)].scale * pose.joints[j].scale : pose.joints[j].scale;
            model[j] = placed;
            Transform local = parent >= 0 ? inverse(model[static_cast<u32>(parent)]) * placed : placed;
            local.rotation = normalize(local.rotation);
            pose.joints[j] = local;
        } else {
            model[j] = parent >= 0 ? model[static_cast<u32>(parent)] * pose.joints[j] : pose.joints[j];
        }
    }
}

} // namespace nt::animation
