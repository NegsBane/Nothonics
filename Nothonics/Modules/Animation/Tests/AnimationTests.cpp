#include <Nothonics/Animation/BlendSpace.h>
#include <Nothonics/Animation/IK.h>
#include <Nothonics/Animation/Import.h>
#include <Nothonics/Animation/RagdollBinding.h>
#include <Nothonics/Animation/Retarget.h>
#include <Nothonics/Animation/Skinning.h>
#include <Nothonics/Animation/SpriteAnimation.h>
#include <Nothonics/Animation/StateMachine.h>
#include <Nothonics/Animation/Tween.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Geometry/Formats.h>
#include <Nothonics/Math/MathReflection.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::animation;

namespace {

using Floats = const f32[]; // for loops over a few values
const Vec3 kX{1, 0, 0}, kY{0, 1, 0}, kZ{0, 0, 1};

Transform at(Vec3 p, Quat r = {}) { return Transform{p, r, {1, 1, 1}}; }

// Pelvis, two legs of two bones and feet, spine, neck, head and arms; facing -z, 1.7 m tall.
Skeleton makeHuman(f32 size = 1.0f) {
    Skeleton s;
    auto add = [&](const char* name, i32 parent, Vec3 offset) { return static_cast<i32>(s.addJoint(Name(name), parent, at(offset * size))); };
    const i32 root = add("Root", -1, {});
    const i32 hips = add("Hips", root, {0, 0.95f, 0});
    const i32 spine = add("Spine", hips, {0, 0.15f, 0});
    const i32 chest = add("Chest", spine, {0, 0.25f, 0});
    const i32 neck = add("Neck", chest, {0, 0.2f, 0});
    add("Head", neck, {0, 0.1f, 0});
    for (const f32 side : Floats{-1.0f, 1.0f}) {
        const bool left = side < 0.0f;
        const i32 arm = add(left ? "LeftArm" : "RightArm", chest, {0.2f * side, 0.12f, 0});
        const i32 fore = add(left ? "LeftForeArm" : "RightForeArm", arm, {0.28f * side, 0, 0});
        add(left ? "LeftHand" : "RightHand", fore, {0.25f * side, 0, 0});
        const i32 thigh = add(left ? "LeftUpLeg" : "RightUpLeg", hips, {0.1f * side, -0.05f, 0});
        const i32 shin = add(left ? "LeftLeg" : "RightLeg", thigh, {0, -0.42f, -0.02f});
        add(left ? "LeftFoot" : "RightFoot", shin, {0, -0.4f, 0.02f});
    }
    return s;
}
u32 joint(const Skeleton& s, const char* name) { return s.find(Name(name)); }

// Walks 1.2 m per second along -z; every joint moves.
KeyframeClip makeWalk(const Skeleton& s, f32 duration = 1.0f, f32 speed = 1.2f, f32 swing = 0.5f) {
    KeyframeClip clip;
    clip.name = String("walk");
    clip.joints.resize(s.jointCount());
    constexpr u32 kKeys = 25;
    for (u32 k = 0; k < kKeys; ++k) {
        const f32 phase = static_cast<f32>(k) / static_cast<f32>(kKeys - 1), t = phase * duration, a = phase * kTwoPi;
        clip.joints[0].translation.key(t, Vec3{0, 0, -speed * t});
        clip.joints[1].translation.key(t, s.rest[1].translation + Vec3{0, 0.03f * sin(2.0f * a), 0});
        auto turn = [&](const char* name, Vec3 axis, f32 angle) { clip.joints[joint(s, name)].rotation.key(t, Quat::fromAxisAngle(axis, angle)); };
        turn("Hips", kY, 0.1f * sin(a));
        turn("Spine", kY, -0.1f * sin(a));
        turn("Head", kX, 0.05f * cos(2.0f * a));
        turn("LeftUpLeg", kX, swing * sin(a));
        turn("RightUpLeg", kX, -swing * sin(a));
        turn("LeftLeg", kX, -swing * (1.0f + cos(a)) * 0.5f);
        turn("RightLeg", kX, -swing * (1.0f - cos(a)) * 0.5f);
        turn("LeftArm", kZ, 1.2f + 0.2f * sin(a));
        turn("RightArm", kZ, -1.2f - 0.2f * sin(a));
    }
    clip.updateDuration();
    clip.events.push(ClipEvent{0.25f * duration, Name("stepLeft"), 1.0f});
    clip.events.push(ClipEvent{0.75f * duration, Name("stepRight"), 2.0f});
    return clip;
}
Array<Transform> modelOf(const Skeleton& s, const Pose& pose) {
    Array<Transform> model;
    model.resize(s.jointCount());
    localToModel(s, pose.joints.span(), model.span());
    return model;
}
f32 angle(Quat a, Quat b) { return angleBetween(a, b); }

} // namespace

// --- Skeletons and clips ----------------------------------------------------------------------------------

NT_TEST(Skeleton, SpacesAndBinding) {
    const Skeleton s = makeHuman();
    NT_EXPECT_EQ(s.jointCount(), 18u);
    NT_EXPECT_EQ(s.find(Name("Nobody")), kNoJoint);
    NT_EXPECT(s.isBelow(joint(s, "Head"), joint(s, "Hips")));
    NT_EXPECT(!s.isBelow(joint(s, "LeftFoot"), joint(s, "Chest")));
    Pose pose;
    makeWalk(s).sample(0.3f, s, pose);
    Array<Transform> model = modelOf(s, pose);
    Array<Transform> back;
    back.resize(s.jointCount());
    modelToLocal(s, model.span(), back.span());
    for (u32 i = 0; i < s.jointCount(); ++i) {
        NT_EXPECT_NEAR(distance(back[i].translation, pose.joints[i].translation), 0.0f, 1e-5f);
        NT_EXPECT_NEAR(angle(back[i].rotation, pose.joints[i].rotation), 0.0f, 2e-3f);
    }
    // The rest pose does not deform.
    Array<Mat4> matrices;
    matrices.resize(s.jointCount());
    const Array<Transform> rest = modelOf(s, s.restPose());
    skinningMatrices(s, rest.span(), matrices.span());
    for (const Mat4& m : matrices) NT_EXPECT_NEAR(distance((m * Vec4{0.3f, 1, 0.2f, 1}).xyz(), Vec3{0.3f, 1, 0.2f}), 0.0f, 1e-5f);
    // Updating a part gives the same as doing it all again.
    const u32 thigh = joint(s, "LeftUpLeg");
    pose.joints[thigh].rotation = Quat::fromAxisAngle(kX, 1.0f);
    updateModel(s, pose.joints.span(), model.span(), thigh);
    const Array<Transform> all = modelOf(s, pose);
    for (u32 i = 0; i < s.jointCount(); ++i) NT_EXPECT_NEAR(distance(all[i].translation, model[i].translation), 0.0f, 1e-6f);
}

NT_TEST(Clip, TracksInterpolate) {
    Track<f32> f;
    f.key(1.0f, 10.0f);
    f.key(2.0f, 20.0f);
    f.key(4.0f, 0.0f);
    NT_EXPECT_NEAR(f.sample(0.0f), 10.0f, 1e-6f);
    NT_EXPECT_NEAR(f.sample(1.5f), 15.0f, 1e-5f);
    NT_EXPECT_NEAR(f.sample(3.0f), 10.0f, 1e-5f);
    NT_EXPECT_NEAR(f.sample(9.0f), 0.0f, 1e-6f);
    f.interpolation = Interpolation::Step;
    NT_EXPECT_NEAR(f.sample(1.999f), 10.0f, 1e-6f);
    NT_EXPECT_NEAR(f.sample(2.0f), 20.0f, 1e-6f);
    // A cubic track with the right tangents reproduces t^3 exactly.
    Track<f32> cubic;
    cubic.interpolation = Interpolation::Cubic;
    for (const f32 t : Floats{0.0f, 1.0f, 3.0f}) {
        cubic.times.push(t);
        cubic.values.pushAll(3.0f * t * t, t * t * t, 3.0f * t * t);
    }
    for (f32 t = 0.0f; t <= 3.0f; t += 0.21f) NT_EXPECT_NEAR(cubic.sample(t), t * t * t, 1e-4f);
    Track<Quat> q;
    q.key(0.0f, Quat{});
    q.key(1.0f, -Quat::fromAxisAngle(kY, 1.0f)); // the same rotation with the other sign
    NT_EXPECT_NEAR(angle(q.sample(0.5f), Quat::fromAxisAngle(kY, 0.5f)), 0.0f, 1e-3f);
}

NT_TEST(Clip, WrappingAndEvents) {
    const Skeleton s = makeHuman();
    KeyframeClip clip = makeWalk(s, 2.0f);
    NT_EXPECT_NEAR(clip.wrap(4.5f), 0.5f, 1e-5f);
    NT_EXPECT_NEAR(clip.wrap(-0.5f), 1.5f, 1e-5f);
    auto count = [&](f32 from, f32 to) {
        u32 n = 0;
        clip.eventsBetween(from, to, [&](const ClipEvent&) { ++n; });
        return n;
    };
    NT_EXPECT_EQ(count(0.0f, 0.4f), 0u);
    NT_EXPECT_EQ(count(0.4f, 0.5f), 1u);
    NT_EXPECT_EQ(count(0.5f, 0.6f), 0u); // reported once
    NT_EXPECT_EQ(count(1.4f, 2.6f), 2u); // around the end
    NT_EXPECT_EQ(count(2.6f, 1.4f), 2u); // backwards
    // Every small step together: each event once per pass.
    u32 total = 0;
    f32 time = 0.0f;
    for (u32 i = 0; i < 600; ++i, time += 1.0f / 60.0f) total += count(time, time + 1.0f / 60.0f);
    NT_EXPECT_EQ(total, 10u);
    clip.loops = false;
    NT_EXPECT_NEAR(clip.wrap(4.5f), 2.0f, 1e-6f);
    NT_EXPECT_EQ(count(1.9f, 4.0f), 0u);
}

NT_TEST(Clip, CompressionKeepsTheToleranceAndSavesMemory) {
    const Skeleton s = makeHuman();
    const KeyframeClip clip = makeWalk(s, 2.0f);
    // A long clip with fine keys, as capture gives them.
    KeyframeClip captured;
    captured.joints.resize(s.jointCount());
    Pose pose;
    for (u32 f = 0; f <= 120; ++f) {
        const f32 t = static_cast<f32>(f) / 60.0f;
        clip.sample(t, s, pose);
        for (u32 j = 0; j < s.jointCount(); ++j) {
            captured.joints[j].translation.key(t, pose.joints[j].translation);
            captured.joints[j].rotation.key(t, pose.joints[j].rotation);
            captured.joints[j].scale.key(t, pose.joints[j].scale);
        }
    }
    captured.updateDuration();
    for (const f32 tolerance : Floats{0.005f, 0.0005f}) {
        CompressedClip packed;
        CompressionSettings settings;
        settings.tolerance = tolerance;
        settings.sampleRate = 60.0f;
        packed.compress(captured, s, settings);
        NT_EXPECT_EQ(packed.frameCount(), 121u);
        NT_EXPECT(packed.measuredError() <= tolerance * 1.5f);
        NT_EXPECT(packed.sizeInBytes() * 10 < captured.sizeInBytes());
        NT_LOG_INFO("AnimationTests", "clip %u bytes, compressed %u (tolerance %.4f, error %.5f)", static_cast<u32>(captured.sizeInBytes()),
                    static_cast<u32>(packed.sizeInBytes()), static_cast<f64>(tolerance), static_cast<f64>(packed.measuredError()));
        Pose a, b;
        for (f32 t = 0.0f; t < 2.0f; t += 0.0371f) {
            captured.sample(t, s, a);
            packed.sample(t, s, b);
            const Array<Transform> x = modelOf(s, a), y = modelOf(s, b);
            for (u32 j = 0; j < s.jointCount(); ++j) NT_EXPECT(distance(x[j].translation, y[j].translation) <= tolerance * 1.5f);
        }
    }
    // Morph weights, a clip of one frame.
    KeyframeClip face;
    face.morphs.resize(2);
    face.morphs[0].key(0.0f, 0.0f);
    face.morphs[0].key(1.0f, 1.0f);
    face.updateDuration();
    CompressedClip packedFace;
    packedFace.compress(face, s, {}, 2);
    packedFace.sample(0.25f, s, pose);
    NT_EXPECT_NEAR(pose.morphs[0], 0.25f, 0.005f);
    NT_EXPECT_NEAR(pose.morphs[1], 0.0f, 1e-6f);
    KeyframeClip still;
    still.joints.resize(2);
    still.joints[1].rotation.key(0.0f, Quat::fromAxisAngle(kZ, 0.5f));
    packedFace.compress(still, s);
    packedFace.sample(0.0f, s, pose);
    NT_EXPECT_NEAR(angle(pose.joints[1].rotation, Quat::fromAxisAngle(kZ, 0.5f)), 0.0f, 2e-3f);
}

NT_TEST(Clip, RootMotion) {
    const Skeleton s = makeHuman();
    const KeyframeClip walk = makeWalk(s, 1.0f, 1.2f);
    // Many small steps across several loops add up.
    Transform character;
    f32 time = 0.0f;
    for (u32 i = 0; i < 210; ++i, time += 1.0f / 60.0f) character = character * rootMotion(walk, s, time, time + 1.0f / 60.0f);
    NT_EXPECT_NEAR(character.translation.z, -1.2f * 3.5f, 0.01f);
    NT_EXPECT_NEAR(rootMotion(walk, s, 0.2f, 5.2f).translation.z, -6.0f, 1e-3f);
    NT_EXPECT_NEAR(rootMotion(walk, s, 5.2f, 0.2f).translation.z, 6.0f, 1e-3f);
    Pose pose;
    walk.sample(0.7f, s, pose);
    removeRootMotion(walk, s, 0.7f, pose);
    NT_EXPECT_NEAR(length(pose.joints[0].translation), 0.0f, 1e-5f);
    // Turning on the spot, a quarter per pass, while walking: a circle.
    KeyframeClip curve;
    curve.joints.resize(1);
    for (u32 k = 0; k <= 30; ++k) {
        const f32 a = static_cast<f32>(k) / 30.0f * kPi * 0.5f;
        curve.joints[0].translation.key(static_cast<f32>(k) / 30.0f, Vec3{cos(a) - 1.0f, 0, -sin(a)});
        curve.joints[0].rotation.key(static_cast<f32>(k) / 30.0f, Quat::fromAxisAngle(kY, a));
    }
    curve.updateDuration();
    character = {};
    f32 farthest = 0.0f;
    for (u32 i = 0; i < 240; ++i) {
        character = character * rootMotion(curve, s, static_cast<f32>(i) / 60.0f, static_cast<f32>(i + 1) / 60.0f);
        farthest = max(farthest, abs(distance(character.translation, Vec3{-1, 0, 0}) - 1.0f));
    }
    NT_EXPECT(farthest < 0.01f);
    NT_EXPECT_NEAR(length(character.translation), 0.0f, 0.02f);
}

// --- Blending ---------------------------------------------------------------------------------------------

NT_TEST(Blend, CrossfadeLayersAndAdditive) {
    const Skeleton s = makeHuman();
    const KeyframeClip walk = makeWalk(s);
    Pose a = s.restPose(), b, out;
    walk.sample(0.2f, s, b);
    const u32 thigh = joint(s, "LeftUpLeg"), arm = joint(s, "LeftArm"), hand = joint(s, "LeftHand");
    blend(a, b, 0.5f, out);
    NT_EXPECT_NEAR(angle(out.joints[thigh].rotation, a.joints[thigh].rotation), 0.5f * angle(b.joints[thigh].rotation, a.joints[thigh].rotation), 1e-3f);
    // Only the upper body.
    JointMask upper;
    upper.set(s, joint(s, "Spine"), 1.0f, 1);
    NT_EXPECT_NEAR(upper[joint(s, "Spine")], 0.5f, 1e-6f);
    NT_EXPECT_NEAR(upper[hand], 1.0f, 1e-6f);
    NT_EXPECT_NEAR(upper[thigh], 0.0f, 1e-6f);
    blend(a, b, 1.0f, out, &upper);
    NT_EXPECT_NEAR(angle(out.joints[thigh].rotation, a.joints[thigh].rotation), 0.0f, 1e-3f);
    NT_EXPECT_NEAR(angle(out.joints[arm].rotation, b.joints[arm].rotation), 0.0f, 1e-3f);
    // The difference added back gives the pose; half of it half the turn.
    Pose difference;
    makeAdditive(b, a, difference);
    addPose(a, difference, 1.0f, out);
    for (u32 j = 0; j < s.jointCount(); ++j) {
        NT_EXPECT_NEAR(angle(out.joints[j].rotation, b.joints[j].rotation), 0.0f, 2e-3f);
        NT_EXPECT_NEAR(distance(out.joints[j].translation, b.joints[j].translation), 0.0f, 1e-6f);
    }
    addPose(a, difference, 0.5f, out);
    NT_EXPECT_NEAR(angle(out.joints[arm].rotation, a.joints[arm].rotation), 0.5f * angle(b.joints[arm].rotation, a.joints[arm].rotation), 2e-3f);
    KeyframeClip additive;
    makeAdditiveClip(walk, s, 0.0f, additive);
    Pose first;
    walk.sample(0.0f, s, first);
    additive.sample(0.2f, s, difference);
    addPose(first, difference, 1.0f, out);
    for (u32 j = 0; j < s.jointCount(); ++j) NT_EXPECT_NEAR(angle(out.joints[j].rotation, b.joints[j].rotation), 0.0f, 3e-3f);
    // Three at once.
    const Pose* list[3] = {&a, &b, &b};
    const f32 weights[3] = {2, 1, 1};
    Pose half;
    blend(list, weights, out);
    blend(a, b, 0.5f, half);
    NT_EXPECT_NEAR(angle(out.joints[thigh].rotation, half.joints[thigh].rotation), 0.0f, 3e-3f);
    // Inertialization starts at the old pose and ends at the new one.
    Inertializer smooth;
    smooth.start(b, a, 0.3f);
    out = a;
    smooth.apply(out, 0.1f);
    NT_EXPECT_NEAR(angle(out.joints[arm].rotation, b.joints[arm].rotation), 0.0f, 2e-3f);
    for (u32 i = 0; i < 3; ++i) {
        out = a;
        smooth.apply(out, 0.1f);
    }
    NT_EXPECT(!smooth.active());
    NT_EXPECT_NEAR(angle(out.joints[arm].rotation, a.joints[arm].rotation), 0.0f, 0.01f);
}

NT_TEST(BlendSpace, LineAndPlane) {
    const Skeleton s = makeHuman();
    const KeyframeClip idle = makeWalk(s, 2.0f, 0.0f, 0.0f), walk = makeWalk(s, 1.0f, 1.5f), run = makeWalk(s, 0.6f, 4.0f, 0.9f);
    BlendSpace line;
    line.add(run, 4.0f); // in any order
    line.add(idle, 0.0f);
    line.add(walk, 1.5f);
    line.finish();
    BlendSpace::Mix mix = line.mixAt(Vec2{0.75f, 0});
    NT_REQUIRE(mix.count == 2);
    NT_EXPECT_NEAR(mix.weights[0], 0.5f, 1e-5f);
    NT_EXPECT_NEAR(line.duration(mix), 1.5f, 1e-5f);
    mix = line.mixAt(Vec2{9, 0});
    NT_REQUIRE(mix.count == 1);
    NT_EXPECT_EQ(mix.samples[0], 0u);
    // Forward and sideways: a square with a center, points on a common circle included.
    BlendSpace plane;
    for (const f32 x : Floats{-1.0f, 0.0f, 1.0f}) {
        for (const f32 y : Floats{-1.0f, 0.0f, 1.0f}) plane.add(walk, Vec2{x, y});
    }
    plane.finish();
    NT_EXPECT_EQ(plane.triangleCount(), 8u);
    Pcg32 rng(3);
    for (u32 i = 0; i < 500; ++i) {
        const Vec2 p{rng.nextFloat(-1, 1), rng.nextFloat(-1, 1)};
        const BlendSpace::Mix m = plane.mixAt(p);
        Vec2 sum{};
        f32 total = 0.0f;
        for (u32 k = 0; k < m.count; ++k) {
            sum += plane.samples()[m.samples[k]].position * m.weights[k];
            total += m.weights[k];
        }
        NT_EXPECT_NEAR(length(sum - p), 0.0f, 1e-4f);
        NT_EXPECT_NEAR(total, 1.0f, 1e-4f);
    }
    const BlendSpace::Mix outside = plane.mixAt(Vec2{3, 0.5f});
    f32 x = 0.0f;
    for (u32 k = 0; k < outside.count; ++k) x += plane.samples()[outside.samples[k]].position.x * outside.weights[k];
    NT_EXPECT_NEAR(x, 1.0f, 1e-4f);
    // Half way between walking and running the feet are in step.
    Pose pose, a, b;
    line.sample(line.mixAt(Vec2{2.75f, 0}), 0.25f, s, pose);
    walk.sample(0.25f, s, a);
    run.sample(0.15f, s, b);
    blend(a, b, 0.5f, a);
    NT_EXPECT_NEAR(angle(pose.joints[joint(s, "LeftUpLeg")].rotation, a.joints[joint(s, "LeftUpLeg")].rotation), 0.0f, 2e-3f);
}

NT_TEST(StateMachine, StatesTransitionsEventsAndMotion) {
    const Skeleton s = makeHuman();
    const KeyframeClip idle = makeWalk(s, 2.0f, 0.0f, 0.0f), walk = makeWalk(s, 1.0f, 1.5f), run = makeWalk(s, 0.6f, 4.0f, 0.9f);
    KeyframeClip jump = makeWalk(s, 0.8f, 0.0f, 1.2f);
    jump.loops = false;
    jump.events.clear();
    BlendSpace locomotion;
    locomotion.add(idle, 0.0f);
    locomotion.add(walk, 1.5f);
    locomotion.add(run, 4.0f);
    locomotion.finish();
    AnimationGraph graph;
    const u32 speed = graph.addFloat("speed"), jumped = graph.addTrigger("jump"), hurt = graph.addBool("hurt");
    const u32 ground = graph.addState("ground", locomotion, speed), air = graph.addState("air", jump), down = graph.addState("down", idle);
    graph.addTransition(ground, air, 0.1f).when(jumped);
    graph.addTransition(air, ground, 0.2f).atEnd();
    graph.addTransition(AnimationGraph::kAnyState, down, 0.25f).when(hurt);
    graph.addTransition(down, ground, 0.25f).unless(hurt);
    NT_EXPECT_EQ(graph.state("air"), air);
    NT_EXPECT_EQ(graph.parameter("speed"), speed);

    StateMachine machine(graph, s);
    machine.extractRootMotion = true;
    Pose pose;
    machine.setFloat(speed, 1.5f);
    constexpr f32 kDt = 1.0f / 60.0f;
    u32 steps = 0;
    Transform character;
    for (u32 i = 0; i < 180; ++i) {
        machine.update(kDt, pose, [&](const ClipEvent&) { ++steps; });
        character = character * machine.rootMotion();
    }
    NT_EXPECT_EQ(steps, 6u);
    NT_EXPECT_NEAR(character.translation.z, -4.5f, 0.02f);
    NT_EXPECT_NEAR(pose.joints[0].translation.z, 0.0f, 1e-4f);
    // Jump: once, with a crossfade that does not jerk.
    machine.trigger(jumped);
    Pose before = pose;
    f32 fastest = 0.0f;
    u32 inAir = 0;
    for (u32 i = 0; i < 120; ++i) {
        machine.update(kDt, pose);
        inAir += machine.state() == air ? 1u : 0u;
        for (u32 j = 0; j < s.jointCount(); ++j) fastest = max(fastest, angle(pose.joints[j].rotation, before.joints[j].rotation) / kDt);
        before = pose;
    }
    NT_EXPECT_NEAR(static_cast<f32>(inAir) * kDt, 0.6f, 0.04f); // 0.8 s less the 0.2 s fade back
    NT_EXPECT(machine.state() == ground);
    NT_EXPECT(machine.parameter(jumped) == 0.0f);
    NT_EXPECT(fastest < 25.0f); // radians per second
    // Interrupted in the middle of a fade.
    machine.trigger(jumped);
    for (u32 i = 0; i < 3; ++i) machine.update(kDt, pose);
    NT_EXPECT(machine.transitioning());
    before = pose;
    machine.setBool(hurt, true);
    machine.update(kDt, pose);
    NT_EXPECT(machine.state() == down);
    f32 jerk = 0.0f;
    for (u32 j = 0; j < s.jointCount(); ++j) jerk = max(jerk, angle(pose.joints[j].rotation, before.joints[j].rotation));
    NT_EXPECT(jerk < 0.1f);
    for (u32 i = 0; i < 30; ++i) machine.update(kDt, pose);
    NT_EXPECT(!machine.transitioning());
    NT_EXPECT(machine.state() == down);
    machine.setBool(hurt, false);
    machine.update(kDt, pose);
    NT_EXPECT(machine.state() == ground);
}

// --- Inverse kinematics -----------------------------------------------------------------------------------

NT_TEST(IK, TwoBoneReachesAndKeepsLengths) {
    const Skeleton s = makeHuman();
    const u32 foot = joint(s, "LeftFoot"), shin = joint(s, "LeftLeg"), thigh = joint(s, "LeftUpLeg");
    Pcg32 rng(11);
    for (u32 i = 0; i < 300; ++i) {
        Pose pose = s.restPose();
        Array<Transform> model = modelOf(s, pose);
        const Vec3 hip = model[thigh].translation;
        const f32 upper = distance(model[shin].translation, hip), lower = distance(model[foot].translation, model[shin].translation);
        const Vec3 target = hip + Vec3{rng.nextFloat(-0.4f, 0.4f), rng.nextFloat(-0.75f, -0.1f), rng.nextFloat(-0.4f, 0.4f)};
        applyTwoBone(s, pose, model.span(), foot, target, hip + Vec3{0, -0.4f, -5});
        const Array<Transform> check = modelOf(s, pose);
        const f32 far = distance(target, hip);
        if (far < upper + lower - 1e-3f) NT_EXPECT_NEAR(distance(check[foot].translation, target), 0.0f, 2e-3f);
        NT_EXPECT_NEAR(distance(check[shin].translation, check[thigh].translation), upper, 1e-4f);
        NT_EXPECT_NEAR(distance(check[foot].translation, check[shin].translation), lower, 1e-4f);
        NT_EXPECT_NEAR(angle(check[foot].rotation, Quat{}), 0.0f, 3e-3f); // the foot stays level
        // The knee is on the pole's side of the line from hip to foot.
        const Vec3 line = normalize(check[foot].translation - hip), knee = check[shin].translation - hip;
        const Vec3 pole = Vec3{0, -0.4f, -5};
        NT_EXPECT(dot(knee - line * dot(knee, line), pole - line * dot(pole, line)) >= -1e-4f);
    }
    // Out of reach: straight towards it.
    Pose pose = s.restPose();
    Array<Transform> model = modelOf(s, pose);
    applyTwoBone(s, pose, model.span(), foot, Vec3{-0.1f, 0.9f, -5}, Vec3{0, 0, -9});
    const Vec3 a = normalize(model[shin].translation - model[thigh].translation), b = normalize(model[foot].translation - model[shin].translation);
    NT_EXPECT(dot(a, b) > 0.999f);
    NT_EXPECT(b.z < -0.99f);
}

NT_TEST(IK, FabrikAndLookAt) {
    // A tail of ten joints.
    Skeleton tail;
    for (u32 i = 0; i < 10; ++i) tail.addJoint(Name("tail"), static_cast<i32>(i) - 1, at(i == 0 ? Vec3{} : Vec3{0, 0.2f, 0}));
    const Vec3 targets[3] = {{1, 0.7f, 0.3f}, {0, 0.9f, 0}, {-0.4f, 0.1f, 0.9f}}; // the second lies on the straight chain
    for (const Vec3 target : targets) {
        Pose pose = tail.restPose();
        Array<Transform> model = modelOf(tail, pose);
        applyFabrik(tail, pose, model.span(), 0, 9, target);
        const Array<Transform> check = modelOf(tail, pose);
        NT_EXPECT_NEAR(distance(check[9].translation, target), 0.0f, 2e-3f);
        for (u32 i = 1; i < 10; ++i) NT_EXPECT_NEAR(distance(check[i].translation, check[i - 1].translation), 0.2f, 1e-4f);
    }
    Pose bent = tail.restPose();
    Array<Transform> model = modelOf(tail, bent);
    applyFabrik(tail, bent, model.span(), 0, 9, Vec3{1.7f, 0, 0}, 1.0f, 0.1f); // stiff
    for (const Transform& j : bent.joints) NT_EXPECT(angle(j.rotation, Quat{}) <= 0.1f + 1e-3f);

    const Skeleton s = makeHuman();
    const u32 head = joint(s, "Head");
    Pose pose = s.restPose();
    model = modelOf(s, pose);
    const Vec3 thing{1.5f, 2.0f, -2.0f};
    applyLookAt(s, pose, model.span(), head, Vec3{0, 0, -1}, thing, 1.0f, 1.4f, 3);
    Array<Transform> check = modelOf(s, pose);
    NT_EXPECT_NEAR(dot(check[head].rotation.rotate(Vec3{0, 0, -1}), normalize(thing - check[head].translation)), 1.0f, 1e-3f);
    NT_EXPECT(angle(pose.joints[joint(s, "Chest")].rotation, Quat{}) > 0.05f); // the spine helps
    // Behind: turns only as far as allowed.
    pose = s.restPose();
    model = modelOf(s, pose);
    applyLookAt(s, pose, model.span(), head, Vec3{0, 0, -1}, Vec3{0.5f, 1.65f, 5}, 1.0f, 1.2f);
    NT_EXPECT_NEAR(angle(model[head].rotation, Quat{}), 1.2f, 0.01f);
    // Half the weight: half the way.
    pose = s.restPose();
    model = modelOf(s, pose);
    applyLookAt(s, pose, model.span(), head, Vec3{0, 0, -1}, model[head].translation + Vec3{-3, 0, 0}, 0.5f, 3.0f);
    NT_EXPECT_NEAR(angle(model[head].rotation, Quat{}), kPi * 0.25f, 0.01f);
}

NT_TEST(IK, FeetStandOnUnevenGround) {
    const Skeleton s = makeHuman();
    FootPlacement feet;
    const FootPlacement::Leg legs[2] = {{joint(s, "LeftFoot"), {0, 0, -1}}, {joint(s, "RightFoot"), {0, 0, -1}}};
    feet.setup(joint(s, "Hips"), legs);
    const f32 ankle = modelOf(s, s.restPose())[legs[0].foot].translation.y;
    // A step under the right foot, a slope under the left one.
    const Vec3 slope = normalize(Vec3{0, 1, 0.3f});
    auto ground = [&](Vec3 p, f32& height, Vec3& normal) {
        height = p.x > 0.0f ? 0.2f : -0.1f;
        normal = p.x > 0.0f ? kY : slope;
        return true;
    };
    Pose pose;
    Array<Transform> model;
    f32 last = 0.0f, fastest = 0.0f;
    for (u32 i = 0; i < 90; ++i) {
        pose = s.restPose();
        model = modelOf(s, pose);
        // The step appears: the feet follow smoothly.
        feet.apply(s, pose, model.span(), 1.0f / 60.0f, 1.0f, [&](Vec3 p, f32& height, Vec3& normal) { return i == 0 ? (height = 0.0f, normal = kY, true) : ground(p, height, normal); });
        const f32 y = model[legs[1].foot].translation.y;
        if (i > 0) fastest = max(fastest, abs(y - last));
        last = y;
    }
    NT_EXPECT(fastest < 0.05f);
    const Array<Transform> check = modelOf(s, pose);
    NT_EXPECT_NEAR(check[legs[0].foot].translation.y, ankle - 0.1f, 5e-3f);
    NT_EXPECT_NEAR(check[legs[1].foot].translation.y, ankle + 0.2f, 5e-3f);
    NT_EXPECT_NEAR(feet.pelvisOffset(), -0.1f, 1e-3f);
    NT_EXPECT_NEAR(distance(check[legs[0].foot].rotation.rotate(kY), slope), 0.0f, 0.01f);
    NT_EXPECT_NEAR(check[legs[1].foot].translation.x, 0.1f, 1e-3f);
}

// --- Skinning ---------------------------------------------------------------------------------------------

NT_TEST(Skinning, LinearLosesVolumeDualQuaternionsDoNot) {
    // A tube along y around two joints, twisted by half a turn at the second.
    Skeleton s;
    s.addJoint(Name("a"), -1, Transform{});
    s.addJoint(Name("b"), 0, at({0, 1, 0}));
    geometry::Mesh tube;
    for (u32 ring = 0; ring <= 20; ++ring) {
        const f32 y = static_cast<f32>(ring) * 0.1f, w = smoothstep(0.5f, 1.5f, y);
        for (u32 k = 0; k < 16; ++k) {
            const f32 a = static_cast<f32>(k) * kTwoPi / 16.0f;
            tube.positions.push(Vec3{cos(a) * 0.3f, y, sin(a) * 0.3f});
            tube.normals.push(Vec3{cos(a), 0, sin(a)});
            geometry::JointIndices j;
            j.index[1] = 1;
            tube.joints.push(j);
            tube.weights.push(Vec4{1.0f - w, w, 0, 0});
        }
    }
    Pose pose = s.restPose();
    pose.joints[1].rotation = Quat::fromAxisAngle(kY, kPi * 0.95f);
    const Array<Transform> model = modelOf(s, pose);
    Mat4 matrices[2];
    DualQuat duals[2];
    skinningMatrices(s, model.span(), matrices);
    skinningDualQuats(s, model.span(), duals);
    Array<Vec3> linear, dual, normals;
    linear.resize(tube.vertexCount());
    dual.resize(tube.vertexCount());
    normals.resize(tube.vertexCount());
    skinLinear(tube, matrices, SkinnedVertices{linear.span(), {}, {}});
    skinDualQuat(tube, duals, SkinnedVertices{dual.span(), normals.span(), {}});
    f32 thinLinear = 1.0f, thinDual = 1.0f;
    for (u32 v = 0; v < tube.vertexCount(); ++v) {
        thinLinear = min(thinLinear, length(Vec2{linear[v].x, linear[v].z}));
        thinDual = min(thinDual, length(Vec2{dual[v].x, dual[v].z}));
        NT_EXPECT_NEAR(length(normals[v]), 1.0f, 1e-3f);
        // Where one joint has all the weight both agree.
        if (tube.weights[v].x == 1.0f || tube.weights[v].y == 1.0f) NT_EXPECT_NEAR(distance(linear[v], dual[v]), 0.0f, 1e-4f);
    }
    NT_EXPECT(thinLinear < 0.05f);
    NT_EXPECT_NEAR(thinDual, 0.3f, 1e-3f);
    // Morphs.
    geometry::MeshMorphs morphs;
    morphs.shapes.resize(2);
    morphs.shapes[0].positions.resize(tube.vertexCount());
    morphs.shapes[1].positions.resize(tube.vertexCount());
    morphs.shapes[0].positions[3] = Vec3{0, 1, 0};
    morphs.shapes[1].positions[3] = Vec3{2, 0, 0};
    Array<Vec3> moved = tube.positions;
    const f32 weights[2] = {0.5f, 0.25f};
    applyMorphs(morphs, weights, moved.span(), {});
    NT_EXPECT_NEAR(distance(moved[3], tube.positions[3] + Vec3{0.5f, 0.5f, 0}), 0.0f, 1e-6f);
    NT_EXPECT(moved[4] == tube.positions[4]);
}

// --- Retargeting ------------------------------------------------------------------------------------------

NT_TEST(Retarget, OtherNamesProportionsAndRestPose) {
    const Skeleton source = makeHuman();
    // Another tool's names, 1.5 times as tall, arms hanging down in the rest pose, turned joint axes.
    Skeleton target;
    const Quat odd = Quat::fromAxisAngle(normalize(Vec3{1, 2, 3}), 1.1f);
    Array<Vec3> places;
    auto add = [&](const char* name, i32 parent, Vec3 place) {
        const Transform world = at(place * 1.5f, odd);
        const Transform local = parent < 0 ? world : inverse(at(places[static_cast<u32>(parent)] * 1.5f, odd)) * world;
        places.push(place);
        return static_cast<i32>(target.addJoint(Name(name), parent, local));
    };
    const i32 pelvis = add("Bip01 Pelvis", -1, {0, 0.95f, 0}), spine = add("Bip01 Spine", pelvis, {0, 1.1f, 0}), chest = add("Bip01 Chest", spine, {0, 1.35f, 0});
    add("Bip01 Head", add("Bip01 Neck", chest, {0, 1.55f, 0}), {0, 1.65f, 0});
    for (const f32 side : Floats{-1.0f, 1.0f}) {
        const bool l = side < 0.0f;
        const i32 arm = add(l ? "Bip01 L UpperArm" : "Bip01 R UpperArm", chest, {0.2f * side, 1.47f, 0});
        add(l ? "Bip01 L Hand" : "Bip01 R Hand", add(l ? "Bip01 L Forearm" : "Bip01 R Forearm", arm, {0.2f * side, 1.19f, 0}), {0.2f * side, 0.94f, 0});
        const i32 thigh = add(l ? "Bip01 L Thigh" : "Bip01 R Thigh", pelvis, {0.1f * side, 0.9f, 0});
        add(l ? "Bip01 L Foot" : "Bip01 R Foot", add(l ? "Bip01 L Calf" : "Bip01 R Calf", thigh, {0.1f * side, 0.48f, -0.02f}), {0.1f * side, 0.08f, 0});
    }
    const Array<Retargeter::Pair> pairs = Retargeter::guessPairs(source, target);
    NT_EXPECT_EQ(pairs.size(), 17u); // all but the source's root
    for (const Retargeter::Pair& p : pairs) {
        if (target.names[p.target] == Name("Bip01 L Forearm")) NT_EXPECT(source.names[p.source] == Name("LeftForeArm"));
        if (target.names[p.target] == Name("Bip01 R Calf")) NT_EXPECT(source.names[p.source] == Name("RightLeg"));
    }
    Retargeter retarget;
    retarget.setup(source, target, pairs.span());
    NT_EXPECT_NEAR(retarget.scale(), 1.5f, 1e-4f);
    const KeyframeClip walk = makeWalk(source);
    KeyframeClip converted;
    retarget.convert(walk, converted);
    Pose a, b;
    for (f32 t = 0.0f; t < 1.0f; t += 0.1f) {
        walk.sample(t, source, a);
        converted.sample(t, target, b);
        const Array<Transform> x = modelOf(source, a), y = modelOf(target, b);
        // Same proportions: every joint is where the source's is, 1.5 times as large.
        for (const Retargeter::Pair& p : pairs) NT_EXPECT_NEAR(distance(x[p.source].translation * 1.5f, y[p.target].translation), 0.0f, 0.02f);
    }
}

// --- Import -----------------------------------------------------------------------------------------------

NT_TEST(Import, GltfSkeletonAndClips) {
    using namespace geometry;
    ModelData model;
    // armature (moved up) > hip > knee, listed children first, and the skin lists knee before hip.
    NodeInfo knee, hip, armature;
    knee.name = String("knee");
    knee.parent = 1;
    knee.local = Mat4::translation({0, -0.5f, 0});
    hip.name = String("hip");
    hip.parent = 2;
    hip.children.push(0);
    hip.local = Mat4::translation({0, 1, 0});
    armature.name = String("armature");
    armature.children.push(1);
    armature.local = Mat4::translation({0, 0, 3});
    armature.mesh = 0;
    model.nodes.push(knee);
    model.nodes.push(hip);
    model.nodes.push(armature);
    model.roots.push(2);
    SkinInfo skin;
    skin.joints.pushAll(0, 1);
    skin.inverseBindMatrices.push(Mat4::translation({0, -0.5f, -3}));
    skin.inverseBindMatrices.push(Mat4::translation({0, -1, -3}));
    model.skins.push(skin);
    Mesh mesh;
    mesh.positions.pushAll(Vec3{0, 0, 3}, Vec3{1, 0, 3}, Vec3{0, 1, 3});
    mesh.indices.pushAll(0u, 1u, 2u);
    for (u32 i = 0; i < 3; ++i) {
        mesh.joints.push(JointIndices{{static_cast<u16>(i == 0 ? 0 : 1), 0, 0, 0}});
        mesh.weights.push(Vec4{1, 0, 0, 0});
    }
    model.meshes.push(mesh);
    AnimationInfo info;
    info.name = String("kick");
    AnimationChannel turn, move, weights;
    turn.node = 0;
    turn.path = AnimationChannel::Path::Rotation;
    turn.times.pushAll(0.0f, 1.0f);
    const Quat q = Quat::fromAxisAngle(kX, 1.0f);
    turn.values.pushAll(0.0f, 0.0f, 0.0f, 1.0f, q.x, q.y, q.z, q.w);
    move.node = 1;
    move.path = AnimationChannel::Path::Translation;
    move.times.pushAll(0.0f, 2.0f);
    move.values.pushAll(0.0f, 1.0f, 0.0f, 0.0f, 3.0f, 0.0f);
    weights.node = 2;
    weights.path = AnimationChannel::Path::Weights;
    weights.times.pushAll(0.0f, 2.0f);
    weights.values.pushAll(0.0f, 1.0f, 1.0f, 0.0f);
    info.channels.push(turn);
    info.channels.push(move);
    info.channels.push(weights);
    model.animations.push(info);
    MeshMorphs morphs;
    morphs.shapes.resize(2);
    for (MorphShape& shape : morphs.shapes) shape.positions.resize(3);
    model.morphs.push(morphs);

    Array<u8> file;
    NT_REQUIRE(exportGltf(model, GltfFormat::Binary, file));
    ModelData loaded;
    String error;
    NT_REQUIRE(importGltf(file.span(), noResources, loaded, &error));
    Skeleton skeleton;
    Array<u32> jointOfSkin;
    NT_REQUIRE(importSkeleton(loaded, 0, skeleton, &jointOfSkin));
    NT_REQUIRE(skeleton.jointCount() == 2);
    NT_EXPECT(skeleton.names[0] == Name("hip"));
    NT_EXPECT_EQ(skeleton.parents[1], 0);
    NT_EXPECT_EQ(jointOfSkin[0], 1u);
    remapJoints(loaded.meshes[0], jointOfSkin.span());
    NT_EXPECT_EQ(loaded.meshes[0].joints[0].index[0], 1u);
    KeyframeClip clip;
    NT_REQUIRE(importClip(loaded, 0, 0, skeleton, clip));
    NT_EXPECT(clip.name == "kick");
    NT_EXPECT_NEAR(clip.duration, 2.0f, 1e-6f);
    Pose pose;
    clip.sample(1.0f, skeleton, pose);
    const Array<Transform> at1 = modelOf(skeleton, pose);
    NT_EXPECT_NEAR(distance(at1[0].translation, Vec3{0, 2, 3}), 0.0f, 1e-5f); // the armature's offset is included
    NT_EXPECT_NEAR(distance(at1[1].translation, Vec3{0, 1.5f, 3}), 0.0f, 1e-5f);
    NT_EXPECT_NEAR(angle(at1[1].rotation, q), 0.0f, 2e-3f);
    NT_REQUIRE(pose.morphs.size() == 2);
    NT_EXPECT_NEAR(pose.morphs[0], 0.5f, 1e-5f);
    Mat4 matrices[2];
    Vec3 skinned[3];
    clip.sample(0.0f, skeleton, pose);
    skinningMatrices(skeleton, modelOf(skeleton, pose).span(), matrices);
    skinLinear(loaded.meshes[0], matrices, SkinnedVertices{skinned, {}, {}});
    NT_EXPECT_NEAR(distance(skinned[1], Vec3{1, 0, 3}), 0.0f, 1e-5f);
    // All nodes, without a skin.
    NT_REQUIRE(importSkeleton(loaded, -1, skeleton));
    NT_EXPECT_EQ(skeleton.jointCount(), 3u);
    NT_EXPECT(importClip(loaded, 0, -1, skeleton, clip));
    NT_EXPECT(!importClip(loaded, 1, -1, skeleton, clip));
}

// --- Ragdolls ---------------------------------------------------------------------------------------------

NT_TEST(RagdollBinding, PoseToBonesAndBack) {
    const Skeleton s = makeHuman();
    const u32 joints[3] = {joint(s, "Hips"), joint(s, "Chest"), joint(s, "LeftUpLeg")};
    const Array<Transform> rest = modelOf(s, s.restPose());
    physics::Pose bones[3];
    for (u32 i = 0; i < 3; ++i) bones[i] = physics::Pose{rest[joints[i]].translation + Vec3{0, 0.1f, 0}, Quat::fromAxisAngle(kX, 0.5f)};
    RagdollBinding binding;
    binding.setup(s, joints, bones);
    Pose pose;
    makeWalk(s).sample(0.4f, s, pose);
    const Array<Transform> model = modelOf(s, pose);
    const Transform character = at({5, 1, -3}, Quat::fromAxisAngle(kY, 0.8f));
    binding.toBones(model.span(), character, bones);
    Pose back = pose;
    for (const u32 j : joints) back.joints[j] = Transform{};
    Array<Transform> modelBack;
    modelBack.resize(s.jointCount());
    // Back from the bodies: every joint where it was.
    binding.toPose(s, bones, character, back, modelBack.span());
    for (u32 j = 0; j < s.jointCount(); ++j) NT_EXPECT_NEAR(distance(modelBack[j].translation, model[j].translation), 0.0f, 1e-4f);
    const Array<Transform> check = modelOf(s, back);
    for (u32 j = 0; j < s.jointCount(); ++j) NT_EXPECT_NEAR(distance(check[j].translation, model[j].translation), 0.0f, 1e-4f);
}

// --- Sprites ----------------------------------------------------------------------------------------------

NT_TEST(SpriteAnimation, SheetsModesAndEvents) {
    const SpriteSheet sheet = SpriteSheet::grid({256, 128}, {30, 30}, 0, {1, 1}, {2, 2});
    NT_EXPECT_EQ(sheet.frames.size(), 32u);
    NT_EXPECT_NEAR(sheet.frames[9].uv.x, 33.0f / 256.0f, 1e-6f);
    NT_EXPECT_NEAR(sheet.frames[9].uv.w, 63.0f / 128.0f, 1e-6f);
    SpriteSheet atlas;
    atlas.add(Name("coin"), {100, 100}, {10, 20}, {30, 40});
    NT_EXPECT_EQ(atlas.find(Name("coin")), 0u);
    NT_EXPECT_NEAR(atlas.frames[0].uv.w, 0.6f, 1e-6f);

    SpriteAnimation run = SpriteAnimation::fromRange("run", 8, 4, 10.0f), pong = run, hit = SpriteAnimation::fromRange("hit", 20, 3, 10.0f, SpriteAnimation::Mode::Once);
    run.frames[2].event = Name("step");
    pong.mode = SpriteAnimation::Mode::PingPong;
    NT_EXPECT_NEAR(pong.duration(), 0.6f, 1e-5f);
    SpriteAnimator animator;
    animator.play(run);
    u32 events = 0;
    for (u32 i = 0; i < 118; ++i) animator.update(1.0f / 60.0f, [&](Name) { ++events; }); // just under 5 passes
    NT_EXPECT_EQ(events, 5u);
    NT_EXPECT_EQ(animator.frame(), 11u);
    animator.update(4.0f, [&](Name) { ++events; }); // a long frame misses none
    NT_EXPECT_EQ(events, 15u);
    animator.play(pong);
    const u32 expected[8] = {8, 9, 10, 11, 10, 9, 8, 9};
    animator.update(0.05f);
    for (const u32 frame : expected) {
        NT_EXPECT_EQ(animator.frame(), frame);
        animator.update(0.1f);
    }
    animator.play(hit);
    animator.update(0.25f);
    NT_EXPECT_EQ(animator.frame(), 22u);
    NT_EXPECT(!animator.finished());
    animator.queue(run);
    animator.update(0.1f);
    NT_EXPECT(animator.animation() == &run);
    NT_EXPECT_EQ(animator.frame(), 8u);
    animator.play(hit);
    animator.update(1.0f);
    NT_EXPECT(animator.finished());
    NT_EXPECT_EQ(animator.frame(), 22u);
}

// --- Tweens -----------------------------------------------------------------------------------------------

NT_TEST(Tween, EasingCurves) {
    for (u32 e = 0; e <= static_cast<u32>(Ease::BounceInOut); ++e) {
        const Ease kind = static_cast<Ease>(e);
        NT_EXPECT_NEAR(ease(kind, 0.0f), 0.0f, 1e-3f);
        NT_EXPECT_NEAR(ease(kind, 1.0f), 1.0f, 1e-3f);
        // No jumps.
        for (f32 t = 0.0f; t < 1.0f; t += 0.001f) NT_EXPECT(abs(ease(kind, t + 0.001f) - ease(kind, t)) < 0.05f);
    }
    NT_EXPECT_NEAR(ease(Ease::QuadIn, 0.5f), 0.25f, 1e-6f);
    NT_EXPECT_NEAR(ease(Ease::CubicOut, 0.5f), 0.875f, 1e-6f);
    NT_EXPECT_NEAR(ease(Ease::SineInOut, 0.5f), 0.5f, 1e-6f);
    NT_EXPECT_NEAR(easeBezier({0.25f, 0.1f}, {0.25f, 1.0f}, 0.5f), 0.8024f, 1e-3f); // CSS "ease"
    NT_EXPECT_NEAR(easeBezier({0, 0}, {1, 1}, 0.3f), 0.3f, 1e-4f);
    Spring<f32> spring;
    f32 top = 0.0f;
    for (u32 i = 0; i < 120; ++i) {
        spring.update(1.0f, 2.0f, 1.0f, 1.0f / 60.0f);
        top = max(top, spring.value);
    }
    NT_EXPECT_NEAR(spring.value, 1.0f, 1e-3f);
    NT_EXPECT(top <= 1.0f + 1e-5f);
    spring.update(1.0f, 50.0f, 0.2f, 10.0f); // stable for any step
    NT_EXPECT_NEAR(spring.value, 1.0f, 1e-2f);
}

NT_TEST(Tween, ValuesSequencesAndCallbacks) {
    Tweens tweens;
    f32 x = 10.0f, y = 0.0f, z = 0.0f;
    Vec3 v{};
    Quat q{};
    u32 done = 0;
    tweens.to(&x, 20.0f, 1.0f).ease(Ease::Linear).onComplete([&] { ++done; });
    tweens.to(&v, Vec3{2, 4, 6}, 1.0f).ease(Ease::Linear).delay(0.5f);
    tweens.to(&q, Quat::fromAxisAngle(kY, 1.0f), 1.0f).ease(Ease::Linear);
    for (u32 i = 0; i < 4; ++i) tweens.update(0.125f);
    NT_EXPECT_NEAR(x, 15.0f, 1e-4f);
    NT_EXPECT_NEAR(length(v), 0.0f, 1e-4f);
    NT_EXPECT_NEAR(angle(q, Quat::fromAxisAngle(kY, 0.5f)), 0.0f, 1e-3f);
    for (u32 i = 0; i < 4; ++i) tweens.update(0.125f);
    NT_EXPECT(x == 20.0f);
    NT_EXPECT_EQ(done, 1u);
    NT_EXPECT_NEAR(v.y, 2.0f, 1e-4f);
    tweens.update(1.0f);
    NT_EXPECT_EQ(tweens.count(), 0u);
    // There and back, three passes.
    tweens.to(&y, 1.0f, 1.0f).ease(Ease::Linear).repeat(2).yoyo();
    tweens.update(1.25f);
    NT_EXPECT_NEAR(y, 0.75f, 1e-4f);
    tweens.update(1.0f);
    NT_EXPECT_NEAR(y, 0.25f, 1e-4f);
    tweens.update(1.0f);
    NT_EXPECT_NEAR(y, 1.0f, 1e-6f);
    // One after the other: no time is lost between them.
    x = 0.0f;
    const TweenId first = tweens.to(&x, 1.0f, 0.5f).ease(Ease::Linear);
    const TweenId second = tweens.wait(0.25f).after(first);
    tweens.to(&x, 5.0f, 1.0f).ease(Ease::Linear).after(second);
    tweens.update(1.25f);
    NT_EXPECT_NEAR(x, 3.0f, 1e-4f);
    tweens.clear();
    // Callbacks may add and cancel tweens.
    const TweenId forever = tweens.to(&z, 1.0f, 0.1f).repeat(Tweens::kForever);
    tweens.to(&y, 0.0f, 0.2f).onComplete([&] {
        tweens.cancel(forever);
        for (u32 i = 0; i < 50; ++i) tweens.wait(0.1f).onComplete([&] { ++done; });
    });
    tweens.update(0.3f);
    NT_EXPECT(!tweens.active(forever));
    NT_EXPECT_EQ(tweens.count(), 50u);
    tweens.update(0.2f);
    NT_EXPECT_EQ(done, 51u);
    const TweenId late = tweens.to(&z, 7.0f, 100.0f);
    tweens.finish(late);
    NT_EXPECT(z == 7.0f);
    tweens.to(&z, 9.0f, 1.0f);
    tweens.cancelAll(&z);
    NT_EXPECT_EQ(tweens.count(), 0u);
}

namespace {
struct Lamp {
    f32 brightness = 1.0f;
    Transform transform;
};
} // namespace
NT_REFLECT_STRUCT_BEGIN(Lamp)
NT_REFLECT_FIELD(brightness)
NT_REFLECT_FIELD(transform)
NT_REFLECT_STRUCT_END()

NT_TEST(Tween, PropertiesOfReflectedObjects) {
    Track<f32> flicker;
    flicker.key(0.0f, 0.0f);
    flicker.key(2.0f, 4.0f);
    Track<Vec3> path;
    path.key(0.0f, Vec3{});
    path.key(1.0f, Vec3{0, 2, 0});
    Track<Quat> turn;
    turn.key(0.0f, Quat::fromAxisAngle(kY, 0.5f));
    PropertyClip clip;
    clip.add("brightness", flicker);
    clip.add("transform.translation", path);
    clip.add("transform.translation.x", flicker);
    clip.add("transform.rotation", turn);
    clip.add("transform.nothing", flicker);
    clip.add("transform.scale", flicker); // the wrong type
    NT_EXPECT_NEAR(clip.duration, 2.0f, 1e-6f);
    Lamp lamp;
    NT_EXPECT_EQ(clip.apply(0.5f, lamp), 4u);
    NT_EXPECT_NEAR(lamp.brightness, 1.0f, 1e-6f);
    NT_EXPECT_NEAR(lamp.transform.translation.x, 1.0f, 1e-6f);
    NT_EXPECT_NEAR(lamp.transform.rotation.y, sin(0.25f), 1e-5f);
    NT_EXPECT(lamp.transform.scale == Vec3(1, 1, 1));
}
