#include <Nothonics/Characters/Humanoid.h>

#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::characters;

namespace {
constexpr f32 kDt = 1.0f / 60.0f;
}

// Runs and turns sharply every now and then, as players do.
NT_TEST(Gait, NoLegSwingsAroundInATurn) {
    const animation::Skeleton skeleton = makeHumanSkeleton();
    animation::Pose pose;
    Transform model[kJointCount];
    f32 worst = 0.0f, widest = 0.0f;
    for (u32 run = 0; run < 40; ++run) {
        Pcg32 random(run);
        Gait gait;
        gait.reset({}, 0.0f);
        Vec3 at{}, velocity{}, wanted{}, before[2];
        f32 yaw = 0.0f;
        for (u32 i = 0; i < 600; ++i) {
            if (i % 40 == 0) {
                const f32 way = random.nextFloat() * kTwoPi;
                wanted = Vec3{sin(way), 0, cos(way)} * (random.nextFloat() < 0.3f ? 3.0f : 5.6f);
            }
            const Vec3 off = wanted - velocity;
            velocity += off * min(1.0f, 22.0f * kDt / max(length(off), 1e-3f));
            const f32 turn = wrapAngle(atan2(-wanted.x, -wanted.z) - yaw);
            yaw = wrapAngle(yaw + clamp(turn * min(1.0f, kDt * 14.0f), -12.0f * kDt, 12.0f * kDt));
            at += velocity * kDt;
            gait.update(kDt, at, yaw, velocity, [](Vec3) { return 0.0f; });
            gait.pose(skeleton, pose, model);
            for (u32 side = 0; side < 2; ++side) {
                // The way the knee points, from the line between hip and ankle
                const Vec3 hip = model[side ? kThighR : kThighL].translation, knee = model[side ? kKneeR : kKneeL].translation, ankle = model[side ? kAnkleR : kAnkleL].translation;
                const Vec3 line = normalize(ankle - hip), out = knee - hip - line * dot(knee - hip, line);
                if (length(out) > 0.06f) widest = max(widest, abs(atan2(out.x, -out.z)) * (out.z > 0.0f || abs(out.x) > abs(out.z) ? 1.0f : 0.0f));
                const f32 moved = i > 0 ? length(knee - before[side]) : 0.0f;
                worst = max(worst, moved);
                before[side] = knee;
            }
        }
    }
    NT_LOG_INFO("Gait", "A knee moves at most %.3f m in a frame and points %.2f to the side", worst, widest);
    NT_EXPECT(worst < 0.33f);
    NT_EXPECT(widest < 1.3f); // never backwards
}
