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

// Elbows stay off the ribs of whoever walks or runs, on both sides alike, and hang as recorded when they stand
NT_TEST(Motions, ArmsAreHeldOffTheBody) {
    MotionSet set;
    NT_REQUIRE(motions(set));
    const animation::Skeleton skeleton = makeHumanSkeleton();
    animation::Pose pose;
    Transform model[kJointCount];
    const auto elbows = [&](f32 arms, f32 speed) { // how far they are apart, over two seconds
        Walker walker;
        walker.use(set);
        walker.settings.arms = arms;
        Vec3 at{};
        walker.reset(at, 0.0f);
        f32 apart = 0.0f;
        for (u32 i = 0; i < 240; ++i) {
            at.z -= speed / 60.0f;
            walker.update(1.0f / 60.0f, at, 0.0f, {0, 0, -speed}, [](Vec3) { return 0.0f; });
            walker.pose(skeleton, pose, model);
            if (i >= 120) apart += (model[kElbowR].translation.x - model[kElbowL].translation.x) / 120.0f;
        }
        return apart;
    };
    const f32 wide = Walker{}.settings.arms;
    NT_EXPECT_NEAR(elbows(wide, 0.0f), elbows(0.0f, 0.0f), 1e-3f);
    const f32 walk = elbows(wide, 1.2f) - elbows(0.0f, 1.2f), run = elbows(wide, 5.0f) - elbows(0.0f, 5.0f);
    NT_LOG_INFO("Motions", "elbows farther apart: %.3f m walking, %.3f m running", static_cast<f64>(walk), static_cast<f64>(run));
    NT_EXPECT(walk > 0.02f && run > walk && run < 0.25f);
}

// The forearms of whoever walks or runs lead inward from the elbows, so that the hands swing before the hips and not out beside
// them, but not into the thighs. The elbows stay where they were, and somebody who stands is as recorded
NT_TEST(Motions, ForearmsPointInward) {
    MotionSet set;
    NT_REQUIRE(motions(set));
    const animation::Skeleton skeleton = makeHumanSkeleton();
    animation::Pose pose;
    Transform model[kJointCount];
    struct Seen {
        f32 out = 0.0f, most = -9.0f;           // how far the forearm points outward, radians
        f32 elbow = 0.0f, near = 9.0f, wide = -9.0f; // of elbow and wrist beside the hip joint, m
        f32 step = 0.0f;                        // that the wrist moves in a frame, from the body
    };
    const auto walk = [&](f32 speed, f32 inward, u32 side) {
        Walker walker;
        walker.use(set);
        walker.settings.inward = inward;
        Vec3 at{}, before{};
        walker.reset(at, 0.0f);
        Seen seen;
        const f32 m = side ? 1.0f : -1.0f;
        for (u32 i = 0; i < 360; ++i) {
            const f32 pace = speed * saturate((static_cast<f32>(i) - 20.0f) / 40.0f); // from standing
            at.z -= pace / 60.0f;
            walker.update(1.0f / 60.0f, at, 0.0f, {0, 0, -pace}, [](Vec3) { return 0.0f; });
            walker.pose(skeleton, pose, model);
            const Vec3 e = model[side ? kElbowR : kElbowL].translation, w = model[side ? kWristR : kWristL].translation, h = model[side ? kThighR : kThighL].translation;
            if (i > 0) seen.step = max(seen.step, distance(w, before));
            before = w;
            if (i < 120) continue;
            const f32 out = asin(clamp(m * (w.x - e.x) / length(w - e), -1.0f, 1.0f)), off = m * (w.x - h.x);
            seen.out += out / 240.0f, seen.most = max(seen.most, out), seen.elbow += m * (e.x - h.x) / 240.0f, seen.near = min(seen.near, off), seen.wide = max(seen.wide, off);
        }
        return seen;
    };
    static constexpr f32 kSpeeds[] = {0.0f, 0.8f, 1.35f, 2.35f, 3.5f, 5.0f, 6.4f};
    for (const f32 speed : kSpeeds) {
        for (u32 side = 0; side < 2; ++side) {
            const Seen was = walk(speed, 0.0f, side), is = walk(speed, 1.0f, side);
            NT_LOG_INFO("Motions", "%.2f m/s, %s: forearm %.2f outward (at most %.2f), as recorded %.2f (%.2f); wrist %.3f to %.3f m beside the hip, elbow %.3f, moves %.3f m a frame", static_cast<f64>(speed), side ? "right" : "left", static_cast<f64>(is.out), static_cast<f64>(is.most), static_cast<f64>(was.out), static_cast<f64>(was.most), static_cast<f64>(is.near), static_cast<f64>(is.wide), static_cast<f64>(is.elbow), static_cast<f64>(is.step));
            NT_EXPECT_NEAR(is.elbow, was.elbow, 1e-3f);
            NT_EXPECT(is.step < was.step + 0.02f); // nothing jerks as they set out, nor on the way
            if (speed == 0.0f) {
                NT_EXPECT_NEAR(is.out, was.out, 1e-3f);
                continue;
            }
            NT_EXPECT(is.most < 0.0f && is.out < was.out - 0.05f && is.out > -0.5f);
            NT_EXPECT(is.wide < is.elbow + 0.01f);
            if (speed < 1.0f) NT_EXPECT(is.near > 0.1f); // arms that hang pass the thigh
        }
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

// In the water: whoever goes somewhere lies flat along the way, legs behind the body and beating in turn, quicker when
// they are faster; whoever stays treads it upright; and on the ground again they stand as before
NT_TEST(Motions, ASwimmerLiesFlatAndKicks) {
    MotionSet set;
    NT_REQUIRE(motions(set));
    const animation::Skeleton skeleton = makeHumanSkeleton();
    animation::Pose pose;
    Transform model[kJointCount];
    constexpr f32 kDt = 1.0f / 60.0f;
    Walker walker;
    walker.use(set);
    NT_REQUIRE(walker.swims());
    Vec3 at{};
    walker.reset(at, 0.0f);
    const auto step = [&](Vec3 speed, bool wet) {
        at += speed * kDt;
        walker.settings.swim = wet ? 1.0f : 0.0f;
        walker.update(kDt, at, 0.0f, speed, [](Vec3) { return 0.0f; }, !wet);
        walker.pose(skeleton, pose, model);
    };
    for (u32 i = 0; i < 60; ++i) step({}, false);
    const f32 stands = model[kHips].translation.y;
    // How often the legs change places in three seconds at a speed, after a second to get there
    const auto swim = [&](f32 speed, f32& upright, f32& behind, f32& apart) {
        u32 beats = 0;
        bool leftHigher = false;
        upright = behind = apart = 0.0f;
        for (u32 i = 0; i < 240; ++i) {
            step({0, 0, -speed}, true);
            if (i < 60) continue;
            const Vec3 spine = normalize(model[kChest].translation - model[kHips].translation);
            const Vec3 left = model[kAnkleL].translation - model[kHips].translation, right = model[kAnkleR].translation - model[kHips].translation;
            upright = max(upright, abs(spine.y)), behind += min(left.z, right.z) / 180.0f, apart = max(apart, abs(left.y - right.y));
            if (abs(left.y - right.y) > 0.03f && (left.y > right.y) != leftHigher) leftHigher = !leftHigher, ++beats;
        }
        return beats;
    };
    f32 upright, behind, apart, fastUpright, fastBehind, fastApart;
    const u32 slow = swim(1.0f, upright, behind, apart), fast = swim(2.6f, fastUpright, fastBehind, fastApart);
    NT_LOG_INFO("Motions", "a swimmer at 1 and 2.6 m/s: the back rises %.2f and %.2f of its length, ankles %.2f and %.2f m behind the hips, up to %.2f and %.2f m apart in height, %u and %u beats in 3 s", static_cast<f64>(upright), static_cast<f64>(fastUpright), static_cast<f64>(behind), static_cast<f64>(fastBehind), static_cast<f64>(apart), static_cast<f64>(fastApart), slow, fast);
    NT_EXPECT(walker.lies() > 0.95f);
    NT_EXPECT(upright < 0.4f && fastUpright < 0.4f);  // flat
    NT_EXPECT(behind > 0.55f && fastBehind > 0.55f); // legs in line with the body, not hanging
    NT_EXPECT(apart > 0.08f && fastApart > 0.08f);   // they beat
    NT_EXPECT(slow >= 6 && fast > slow + 3);         // as quick as they are fast
    NT_EXPECT(model[kHips].translation.y > stands + 0.2f); // up at the surface
    // Staying: upright, legs below
    for (u32 i = 0; i < 150; ++i) step({}, true);
    NT_EXPECT(walker.lies() < 0.05f);
    NT_EXPECT(normalize(model[kChest].translation - model[kHips].translation).y > 0.9f);
    NT_EXPECT(model[kAnkleL].translation.y < model[kHips].translation.y - 0.5f);
    for (u32 i = 0; i < 90; ++i) step({}, false);
    NT_EXPECT_NEAR(model[kHips].translation.y, stands, 0.03f);
    NT_EXPECT(model[kAnkleL].translation.y < kAnkleHeight + 0.03f);
}

// Work that was recorded: they turn to it, bend down to the ground for it, and stand as before when it is done. A clip
// that goes round is done as often as asked. Going somewhere ends it at once
NT_TEST(Motions, WorkIsDoneAndEndsWhenTheyGo) {
    struct Rules final : FrayRules {
        f32 worth(const Strike&) override { return 0.0f; }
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
        Fighter hero;
        hero.create(engine, kit, Arms{}, {0, 0.05f, 0}, 0.0f);
        leader.lead(fray.add(hero, 0));
        const auto run = [&](f32 seconds, FunctionRef<void()> each) {
            for (u32 i = 0; i < static_cast<u32>(seconds * 60.0f); ++i) {
                leader.update(1.0f / 60.0f), fray.update(1.0f / 60.0f);
                leader.step(1.0f / 60.0f), fray.step(1.0f / 60.0f);
                engine.update(1.0 / 60.0);
                fray.late();
                each();
            }
        };
        run(2.5f, [] {}); // until the arms hang, with nobody to fight
        NT_EXPECT(hero.person.walks() && !hero.works());
        const f32 stands = hero.person.joints()[kHead].translation.y;
        NT_EXPECT(!hero.work("No_Such_Clip", 0.0f));
        // Picking something up from the ground, turned to the left for it
        NT_REQUIRE(hero.work("Farm_Harvest", kHalfPi));
        f32 lowest = stands;
        run(1.3f, [&] { lowest = min(lowest, hero.person.joints()[kHead].translation.y); });
        NT_EXPECT(hero.works());
        NT_EXPECT(lowest < stands - 0.4f);
        NT_EXPECT_NEAR(hero.person.yaw, kHalfPi, 0.1f);
        run(set.seconds(set.find("Farm_Harvest")), [] {});
        NT_EXPECT(!hero.works());
        NT_EXPECT_NEAR(hero.person.joints()[kHead].translation.y, stands, 0.04f);
        // Felling: twice round, then it is over by itself
        const f32 round = set.seconds(set.find("TreeChopping_Loop"));
        NT_REQUIRE(hero.work("TreeChopping_Loop", kHalfPi, 2.0f));
        run(2.0f * round - 0.5f, [] {});
        NT_EXPECT(hero.works());
        run(1.0f, [] {});
        NT_EXPECT(!hero.works() && !hero.person.motion.acts());
        // Going somewhere ends it
        NT_REQUIRE(hero.work("Fixing_Kneeling", kHalfPi));
        run(1.0f, [] {});
        NT_EXPECT(hero.works());
        leader.wish.move = {0, 1};
        run(0.6f, [] {});
        NT_EXPECT(!hero.works() && !hero.person.motion.acts());
        NT_EXPECT(length(hero.person.velocity()) > 1.0f);
        hero.destroy();
        fray.clear();
    }
    engine.shutdown();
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
