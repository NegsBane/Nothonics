#include <Nothonics/Characters/Climber.h>

#include <Nothonics/Animation/IK.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

using namespace animation;

namespace {

constexpr Vec3 kX{1, 0, 0}, kY{0, 1, 0};
constexpr f32 kArm = 0.53f;       // from the shoulder to the wrist of an arm that is not quite straight
constexpr f32 kBody = 0.36f;      // from the ladder to the hips
constexpr f32 kReaches = 1.48f;   // where the hands are on average, above where the body stands

// The same for those who are built in another way
f32 armOf(const Lengths& l) { return kArm * l.arms(); }
f32 bodyOf(const Lengths& l) { return l.usual ? kBody : kBody * lerp(1.0f, l.arms(), 0.7f) + 0.8f * max(l.deep, l.belly); }
f32 reachesOf(const Lengths& l) { return l.usual ? kReaches : l.shoulders() + 0.055f * l.arms(); }

Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }
f32 nearestTo(f32 x) { return floor(x + 0.5f); }
f32 eased(f32 t) { return t * t * (3.0f - 2.0f * t); }
f32 sideOf(u32 limb) { return limb % 2 ? 1.0f : -1.0f; }
Vec3 unit(Vec3 v, Vec3 otherwise) { const f32 far = length(v); return far > 1e-4f ? v * (1.0f / far) : otherwise; }

} // namespace

Climber::Hold Climber::holdOf(u32 limb, i32 index, Vec3 feet, f32 size) const {
    const Vec3 right = cross(m_ahead, kY);
    const f32 side = sideOf(limb), y = m_ladder.rung.y + m_ladder.next.y * static_cast<f32>(index);
    if (limb < 2) {
        if (index < static_cast<i32>(m_ladder.rungs)) return {onRails(y) + right * (side * min(0.17f * size, 0.5f * m_ladder.width - 0.06f)), On::Rung};
        return {onRails(min(y, m_ladder.ends.y - 0.07f)) + right * (side * 0.5f * m_ladder.width), On::Rail};
    }
    const Vec3 aside = right * (side * min(max(0.1f, built.aside * 0.9f) * size, 0.5f * m_ladder.width - 0.06f));
    if (index < 0) return {Vec3{feet.x, m_ladder.foot.y, feet.z} + aside, On::Ground};
    // A foot that comes near the floor above goes over its edge
    if (y > m_ladder.top.y - 0.5f * m_ladder.next.y || index >= static_cast<i32>(m_ladder.rungs)) return {onRails(m_ladder.top.y) + m_ahead * (0.2f * size) + aside, On::Ground};
    return {onRails(y) + aside, On::Rung};
}

void Climber::update(f32 dt, const runtime::Ladder* ladder, const Transform& place, f32 size, bool over, Span<const Transform> shown) {
    const bool on = ladder && ladder->rungs > 1 && ladder->next.y > 0.05f;
    if (on) m_ladder = *ladder, m_place = place, m_size = size, m_ahead = unit(Vec3{ladder->top.x - ladder->foot.x, 0, ladder->top.z - ladder->foot.z}, {0, 0, -1});
    else if (!climbs()) return static_cast<void>(m_started = false);
    else m_place = place;
    const Transform back = inverse(m_place);
    const Vec3 feet = back.transformPoint({});
    const f32 speed = m_started && dt > 0.0f ? abs(feet.y - m_height) / dt : 0.0f, step = m_ladder.next.y;
    m_height = feet.y;
    // A grown human leaves out a rung each time, so that the hands are never side by side; short arms take one after the other
    const f32 stride = size > 0.85f ? 2.0f : 1.0f, half = 0.5f * stride;
    const f32 reaches = reachesOf(built), arm = armOf(built);
    // The feet are whole rungs below the hands: a hand moves with the foot of the other side
    const f32 above = max(nearestTo((reaches - (size > 0.85f ? 0.3f : 0.22f)) * size / step), 1.0f), low = reaches * size - above * step;
    for (u32 i = 0; i < 4; ++i) {
        Limb& limb = m_limbs[i];
        const bool hand = i < 2;
        // Which of its rungs is the nearest to where this one would be
        const f32 own = hand ? (i ? half : 0.0f) : (i == 2 ? half : 0.0f) - above, first = floor(own);
        const f32 at = (feet.y + low - m_ladder.rung.y) / step + (hand ? above : 0.0f) - (own - first);
        const i32 nearest = max(static_cast<i32>(nearestTo(first + stride * nearestTo((at - first) / stride))), hand ? 0 : -1);
        if (on && !m_started) {
            limb = {};
            limb.index = nearest, limb.t = 0.0f, limb.lasts = 0.32f, limb.from = back.transformPoint(hand ? shown[i ? kWristR : kWristL].transformPoint(built.grip()) : shown[i == 3 ? kAnkleR : kAnkleL].translation - Vec3{0, built.ankle, 0});
            limb.to = holdOf(i, nearest, feet, size), limb.was = limb.to.on;
        } else if (on && !over && abs(at - static_cast<f32>(limb.index)) > half + 0.12f && nearest != limb.index) {
            limb.index = nearest;
            // The end of the rails, and the floor above, are the same place for all that lie beyond
            if (distance(holdOf(i, nearest, feet, size).at, limb.to.at) > 0.02f) limb.from = back.transformPoint(limb.at), limb.was = limb.to.on, limb.t = 0.0f, limb.lasts = clamp(0.5f * stride * step / max(speed, 0.01f), 0.1f, 0.28f);
        }
        limb.to = holdOf(i, limb.index, feet, size);
        limb.t = min(limb.t + dt / limb.lasts, 1.0f);
        const f32 t = eased(limb.t), swing = sin(kPi * limb.t) * size;
        limb.at = m_place.transformPoint(lerp(limb.from, limb.to.at, t) - m_ahead * (swing * 0.06f) + Vec3{0, hand ? 0.0f : swing * 0.03f, 0});
        // While they step over the edge a hand holds what it can reach before the shoulder
        bool holds = on && !over;
        if (hand && on && over) {
            const Vec3 off = limb.at - shown[i ? kShoulderR : kShoulderL].translation;
            const f32 ahead = dot(off, m_place.rotation.rotate(m_ahead)), far = length(off);
            holds = limb.holds ? ahead > -0.1f && far < arm + 0.13f : ahead > 0.05f && far < arm + 0.05f;
        }
        limb.holds = holds;
        limb.weight = clamp(limb.weight + (holds ? dt / 0.24f : -dt / 0.2f), 0.0f, 1.0f);
    }
    m_body = clamp(m_body + (on && !over ? dt / 0.2f : -dt / 0.28f), 0.0f, 1.0f);
    m_phase = (feet.y - m_ladder.rung.y) / step;
    m_started = on, m_follows = 1.0f - exp(-20.0f * dt);
}

bool Climber::holds(u32 limb, Vec3& at) const {
    at = m_limbs[limb].at;
    return m_limbs[limb].holds && m_limbs[limb].t >= 1.0f && m_limbs[limb].weight >= 1.0f;
}

void Climber::pose(const Skeleton& skeleton, Pose& pose, Span<Transform> model) {
    if (!climbs()) return;
    const f32 weight = eased(m_body);
    const Vec3 ahead = m_place.rotation.rotate(m_ahead), axis = cross(kY, ahead);
    const f32 slope = dot(m_ladder.next, m_ahead) / m_ladder.next.y;
    // The hips before the ladder, as near as arms want it, and never higher than the legs reach
    const f32 hipsAt = built.usual ? 0.93f : built.ankle + built.high + built.below - 0.03f, leg = built.usual ? 0.78f : built.high + built.below - 0.095f * built.legs();
    const Vec3 middle = m_place.transformPoint(onRails(m_height + hipsAt * m_size));
    f32 high = hipsAt;
    for (u32 i = 2; i < 4; ++i) high = min(high, lerp(high, m_limbs[i].at.y + built.ankle + leg, m_limbs[i].weight));
    Transform& hips = pose.joints[kHips];
    hips.translation = lerp(hips.translation, Vec3{middle.x, high, middle.z} - ahead * bodyOf(built), weight);
    const Transform standing[] = {pose.joints[kSpine], pose.joints[kChest], pose.joints[kNeck], pose.joints[kHead]};
    const Quat stood = hips.rotation;
    const auto bent = [&](f32 bend) {
        const auto put = [&](u32 joint, Quat was, Quat to) { pose.joints[joint].rotation = slerp(was, to, weight); };
        const f32 sway = 0.05f * sin(m_phase * kHalfPi);
        put(kHips, stood, about(axis, atan(slope) + 0.05f + 0.35f * bend)), put(kSpine, standing[0].rotation, about({0, 0, 1}, sway) * about(kX, -0.4f * bend)), put(kChest, standing[1].rotation, about({0, 0, 1}, -0.5f * sway) * about(kX, 0.04f - 0.4f * bend));
        put(kNeck, standing[2].rotation, about(kX, 0.1f + 0.3f * bend)), put(kHead, standing[3].rotation, about(kX, 0.18f + 0.3f * bend));
        localToModel(skeleton, pose.joints.span(), model);
        f32 far = 0.0f;
        for (u32 i = 0; i < 2; ++i) far = max(far, (length(m_limbs[i].at - model[i ? kShoulderR : kShoulderL].translation) - armOf(built) - 0.06f) * m_limbs[i].weight);
        return far;
    };
    // Rails that end low are held bent over them
    f32 bend = 0.0f;
    for (u32 round = 0; round < 4; ++round) {
        const f32 far = bent(bend);
        if (far <= 0.0f) break;
        bend = min(bend + far * 1.8f, 1.1f);
    }
    m_bend += (bend - m_bend) * m_follows;
    bent(m_bend);
    holdOn(skeleton, pose, model);
}

void Climber::holdOn(const Skeleton& skeleton, Pose& pose, Span<Transform> model) const {
    if (!climbs()) return;
    const Vec3 ahead = m_place.rotation.rotate(m_ahead), right = cross(ahead, kY), rail = unit(m_place.rotation.rotate(m_ladder.next), kY);
    const Quat faces = about(kY, atan2(-ahead.x, -ahead.z));
    for (u32 i = 2; i < 4; ++i) {
        const Limb& limb = m_limbs[i];
        if (limb.weight <= 0.0f) continue;
        const f32 side = sideOf(i), rung = lerp(limb.was == On::Rung ? 1.0f : 0.0f, limb.to.on == On::Rung ? 1.0f : 0.0f, eased(limb.t));
        // On a rung they stand with the ball of the foot, the heel behind it
        const u32 ankle = i == 3 ? kAnkleR : kAnkleL;
        const Vec3 to = limb.at + kY * (built.ankle + 0.02f * rung) - ahead * (built.ball * rung), hip = model[ankle - 2].translation;
        const Quat turned = faces * about(kY, -0.12f * side) * about(kX, 0.12f * rung);
        applyTwoBone(skeleton, pose, model, ankle, to, (hip + to) * 0.5f + ahead * 0.5f + right * (0.4f * side) + kY * 0.25f, limb.weight, &turned);
    }
    for (u32 i = 0; i < 2; ++i) {
        const Limb& limb = m_limbs[i];
        if (limb.weight <= 0.0f) continue;
        const f32 side = sideOf(i), upright = lerp(limb.was == On::Rail ? 1.0f : 0.0f, limb.to.on == On::Rail ? 1.0f : 0.0f, eased(limb.t));
        const u32 wrist = i ? kWristR : kWristL, elbow = wrist - 1, shoulder = wrist - 2;
        const Vec3 root = model[shoulder].translation;
        // The fingers go on where the forearm points, around what they hold: a rung with the thumbs inside, a rail with the thumbs up
        const Vec3 along = unit(limb.at - (root - kY * 0.26f + right * (side * 0.1f)), ahead) + ahead * 0.5f;
        const auto around = [&](Vec3 bar) {
            const Vec3 z = bar, y = -unit(along - bar * dot(along, bar), ahead);
            return Quat::fromMat3(Mat3::fromColumns(cross(y, z), y, z));
        };
        const Quat turned = slerp(around(right * side), around(-rail), upright);
        applyTwoBone(skeleton, pose, model, wrist, limb.at - turned.rotate(built.grip() + Vec3{-0.015f * side, 0, 0}), root + right * (side * 0.45f) - kY * 0.6f - ahead * 0.1f, limb.weight, &turned);
        // Half of the wrist's turn happens in the forearm, as in real ones
        const Quat bone = model[elbow].rotation, hand = model[wrist].rotation, local = conjugate(bone) * hand;
        const Quat rolled = bone * about(kY, wrapAngle(2.0f * atan2(local.y, local.w)) * 0.5f);
        pose.joints[elbow].rotation = conjugate(model[shoulder].rotation) * rolled, pose.joints[wrist].rotation = conjugate(rolled) * hand;
        model[elbow].rotation = rolled;
    }
}

} // namespace nt::characters
