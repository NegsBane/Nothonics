#pragma once

#include <Nothonics/Animation/Clip.h>

// Combining poses. Every function may write to one of its inputs.
namespace nt::animation {

// How much of a layer each joint takes, e.g. an upper body that aims while the legs run.
struct JointMask {
    Array<f32> weights; // one per joint; empty: 1 everywhere

    f32 operator[](u32 joint) const { return weights.empty() ? 1.0f : joint < weights.size() ? weights[joint] : 0.0f; }
    // `weight` for `joint` and everything below it. With blendDepth > 0 the weight grows over that many
    // joints from the first one down (a smooth waist).
    void set(const Skeleton& skeleton, u32 joint, f32 weight, u32 blendDepth = 0);
};

// From a (t = 0) to b (t = 1): crossfades, and layers with a mask. Morph weights blend unmasked.
void blend(const Pose& a, const Pose& b, f32 t, Pose& out, const JointMask* mask = nullptr);
// A weighted mix; the weights need not add up to 1.
void blend(Span<const Pose* const> poses, Span<const f32> weights, Pose& out);

// Additive animation: the difference between a pose and a reference (often the clip's first frame, or
// the rest pose), added on top of anything: breathing, recoil, leaning.
void makeAdditive(const Pose& pose, const Pose& reference, Pose& out);
void addPose(const Pose& base, const Pose& additive, f32 weight, Pose& out, const JointMask* mask = nullptr);

// Turns a clip into one of differences from its pose at `referenceTime`, to be used with addPose().
void makeAdditiveClip(const KeyframeClip& source, const Skeleton& skeleton, f32 referenceTime, KeyframeClip& out);

// Smooths a switch without evaluating the old animation any longer: remembers the difference at the
// moment of the switch, and lets it fade out.
class Inertializer {
public:
    // The pose shown last and the new animation's pose now.
    void start(const Pose& previous, const Pose& next, f32 duration);
    // Adds what is left of the difference to the new animation's pose.
    void apply(Pose& pose, f32 dt);
    bool active() const { return m_time < m_duration; }

private:
    Pose m_offset;
    f32 m_time = 0.0f, m_duration = 0.0f;
};

} // namespace nt::animation
