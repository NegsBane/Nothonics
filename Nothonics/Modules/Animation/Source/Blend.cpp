#include <Nothonics/Animation/Blend.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::animation {

namespace {

Transform mix(const Transform& a, const Transform& b, f32 t) {
    if (t <= 0.0f) return a;
    if (t >= 1.0f) return b;
    return {lerp(a.translation, b.translation, t), nlerp(a.rotation, b.rotation, t), lerp(a.scale, b.scale, t)};
}
f32 morphOf(const Pose& p, u32 i) { return i < p.morphs.size() ? p.morphs[i] : 0.0f; }

} // namespace

void JointMask::set(const Skeleton& skeleton, u32 joint, f32 weight, u32 blendDepth) {
    weights.resize(skeleton.jointCount());
    Array<u32> depth;
    depth.resize(skeleton.jointCount());
    for (u32 i = joint; i < skeleton.jointCount(); ++i) {
        if (i != joint) {
            if (skeleton.parents[i] < static_cast<i32>(joint) || depth[static_cast<u32>(skeleton.parents[i])] == 0) continue;
            depth[i] = depth[static_cast<u32>(skeleton.parents[i])];
        }
        depth[i] += 1;
        weights[i] = blendDepth == 0 ? weight : weight * min(static_cast<f32>(depth[i]) / static_cast<f32>(blendDepth + 1), 1.0f);
    }
}

void blend(const Pose& a, const Pose& b, f32 t, Pose& out, const JointMask* mask) {
    const u32 joints = min(a.joints.size(), b.joints.size()), morphs = max(a.morphs.size(), b.morphs.size());
    out.joints.resize(joints);
    for (u32 i = 0; i < joints; ++i) out.joints[i] = mix(a.joints[i], b.joints[i], mask ? t * (*mask)[i] : t);
    if (out.morphs.size() < morphs) out.morphs.resize(morphs); // `a` or `b` may be `out`
    for (u32 i = 0; i < morphs; ++i) out.morphs[i] = lerp(morphOf(a, i), morphOf(b, i), t);
}

void blend(Span<const Pose* const> poses, Span<const f32> weights, Pose& out) {
    f32 total = 0.0f;
    u32 joints = kNoJoint, morphs = 0;
    for (u32 p = 0; p < poses.size(); ++p) {
        total += weights[p];
        joints = min(joints, poses[p]->joints.size());
        morphs = max(morphs, poses[p]->morphs.size());
    }
    if (poses.empty() || total <= 0.0f) return;
    out.joints.resize(joints);
    if (out.morphs.size() < morphs) out.morphs.resize(morphs);
    for (u32 i = 0; i < joints; ++i) {
        Transform sum{{}, Quat{0, 0, 0, 0}, {}};
        const Quat first = poses[0]->joints[i].rotation;
        for (u32 p = 0; p < poses.size(); ++p) {
            const Transform& j = poses[p]->joints[i];
            const f32 w = weights[p] / total;
            sum.translation += j.translation * w;
            sum.scale += j.scale * w;
            sum.rotation = sum.rotation + j.rotation * (dot(j.rotation, first) < 0.0f ? -w : w);
        }
        sum.rotation = normalize(sum.rotation);
        out.joints[i] = sum;
    }
    for (u32 i = 0; i < morphs; ++i) {
        f32 sum = 0.0f;
        for (u32 p = 0; p < poses.size(); ++p) sum += morphOf(*poses[p], i) * weights[p] / total;
        out.morphs[i] = sum;
    }
}

void makeAdditive(const Pose& pose, const Pose& reference, Pose& out) {
    const u32 joints = min(pose.joints.size(), reference.joints.size()), morphs = max(pose.morphs.size(), reference.morphs.size());
    out.joints.resize(joints);
    if (out.morphs.size() < morphs) out.morphs.resize(morphs);
    for (u32 i = 0; i < joints; ++i) {
        const Transform &p = pose.joints[i], &r = reference.joints[i];
        const Vec3 scale{r.scale.x != 0.0f ? p.scale.x / r.scale.x : 1.0f, r.scale.y != 0.0f ? p.scale.y / r.scale.y : 1.0f, r.scale.z != 0.0f ? p.scale.z / r.scale.z : 1.0f};
        out.joints[i] = Transform{p.translation - r.translation, conjugate(r.rotation) * p.rotation, scale};
    }
    for (u32 i = 0; i < morphs; ++i) out.morphs[i] = morphOf(pose, i) - morphOf(reference, i);
}

void addPose(const Pose& base, const Pose& additive, f32 weight, Pose& out, const JointMask* mask) {
    const u32 joints = base.joints.size(), morphs = max(base.morphs.size(), additive.morphs.size());
    out.joints.resize(joints);
    if (out.morphs.size() < morphs) out.morphs.resize(morphs);
    for (u32 i = 0; i < joints; ++i) {
        Transform t = base.joints[i];
        const f32 w = mask ? weight * (*mask)[i] : weight;
        if (w != 0.0f && i < additive.joints.size()) {
            const Transform& d = additive.joints[i];
            t.translation += d.translation * w;
            t.rotation = normalize(t.rotation * (w == 1.0f ? d.rotation : slerp(Quat{}, d.rotation, w)));
            t.scale = t.scale * lerp(Vec3{1, 1, 1}, d.scale, w);
        }
        out.joints[i] = t;
    }
    for (u32 i = 0; i < morphs; ++i) out.morphs[i] = morphOf(base, i) + morphOf(additive, i) * weight;
}

void makeAdditiveClip(const KeyframeClip& source, const Skeleton& skeleton, f32 referenceTime, KeyframeClip& out) {
    KeyframeClip clip = source;
    Pose reference;
    source.sample(referenceTime, skeleton, reference);
    clip.joints.resize(skeleton.jointCount());
    for (u32 j = 0; j < clip.joints.size(); ++j) {
        const Transform& r = reference.joints[j];
        JointTracks& t = clip.joints[j];
        // Tangents of cubic tracks change by the linear part only.
        const bool cubicT = t.translation.interpolation == Interpolation::Cubic;
        for (u32 k = 0; k < t.translation.values.size(); ++k) {
            if (!cubicT || k % 3 == 1) t.translation.values[k] -= r.translation;
        }
        const Quat back = conjugate(r.rotation);
        for (Quat& q : t.rotation.values) q = back * q;
        for (Vec3& s : t.scale.values) s = s / r.scale;
        // What the clip leaves alone does not differ from anything.
        if (t.translation.empty()) t.translation.key(0.0f, Vec3{});
        if (t.rotation.empty()) t.rotation.key(0.0f, Quat{});
        if (t.scale.empty()) t.scale.key(0.0f, Vec3{1, 1, 1});
    }
    for (u32 m = 0; m < clip.morphs.size(); ++m) {
        const bool cubic = clip.morphs[m].interpolation == Interpolation::Cubic;
        for (u32 k = 0; k < clip.morphs[m].values.size(); ++k) {
            if (!cubic || k % 3 == 1) clip.morphs[m].values[k] -= reference.morphs[m];
        }
    }
    out = static_cast<KeyframeClip&&>(clip);
}

void Inertializer::start(const Pose& previous, const Pose& next, f32 duration) {
    makeAdditive(previous, next, m_offset);
    m_time = 0.0f;
    m_duration = duration;
}
void Inertializer::apply(Pose& pose, f32 dt) {
    if (!active()) return;
    // Starts at the full difference and ends flat (a quintic with no speed or acceleration at both ends).
    const f32 t = m_time / m_duration;
    addPose(pose, m_offset, 1.0f - t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f), pose);
    m_time += dt;
}

} // namespace nt::animation
