#include <Nothonics/Characters/Cape.h>
#include <Nothonics/Characters/LimpBody.h>

#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::characters;

namespace {

// Somebody with a tail and long hair
struct Tailed {
    animation::Skeleton skeleton = makeHumanSkeleton();
    Array<SwayChain> chains;
    animation::Pose pose;
    Array<Transform> model;
    Array<physics::RoundedCone> limbs;
    Sway sway;

    explicit Tailed(f32 radius = 0.03f) {
        SwayChain tail{skeleton.jointCount(), 8, 0.35f, 0.3f, 0.0f, 0.5f, 0.4f, radius};
        for (u32 i = 0; i < 8; ++i) skeleton.addJoint(Name(String::format("tail%u", i).view()), i ? static_cast<i32>(skeleton.jointCount()) - 1 : static_cast<i32>(kHips), Transform::fromTranslation(i ? Vec3{0, -0.06f, 0.08f} : Vec3{0, 0.0f, 0.12f}));
        SwayChain hair{skeleton.jointCount(), 4, 0.1f, 0.3f, 0.6f, 0.6f, 0.0f, radius * 0.5f};
        for (u32 i = 0; i < 4; ++i) skeleton.addJoint(Name(String::format("hair%u", i).view()), i ? static_cast<i32>(skeleton.jointCount()) - 1 : static_cast<i32>(kHead), Transform::fromTranslation(i ? Vec3{0, -0.09f, 0.01f} : Vec3{0, 0.1f, 0.11f}));
        chains.pushAll(tail, hair);
        still();
        limbsOf({}, model.span(), limbs);
        sway.setup(skeleton, chains.span(), limbs.span());
    }
    void still() {
        pose = skeleton.restPose();
        model.resize(skeleton.jointCount());
        animation::localToModel(skeleton, pose.joints.span(), model.span());
    }
    void step(f32 dt, const Transform& place, Vec3 wind = {}) {
        still();
        limbsOf({}, model.span(), limbs);
        sway.update(dt, skeleton, {place, wind, limbs.span()}, pose.joints.span(), model.span());
    }
    Vec3 tip(u32 chain) const {
        const u32 last = chains[chain].first + chains[chain].count - 1;
        return model[last].transformPoint(skeleton.rest[last].translation);
    }
};

} // namespace

NT_TEST(Sway, KeepsItsLengthAndItsShape) {
    static constexpr f32 kFrames[] = {1.0f / 144.0f, 1.0f / 60.0f, 1.0f / 20.0f};
    for (const f32 dt : kFrames) {
        Tailed one;
        Vec3 at{};
        f32 yaw = 0.0f, stretched = 0.0f, inside = 0.0f, farthest = 0.0f, lowest = 1.0f;
        const Vec3 calm = one.tip(0);
        for (f32 time = 0.0f; time < 12.0f; time += dt) {
            // Runs, turns sharply, stands still, and is suddenly somewhere else
            const f32 speed = time > 2.0f && time < 8.0f ? 5.0f : 0.0f;
            yaw = wrapAngle(yaw + (time > 4.0f && time < 7.0f ? 7.0f * (sin(time * 5.0f) > 0.0f ? 1.0f : -1.0f) : 0.0f) * dt);
            at += Quat::fromAxisAngle({0, 1, 0}, yaw).rotate({0, 0, -speed * dt});
            if (abs(time - 9.0f) < dt * 0.6f) at += Vec3{300.0f, 20.0f, -80.0f};
            one.step(dt, Transform{at, Quat::fromAxisAngle({0, 1, 0}, yaw), Vec3{1.0f}});
            for (u32 j = kJointCount; j < one.skeleton.jointCount(); ++j) {
                const Vec3 p = one.model[j].translation;
                NT_REQUIRE(isFinite(p.x) && isFinite(p.y) && isFinite(p.z));
                const u32 parent = static_cast<u32>(one.skeleton.parents[j]);
                stretched = max(stretched, abs(length(p - one.model[parent].translation) - length(one.skeleton.rest[j].translation)));
                lowest = min(lowest, p.y);
                if (parent < kJointCount) continue;
                // Not in the legs, which the tail does not begin in
                for (u32 side = 0; side < 2; ++side) {
                    const Vec3 a = one.model[side ? kKneeR : kKneeL].translation, b = one.model[side ? kAnkleR : kAnkleL].translation;
                    const f32 t = saturate(dot(p - a, b - a) / lengthSquared(b - a));
                    inside = max(inside, 0.05f - length(p - lerp(a, b, t)));
                }
            }
            farthest = max(farthest, length(one.tip(0) - calm));
            if (time > 11.5f) NT_EXPECT(length(one.tip(0) - calm) < 0.35f); // back to its shape, but for the wagging
        }
        NT_LOG_INFO("Sway", "%.0f frames a second: stretched by %.4f, the tip went %.2f m, %.3f m into a leg", 1.0 / static_cast<f64>(dt), stretched, farthest, max(inside, 0.0f));
        NT_EXPECT(stretched < 1e-3f && inside < 0.01f && farthest > 0.1f && farthest < 1.5f && lowest > 0.0f);
    }
}

// Whoever moves evenly is as calm as somebody who stands: nothing hangs ahead of them
NT_TEST(Sway, DoesNotRunAhead) {
    Tailed one(0.0f);
    for (SwayChain& chain : one.chains) chain.wind = chain.wag = chain.gravity = 0.0f, chain.stiffness = 0.9f, chain.damping = 0.8f;
    one.sway.setup(one.skeleton, one.chains.span());
    const Vec3 tail = one.tip(0), hair = one.tip(1);
    for (u32 i = 0; i < 400; ++i) one.step(1.0f / 60.0f, Transform::fromTranslation({0, 0, -5.0f * static_cast<f32>(i) / 60.0f}));
    NT_LOG_INFO("Sway", "evenly: the tail is off by %.4f m, the hair by %.4f m", length(one.tip(0) - tail), length(one.tip(1) - hair));
    NT_EXPECT(length(one.tip(0) - tail) < 0.01f && length(one.tip(1) - hair) < 0.01f);
}

NT_TEST(Sway, FollowsWindAndGravityAndWagsByItself) {
    Tailed calm(0.0f), windy(0.0f);
    f32 least = 10.0f, most = -10.0f;
    for (u32 i = 0; i < 600; ++i) {
        calm.step(1.0f / 60.0f, Transform{}), windy.step(1.0f / 60.0f, Transform{}, {8.0f, 0, 0});
        if (i > 120) least = min(least, calm.tip(0).x), most = max(most, calm.tip(0).x);
    }
    NT_EXPECT(most - least > 0.1f && most - least < 0.7f);
    NT_EXPECT(windy.tip(1).x > calm.tip(1).x + 0.05f);
    // Of forty people in a town
    const Stopwatch watch;
    for (u32 i = 0; i < 4000; ++i) windy.step(1.0f / 60.0f, Transform{});
    NT_LOG_INFO("Sway", "Two chains with 12 joints take %.4f ms a frame", watch.elapsed().milliseconds() / 4000.0);
}

// A kit is dressed anew while somebody wears it: a slider is dragged
NT_TEST(Sway, SomebodyBecomesAnotherWithoutAJump) {
    runtime::Engine engine;
    NT_REQUIRE(engine.initialize(nullptr));
    {
        engine.world().create(runtime::LocalTransform{Transform::fromTranslation({0, -0.5f, 0})}, runtime::Collider{physics::Shape::makeBox({50, 0.5f, 50}), {}, {}, false});
        PersonKit kit;
        kit.make(engine, {});
        kit.size = 1.0f;
        Person person;
        person.create(engine, kit, {1, 0, 2}, 0.3f, kit.size);
        for (u32 i = 0; i < 30; ++i) engine.update(1.0 / 60.0);
        for (u32 change = 0; change < 60; ++change) {
            const f32 share = static_cast<f32>(change + 1) / 60.0f;
            const Vec3 feet = person.feet();
            Proportions built;
            built.thigh = 1.0f - 0.3f * share, built.shin = 1.0f - 0.35f * share, built.shoulders = 1.0f + 0.5f * share, built.upperArm = 1.0f - 0.2f * share, built.foot = 1.0f + 0.3f * share;
            kit.built = built, kit.skeleton = makeHumanSkeleton(built), kit.size = 1.0f - 0.3f * share;
            kit.chains.clear();
            if (change % 20 >= 10) { // a tail comes and goes
                SwayChain tail{kit.skeleton.jointCount(), 3};
                for (u32 i = 0; i < 3; ++i) kit.skeleton.addJoint(Name(String::format("tail%u", i).view()), i ? static_cast<i32>(kit.skeleton.jointCount()) - 1 : static_cast<i32>(kHips), Transform::fromTranslation({0, -0.05f, 0.1f}));
                kit.chains.push(tail);
            }
            ++kit.revision;
            for (u32 i = 0; i < 3; ++i) engine.update(1.0 / 60.0);
            NT_EXPECT(person.joints().size() == kit.skeleton.jointCount() && abs(person.size() - kit.size) < 1e-5f);
            NT_EXPECT(length(person.feet() - feet) < 0.02f && person.grounded());
            // One foot stands, while the other may just step to where it belongs now
            const f32 ankle = min(person.joints()[kAnkleL].translation.y, person.joints()[kAnkleR].translation.y);
            NT_EXPECT(abs(ankle - lengthsOf(kit.skeleton).ankle) < 0.02f);
            NT_EXPECT(abs(engine.world().get<runtime::LocalTransform>(person.body)->value.scale.x - kit.size) < 1e-5f);
        }
        person.destroy();
    }
    engine.shutdown();
}

// Small and broad ones, and those with the legs of an animal, fall as others do
NT_TEST(LimpBody, AnyBodyFallsAndHoldsTogether) {
    runtime::Engine engine;
    NT_REQUIRE(engine.initialize(nullptr));
    {
        engine.world().create(runtime::LocalTransform{Transform::fromTranslation({0, -0.5f, 0})}, runtime::Collider{physics::Shape::makeBox({50, 0.5f, 50}), {}, {}, false});
        for (u32 kind = 0; kind < 4; ++kind) {
            PersonKit kit;
            Proportions built;
            if (kind % 2) built.thigh = 0.6f, built.shin = 0.5f, built.shoulders = built.hips = 1.5f, built.chest = built.waist = built.arm = built.leg = 1.6f, built.head = 1.4f;
            if (kind > 1) built.animal = 1.0f;
            kit.built = built, kit.skeleton = makeHumanSkeleton(built), kit.size = kind % 2 ? 0.6f : 1.1f;
            Array<u32> joints;
            makeHumanBones(kit.skeleton, kit.bones, kit.restBones, joints, built);
            kit.binding.setup(kit.skeleton, joints.span(), kit.restBones.span());
            LimpBody body;
            body.create(engine, kit, {0, 0.5f, 0}, {}, {0.5f, 0, 1.0f});
            f32 apart = 0.0f, moves = 0.0f;
            Vec3 before{};
            for (u32 i = 0; i < 300; ++i) {
                body.step(), engine.update(1.0 / 60.0);
                if (i < 120) continue;
                moves = max(moves, i > 270 ? length(body.place() - before) * 60.0f : 0.0f), before = body.place();
                // The bones stay as far from each other as they are long
                const physics::Pose thigh = body.ragdoll().bonePose(7), shin = body.ragdoll().bonePose(8);
                apart = max(apart, abs(length(thigh.position - shin.position) - lengthsOf(kit.skeleton).thigh * kit.size));
            }
            NT_LOG_INFO("LimpBody", "kind %u lies with the hips at %.2f m, joints %.3f m apart", kind, body.place().y, apart);
            NT_EXPECT(body.place().y > 0.01f && body.place().y < 0.45f && apart < 0.06f);
            NT_EXPECT(moves < 1.5f);
            body.destroy();
        }
    }
    engine.shutdown();
}

// A skirt: twelve chains around the legs
NT_TEST(Sway, ASkirtLiesOnTheLegs) {
    PersonKit kit;
    kit.skeleton = makeHumanSkeleton();
    for (u32 c = 0; c < 12; ++c) {
        const f32 way = static_cast<f32>(c) / 12.0f * kTwoPi;
        const u32 first = kit.skeleton.jointCount();
        for (u32 i = 0; i < 4; ++i) {
            const auto at = [&](u32 row) { const f32 out = 0.17f + 0.03f * static_cast<f32>(row); return Vec3{sin(way) * out, -0.03f - 0.22f * static_cast<f32>(row), -cos(way) * out}; };
            kit.skeleton.addJoint(Name(String::format("skirt%u_%u", c, i).view()), i ? static_cast<i32>(first + i - 1) : static_cast<i32>(kHips), Transform::fromTranslation(i ? at(i) - at(i - 1) : at(0)));
        }
        kit.chains.push(SwayChain{.first = first, .count = 4, .stiffness = 0.1f, .damping = 0.34f, .gravity = 1.0f, .wind = 0.7f, .radius = 0.04f, .around = true});
    }
    Array<Transform> model;
    model.resize(kit.skeleton.jointCount());
    Array<physics::RoundedCone> limbs;
    animation::localToModel(kit.skeleton, kit.skeleton.rest.span(), model.span());
    limbsOf(kit.look, model.span(), limbs);
    Sway sway;
    sway.setup(kit.skeleton, kit.chains.span(), limbs.span(), legsAmong(kit.look));
    for (u32 pose = 0; pose < 3; ++pose) { // standing, a knee ahead, sitting
        animation::Pose now = kit.skeleton.restPose();
        if (pose > 0) now.joints[kThighL].rotation = Quat::fromAxisAngle({1, 0, 0}, 1.35f), now.joints[kKneeL].rotation = Quat::fromAxisAngle({1, 0, 0}, -1.3f);
        if (pose > 1) now.joints[kThighR].rotation = Quat::fromAxisAngle({1, 0, 0}, 1.35f), now.joints[kKneeR].rotation = Quat::fromAxisAngle({1, 0, 0}, -1.3f);
        for (u32 i = 0; i < 180; ++i) {
            animation::localToModel(kit.skeleton, now.joints.span(), model.span());
            limbsOf(kit.look, model.span(), limbs);
            sway.update(1.0f / 60.0f, kit.skeleton, {Transform{}, {}, limbs.span(), false}, now.joints.span(), model.span());
        }
        // The column before the left leg hangs down, and lies on the thigh when that is raised
        const Vec3 second = model[kit.chains[11].first + 1].translation, third = model[kit.chains[11].first + 2].translation;
        if (pose == 0) NT_EXPECT(second.y < 0.75f && third.y < 0.55f && second.z < -0.12f);
        else NT_EXPECT(second.y > 0.95f && second.z < -0.2f && third.z < model[kKneeL].translation.z);
    }
}
