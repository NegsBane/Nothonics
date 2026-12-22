#include <Nothonics/Animation/Blend.h>
#include <Nothonics/Animation/Clip.h>
#include <Nothonics/Animation/Skinning.h>
#include <Nothonics/Test/Benchmark.h>

using namespace nt;
using namespace nt::animation;

namespace {

constexpr u32 kJoints = 64, kVertices = 20000;

// Four chains of 16 joints, two seconds of keys 30 times per second.
struct Fixture {
    Skeleton skeleton;
    KeyframeClip clip;
    CompressedClip packed;
    Fixture() {
        for (u32 i = 0; i < kJoints; ++i) skeleton.addJoint(Name("joint"), i % 16 == 0 ? (i == 0 ? -1 : 0) : static_cast<i32>(i) - 1, Transform{Vec3{0, 0.1f, 0}, {}, {1, 1, 1}});
        clip.joints.resize(kJoints);
        for (u32 k = 0; k <= 60; ++k) {
            const f32 t = static_cast<f32>(k) / 30.0f;
            for (u32 j = 0; j < kJoints; ++j) {
                const f32 phase = static_cast<f32>(j) * 0.7f;
                clip.joints[j].rotation.key(t, Quat::fromAxisAngle(normalize(Vec3{sin(phase), cos(phase), 0.5f}), 0.4f * sin(kPi * t + phase)));
                clip.joints[j].translation.key(t, Vec3{0, 0.1f, 0});
            }
        }
        clip.updateDuration();
        packed.compress(clip, skeleton);
    }
};

void sampleClip(bench::State& state, const Clip& clip, const Skeleton& skeleton) {
    Pose pose;
    f32 time = 0.0f;
    while (state.keepRunning()) {
        clip.sample(clip.wrap(time), skeleton, pose);
        time += 0.0167f;
    }
    state.setItemsProcessed(kJoints);
}

void skin(bench::State& state, bool dual) {
    const Fixture f;
    geometry::Mesh mesh;
    for (u32 i = 0; i < kVertices; ++i) {
        const u16 j = static_cast<u16>(i % (kJoints - 3));
        mesh.positions.push(Vec3{0.1f, static_cast<f32>(j) * 0.1f, 0});
        mesh.normals.push(Vec3{1, 0, 0});
        mesh.joints.push(geometry::JointIndices{{j, static_cast<u16>(j + 1), static_cast<u16>(j + 2), static_cast<u16>(j + 3)}});
        mesh.weights.push(Vec4{0.4f, 0.3f, 0.2f, 0.1f});
    }
    Pose pose;
    f.clip.sample(0.7f, f.skeleton, pose);
    Array<Transform> model;
    model.resize(kJoints);
    localToModel(f.skeleton, pose.joints.span(), model.span());
    Mat4 matrices[kJoints];
    DualQuat duals[kJoints];
    skinningMatrices(f.skeleton, model.span(), matrices);
    skinningDualQuats(f.skeleton, model.span(), duals);
    Array<Vec3> positions, normals;
    positions.resize(kVertices);
    normals.resize(kVertices);
    const SkinnedVertices out{positions.span(), normals.span(), {}};
    while (state.keepRunning()) {
        if (dual) skinDualQuat(mesh, duals, out);
        else skinLinear(mesh, matrices, out);
    }
    state.setItemsProcessed(kVertices);
}

} // namespace

NT_BENCHMARK(Animation, SampleKeyframes64Joints) {
    const Fixture f;
    sampleClip(state, f.clip, f.skeleton);
}
NT_BENCHMARK(Animation, SampleCompressed64Joints) {
    const Fixture f;
    sampleClip(state, f.packed, f.skeleton);
}
NT_BENCHMARK(Animation, BlendAndLocalToModel64Joints) {
    const Fixture f;
    Pose a, b, out;
    f.clip.sample(0.3f, f.skeleton, a);
    f.clip.sample(1.1f, f.skeleton, b);
    Array<Transform> model;
    model.resize(kJoints);
    while (state.keepRunning()) {
        blend(a, b, 0.4f, out);
        localToModel(f.skeleton, out.joints.span(), model.span());
    }
    state.setItemsProcessed(kJoints);
}
NT_BENCHMARK(Animation, SkinLinear20kVertices) { skin(state, false); }
NT_BENCHMARK(Animation, SkinDualQuat20kVertices) { skin(state, true); }
