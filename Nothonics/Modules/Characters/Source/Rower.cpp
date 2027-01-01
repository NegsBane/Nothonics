#include <Nothonics/Characters/Rower.h>

#include <Nothonics/Animation/IK.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

using namespace animation;

namespace {

constexpr Vec3 kX{1, 0, 0}, kY{0, 1, 0}, kZ{0, 0, 1};
constexpr f32 kArm = 0.56f; // from the shoulder to the fist of an arm that is nearly straight

Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }
Vec3 unit(Vec3 v, Vec3 otherwise) { const f32 far = length(v); return far > 1e-4f ? v * (1.0f / far) : otherwise; }

} // namespace

void Rower::update(f32 dt) { m_holds = clamp(m_holds + (on ? dt : -dt) / 0.3f, 0.0f, 1.0f); }

void Rower::pose(const Skeleton& skeleton, Pose& pose, Span<Transform> model) const {
    pose = skeleton.restPose();
    Array<Transform>& joint = pose.joints;
    // Forward as far as the arms do not reach what they hold, and back when it comes to the chest
    const Vec3 hips = joint[kHips].translation;
    const f32 ahead = hips.z - 0.5f * (grips.hands[0].z + grips.hands[1].z), twist = m_holds * grips.twist;
    f32 lean = m_holds * clamp((ahead - 0.45f * built.arms()) * 1.25f, -0.32f, 0.62f);
    const auto bent = [&] {
        joint[kHips].rotation = about(kX, -0.25f * lean);
        joint[kSpine].rotation = about(kY, 0.4f * twist) * about(kX, -0.04f - 0.4f * lean), joint[kChest].rotation = about(kY, 0.6f * twist) * about(kX, -0.35f * lean);
        joint[kNeck].rotation = about(kY, -0.5f * twist) * about(kX, 0.4f * lean), joint[kHead].rotation = about(kY, -0.5f * twist) * about(kX, 0.05f + 0.4f * lean);
    };
    const f32 arm = kArm * built.arms();
    // Farther, while one of them is still out of reach
    for (u32 round = 0; round < 5; ++round) {
        bent(), localToModel(skeleton, joint.span(), model);
        f32 far = 0.0f;
        for (u32 i = 0; i < 2; ++i) far = max(far, length(grips.hands[i] - model[i ? kShoulderR : kShoulderL].translation) - arm);
        if (far * m_holds < 0.002f) break;
        lean = min(lean + 1.6f * far * m_holds, 0.75f);
    }
    bent();
    for (u32 side = 0; side < 2; ++side) { // the hands in the lap
        const f32 out = side ? 1.0f : -1.0f;
        joint[side ? kShoulderR : kShoulderL].rotation = about(kZ, out * 0.12f) * about(kX, 0.42f), joint[side ? kElbowR : kElbowL].rotation = about(kZ, -out * 0.35f) * about(kX, 0.95f);
        joint[side ? kThighR : kThighL].rotation = about(kX, 1.35f), joint[side ? kKneeR : kKneeL].rotation = about(kX, -1.1f);
    }
    localToModel(skeleton, joint.span(), model);
    holdOn(skeleton, pose, model);
}

void Rower::holdOn(const Skeleton& skeleton, Pose& pose, Span<Transform> model) const {
    for (u32 i = 0; i < 2; ++i) {
        const f32 side = i ? 1.0f : -1.0f;
        const u32 ankle = i ? kAnkleR : kAnkleL;
        const Vec3 to = grips.feet + Vec3{side * 0.13f, built.ankle, 0}, hip = model[ankle - 2].translation;
        const Quat turned = about(kY, -0.15f * side);
        applyTwoBone(skeleton, pose, model, ankle, to, (hip + to) * 0.5f + Vec3{side * 0.12f, 0.6f, -0.1f}, 1.0f, &turned);
    }
    if (m_holds <= 0.0f) return;
    const f32 weight = m_holds * m_holds * (3.0f - 2.0f * m_holds);
    for (u32 i = 0; i < 2; ++i) {
        const f32 side = i ? 1.0f : -1.0f;
        const u32 wrist = i ? kWristR : kWristL, elbow = wrist - 1, shoulder = wrist - 2;
        const Vec3 root = model[shoulder].translation, bar = unit(grips.along[i], kX);
        Vec3 fist = grips.hands[i];
        if (const Vec3 reach = fist - root; length(reach) > kArm * built.arms() + 0.06f) fist = root + reach * ((kArm * built.arms() + 0.06f) / length(reach));
        // The fingers go on where the forearm points, around what they hold
        const Vec3 along = unit(fist - (root - kY * 0.26f + kX * (side * 0.14f)), -kZ);
        const Vec3 y = -unit(along - bar * dot(along, bar), -kZ);
        const Quat turned = Quat::fromMat3(Mat3::fromColumns(cross(y, bar), y, bar));
        applyTwoBone(skeleton, pose, model, wrist, fist - turned.rotate(built.grip()), root + kX * (side * 0.4f) - kY * 0.55f + kZ * 0.25f, weight, &turned);
        // Half of the wrist's turn happens in the forearm, as in real ones
        const Quat bone = model[elbow].rotation, hand = model[wrist].rotation, local = conjugate(bone) * hand;
        const Quat rolled = bone * about(kY, wrapAngle(2.0f * atan2(local.y, local.w)) * 0.5f);
        pose.joints[elbow].rotation = conjugate(model[shoulder].rotation) * rolled, pose.joints[wrist].rotation = conjugate(rolled) * hand;
        model[elbow].rotation = rolled;
    }
}

} // namespace nt::characters
