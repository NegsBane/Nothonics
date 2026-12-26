#include <Nothonics/Animation/Skeleton.h>
#include <Nothonics/Characters/Leader.h>
#include <Nothonics/Characters/Motions.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::characters;

#if defined(NT_PACK_FOLDER) // there are no files on the Web

namespace {
bool motions(MotionSet& set) {
    Array<u8> file;
    return platform::readFile(NT_PACK_FOLDER "/Motions/Human.motions", file) == platform::FileError::None && set.load(file.span());
}
} // namespace

NT_TEST(Motions, TheFileHasWalksInAllDirections) {
    MotionSet set;
    NT_REQUIRE(motions(set));
    NT_EXPECT(set.count() > 80);
    static constexpr const char* const kWalks[] = {"Walk_Fwd", "Walk_Back", "Walk_Left", "Walk_Right", "Run_Fwd", "Run_Back", "Run_Left", "Run_Right", "Jog_Fwd", "Dash_Fwd", "Crouch_Fwd_Loop"};
    for (const char* const name : kWalks) {
        const u32 clip = set.find(name);
        NT_REQUIRE(clip != MotionSet::kNone);
        NT_EXPECT(set.clip(clip).loops && length(set.clip(clip).speed) > 0.4f && set.seconds(clip) > 0.4f && set.seconds(clip) < 2.5f);
        // Each begins as the left foot comes down, and both feet stand at some time
        u32 seen = 0, early = 0;
        for (f32 t = 0.0f; t < set.seconds(clip); t += 1.0f / 30.0f) seen |= set.stands(clip, t), early |= t < 0.25f * set.seconds(clip) ? set.stands(clip, t) : 0u;
        if ((seen >> 2) != 3 || !(early & 4)) NT_LOG_ERROR("Motions", "%s: feet %u, early %u", name, seen, early);
        NT_EXPECT((seen >> 2) == 3 && (early & 4));
    }
    NT_EXPECT(set.clip(set.find("Walk_Fwd")).speed.y > 0.5f && set.clip(set.find("Walk_Back")).speed.y < -0.4f);
    NT_EXPECT(set.clip(set.find("Walk_Right")).speed.x > 0.4f && set.clip(set.find("Walk_Left")).speed.x < -0.4f);
    static constexpr const char* const kOthers[] = {"Idle_Loop", "Roll", "Jump_Loop", "Jump_Land", "Hit_Chest", "Hit_Head", "Hit_Knockback", "Crouch_Idle_Loop"};
    for (const char* const name : kOthers) NT_EXPECT(set.find(name) != MotionSet::kNone);
}

// Whoever walks at any pace and in any direction stands upright, and a foot that stands does not slide
NT_TEST(Motions, FeetThatStandDoNotSlide) {
    MotionSet set;
    NT_REQUIRE(motions(set));
    const animation::Skeleton skeleton = makeHumanSkeleton();
    animation::Pose pose;
    Transform model[kJointCount];
    constexpr f32 kDt = 1.0f / 60.0f;
    static constexpr Vec3 kWays[] = {{0, 0, -0.8f}, {0, 0, -2.35f}, {0, 0, -4.6f}, {0, 0, -6.4f}, {0, 0, 1.9f}, {1.35f, 0, 0}, {-2.35f, 0, 0}, {1.2f, 0, -1.2f}, {-1.0f, 0, 1.0f}, {1.6f, 0, -3.0f}};
    for (const Vec3 way : kWays) {
        Walker walker;
        walker.use(set);
        NT_REQUIRE(walker.ready());
        Vec3 at{};
        walker.reset(at, 0.0f);
        f32 slid = 0.0f, stood = 0.0f, lowest = 9.0f, highest = 0.0f, lean = 0.0f, low = 9.0f;
        Vec3 before[2]{};
        bool was[2]{};
        for (u32 i = 0; i < 600; ++i) {
            at += way * kDt;
            walker.update(kDt, at, 0.0f, way, [](Vec3) { return 0.0f; });
            walker.pose(skeleton, pose, model);
            if (i < 120) continue; // until it has its pace
            for (u32 side = 0; side < 2; ++side) {
                const Vec3 ankle = at + model[side ? kAnkleR : kAnkleL].translation;
                const bool stands = ankle.y < kAnkleHeight + 0.012f;
                if (stands && was[side]) slid += length(Vec3{ankle.x - before[side].x, 0, ankle.z - before[side].z}), stood += kDt;
                before[side] = ankle, was[side] = stands;
                low = min(low, ankle.y);
            }
            lowest = min(lowest, model[kHips].translation.y), highest = max(highest, model[kHips].translation.y);
            lean = max(lean, acos(clamp(model[kChest].rotation.rotate({0, 1, 0}).y, -1.0f, 1.0f)));
        }
        NT_LOG_INFO("Motions", "%.2f, %.2f m/s: slides %.3f m in each second that a foot stands (%.1f s), hips %.2f to %.2f m, ankles from %.3f m, leans up to %.2f, %u steps", way.x, -way.z, slid / max(stood, 0.01f), stood, lowest, highest, low, lean, walker.steps());
        // Straight on nothing slides; between two ways a foot gives a little as it is set down and taken up
        NT_EXPECT(stood > 0.5f && slid / max(stood, 0.01f) < (way.x != 0.0f && way.z != 0.0f ? 0.25f : 0.12f));
        NT_EXPECT(lowest > 0.7f && highest < 1.1f && lean < 0.7f && low > kAnkleHeight - 0.03f);
        NT_EXPECT(walker.steps() > 6);
    }
}

// A moment of a clip that is held over the standing, as a blow does: the hips go down into the step and come up again, no
// foot leaves the ground far or goes into it, and a jump in the time is not a jump of the body
NT_TEST(Motions, AHeldBlowIsAStepAndBack) {
    MotionSet set;
    NT_REQUIRE(motions(set));
    const u32 clip = set.find("Sword_Attack");
    NT_REQUIRE(clip != MotionSet::kNone);
    const animation::Skeleton skeleton = makeHumanSkeleton();
    animation::Pose pose;
    Transform model[kJointCount];
    constexpr f32 kDt = 1.0f / 60.0f;
    Walker walker;
    walker.use(set);
    Vec3 at{};
    walker.reset(at, 0.0f);
    const auto step = [&](Vec3 speed) {
        at += speed * kDt;
        walker.update(kDt, at, 0.0f, speed, [](Vec3) { return 0.0f; });
        walker.pose(skeleton, pose, model);
    };
    for (u32 i = 0; i < 60; ++i) step({});
    const f32 stands = model[kHips].translation.y;
    f32 lowest = stands, low = 9.0f, high = 0.0f, jerk = 0.0f, before = stands;
    for (u32 i = 0; i < 72; ++i) {
        const f32 time = static_cast<f32>(i) * kDt;
        // Half a meter forward as the blade sets out, and a jump back in the clip half way, as a second blow makes one
        walker.hold(clip, i < 40 ? time : time - 0.35f, min(time * 6.0f, 0.42f), 0.3f);
        step(time > 0.15f && time < 0.4f ? Vec3{0, 0, -2.0f} : Vec3{});
        const f32 hips = model[kHips].translation.y;
        lowest = min(lowest, hips), jerk = max(jerk, abs(hips - before)), before = hips;
        static constexpr u32 kAnkles[] = {kAnkleL, kAnkleR};
        for (const u32 ankle : kAnkles) low = min(low, model[ankle].translation.y), high = max(high, model[ankle].translation.y);
    }
    NT_LOG_INFO("Motions", "a held blow: hips from %.2f down to %.2f m, at most %.3f m a frame; ankles %.3f to %.3f m", static_cast<f64>(stands), static_cast<f64>(lowest), static_cast<f64>(jerk), static_cast<f64>(low), static_cast<f64>(high));
    NT_EXPECT(lowest < stands - 0.04f && lowest > stands - 0.22f);
    NT_EXPECT(low > kAnkleHeight - 0.03f && high < 0.4f);
    NT_EXPECT(jerk < 0.035f);
    for (u32 i = 0; i < 50; ++i) walker.hold(clip, 1.3f, 0.42f * exp(-static_cast<f32>(i) * 0.15f), 0.3f), step({});
    walker.hold(clip, 1.3f, 0.0f);
    for (u32 i = 0; i < 20; ++i) step({});
    NT_EXPECT_NEAR(model[kHips].translation.y, stands, 0.02f);
}

// People who move as recorded fight as the others do: three blows in a row land, with a step into each
NT_TEST(Motions, BlowsOfThoseWhoWalkAsRecordedLand) {
    struct Rules final : FrayRules {
        u32 hits = 0;
        f32 worth(const Strike&) override { return ++hits, 0.0f; }
        void falls(FrayMember&, const Strike&) override {}
    } rules;
    MotionSet set;
    NT_REQUIRE(motions(set));
    runtime::Engine engine;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr)));
    {
        engine.world().create(runtime::LocalTransform{Transform::fromTranslation({0, -0.5f, 0})}, runtime::Collider{physics::Shape::makeBox({40, 0.5f, 40}), {}, {}, false});
        PersonKit kit;
        kit.make(engine, {});
        kit.motions = &set;
        Fray fray;
        fray.create(engine, rules, 3);
        Leader leader;
        leader.create(engine, fray);
        Arms arms;
        arms.reach = 0.95f;
        Fighter hero, foe;
        hero.create(engine, kit, arms, {0, 0.05f, 0}, 0.0f);
        foe.create(engine, kit, arms, {0, 0.05f, -2.1f}, kPi);
        leader.lead(fray.add(hero, 0));
        fray.add(foe, 1);
        fray.frozen = true;
        f32 stands = 0.0f, lowest = 9.0f;
        const Vec3 from = hero.person.feet();
        for (u32 i = 0; i < 150; ++i) {
            if (i >= 30 && i % 15 == 0) leader.wish.attack = true;
            leader.update(1.0f / 60.0f), fray.update(1.0f / 60.0f);
            leader.step(1.0f / 60.0f), fray.step(1.0f / 60.0f);
            engine.update(1.0 / 60.0);
            fray.late();
            const f32 hips = hero.person.joints()[kHips].translation.y;
            if (i == 29) stands = hips;
            if (i >= 30) lowest = min(lowest, hips);
        }
        NT_EXPECT(hero.person.walks());
        NT_EXPECT(rules.hits >= 3);
        NT_EXPECT(hero.attacks() >= 3u);
        NT_EXPECT(lowest < stands - 0.05f && lowest > stands - 0.3f);
        NT_EXPECT(distance(hero.person.feet(), from) > 0.3f && distance(hero.person.feet(), foe.person.feet()) > 0.9f);
        hero.destroy(), foe.destroy();
        fray.clear();
    }
    engine.shutdown();
}

#endif
