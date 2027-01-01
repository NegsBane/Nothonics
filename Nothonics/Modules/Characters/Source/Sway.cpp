#include <Nothonics/Characters/Sway.h>

#include <Nothonics/Characters/Humanoid.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

namespace {
constexpr u32 kCarries[5] = {kHips, kThighL, kThighR, kKneeL, kKneeR};
constexpr f32 kStep = 1.0f / 60.0f;
constexpr f32 kBetween[] = {0.5f, 0.75f}; // of a bone: where cloth is pushed besides its end
constexpr u32 kSteps = 4; // in one frame: below 15 frames a second it swings more slowly instead of tearing

bool nearTo(const physics::RoundedCone& limb, Vec3 point, f32 margin) {
    const Vec3 middle = (limb.a + limb.b) * 0.5f;
    const f32 reach = length(limb.b - limb.a) * 0.5f + max(limb.radiusA, limb.radiusB) + margin;
    return lengthSquared(point - middle) < reach * reach;
}
} // namespace

void Sway::setup(const animation::Skeleton& skeleton, Span<const SwayChain> chains, Span<const physics::RoundedCone> body, u32 legs) {
    const Array<Bone> had = move(m_bones);
    m_bones.clear(), m_chains.clear();
    for (const SwayChain& chain : chains) {
        if (chain.count == 0 || chain.first + chain.count > skeleton.jointCount() || m_bones.size() + chain.count > kMost) continue;
        const u32 number = m_chains.size();
        m_chains.push(chain);
        for (u32 i = 0; i < chain.count; ++i) {
            Bone& bone = m_bones.emplace();
            bone.joint = chain.first + i, bone.chain = number, bone.place = i;
            for (u32 k = 0; k + 1 < m_bones.size(); ++k) {
                if (static_cast<i32>(m_bones[k].joint) == skeleton.parents[bone.joint]) bone.above = static_cast<i32>(k);
            }
            // To the next joint; the last one goes on as the one before it
            bone.along = i + 1 < chain.count ? skeleton.rest[bone.joint + 1].translation : conjugate(skeleton.rest[bone.joint].rotation).rotate(skeleton.rest[bone.joint].translation);
            if (i + 1 == chain.count && i == 0) bone.along = {0, -0.1f, 0};
            bone.length = length(bone.along);
            if (bone.length < 0.005f) bone.along = {0, -0.03f, 0}, bone.length = 0.03f;
        }
    }
    bool same = had.size() == m_bones.size();
    for (u32 i = 0; same && i < had.size(); ++i) same = had[i].joint == m_bones[i].joint;
    if (same) {
        for (u32 i = 0; i < had.size(); ++i) m_bones[i].at = had[i].at, m_bones[i].speed = had[i].speed, m_bones[i].turn = had[i].turn;
    } else m_awake = false;
    // Hair begins on the head and a tail in the hips: what is inside of a part of the body at rest may be there
    if (body.empty()) return;
    Array<Transform> still;
    still.resize(skeleton.jointCount());
    animation::localToModel(skeleton, skeleton.rest.span(), still.span());
    const bool legged = skeleton.jointCount() >= kJointCount;
    for (u32 i = 0; i < 5 && legged; ++i) m_still[i] = inverse(still[kCarries[i]]);
    const f32 knee = legged ? still[kKneeR].translation.y : 0.0f;
    for (u32 i = 0; i < 32; ++i) m_axes[i] = i < body.size() && length(body[i].b - body[i].a) > 1e-3f ? normalize(body[i].b - body[i].a) : Vec3{};
    for (Bone& bone : m_bones) {
        const f32 room = m_chains[bone.chain].radius * (m_chains[bone.chain].around ? 0.3f : 1.0f);
        bone.through = m_chains[bone.chain].passes;
        if (const Vec3 rests = still[bone.joint].transformPoint(bone.along) * Vec3{1, 0, 1}; length(rests) > 0.02f) bone.side = normalize(rests);
        if (m_chains[bone.chain].around) {
            bone.through = ~legs, bone.rests = still[bone.joint].transformPoint(bone.along);
            bone.near[0] = smoothstep(0.15f, 0.0f, bone.rests.x), bone.near[1] = smoothstep(-0.15f, 0.0f, bone.rests.x), bone.low = smoothstep(knee - 0.01f, knee - 0.16f, bone.rests.y);
        }
        for (u32 i = 0; i < body.size() && i < 32; ++i) {
            Vec3 end = still[bone.joint].transformPoint(bone.along);
            if (m_chains[bone.chain].close) {
                const auto from = [&](Vec3 p) {
                    const Vec3 way = body[i].b - body[i].a;
                    const f32 t = clamp(dot(p - body[i].a, way) / max(lengthSquared(way), 1e-8f), 0.0f, 1.0f);
                    return distance(p, body[i].a + way * t) - lerp(body[i].radiusA, body[i].radiusB, t);
                };
                // (The last one has no joint at its end, only a guess that may lie inside)
                f32 far = from(end);
                if (far < 0.003f) far = from(still[bone.joint].translation);
                bone.room[i] = clamp(far, 0.0f, room);
                if (far < 0.003f) bone.through |= 1u << i;
                continue;
            }
            // A beard hangs before the chest, however broad that is
            const bool beard = !m_chains[bone.chain].around && end.z < -0.05f && end.y > still[bone.joint].translation.y * 0.5f;
            if (physics::pushOut(body[i], room * 0.5f, end) && !beard) bone.through |= 1u << i;
        }
    }
}

void Sway::update(f32 dt, const animation::Skeleton& skeleton, const Around& around, Span<Transform> pose, Span<Transform> model) {
    if (m_bones.empty()) return;
    const f32 size = max(around.place.scale.x, 1e-3f);
    // As if the person were as large as the skeleton: lengths are its own
    const Transform now{around.place.translation / size, around.place.rotation, Vec3{1.0f}};

    // What it hangs on, and where it would be if nothing moved it
    const auto stands = [&](Bone& bone, Vec3 head, Quat above) {
        bone.turn = above * skeleton.rest[bone.joint].rotation;
        bone.at = head + bone.turn.rotate(bone.along), bone.speed = {};
    };
    const auto rooted = [&](const Bone& bone, const Transform& place, Vec3& head, Quat& above) {
        const Transform& on = model[static_cast<u32>(skeleton.parents[bone.joint])];
        head = place.transformPoint(on.transformPoint(skeleton.rest[bone.joint].translation)), above = place.rotation * on.rotation;
    };
    const auto headOf = [&](const Bone& bone, const Transform& place, Vec3& head, Quat& above) {
        if (bone.above < 0) return rooted(bone, place, head, above);
        const Bone& up = m_bones[static_cast<u32>(bone.above)];
        above = up.turn;
        // At the end of the one above, or beside it where a chain begins on another
        head = bone.place > 0 ? up.at : up.at - up.turn.rotate(up.along) + up.turn.rotate(skeleton.rest[bone.joint].translation);
    };

    const Vec3 moved = now.translation - m_before.translation;
    if (!m_awake) {
        for (Bone& bone : m_bones) {
            Vec3 head;
            Quat above;
            headOf(bone, now, head, above);
            stands(bone, head, above);
        }
        m_before = now, m_awake = true, m_left = 0.0f, m_rode = {};
    } else if (length(moved) > 1.0f + 14.0f * dt / size) { // somewhere else all at once: it comes along as it is
        const Quat turned = now.rotation * conjugate(m_before.rotation);
        for (Bone& bone : m_bones) bone.at = now.translation + turned.rotate(bone.at - m_before.translation), bone.speed = turned.rotate(bone.speed), bone.turn = turned * bone.turn;
        m_before = now;
    }
    m_left += min(dt, kStep * static_cast<f32>(kSteps));
    const u32 steps = min(static_cast<u32>(m_left / kStep + 0.5f), kSteps);
    m_left -= static_cast<f32>(steps) * kStep;
    // Which side of a limb is which: a thigh that lies level has its front on top
    Quat turned[32];
    const u32 known = min(static_cast<u32>(around.body.size()), 32u);
    for (u32 i = 0; i < known; ++i) {
        const Vec3 axis = around.body[i].b - around.body[i].a;
        if (lengthSquared(m_axes[i]) > 0.5f && length(axis) > 1e-3f) turned[i] = Quat::fromTo(m_axes[i], normalize(axis));
    }
    // Legs carry along the cloth that lies on them: a knee that comes forward what is before it, thighs that lie level the lap, and a heel
    // that goes back what is behind it
    if (model.size() >= kJointCount) {
        Transform carry[5];
        for (u32 i = 0; i < 5; ++i) carry[i] = model[kCarries[i]] * m_still[i];
        for (Bone& bone : m_bones) {
            if (!m_chains[bone.chain].around) continue;
            const Vec3 hangs = carry[0].transformPoint(bone.rests), out = carry[0].rotation.rotate(bone.side);
            Vec3 sum{};
            f32 all = 1e-6f;
            for (u32 leg = 0; leg < 2; ++leg) {
                const Vec3 off = lerp(carry[1 + leg].transformPoint(bone.rests), carry[3 + leg].transformPoint(bone.rests), bone.low) - hangs;
                // Outward is between what it is for the hips and what it is for this leg: a lap has its front on top
                const Vec3 outward = normalize(out + lerp(carry[1 + leg].rotation.rotate(bone.side), carry[3 + leg].rotation.rotate(bone.side), 0.5f * bone.low) + Vec3{0, 1e-3f, 0});
                const Vec3 push = (off + outward * 0.04f) * (saturate(2.2f * dot(off, outward) / max(length(off), 1e-4f)) * bone.near[leg]);
                const f32 weight = lengthSquared(push);
                sum += push * weight, all += weight;
            }
            const Vec3 push = sum / all;
            bone.carried = now.transformPoint(hangs + push), bone.pull = saturate(length(push) / 0.08f);
        }
    }
    const Vec3 rides = steps > 0 ? (now.translation - m_before.translation) / (static_cast<f32>(steps) * kStep) : Vec3{}; // how fast all of it goes
    if (steps > 0) {
        // (Not straight up: who jumps leaves their hair behind)
        const Vec3 change{rides.x - m_rode.x, 0.0f, rides.z - m_rode.z};
        for (Bone& bone : m_bones) bone.speed += change * m_chains[bone.chain].carried;
        m_rode = rides;
    }
    const Vec3 up = now.rotation.rotate({0, 1, 0});
    for (u32 step = 1; step <= steps; ++step) {
        const f32 part = static_cast<f32>(step) / static_cast<f32>(steps);
        const Transform place{lerp(m_before.translation, now.translation, part), nlerp(m_before.rotation, now.rotation, part), Vec3{1.0f}};
        const Transform back = inverse(place);
        m_time = modulo(m_time + kStep, 1000.0f);
        for (Bone& bone : m_bones) {
            const SwayChain& chain = m_chains[bone.chain];
            Vec3 head;
            Quat above;
            headOf(bone, place, head, above);
            Quat holds = above * skeleton.rest[bone.joint].rotation;
            if (chain.wag > 0.0f) {
                const f32 share = 1.7f * chain.wag / static_cast<f32>(chain.count), late = 0.55f * static_cast<f32>(bone.place), slow = 0.75f + 0.25f * sin(m_time * 0.23f + static_cast<f32>(bone.chain));
                holds = Quat::fromAxisAngle(up, share * slow * (sin(m_time * 1.35f + static_cast<f32>(bone.chain) * 1.9f - late) + 0.25f * sin(m_time * 3.1f - late * 1.6f))) * holds;
            }
            Vec3 wanted = head + holds.rotate(bone.along);
            if (const Vec3 way = bone.carried - head; bone.pull > 0.0f && length(way) > 1e-3f) wanted = lerp(wanted, head + way * (bone.length / length(way)), bone.pull);
            // A spring that never pulls farther than to where it wants to be, however stiff it is
            const f32 stiff = saturate(chain.stiffness), pull = lerp(6.0f, 60.0f, stiff) + 1500.0f * stiff * stiff * stiff + 900.0f * bone.pull, spring = pull * kStep / (1.0f + pull * kStep * kStep);
            // (From where it has come along to by now: else it would hang ahead of whoever runs)
            Vec3 speed = bone.speed + (wanted - bone.at - rides * kStep) * spring;
            speed.y -= 9.81f * chain.gravity * kStep * (1.0f - 0.7f * bone.pull);
            if (chain.wind > 0.0f) speed += ((around.wind + Vec3{sin(m_time * 0.7f + static_cast<f32>(bone.chain)), 0.0f, cos(m_time * 0.9f)} * 0.25f) / size - speed) * (1.0f - exp(-3.2f * chain.wind * kStep));
            speed = rides + (speed - rides) * exp(-lerp(1.2f, 26.0f, saturate(chain.damping)) * kStep);
            Vec3 end = bone.at + speed * kStep;
            const auto held = [&] {
                const Vec3 way = end - head;
                const f32 far = length(way);
                end = far > 1e-5f ? head + way * (bone.length / far) : wanted;
            };
            held();
            if (chain.radius > 0.0f && bone.pull < 0.75f) { // what a leg carries is where it should be
                const Vec3 from = back.transformPoint(head);
                Vec3 local = back.transformPoint(end);
                bool pushed = false;
                // How far a point has to go to be outside, on its own side of each limb
                const auto outside = [&](Vec3& point) {
                    const Vec3 began = point;
                    const bool strict = chain.around && bone.pull < 0.2f;
                    for (u32 i = 0; i < around.body.size(); ++i) {
                        const physics::RoundedCone& limb = around.body[i];
                        f32 room = chain.radius;
                        if (chain.close && i < 32) {
                            // Where the body has come closer to its beginning, its end cannot be as far away without standing up
                            const Vec3 axis = limb.b - limb.a;
                            const f32 t = clamp(dot(from - limb.a, axis) / max(lengthSquared(axis), 1e-8f), 0.0f, 1.0f);
                            room = min(bone.room[i], max(distance(from, limb.a + axis * t) - lerp(limb.radiusA, limb.radiusB, t), 0.0f) + 0.35f * bone.length);
                            // A head that nods or sits a little lower brings its hair along. The limbs are rough: what gives way to each of these
                            // centimeters would stand off from the shoulders and be bent sharply
                            room = max(room - chain.give, -chain.give);
                        }
                        if ((i < 32 && bone.through >> i & 1u) || !nearTo(limb, point, strict ? room + 0.12f : room)) continue;
                        const Vec3 was = point, side = i < known ? turned[i].rotate(bone.side) : normalize(bone.side + Vec3{0, 1.0f, 0}); // what is no part of the body is below it
                        f32 along = 0.0f;
                        if (!physics::pushOut(limb, room, point, nullptr, &along)) {
                            // Cloth on the wrong side of a limb, without touching it
                            if (!strict) continue;
                            const Vec3 axis = limb.b - limb.a;
                            along = dot(point - limb.a, axis) / max(lengthSquared(axis), 1e-6f);
                            if (along < 0.08f || along > 0.95f || dot(point - lerp(limb.a, limb.b, along), side) >= 0.0f) continue;
                        } else if (dot(point - was, side) >= 0.0f || (chain.around && !strict)) continue;
                        // A leg that swings back would take a tail along to its front: that one goes through the leg, to the side where it belongs
                        const Vec3 way = lerp(limb.a, limb.b, along) + side * (lerp(limb.radiusA, limb.radiusB, along) + room) - was;
                        point = was + way * min(1.0f, (chain.around ? 0.06f : 0.035f) / max(length(way), 1e-4f));
                    }
                    return lengthSquared(point - began) > 1e-10f;
                };
                // Cloth is also pushed where it is between two joints: a knee would come through there
                if (chain.around) {
                    for (const f32 between : kBetween) {
                        Vec3 middle = lerp(from, local, between);
                        const Vec3 was = middle;
                        if (outside(middle)) local += (middle - was) * (1.0f / between), pushed = true;
                    }
                }
                pushed |= outside(local);
                if (const f32 floor = min(chain.radius, 0.02f); around.ground && local.y < floor) local.y = floor, pushed = true;
                if (pushed) {
                    const f32 was = max((end - head).y, (wanted - head).y) / bone.length;
                    end = place.transformPoint(local), held();
                    // What lies on a shoulder is not stood up by it: it rather sinks in a little
                    if (const Vec3 way = (end - head) / bone.length; chain.close && way.y > was + 0.3f && was < 0.6f) {
                        const f32 flat = sqrt(max(way.x * way.x + way.z * way.z, 1e-8f)), high = was + 0.3f, wide = sqrt(max(1.0f - high * high, 0.0f));
                        end = head + Vec3{way.x / flat * wide, high, way.z / flat * wide} * bone.length;
                    }
                }
            }
            bone.speed = (end - bone.at) / kStep;
            if (const f32 fast = length(bone.speed); fast > 30.0f) bone.speed *= 30.0f / fast;
            bone.at = end;
            bone.turn = normalize(Quat::fromTo(normalize(holds.rotate(bone.along)), normalize(end - head)) * holds);
        }
    }

    // The pose: at the place of this frame, also when no step was due
    const Quat into = conjugate(now.rotation);
    for (Bone& bone : m_bones) {
        const u32 parent = static_cast<u32>(skeleton.parents[bone.joint]);
        const Quat turn = into * bone.turn;
        pose[bone.joint] = Transform{skeleton.rest[bone.joint].translation, normalize(conjugate(model[parent].rotation) * turn), skeleton.rest[bone.joint].scale};
        model[bone.joint] = model[parent] * pose[bone.joint];
    }
    if (steps > 0) m_before = now;
}

} // namespace nt::characters
