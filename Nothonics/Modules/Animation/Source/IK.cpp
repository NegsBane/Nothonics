#include <Nothonics/Animation/IK.h>
#include <Nothonics/Core/Assert.h>
#include <Nothonics/Math/Geometry.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::animation {

namespace {

// The shortest turn from one direction to another (of any length).
Quat arc(Vec3 from, Vec3 to) { return lengthSquared(from) > 1e-16f && lengthSquared(to) > 1e-16f ? Quat::fromTo(normalize(from), normalize(to)) : Quat{}; }

// Turns a joint by a model-space rotation about its own position.
void turn(const Skeleton& skeleton, Pose& pose, Span<Transform> model, u32 joint, Quat rotation) {
    const i32 parent = skeleton.parents[joint];
    const Quat parentRotation = parent >= 0 ? model[static_cast<u32>(parent)].rotation : Quat{};
    pose.joints[joint].rotation = normalize(conjugate(parentRotation) * rotation * model[joint].rotation);
    updateModel(skeleton, pose.joints.span(), model, joint);
}
u32 parentOf(const Skeleton& skeleton, u32 joint) {
    NT_ASSERT(skeleton.parents[joint] >= 0, "IK: the chain is longer than the skeleton");
    return static_cast<u32>(skeleton.parents[joint]);
}
Quat limited(Quat q, f32 maxAngle) {
    if (q.w < 0.0f) q = -q;
    Vec3 axis;
    f32 angle;
    q.toAxisAngle(axis, angle);
    return angle > maxAngle ? Quat::fromAxisAngle(axis, maxAngle) : q;
}

} // namespace

Vec3 solveTwoBone(Vec3 a, Vec3 b, Vec3 c, Vec3 target, Vec3 pole, Vec3& middle) {
    const f32 upper = distance(a, b), lower = distance(b, c);
    const Vec3 toTarget = target - a;
    const f32 far = length(toTarget);
    const Vec3 direction = far > 1e-6f ? toTarget / far : normalize(c - a);
    // Between folded and straight.
    const f32 reach = clamp(far, abs(upper - lower) + 1e-5f, upper + lower);
    // The side the middle joint goes to: towards the pole, at right angles to the line.
    Vec3 side = pole - a;
    side -= direction * dot(side, direction);
    if (lengthSquared(side) < 1e-10f) {
        side = b - a;
        side -= direction * dot(side, direction);
    }
    if (lengthSquared(side) < 1e-10f) {
        Vec3 unused;
        orthonormalBasis(direction, side, unused);
    }
    side = normalize(side);
    const f32 along = (reach * reach + upper * upper - lower * lower) / (2.0f * reach);
    middle = a + direction * along + side * sqrt(max(upper * upper - along * along, 0.0f));
    return a + direction * reach;
}

f32 solveFabrik(Span<Vec3> p, Vec3 target, u32 iterations, f32 tolerance) {
    const u32 count = static_cast<u32>(p.size());
    if (count < 2) return 0.0f;
    Array<f32> lengths;
    f32 total = 0.0f;
    for (u32 i = 0; i + 1 < count; ++i) {
        lengths.push(distance(p[i], p[i + 1]));
        total += lengths[i];
    }
    const Vec3 root = p[0];
    auto place = [&](u32 moved, u32 fixed, f32 l) {
        const Vec3 d = p[moved] - p[fixed];
        const f32 size = length(d);
        p[moved] = p[fixed] + (size > 1e-9f ? d * (l / size) : Vec3{0, l, 0});
    };
    const f32 far = distance(root, target);
    if (far >= total) {
        const Vec3 direction = (target - root) / max(far, 1e-9f);
        for (u32 i = 1; i < count; ++i) p[i] = p[i - 1] + direction * lengths[i - 1];
        return far - total;
    }
    // A straight chain pointing at the target would never bend: help it.
    const Vec3 line = normalize(p[count - 1] - root);
    f32 bend = 0.0f;
    for (u32 i = 1; i + 1 < count; ++i) bend = max(bend, length(cross(line, p[i] - root)));
    if (count > 2 && bend < 1e-4f * total && length(cross(line, target - root)) < 1e-4f * total) {
        Vec3 side, unused;
        orthonormalBasis(line, side, unused);
        for (u32 i = 1; i + 1 < count; ++i) p[i] += side * (total * 0.01f);
    }
    for (u32 k = 0; k < iterations && distance(p[count - 1], target) > tolerance; ++k) {
        p[count - 1] = target;
        for (u32 i = count - 1; i-- > 0;) place(i, i + 1, lengths[i]);
        p[0] = root;
        for (u32 i = 1; i < count; ++i) place(i, i - 1, lengths[i - 1]);
    }
    return distance(p[count - 1], target);
}

void applyTwoBone(const Skeleton& skeleton, Pose& pose, Span<Transform> model, u32 end, Vec3 target, Vec3 pole, f32 weight, const Quat* endRotation) {
    if (weight <= 0.0f) return;
    const u32 middle = parentOf(skeleton, end), root = parentOf(skeleton, middle);
    const Vec3 a = model[root].translation, b = model[middle].translation, c = model[end].translation;
    const Quat wanted = endRotation ? nlerp(model[end].rotation, *endRotation, weight) : model[end].rotation;
    Vec3 knee;
    const Vec3 goal = solveTwoBone(a, b, c, lerp(c, target, min(weight, 1.0f)), pole, knee);
    turn(skeleton, pose, model, root, arc(b - a, knee - a));
    turn(skeleton, pose, model, middle, arc(model[end].translation - model[middle].translation, goal - model[middle].translation));
    turn(skeleton, pose, model, end, wanted * conjugate(model[end].rotation));
}

void applyFabrik(const Skeleton& skeleton, Pose& pose, Span<Transform> model, u32 root, u32 end, Vec3 target, f32 weight, f32 maxAngle) {
    if (weight <= 0.0f || root == end) return;
    Array<u32> chain;
    for (u32 j = end; j != root; j = parentOf(skeleton, j)) chain.push(j);
    chain.push(root);
    for (u32 i = 0; i < chain.size() / 2; ++i) swap(chain[i], chain[chain.size() - 1 - i]);
    Array<Vec3> positions;
    for (const u32 j : chain) positions.push(model[j].translation);
    solveFabrik(positions.span(), lerp(model[end].translation, target, min(weight, 1.0f)));
    for (u32 i = 0; i + 1 < chain.size(); ++i) {
        const Vec3 now = model[chain[i + 1]].translation - model[chain[i]].translation;
        const Quat before = pose.joints[chain[i]].rotation;
        turn(skeleton, pose, model, chain[i], arc(now, positions[i + 1] - model[chain[i]].translation));
        if (maxAngle < kPi) {
            pose.joints[chain[i]].rotation = normalize(before * limited(conjugate(before) * pose.joints[chain[i]].rotation, maxAngle));
            updateModel(skeleton, pose.joints.span(), model, chain[i]);
        }
    }
}

void applyLookAt(const Skeleton& skeleton, Pose& pose, Span<Transform> model, u32 joint, Vec3 forward, Vec3 target, f32 weight, f32 maxAngle, u32 spread) {
    if (weight <= 0.0f) return;
    const Vec3 animated = model[joint].rotation.rotate(normalize(forward));
    // Joints above take their share first; the joint itself does the rest, which also makes up for its
    // position having moved.
    Array<u32> chain;
    chain.push(joint);
    for (u32 i = 0; i < spread && skeleton.parents[chain.back()] >= 0; ++i) chain.push(static_cast<u32>(skeleton.parents[chain.back()]));
    for (u32 i = chain.size(); i-- > 0;) {
        const Vec3 now = model[joint].rotation.rotate(normalize(forward));
        const Vec3 direct = target - model[joint].translation;
        if (lengthSquared(direct) < 1e-12f) return;
        // Not farther from the animated direction than allowed.
        const Quat allowed = limited(arc(animated, normalize(direct)), maxAngle);
        const Quat whole = arc(now, slerp(Quat{}, allowed, min(weight, 1.0f)).rotate(animated));
        turn(skeleton, pose, model, chain[i], i == 0 ? whole : slerp(Quat{}, whole, 1.0f / static_cast<f32>(i + 1)));
    }
}

// --- Feet -------------------------------------------------------------------------------------------------

void FootPlacement::setup(u32 pelvis, Span<const Leg> legs) {
    m_pelvis = pelvis;
    m_legs.clear();
    for (const Leg& l : legs) m_legs.push(State{l, 0.0f, {0, 1, 0}});
    m_pelvisOffset = 0.0f;
    m_started = false;
}

void FootPlacement::apply(const Skeleton& skeleton, Pose& pose, Span<Transform> model, f32 dt, f32 weight, Ground ground) {
    if (m_legs.empty()) return;
    const f32 follow = settings.smoothTime > 0.0f && m_started ? 1.0f - exp(-dt / settings.smoothTime) : 1.0f;
    m_started = true;
    f32 lowest = 0.0f;
    Array<Transform> feet; // as animated
    for (State& s : m_legs) {
        const Transform& foot = model[s.leg.foot];
        feet.push(foot);
        f32 height = 0.0f;
        Vec3 normal{0, 1, 0};
        // The animation is made for flat ground at y = 0.
        const bool found = ground(foot.translation, height, normal) && height <= settings.maxRaise && height >= -settings.maxLower;
        s.offset += ((found ? height : 0.0f) - s.offset) * follow;
        s.normal = normalize(lerp(s.normal, found ? normal : Vec3{0, 1, 0}, follow));
        lowest = min(lowest, s.offset);
    }
    m_pelvisOffset = lowest;
    if (weight <= 0.0f) return;
    // The pelvis goes down with the lowest foot; the other legs bend more.
    const i32 parent = skeleton.parents[m_pelvis];
    Transform pelvis = model[m_pelvis];
    pelvis.translation.y += m_pelvisOffset * weight;
    pose.joints[m_pelvis] = parent >= 0 ? inverse(model[static_cast<u32>(parent)]) * pelvis : pelvis;
    updateModel(skeleton, pose.joints.span(), model, m_pelvis);
    for (u32 i = 0; i < m_legs.size(); ++i) {
        const State& s = m_legs[i];
        const Quat tilt = slerp(Quat{}, limited(arc(Vec3{0, 1, 0}, s.normal), settings.maxTilt), weight);
        const Quat rotation = tilt * feet[i].rotation;
        const Vec3 target = feet[i].translation + Vec3{0, s.offset * weight, 0};
        const u32 knee = parentOf(skeleton, s.leg.foot);
        const Vec3 pole = model[knee].translation + s.leg.kneeForward * 10.0f;
        applyTwoBone(skeleton, pose, model, s.leg.foot, target, pole, 1.0f, &rotation);
    }
}

} // namespace nt::animation
