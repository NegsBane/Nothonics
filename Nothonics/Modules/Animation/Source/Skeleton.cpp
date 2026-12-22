#include <Nothonics/Animation/Skeleton.h>
#include <Nothonics/Core/Assert.h>

namespace nt::animation {

u32 Skeleton::addJoint(Name name, i32 parent, const Transform& local) {
    NT_ASSERT(parent < static_cast<i32>(parents.size()), "Parents come first");
    names.push(name);
    parents.push(parent);
    rest.push(local);
    inverseBind.push(parent >= 0 ? inverse(local).toMat4() * inverseBind[static_cast<u32>(parent)] : inverse(local).toMat4());
    return parents.size() - 1;
}

u32 Skeleton::find(Name name) const {
    for (u32 i = 0; i < names.size(); ++i) {
        if (names[i] == name) return i;
    }
    return kNoJoint;
}

bool Skeleton::isBelow(u32 joint, u32 ancestor) const {
    for (i32 j = static_cast<i32>(joint); j >= static_cast<i32>(ancestor); j = parents[static_cast<u32>(j)]) {
        if (j == static_cast<i32>(ancestor)) return true;
    }
    return false;
}

void Skeleton::bindToRest() {
    Array<Transform> model;
    model.resize(jointCount());
    localToModel(*this, rest.span(), model.span());
    inverseBind.resize(jointCount());
    for (u32 i = 0; i < jointCount(); ++i) inverseBind[i] = inverse(model[i]).toMat4();
}

Pose Skeleton::restPose(u32 morphCount) const {
    Pose pose;
    pose.joints = rest;
    pose.morphs.resize(morphCount);
    return pose;
}

void localToModel(const Skeleton& skeleton, Span<const Transform> local, Span<Transform> model) {
    for (u32 i = 0; i < skeleton.jointCount(); ++i) {
        const i32 parent = skeleton.parents[i];
        model[i] = parent >= 0 ? model[static_cast<u32>(parent)] * local[i] : local[i];
    }
}

void modelToLocal(const Skeleton& skeleton, Span<const Transform> model, Span<Transform> local) {
    // Backwards, so that parents are still in model space when `local` is the same span.
    for (u32 i = skeleton.jointCount(); i-- > 0;) {
        const i32 parent = skeleton.parents[i];
        local[i] = parent >= 0 ? inverse(model[static_cast<u32>(parent)]) * model[i] : model[i];
    }
}

void updateModel(const Skeleton& skeleton, Span<const Transform> local, Span<Transform> model, u32 joint) {
    Array<u8> changed;
    changed.resize(skeleton.jointCount());
    for (u32 i = joint; i < skeleton.jointCount(); ++i) {
        const i32 parent = skeleton.parents[i];
        if (i != joint && (parent < 0 || !changed[static_cast<u32>(parent)])) continue;
        changed[i] = 1;
        model[i] = parent >= 0 ? model[static_cast<u32>(parent)] * local[i] : local[i];
    }
}

void skinningMatrices(const Skeleton& skeleton, Span<const Transform> model, Span<Mat4> out) {
    for (u32 i = 0; i < skeleton.jointCount(); ++i) out[i] = model[i].toMat4() * skeleton.inverseBind[i];
}

void skinningDualQuats(const Skeleton& skeleton, Span<const Transform> model, Span<DualQuat> out) {
    for (u32 i = 0; i < skeleton.jointCount(); ++i) {
        const Transform t = Transform::fromMat4(model[i].toMat4() * skeleton.inverseBind[i]);
        out[i] = DualQuat::fromRotationTranslation(t.rotation, t.translation);
    }
}

} // namespace nt::animation
