#pragma once

#include <Nothonics/Animation/Skeleton.h>
#include <Nothonics/Physics/Ragdoll.h>

namespace nt::animation {

// Connects a skeleton with the (fewer) bones of a physical ragdoll. Each bone sits rigidly on a joint.
//
//   ragdoll.create(bones, binding.bonePoses(model, character));  // falls over from the animated pose
//   binding.toModel(ragdollPoses, character, model);              // and back, every frame after
class RagdollBinding {
public:
    // joints[i]: the joint of bone i. bonePoses: the bones' poses in model space when the skeleton is in
    // its rest pose.
    void setup(const Skeleton& skeleton, Span<const u32> joints, Span<const physics::Pose> bonePoses);
    // Where the bones are for a pose; `character` places model space in the world (without scale).
    void toBones(Span<const Transform> model, const Transform& character, Span<physics::Pose> bones) const;
    // Moves the bound joints to their bones. The others follow their parents as they are in `pose`.
    void toPose(const Skeleton& skeleton, Span<const physics::Pose> bones, const Transform& character, Pose& pose, Span<Transform> model) const;

private:
    Array<u32> m_joints;
    Array<physics::Pose> m_offsets; // bone in joint space
};

} // namespace nt::animation
