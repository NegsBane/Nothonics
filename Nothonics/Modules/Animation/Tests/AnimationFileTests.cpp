#include <Nothonics/Animation/AnimationFile.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/VersionedFile.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::animation;

namespace {

// An arm of three joints that waves for a second, with one morph target.
geometry::ModelData waving() {
    geometry::ModelData model;
    for (u32 i = 0; i < 3; ++i) {
        geometry::NodeInfo& node = model.nodes.emplace();
        node.name = String::format("Bone%u", i);
        node.parent = static_cast<i32>(i) - 1;
        node.local = Mat4::translation({0, i ? 1.0f : 0.0f, 0});
        if (i) model.nodes[i - 1].children.push(static_cast<i32>(i));
    }
    model.roots.push(0);
    geometry::SkinInfo& skin = model.skins.emplace();
    for (i32 i = 0; i < 3; ++i) skin.joints.push(i), skin.inverseBindMatrices.push(Mat4::translation({0, -static_cast<f32>(i), 0}));
    const char* const names[] = {"Rest", "Wave"};
    for (const char* name : names) {
        geometry::AnimationInfo& animation = model.animations.emplace();
        animation.name = name;
        geometry::AnimationChannel& channel = animation.channels.emplace();
        channel.node = 1;
        channel.path = geometry::AnimationChannel::Path::Rotation;
        for (u32 k = 0; k <= 30; ++k) {
            const Quat q = Quat::fromAxisAngle({0, 0, 1}, name[0] == 'W' ? sin(static_cast<f32>(k) * 0.2f) : 0.0f);
            channel.times.push(static_cast<f32>(k) / 30.0f);
            channel.values.pushAll(q.x, q.y, q.z, q.w);
        }
    }
    return model;
}

Span<const u8> bytesOf(StringView text) { return {reinterpret_cast<const u8*>(text.data()), text.size()}; }

} // namespace

NT_TEST(AnimationFile, FromModels) {
    Array<u8> model;
    geometry::encodeModel(waving(), model);
    const auto load = [&](StringView path, Array<u8>& out) {
        if (path != "@Models/Arm.glb") return false;
        out = model;
        return true;
    };
    Skeleton skeleton, sameSkeleton;
    CompressedClip clip, sameClip;
    String error;
    if (!NT_EXPECT(loadSkeleton(bytesOf(R"({"model": "@Models/Arm.glb"})"), load, skeleton, &error))) NT_LOG_ERROR("AnimationTests", "%s", error.cStr());
    const char* const text = R"({"model": "@Models/Arm.glb", "animation": "Wave", "loops": false, "tolerance": 0.0002,
        "events": [{"time": 0.8, "name": "Down", "value": 2}, {"time": 0.1, "name": "Up"}]})";
    if (!NT_EXPECT(loadClip(bytesOf(text), load, clip, &error))) NT_LOG_ERROR("AnimationTests", "%s", error.cStr());
    NT_EXPECT(skeleton.jointCount() == 3 && !clip.loops && clip.events.size() == 2 && clip.events[0].name.view() == "Up" && abs(clip.duration - 1.0f) < 1e-4f);

    Array<u8> skeletonFile, clipFile;
    encodeSkeleton(skeleton, skeletonFile);
    encodeClip(clip, clipFile);
    NT_REQUIRE(loadSkeleton(skeletonFile.span(), load, sameSkeleton) && loadClip(clipFile.span(), load, sameClip, &error));
    NT_EXPECT(sameSkeleton.names[2] == skeleton.names[2] && sameSkeleton.parents[2] == 1 && sameSkeleton.inverseBind[2].columns[3].y == skeleton.inverseBind[2].columns[3].y);
    NT_EXPECT(sameClip.name == "Wave" && !sameClip.loops && sameClip.events[1].value == 2.0f && sameClip.events[1].name.view() == "Down");
    for (u32 i = 0; i <= 50; ++i) {
        const f32 time = static_cast<f32>(i) / 50.0f;
        const Quat a = clip.sampleJoint(1, time, skeleton).rotation, b = sameClip.sampleJoint(1, time, sameSkeleton).rotation;
        NT_EXPECT(a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w);
    }
    const Quat q = sameClip.sampleJoint(1, 0.25f, skeleton).rotation;
    NT_EXPECT(abs(2.0f * asin(q.z) - sin(7.5f * 0.2f)) < 0.01f);

    const char* const wrong[] = {"{", R"({"animation": "Wave"})", R"({"model": "@Models/Leg.glb"})", R"({"model": "@Models/Arm.glb", "animation": "Jump"})",
                                 R"({"model": "@Models/Arm.glb", "skin": 4})", R"({"model": "@Models/Arm.glb", "events": [{"time": 9, "name": "Late"}]})"};
    for (const char* bad : wrong) {
        error.clear();
        NT_EXPECT(!loadClip(bytesOf(bad), load, clip, &error) && !error.empty());
    }
    NT_EXPECT(!loadClip(skeletonFile.span(), load, clip, &error));

    // What is written is what was read.
    ClipText first, second;
    String written;
    NT_REQUIRE(readClipText(bytesOf(text), first, &error));
    writeClipText(first, written);
    NT_REQUIRE(readClipText(bytesOf(written), second, &error));
    NT_EXPECT(second.model == "@Models/Arm.glb" && second.animation == "Wave" && !second.loops && second.settings.tolerance == 0.0002f && second.skin == ClipText::kFirstSkin);
    NT_EXPECT(second.events.size() == 2 && second.events[0].name.view() == "Up" && second.events[1].time == 0.8f && second.events[1].value == 2.0f);
    String plain;
    writeClipText({}, plain);
    NT_EXPECT(plain == "{}\n");

    test::fuzz(clipFile.span().subspan(24), [&](Span<const u8> damaged) {
        Array<u8> whole;
        writeVersionedFile({fileType("CLIP"), 1, 1, {}}, damaged, whole);
        CompressedClip c;
        Pose pose;
        if (loadClip(whole.span(), load, c)) c.sample(0.4f, skeleton, pose);
    });
    test::fuzz(skeletonFile.span().subspan(24), [&](Span<const u8> damaged) {
        Array<u8> whole;
        writeVersionedFile({fileType("SKEL"), 1, 1, {}}, damaged, whole);
        Skeleton s;
        loadSkeleton(whole.span(), load, s);
    });
}
