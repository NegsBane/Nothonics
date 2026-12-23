#include <Nothonics/Characters/Moves.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

using namespace animation;

namespace {
Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }
constexpr Vec3 kX{1, 0, 0}, kY{0, 1, 0}, kZ{0, 0, 1};
} // namespace

void Moves::make(const Skeleton& skeleton) {
    bakeGait(skeleton, {}, stand);
    bakeGait(skeleton, {0, 0, -kWalk}, walk);
    bakeGait(skeleton, {0, 0, -kRun}, run);
    bakeGait(skeleton, {0, 0, kAside}, back);
    bakeGait(skeleton, {-kAside, 0, 0}, left);
    bakeGait(skeleton, {kAside, 0, 0}, right);

    // By hand: a pose at each of some times, everything else as when standing
    const Pose still = [&] {
        Pose pose;
        stand.sample(0.0f, skeleton, pose);
        return pose;
    }();
    const auto begin = [&](KeyframeClip& clip) {
        clip.joints.clear();
        clip.joints.resize(kJointCount);
        clip.loops = false;
        for (u32 i = 0; i < kJointCount; ++i) clip.joints[i].rotation.key(0.0f, still.joints[i].rotation);
        clip.joints[kHips].translation.key(0.0f, still.joints[kHips].translation);
    };
    const auto end = [&](KeyframeClip& clip, f32 time) {
        for (u32 i = 0; i < kJointCount; ++i) clip.joints[i].rotation.key(time, still.joints[i].rotation);
        clip.joints[kHips].translation.key(time, still.joints[kHips].translation);
        clip.updateDuration();
    };
    // Crouch, up, and down again
    begin(jump);
    constexpr f32 times[] = {0.16f, 0.3f, 0.52f, 0.74f, 0.84f};
    constexpr f32 height[] = {-0.2f, 0.06f, 0.5f, 0.04f, -0.22f}, knee[] = {1.05f, 0.05f, 0.95f, 0.2f, 1.1f}, thigh[] = {0.75f, 0.02f, 0.65f, 0.12f, 0.8f}, arm[] = {-0.8f, 2.2f, 1.6f, 0.6f, 0.2f}, lean[] = {-0.35f, 0.03f, -0.1f, 0.0f, -0.35f};
    for (u32 i = 0; i < 5; ++i) {
        jump.joints[kHips].translation.key(times[i], still.joints[kHips].translation + Vec3{0, height[i], 0});
        jump.joints[kSpine].rotation.key(times[i], about(kX, lean[i]));
        for (u32 side = 0; side < 2; ++side) {
            const f32 m = side ? 1.0f : -1.0f;
            jump.joints[side ? kThighR : kThighL].rotation.key(times[i], about(kX, thigh[i]));
            jump.joints[side ? kKneeR : kKneeL].rotation.key(times[i], about(kX, -knee[i]));
            jump.joints[side ? kAnkleR : kAnkleL].rotation.key(times[i], about(kX, i == 1 || i == 2 || i == 3 ? -0.6f : knee[i] - thigh[i]));
            jump.joints[side ? kShoulderR : kShoulderL].rotation.key(times[i], about(kZ, m * 0.25f) * about(kX, arm[i]));
            jump.joints[side ? kElbowR : kElbowL].rotation.key(times[i], about(kX, 0.5f));
        }
    }
    end(jump, 1.15f);
    begin(wave);
    for (u32 i = 0; i < 7; ++i) {
        const f32 t = 0.35f + 0.22f * static_cast<f32>(i), out = i % 2 ? 0.42f : -0.3f;
        wave.joints[kShoulderR].rotation.key(t, about(kZ, 1.75f) * about(kY, 0.5f));
        wave.joints[kElbowR].rotation.key(t, about(kZ, 1.05f + out));
        wave.joints[kWristR].rotation.key(t, about(kZ, out * 0.5f));
        wave.joints[kHead].rotation.key(t, about(kZ, -0.12f) * about(kY, -0.1f));
        wave.joints[kChest].rotation.key(t, about(kZ, 0.05f));
    }
    end(wave, 2.1f);
    begin(bow);
    for (u32 i = 0; i < 2; ++i) {
        const f32 t = i ? 1.25f : 0.6f;
        bow.joints[kHips].rotation.key(t, about(kX, -0.35f));
        bow.joints[kSpine].rotation.key(t, about(kX, -0.45f));
        bow.joints[kChest].rotation.key(t, about(kX, -0.3f));
        bow.joints[kHead].rotation.key(t, about(kX, -0.25f));
        bow.joints[kThighL].rotation.key(t, still.joints[kThighL].rotation * about(kX, 0.35f));
        bow.joints[kThighR].rotation.key(t, still.joints[kThighR].rotation * about(kX, 0.35f));
        bow.joints[kShoulderR].rotation.key(t, about(kX, 0.55f) * about(kY, 0.7f));
        bow.joints[kElbowR].rotation.key(t, about(kX, 1.5f));
        bow.joints[kShoulderL].rotation.key(t, about(kZ, -0.5f) * about(kX, -0.4f));
    }
    end(bow, 1.9f);
}

} // namespace nt::characters
