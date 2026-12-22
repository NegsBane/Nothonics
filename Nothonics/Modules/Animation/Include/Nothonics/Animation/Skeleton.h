#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Name.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Math/DualQuaternion.h>
#include <Nothonics/Math/Transform.h>

// Skeletons and poses. A pose holds each joint's transform relative to its parent ("local"); IK,
// attachments and skinning use transforms relative to the character ("model"):
//
//   Pose pose = skeleton.restPose();
//   clip.sample(time, skeleton, pose);
//   localToModel(skeleton, pose.joints, model);
//   skinningMatrices(skeleton, model, matrices);   // for the GPU
namespace nt::animation {

inline constexpr u32 kNoJoint = 0xFFFFFFFFu;

struct Pose {
    Array<Transform> joints; // relative to the parents
    Array<f32> morphs;       // morph target weights

    void resize(u32 jointCount, u32 morphCount = 0) { joints.resize(jointCount), morphs.resize(morphCount); }
};

struct Skeleton {
    Array<Name> names;
    Array<i32> parents;       // an earlier joint, or -1
    Array<Transform> rest;    // relative to the parents
    Array<Mat4> inverseBind;  // from the mesh's space to the joint's, in the pose the mesh was modeled in

    u32 jointCount() const { return parents.size(); }
    // Parents first. The inverse bind matrix is that of the rest pose.
    u32 addJoint(Name name, i32 parent, const Transform& local);
    u32 find(Name name) const; // kNoJoint if there is none
    bool isBelow(u32 joint, u32 ancestor) const; // or the same
    void bindToRest(); // recomputes all inverse bind matrices from the rest pose
    Pose restPose(u32 morphCount = 0) const;
};

// `model` may be the same span as `local`.
void localToModel(const Skeleton& skeleton, Span<const Transform> local, Span<Transform> model);
void modelToLocal(const Skeleton& skeleton, Span<const Transform> model, Span<Transform> local);
// Recomputes `joint` and everything below it, after its local transform changed.
void updateModel(const Skeleton& skeleton, Span<const Transform> local, Span<Transform> model, u32 joint);

// Rest pose to animated pose, one per joint.
void skinningMatrices(const Skeleton& skeleton, Span<const Transform> model, Span<Mat4> out);
void skinningDualQuats(const Skeleton& skeleton, Span<const Transform> model, Span<DualQuat> out); // without scale

} // namespace nt::animation
