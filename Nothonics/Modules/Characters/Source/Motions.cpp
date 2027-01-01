#include <Nothonics/Characters/Motions.h>

#include <Nothonics/Animation/IK.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

using namespace animation;

namespace {

Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }
constexpr Vec3 kUp{0, 1, 0};
constexpr u32 kHeaderBytes = 24, kClipBytes = 64, kNameBytes = 40;

u32 readU32(const u8* at) {
    u32 value;
    copyMemory(&value, at, sizeof(value));
    return value;
}
f32 readF32(const u8* at) {
    f32 value;
    copyMemory(&value, at, sizeof(value));
    return value;
}
Vec3 flat(Vec3 v) { return {v.x, 0, v.z}; }
f32 eased(f32 t) { return t * t * (3.0f - 2.0f * t); }

// Where the joints of a grown human are from their parents: Humanoid.cpp
constexpr f32 kThigh = -0.04f;
constexpr Vec3 kKnee{0, -0.42f, 0}, kAnkle{0, -0.415f, 0};
constexpr f32 kSwimSpeed = 1.5f; // m/s at which the recorded stroke is as quick as it was recorded
constexpr f32 kKicks = 2.25f;    // of each leg in a second of the stroke

} // namespace

// --- The file ------------------------------------------------------------------------------------------------------------

bool MotionSet::load(Span<const u8> file) {
    static_assert(sizeof(Frame) == 164);
    m_clips.clear(), m_frames.clear();
    const u8* const data = file.data();
    if (file.size() < kHeaderBytes || data[0] != 'N' || data[1] != 'T' || data[2] != 'M' || data[3] != 'O') return false;
    const u32 version = readU32(data + 4), joints = readU32(data + 8), clips = readU32(data + 12), frames = readU32(data + 20);
    if (version != 1 || joints != kJointCount) return false;
    if (file.size() < kHeaderBytes + static_cast<usize>(clips) * kClipBytes + static_cast<usize>(frames) * sizeof(Frame)) return false;
    m_rate = readF32(data + 16);
    m_clips.resize(clips);
    for (u32 i = 0; i < clips; ++i) {
        const u8* const at = data + kHeaderBytes + static_cast<usize>(i) * kClipBytes;
        u32 length = 0;
        while (length < kNameBytes && at[length]) ++length;
        MotionClip& clip = m_clips[i];
        clip.name = Name(StringView(reinterpret_cast<const char*>(at), length));
        clip.first = readU32(at + 40), clip.count = readU32(at + 44);
        const u32 flags = readU32(at + 48);
        clip.loops = (flags & 1) != 0, clip.moves = (flags & 2) != 0;
        clip.speed = {readF32(at + 52), -readF32(at + 56)}; // people face -z
        if (clip.count == 0 || clip.first + clip.count > frames) return m_clips.clear(), false;
    }
    m_frames.resize(frames);
    if (frames) copyMemory(m_frames.data(), data + kHeaderBytes + static_cast<usize>(clips) * kClipBytes, static_cast<usize>(frames) * sizeof(Frame));
    return true;
}

u32 MotionSet::find(StringView name) const {
    for (u32 i = 0; i < m_clips.size(); ++i) {
        if (m_clips[i].name.view() == name) return i;
    }
    return kNone;
}

f32 MotionSet::seconds(u32 clip) const {
    const MotionClip& c = m_clips[clip];
    return static_cast<f32>(c.loops ? c.count : max(c.count, 2u) - 1) / m_rate;
}

void MotionSet::place(u32 clip, f32 time, u32& a, u32& b, f32& t) const {
    const MotionClip& c = m_clips[clip];
    f32 at = time * m_rate;
    if (c.loops) {
        at = modulo(at, static_cast<f32>(c.count));
        const u32 i = min(static_cast<u32>(at), c.count - 1);
        a = c.first + i, b = c.first + (i + 1) % c.count, t = at - static_cast<f32>(i);
    } else {
        at = clamp(at, 0.0f, static_cast<f32>(c.count - 1));
        const u32 i = min(static_cast<u32>(at), c.count - 1);
        a = c.first + i, b = c.first + min(i + 1, c.count - 1), t = at - static_cast<f32>(i);
    }
}

void MotionSet::sample(u32 clip, f32 time, Span<Transform> joints) const {
    u32 a, b;
    f32 t;
    place(clip, time, a, b, t);
    const Frame &from = m_frames[a], &to = m_frames[b];
    constexpr f32 kUnit = 1.0f / 32767.0f;
    for (u32 j = 0; j < kJointCount && j < joints.size(); ++j) {
        const Quat p{static_cast<f32>(from.turns[j][0]) * kUnit, static_cast<f32>(from.turns[j][1]) * kUnit, static_cast<f32>(from.turns[j][2]) * kUnit, static_cast<f32>(from.turns[j][3]) * kUnit};
        const Quat q{static_cast<f32>(to.turns[j][0]) * kUnit, static_cast<f32>(to.turns[j][1]) * kUnit, static_cast<f32>(to.turns[j][2]) * kUnit, static_cast<f32>(to.turns[j][3]) * kUnit};
        joints[j].rotation = nlerp(p, q, t);
    }
    joints[kHips].translation = lerp(from.hips, to.hips, t);
}

u32 MotionSet::stands(u32 clip, f32 time) const {
    u32 a, b;
    f32 t;
    place(clip, time, a, b, t);
    return m_frames[t < 0.5f ? a : b].stands;
}

Vec3 MotionSet::moved(u32 clip, f32 from, f32 to) const {
    const MotionClip& c = m_clips[clip];
    Vec3 total{};
    if (!c.moves || to <= from) return total;
    const u32 last = c.count - 1, first = min(static_cast<u32>(max(from, 0.0f) * m_rate), last), end = min(static_cast<u32>(max(to, 0.0f) * m_rate), last);
    for (u32 i = first + 1; i <= end; ++i) {
        const Vec3 step = m_frames[c.first + i].root;
        const Vec3 turned = about(kUp, total.y).rotate({step.x, 0, step.y});
        total.x += turned.x, total.z += turned.z, total.y += step.z;
    }
    return total;
}

Quat forearmInward(Vec3 forearm, f32 side, f32 weight) {
    const f32 far = length(forearm);
    if (weight < 1e-3f || far < 1e-4f) return {};
    const Vec3 way = forearm * (1.0f / far);
    const f32 out = asin(clamp(side * way.x, -1.0f, 1.0f)), wanted = -0.02f - 0.2f * saturate(-way.z), over = out - wanted;
    // The smaller of both, without a corner: nothing jerks where the arm swings from one into the other
    const Vec3 axis = cross(way, Vec3{-side, 0, 0});
    if (length(axis) < 0.05f) return {};
    return about(normalize(axis), 0.5f * weight * (over + sqrt(over * over + 0.0144f)));
}

// --- Walking -------------------------------------------------------------------------------------------------------------

void Walker::use(const MotionSet& set) {
    m_set = nullptr;
    for (Stance& stance : m_stances) {
        stance.idle = MotionSet::kNone;
        for (Way& way : stance.ways) way.gaits.clear();
    }
    m_stances[0].idle = set.find("Idle_Loop"), m_stances[1].idle = set.find("Crouch_Idle_Loop"), m_air = set.find("Jump_Loop"), m_land = set.find("Jump_Land");
    m_swim = set.find("Swim_Fwd_Loop"), m_tread = set.find("Swim_Idle_Loop");
    if (m_stances[0].idle == MotionSet::kNone) return;
    if (m_stances[1].idle == MotionSet::kNone) m_stances[1].idle = m_stances[0].idle;
    // Each walk belongs to the way that it goes, the slowest first
    const auto add = [&](Stance& stance, StringView name) {
        const u32 clip = set.find(name);
        if (clip == MotionSet::kNone || !set.clip(clip).loops) return;
        const Vec2 speed = set.clip(clip).speed;
        const f32 fast = length(speed);
        if (fast < 0.2f) return;
        Array<Gait>& gaits = stance.ways[abs(speed.y) >= abs(speed.x) ? (speed.y > 0.0f ? kAhead : kBack) : (speed.x > 0.0f ? kRight : kLeft)].gaits;
        gaits.push(Gait{clip, fast});
        for (u32 i = gaits.size() - 1; i > 0 && gaits[i].speed < gaits[i - 1].speed; --i) {
            const Gait slower = gaits[i];
            gaits[i] = gaits[i - 1], gaits[i - 1] = slower;
        }
    };
    // Captured: walks and slow runs in all directions, and faster ones straight on
    static constexpr const char* const kUpright[] = {"Walk_Fwd", "Walk_Back", "Walk_Left", "Walk_Right", "Run_Fwd", "Run_Back", "Run_Left", "Run_Right", "Jog_Fwd", "Dash_Fwd"};
    for (const char* const name : kUpright) add(m_stances[0], name);
    if (m_stances[0].ways[kAhead].gaits.empty()) add(m_stances[0], "Walk_Loop"), add(m_stances[0], "Jog_Fwd_Loop"); // drawn by hand
    static constexpr const char* const kLow[] = {"Crouch_Fwd_Loop", "Crouch_Back", "Crouch_Left", "Crouch_Right"};
    for (const char* const name : kLow) add(m_stances[1], name);
    m_set = &set;
    m_started = false;
}

void Walker::use(const Lengths& lengths, f32 quick) {
    scale(m_lengths.legs() / lengths.legs());
    m_lengths = lengths, m_quick = quick;
}
void Walker::scale(f32 by) {
    m_body *= by;
    for (Foot& foot : m_feet) foot.at *= by, foot.off *= by, foot.from *= by;
}

void Walker::reset(Vec3 feet, f32 yaw) {
    if (!m_lengths.usual) feet = feet / m_lengths.legs();
    m_body = feet, m_yaw = yaw, m_wanted = {}, m_flies = 0.0f, m_flown = 0.0f, m_drop = 0.0f, m_act = MotionSet::kNone, m_started = false;
    m_held = MotionSet::kNone, m_heldWeight = 0.0f, m_holds = false, m_inward = 0.0f;
    m_way = kAhead, m_warp = 0.0f, m_lies = 0.0f;
    for (u32 i = 0; i < kWays; ++i) m_share[i] = i == kAhead ? 1.0f : 0.0f;
    for (Foot& foot : m_feet) foot = {};
}

// The walks of one way at a speed: standing and the slowest below that one, the two nearest between them, the fastest above
void Walker::mix(const Stance& stance, u32 way, f32 speed, Mix& out) const {
    const Array<Gait>* gaits = &stance.ways[way].gaits;
    out = {};
    if (gaits->empty()) { // nothing was recorded that way: steps ahead, taken backwards or with the legs turned
        gaits = &stance.ways[kAhead].gaits;
        out.backwards = way == kBack, out.turned = way == kRight ? kHalfPi : way == kLeft ? -kHalfPi : 0.0f;
    }
    if (gaits->empty() || speed < 1e-3f) return;
    const Array<Gait>& g = *gaits;
    if (speed <= g[0].speed) return static_cast<void>((out.gaits[0] = g[0], out.weights[0] = speed / g[0].speed, out.count = 1, out.idle = 1.0f - out.weights[0]));
    u32 k = 0;
    while (k + 1 < g.size() && g[k + 1].speed < speed) ++k;
    out.idle = 0.0f, out.gaits[0] = g[k], out.weights[0] = 1.0f, out.count = 1;
    if (k + 1 < g.size()) {
        const f32 t = saturate((speed - g[k].speed) / (g[k + 1].speed - g[k].speed));
        out.gaits[1] = g[k + 1], out.weights[0] = 1.0f - t, out.weights[1] = t, out.count = 2;
    }
}

void Walker::blendIn(u32 clip, f32 time, f32 weight, f32& total, Span<Transform> into) const {
    if (weight < 1e-3f) return;
    Transform sampled[kJointCount];
    m_set->sample(clip, time, sampled);
    for (u32 j = 0; j < kJointCount; ++j) {
        Quat q = sampled[j].rotation;
        Quat& sum = into[j].rotation;
        if (total > 0.0f && dot(sum, q) < 0.0f) q = Quat{-q.x, -q.y, -q.z, -q.w};
        if (total > 0.0f) sum = Quat{sum.x + q.x * weight, sum.y + q.y * weight, sum.z + q.z * weight, sum.w + q.w * weight};
        else sum = Quat{q.x * weight, q.y * weight, q.z * weight, q.w * weight};
    }
    into[kHips].translation = (total > 0.0f ? into[kHips].translation : Vec3{}) + sampled[kHips].translation * weight;
    total += weight;
}

void Walker::update(f32 dt, Vec3 feet, f32 yaw, Vec3 velocity, Ground below, bool grounded) {
    if (!m_set) return;
    // All of it is done with the legs of a grown human, for whom the world is as much larger as these are shorter
    const f32 legs_ = m_lengths.legs(), apart = m_lengths.apart();
    if (!m_lengths.usual) feet = feet / legs_, velocity = velocity / legs_;
    const auto ground = [&](Vec3 at) { return m_lengths.usual ? below(at) : below(at * legs_) / legs_; };
    const MotionSet& set = *m_set;
    const Quat back = about(kUp, -yaw), turned = about(kUp, yaw);
    const Vec3 v = back.rotate(velocity);
    const Vec2 wanted{v.x, -v.z};
    if (!m_started) m_wanted = wanted, m_low01 = settings.crouch ? 1.0f : 0.0f, m_flies = grounded ? 0.0f : 1.0f;
    m_wanted += (wanted - m_wanted) * (1.0f - exp(-14.0f * dt));
    m_low01 += ((settings.crouch ? 1.0f : 0.0f) - m_low01) * (1.0f - exp(-10.0f * dt));
    m_flies += ((grounded ? 0.0f : 1.0f) - m_flies) * (1.0f - exp(-(grounded ? 16.0f : 9.0f) * dt));
    if (grounded && !m_grounded && m_flown > 0.35f && m_land != MotionSet::kNone && m_act == MotionSet::kNone) act(m_land, 0.05f, 0.3f, 1.7f);
    const f32 swim = swims() ? saturate(settings.swim) : 0.0f;
    m_flown = grounded || swim > 0.3f ? 0.0f : m_flown + dt; // whoever wades out of the water has not come down from a jump
    m_grounded = grounded;

    // Which way it goes: ahead, back or to a side. Between two of them the legs turn into the way, and the chest stays
    const f32 speed = length(m_wanted);
    static constexpr f32 kAxes[kWays] = {0.0f, kHalfPi, kPi, -kHalfPi};
    f32 warp = 0.0f;
    if (speed > 0.15f) {
        const f32 angle = atan2(m_wanted.x, m_wanted.y);
        if (abs(wrapAngle(angle - kAxes[m_way])) > 0.96f) {
            for (u32 i = 0; i < kWays; ++i) m_way = abs(wrapAngle(angle - kAxes[i])) < abs(wrapAngle(angle - kAxes[m_way])) ? i : m_way;
        }
        warp = wrapAngle(angle - kAxes[m_way]);
    }
    m_warp += (warp - m_warp) * (m_started ? 1.0f - exp(-10.0f * dt) : 1.0f);
    for (u32 i = 0; i < kWays; ++i) m_share[i] += ((i == m_way ? 1.0f : 0.0f) - m_share[i]) * (m_started ? 1.0f - exp(-9.0f * dt) : 1.0f);

    // The pace at which the feet of this mix go as fast as the ground does
    const f32 low = m_stances[1].ways[kAhead].gaits.empty() ? 0.0f : m_low01; // nothing to walk bent with: upright it is
    Mix mixes[2][kWays];
    f32 moving = 0.0f, seconds = 0.0f, natural = 0.0f;
    for (u32 s = 0; s < 2; ++s) {
        for (u32 way = 0; way < kWays; ++way) {
            Mix& m = mixes[s][way];
            mix(m_stances[s], way, speed * m_quick, m);
            const f32 share = (s ? low : 1.0f - low) * m_share[way];
            for (u32 k = 0; k < m.count; ++k) {
                const f32 weight = share * m.weights[k] * (1.0f - m.idle);
                moving += weight, seconds += weight * set.seconds(m.gaits[k].clip), natural += weight * m.gaits[k].speed;
            }
        }
    }
    if (moving <= 1e-3f) m_stride = 1.0f;
    else {
        // Faster than the fastest walk there is: quicker steps, and then longer ones
        f32 pace = clamp(speed * moving / max(natural, 0.05f), 0.55f, 2.2f);
        m_stride = clamp(pace / 1.2f, 1.0f, 1.4f), pace /= m_stride;
        m_phase += dt * pace * moving / seconds;
        m_phase -= floor(m_phase);
    }
    m_time += dt;
    if (m_act != MotionSet::kNone) {
        m_actTime += dt * m_actSpeed;
        if (m_actLeft >= 0.0f && (m_actLeft -= dt) <= 0.0f) m_act = MotionSet::kNone;
        else if (!set.clip(m_act).loops && m_actTime >= set.seconds(m_act)) m_act = MotionSet::kNone;
    }

    // The pose: walks in step with each other, standing in its own time
    f32 total = 0.0f, stands[2] = {}, touches[2] = {}, legs = 0.0f;
    const auto add = [&](u32 clip, f32 time, f32 weight) {
        if (weight < 1e-3f) return;
        blendIn(clip, time, weight, total, m_local);
        const u32 bits = set.stands(clip, time);
        stands[0] += bits & 1 ? weight : 0.0f, stands[1] += bits & 2 ? weight : 0.0f, touches[0] += bits & 4 ? weight : 0.0f, touches[1] += bits & 8 ? weight : 0.0f;
    };
    for (u32 s = 0; s < 2; ++s) {
        f32 idle = 0.0f;
        for (u32 way = 0; way < kWays; ++way) {
            const Mix& m = mixes[s][way];
            const f32 share = (s ? low : 1.0f - low) * m_share[way];
            idle += share * m.idle, legs += share * (1.0f - m.idle) * m.turned;
            for (u32 k = 0; k < m.count; ++k) add(m.gaits[k].clip, (m.backwards ? 1.0f - m_phase : m_phase) * set.seconds(m.gaits[k].clip), share * m.weights[k] * (1.0f - m.idle));
        }
        add(m_stances[s].idle, m_time, idle);
    }
    for (Transform& joint : m_local) joint.rotation = normalize(joint.rotation);
    m_local[kHips].translation = m_local[kHips].translation / max(total, 1e-3f);
    stands[0] /= max(total, 1e-3f), stands[1] /= max(total, 1e-3f);
    // The arms a little off the body, the elbows more than the fists
    if (const f32 out = settings.arms * saturate(moving / max(total, 1e-3f)) * lerp(0.5f, 1.0f, saturate((speed - 0.8f) / 2.0f)); out > 1e-3f) {
        for (u32 side = 0; side < 2; ++side) {
            const f32 way = side ? out : -out;
            Quat& shoulder = m_local[side ? kShoulderR : kShoulderL].rotation;
            shoulder = about({0, 0, 1}, way) * about(kUp, -0.8f * way) * shoulder;
        }
    }
    if (m_inward = settings.inward * saturate(moving / max(total, 1e-3f)); m_inward > 1e-3f) {
        const Quat chest = m_local[kHips].rotation * m_local[kSpine].rotation * m_local[kChest].rotation;
        for (u32 side = 0; side < 2; ++side) {
            const Quat upper = chest * m_local[side ? kShoulderR : kShoulderL].rotation;
            Quat& elbow = m_local[side ? kElbowR : kElbowL].rotation;
            elbow = conjugate(upper) * forearmInward((upper * elbow).rotate({0, -1, 0}), side ? 1.0f : -1.0f, m_inward) * upper * elbow;
        }
    }
    // Footfalls, for whoever counts steps
    for (u32 side = 0; side < 2; ++side) {
        const bool touched = touches[side] / max(total, 1e-3f) > 0.5f;
        if (touched && !m_touched[side] && moving > 0.2f && grounded && m_act == MotionSet::kNone) ++m_steps;
        m_touched[side] = touched;
    }
    if (const f32 turn = clamp(m_warp * saturate(moving / max(total, 1e-3f)) + legs, -1.35f, 1.35f); abs(turn) > 1e-3f) {
        // Hips and legs into the way that it goes; the belly half of that, the chest not at all
        Transform& hips = m_local[kHips];
        const Quat spine = hips.rotation * m_local[kSpine].rotation, chest = spine * m_local[kChest].rotation, half = about(kUp, -0.5f * turn) * spine;
        hips.rotation = about(kUp, -turn) * hips.rotation, hips.translation = about(kUp, -turn).rotate(hips.translation);
        m_local[kSpine].rotation = conjugate(hips.rotation) * half, m_local[kChest].rotation = conjugate(half) * chest;
    }
    const auto over = [&](u32 clip, f32 time, f32 weight) {
        Transform sampled[kJointCount];
        set.sample(clip, time, sampled);
        for (u32 j = 0; j < kJointCount; ++j) m_local[j].rotation = nlerp(m_local[j].rotation, sampled[j].rotation, weight);
        m_local[kHips].translation = lerp(m_local[kHips].translation, sampled[kHips].translation, weight);
        const u32 bits = set.stands(clip, time);
        stands[0] = lerp(stands[0], bits & 1 ? 1.0f : 0.0f, weight), stands[1] = lerp(stands[1], bits & 2 ? 1.0f : 0.0f, weight);
    };
    if (m_flies > 0.01f && m_air != MotionSet::kNone) over(m_air, m_time, m_flies);
    if (swim > 0.01f) {
        // In the water: upright and treading it while they stay, flat along the way they go, with strokes and kicks as
        // quick as they are fast. The hips of the one who lies come up to the surface
        m_lies += (saturate((speed - 0.25f) / 0.6f) - m_lies) * (1.0f - exp(-3.5f * dt));
        m_stroke += dt * clamp(speed / kSwimSpeed, 0.75f, 1.8f);
        over(m_tread, m_time, swim), over(m_swim, m_stroke, swim * m_lies);
        m_local[kHips].translation.y += settings.afloat * swim * m_lies;
        // The legs beat up and down in turn, over what was recorded: a kick that is seen, and as quick as the stroke
        for (u32 side = 0; side < 2; ++side) {
            const f32 beat = sin(m_stroke * kKicks * kTwoPi + (side ? kPi : 0.0f)), much = swim * m_lies;
            m_local[side ? kThighR : kThighL].rotation = m_local[side ? kThighR : kThighL].rotation * about({1, 0, 0}, 0.17f * beat * much);
            m_local[side ? kKneeR : kKneeL].rotation = m_local[side ? kKneeR : kKneeL].rotation * about({1, 0, 0}, -0.16f * max(-beat, 0.0f) * much);
        }
        stands[0] = lerp(stands[0], 0.0f, swim), stands[1] = lerp(stands[1], 0.0f, swim);
    } else m_lies = 0.0f;
    if (m_act != MotionSet::kNone) {
        const f32 length = set.seconds(m_act), in = saturate(m_actTime / max(m_actIn * m_actSpeed, 1e-3f));
        const f32 out = set.clip(m_act).loops ? 1.0f : saturate((length - m_actTime) / max(m_actOut * m_actSpeed, 1e-3f));
        over(m_act, m_actTime, eased(min(min(in, out), m_actLeft >= 0.0f ? saturate(m_actLeft / m_actFade) : 1.0f)));
    }
    // Where an ankle is, from the place on the ground below the body
    const auto ankleOf = [apart](const Transform* local, u32 side) {
        const Quat upper = local[kHips].rotation * local[side ? kThighR : kThighL].rotation, lower = upper * local[side ? kKneeR : kKneeL].rotation;
        return local[kHips].translation + local[kHips].rotation.rotate(Vec3{side ? apart : -apart, kThigh, 0}) + upper.rotate(kKnee) + lower.rotate(kAnkle);
    };
    Vec3 ankles[2];
    bool mixed = false; // the ankles are between those of two poses: turns that are mixed would put them elsewhere, also below the ground
    if (m_held != MotionSet::kNone && m_heldWeight > 1e-3f) {
        Transform sampled[kJointCount];
        set.sample(m_held, m_heldTime, sampled);
        const f32 follow = m_holds ? 1.0f - exp(-18.0f * dt) : 1.0f;
        for (u32 j = 0; j < kJointCount; ++j) m_heldPose[j].rotation = nlerp(m_heldPose[j].rotation, sampled[j].rotation, follow);
        m_heldPose[kHips].translation = lerp(m_heldPose[kHips].translation, sampled[kHips].translation, follow);
        for (u32 side = 0; side < 2; ++side) ankles[side] = lerp(ankleOf(m_local, side), ankleOf(m_heldPose, side), m_heldWeight);
        mixed = true;
        for (u32 j = 0; j < kJointCount; ++j) {
            const f32 weight = j == kNeck || j == kHead ? 0.0f : j == kSpine || j == kChest ? m_heldWeight * m_heldUpper : m_heldWeight;
            m_local[j].rotation = nlerp(m_local[j].rotation, m_heldPose[j].rotation, weight);
        }
        m_local[kHips].translation = lerp(m_local[kHips].translation, m_heldPose[kHips].translation, m_heldWeight);
        const u32 bits = set.stands(m_held, m_heldTime);
        stands[0] = lerp(stands[0], bits & 1 ? 1.0f : 0.0f, m_heldWeight), stands[1] = lerp(stands[1], bits & 2 ? 1.0f : 0.0f, m_heldWeight);
        m_holds = true;
    } else m_holds = false;

    // The feet: where the motion has them, and where they stand
    const Transform& hips = m_local[kHips];
    const f32 leash = 0.16f + 0.05f * saturate(length(m_wanted)); // how far a standing foot may be from where it should be
    bool stepping = m_feet[0].state == Foot::State::Steps || m_feet[1].state == Foot::State::Steps;
    f32 lowest = 0.0f;
    for (u32 side = 0; side < 2; ++side) {
        const u32 thigh = side ? kThighR : kThighL, knee = side ? kKneeR : kKneeL, ankle = side ? kAnkleR : kAnkleL;
        const Quat upper = hips.rotation * m_local[thigh].rotation, lower = upper * m_local[knee].rotation, turn = lower * m_local[ankle].rotation;
        Vec3 shown = mixed ? ankles[side] : hips.translation + hips.rotation.rotate(Vec3{side ? apart : -apart, kThigh, 0}) + upper.rotate(kKnee) + lower.rotate(kAnkle);
        if (m_stride > 1.0f && length(m_wanted) > 0.1f) { // longer steps: the feet go farther from below the hips, along the way
            const Vec2 way = m_wanted / length(m_wanted);
            const Vec3 along{way.x, 0, -way.y};
            shown += along * (dot(shown - hips.translation, along) * (m_stride - 1.0f) * (1.0f - swim)); // not of legs that kick
        }
        const Vec3 there = feet + turned.rotate(Vec3{shown.x, 0, shown.z});
        Foot& foot = m_feet[side];
        const bool stand = grounded && m_flies < 0.5f && stands[side] > 0.5f;
        foot.off = foot.off * exp(-dt / 0.08f);
        if (!m_started) foot = {}, foot.at = there, foot.yaw = yaw, foot.state = stand ? Foot::State::Stands : Foot::State::Free;
        switch (foot.state) {
        case Foot::State::Free:
            foot.at = there + foot.off, foot.yaw = yaw;
            if (stand) foot.state = Foot::State::Stands;
            break;
        case Foot::State::Stands:
            if (!stand) foot.state = Foot::State::Free, foot.off = flat(foot.at - there), foot.at = there + foot.off;
            else if (!stepping && (length(flat(there - foot.at)) > leash || abs(wrapAngle(yaw - foot.yaw)) > 0.6f)) foot.state = Foot::State::Steps, foot.from = foot.at, foot.fromYaw = foot.yaw, foot.t = 0.0f, stepping = true;
            break;
        case Foot::State::Steps:
            foot.t += dt / 0.2f;
            if (!stand) foot.state = Foot::State::Free, foot.off = flat(foot.at - there), foot.at = there + foot.off;
            else if (foot.t >= 1.0f) foot.state = Foot::State::Stands, foot.at = there, foot.yaw = yaw, ++m_steps;
            else foot.at = lerp(foot.from, there, eased(foot.t)), foot.yaw = foot.fromYaw + wrapAngle(yaw - foot.fromYaw) * eased(foot.t);
            break;
        }
        // On the ground that is there, which may be higher or lower than where the body stands. Heels and toes rise and fall
        // as the motion has them; only the ground below is taken slowly
        const f32 under = grounded ? clamp(ground(foot.at) - feet.y, -0.4f, 0.4f) : 0.0f;
        foot.rise = m_started ? foot.rise + (under - foot.rise) * (1.0f - exp(-dt / 0.05f)) : under;
        const f32 lift = foot.state == Foot::State::Steps ? 0.05f * sin(kPi * saturate(foot.t)) : 0.0f;
        foot.at.y = feet.y + under;
        const Vec3 from = back.rotate(foot.at - feet);
        foot.shown = {from.x, shown.y + foot.rise + lift, from.z};
        foot.facing = about(kUp, foot.state == Foot::State::Free ? 0.0f : wrapAngle(foot.yaw - yaw));
        foot.turn = foot.facing * turn;
        if (foot.state != Foot::State::Free) lowest = min(lowest, foot.rise);
    }
    m_drop += (-lowest - m_drop) * (m_started ? 1.0f - exp(-dt / 0.1f) : 1.0f);
    m_body = feet, m_yaw = yaw, m_started = true;
}

void Walker::carry(const Transform& before, const Transform& after) {
    const f32 size = m_lengths.legs();
    const auto carried = [&](Vec3 point) { return after.transformPoint(inverse(before).transformPoint(point * size)) / size; };
    const Vec3 ahead = (after.rotation * conjugate(before.rotation)).rotate({0, 0, -1});
    const f32 turn = atan2(-ahead.x, -ahead.z);
    for (Foot& foot : m_feet) foot.at = carried(foot.at), foot.from = carried(foot.from), foot.yaw += turn, foot.fromYaw += turn;
}

void Walker::act(u32 clip, f32 fadeIn, f32 fadeOut, f32 speed) {
    m_act = m_set && clip < m_set->count() ? clip : MotionSet::kNone;
    m_actTime = 0.0f, m_actIn = fadeIn, m_actOut = fadeOut, m_actSpeed = speed, m_actLeft = -1.0f;
}

void Walker::end(f32 fadeOut) {
    if (m_act == MotionSet::kNone || m_actLeft >= 0.0f) return;
    m_actFade = max(fadeOut, 1e-3f), m_actLeft = m_actFade;
}

void Walker::hold(u32 clip, f32 time, f32 weight, f32 upper) {
    m_held = m_set && clip < m_set->count() ? clip : MotionSet::kNone;
    m_heldTime = time, m_heldWeight = saturate(weight), m_heldUpper = saturate(upper);
}

void Walker::pose(const Skeleton& skeleton, Pose& pose, Span<Transform> model) {
    pose = skeleton.restPose();
    for (u32 j = 0; j < kJointCount; ++j) pose.joints[j].rotation = m_local[j].rotation;
    pose.joints[kHips].translation = m_lengths.hipsFrom(m_local[kHips].translation - Vec3{0, settings.sink + m_drop, 0}, m_local[kHips].rotation);
    localToModel(skeleton, pose.joints.span(), model);
    poseLegs(skeleton, pose, model);
}

void Walker::poseLegs(const Skeleton& skeleton, Pose& pose, Span<Transform> model) const {
    for (u32 side = 0; side < 2; ++side) {
        const Foot& foot = m_feet[side];
        const u32 thigh = side ? kThighR : kThighL, knee = side ? kKneeR : kKneeL, ankle = side ? kAnkleR : kAnkleL;
        // The knee keeps pointing the way that the motion has it
        const Vec3 to = m_lengths.ankleFrom(foot.shown, foot.turn, foot.facing);
        const Vec3 hip = model[thigh].translation, middle = (hip + model[ankle].translation) * 0.5f;
        Vec3 bend = model[knee].translation - middle;
        if (length(bend) < 0.02f) bend = model[kHips].rotation.rotate({0, 0, -1});
        const Vec3 pole = (hip + to) * 0.5f + normalize(bend) * 0.6f;
        applyTwoBone(skeleton, pose, model, ankle, to, pole, 1.0f, &foot.turn);
    }
}

} // namespace nt::characters
