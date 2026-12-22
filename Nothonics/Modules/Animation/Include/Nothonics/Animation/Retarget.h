#pragma once

#include <Nothonics/Animation/Clip.h>

namespace nt::animation {

// Plays one skeleton's animations on another of different proportions. Joints are paired; each target
// joint turns as its partner turns away from the rest pose. The root's movement is scaled by the
// ratio of the hips' heights.
class Retargeter {
public:
    struct Pair {
        u32 source, target;
    };

    // Pairs by name: equal names first, then common names for the parts of a human or animal body, in
    // the styles of the usual tools (mixamorig:LeftArm, upper_arm.L, Bip01 L UpperArm, ...).
    static Array<Pair> guessPairs(const Skeleton& source, const Skeleton& target);

    // matchBones: when the rest poses differ (arms down here, stretched out there), turn the target's
    // bones to the source's directions first.
    void setup(const Skeleton& source, const Skeleton& target, Span<const Pair> pairs, bool matchBones = true);
    void apply(const Pose& source, Pose& target) const;
    // The whole clip, at a fixed rate.
    void convert(const Clip& source, KeyframeClip& target, f32 sampleRate = 30.0f) const;

    f32 scale() const { return m_scale; }

private:
    struct Joint {
        u32 source = kNoJoint;
        Quat correction{}; // turns the target's rest rotation to match the source's bone
    };
    const Skeleton* m_source = nullptr;
    const Skeleton* m_target = nullptr;
    Array<Joint> m_joints; // per target joint
    Array<Transform> m_sourceRest, m_targetRest; // model space
    u32 m_root = kNoJoint; // the first paired target joint: it also moves
    f32 m_scale = 1.0f;
};

} // namespace nt::animation
