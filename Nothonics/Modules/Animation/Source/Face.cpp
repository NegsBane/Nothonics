#include <Nothonics/Animation/Face.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::animation {

namespace {

constexpr f32 kBlinkClose = 0.07f, kBlinkHold = 0.03f, kBlinkOpen = 0.16f; // seconds

char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }
bool sameName(StringView name, StringView a, StringView b) {
    if (name.size() != a.size() + b.size()) return false;
    for (usize i = 0; i < name.size(); ++i) {
        if (lower(name[i]) != lower(i < a.size() ? a[i] : b[i - a.size()])) return false;
    }
    return true;
}

// How far each shape opens the jaw
constexpr f32 kJawOpen[kVisemeCount] = {0.0f, 0.0f, 0.05f, 0.15f, 0.2f, 0.25f, 0.15f, 0.08f, 0.15f, 0.25f, 1.0f, 0.55f, 0.3f, 0.65f, 0.3f};

} // namespace

// --- Rig ----------------------------------------------------------------------------------------------------

FaceRig::FaceRig() {
    for (u32& v : m_visemes) v = kNoJoint;
}

void FaceRig::setMorphNames(Span<const Name> names) {
    m_names.clear();
    for (const Name& name : names) m_names.push(name);
}
u32 FaceRig::morph(StringView name) const {
    for (u32 i = 0; i < m_names.size(); ++i) {
        if (sameName(m_names[i].view(), name, {})) return i;
    }
    return kNoJoint;
}

u32 FaceRig::addExpression(StringView name, Span<const Part> parts) {
    Expression e;
    e.name = Name(name);
    for (const Part& part : parts) {
        const u32 index = morph(part.morph);
        if (index != kNoJoint) e.parts.push(MorphWeight{index, part.weight});
    }
    m_expressions.push(static_cast<Expression&&>(e));
    return m_expressions.size() - 1;
}
u32 FaceRig::expression(StringView name) const {
    const Name wanted(name);
    for (u32 i = 0; i < m_expressions.size(); ++i) {
        if (m_expressions[i].name == wanted) return i;
    }
    return kNoJoint;
}

u32 FaceRig::findVisemes(StringView prefix) {
    u32 count = 0;
    for (u32 v = 0; v < kVisemeCount; ++v) {
        m_visemes[v] = kNoJoint;
        for (u32 i = 0; i < m_names.size() && m_visemes[v] == kNoJoint; ++i) {
            if (sameName(m_names[i].view(), prefix, visemeName(static_cast<Viseme>(v)))) m_visemes[v] = i;
        }
        count += m_visemes[v] != kNoJoint ? 1 : 0;
    }
    return count;
}

bool FaceRig::setBlink(StringView left, StringView right) {
    m_blink[0] = morph(left);
    m_blink[1] = right.empty() ? kNoJoint : morph(right);
    return m_blink[0] != kNoJoint && (right.empty() || m_blink[1] != kNoJoint);
}
void FaceRig::setEyes(u32 left, u32 right, u32 head, f32 sideways, f32 upDown) {
    m_eyes[0] = left;
    m_eyes[1] = right;
    m_head = head;
    m_eyeLimit[0] = sideways;
    m_eyeLimit[1] = upDown;
}

// --- Face ---------------------------------------------------------------------------------------------------

Face::Face(const FaceRig& rig, u64 seed) : m_rig(rig), m_random(seed) {
    m_states.resize(rig.m_expressions.size());
    m_nextBlink = m_random.nextFloat(0.5f, 4.0f);
}

void Face::setExpression(u32 expression, f32 weight, f32 seconds) {
    if (expression >= m_rig.m_expressions.size()) return;
    if (m_states.size() < m_rig.m_expressions.size()) m_states.resize(m_rig.m_expressions.size());
    State& s = m_states[expression];
    s.target = weight;
    s.rate = seconds > 0.0f ? abs(weight - s.weight) / seconds : 1e9f;
}
void Face::clearExpressions(f32 seconds) {
    for (u32 i = 0; i < m_states.size(); ++i) setExpression(i, 0.0f, seconds);
}

void Face::speak(const LipSyncTrack& track, f32 at) {
    m_speech = &track;
    m_speechTime = at;
    m_direct = false;
}
void Face::setVisemes(Span<const f32> weights) {
    m_speech = nullptr;
    m_direct = true;
    for (u32 i = 0; i < kVisemeCount; ++i) m_visemes[i] = i < weights.size() ? weights[i] : 0.0f;
}

f32 Face::eyesClosed() const {
    if (m_blink < kBlinkClose) return smoothstep(0.0f, kBlinkClose, m_blink);
    return 1.0f - smoothstep(kBlinkClose + kBlinkHold, kBlinkClose + kBlinkHold + kBlinkOpen, m_blink);
}

void Face::update(f32 dt) {
    m_dt += dt;
    for (State& s : m_states) {
        const f32 step = s.rate * dt;
        s.weight = abs(s.target - s.weight) <= step ? s.target : s.weight + (s.target > s.weight ? step : -step);
    }
    if (m_speech) {
        m_speech->sample(m_speechTime, m_visemes);
        m_speechTime += dt;
        if (m_speechTime > m_speech->duration + 0.1f) m_speech = nullptr;
    } else if (!m_direct) {
        for (f32& v : m_visemes) v = 0.0f;
        m_visemes[0] = 1.0f;
    }
    // Lips are quick, but not instant: about 20 ms.
    const f32 follow = 1.0f - exp(-dt / 0.02f);
    for (u32 i = 0; i < kVisemeCount; ++i) m_shown[i] = lerp(m_shown[i], m_visemes[i], follow);

    m_blink += dt;
    if (blinksPerMinute > 0.0f && (m_nextBlink -= dt) <= 0.0f) {
        m_blink = 0.0f;
        // Uneven, and now and then two in a row
        const f32 average = 60.0f / blinksPerMinute;
        m_nextBlink = m_random.nextFloat() < 0.12f ? 0.35f : average * m_random.nextFloat(0.4f, 1.6f);
    }
    if ((m_nextJump -= dt) <= 0.0f) {
        m_nextJump = m_random.nextFloat(0.3f, 1.8f);
        m_drift = Vec2{m_random.nextFloat(-0.03f, 0.03f), m_random.nextFloat(-0.015f, 0.015f)} * restlessness;
        // People blink when their eyes make a large turn; small ones do not need it.
    }
}

void Face::apply(const Skeleton& skeleton, const Transform& character, Pose& pose) {
    const auto add = [&](u32 morph, f32 weight) {
        if (morph == kNoJoint || weight == 0.0f) return;
        if (morph >= pose.morphs.size()) pose.morphs.resize(morph + 1);
        pose.morphs[morph] = clamp(pose.morphs[morph] + weight, 0.0f, 1.0f);
    };
    for (u32 i = 0; i < m_states.size(); ++i) {
        if (m_states[i].weight == 0.0f) continue;
        for (const FaceRig::MorphWeight& part : m_rig.m_expressions[i].parts) add(part.morph, part.weight * m_states[i].weight);
    }
    f32 open = 0.0f;
    for (u32 v = 1; v < kVisemeCount; ++v) {
        add(m_rig.m_visemes[v], m_shown[v] * speechStrength);
        open += kJawOpen[v] * m_shown[v] * speechStrength;
    }
    const f32 closed = eyesClosed();
    add(m_rig.m_blink[0], closed);
    add(m_rig.m_blink[1], closed);
    if (m_rig.m_jaw < pose.joints.size()) {
        Transform& jaw = pose.joints[m_rig.m_jaw];
        jaw.rotation = normalize(jaw.rotation * Quat::fromAxisAngle({1, 0, 0}, open * m_rig.m_jawAngle));
    }
    const f32 dt = m_dt;
    m_dt = 0.0f;
    if (m_rig.m_head >= pose.joints.size()) return;
    m_model.resize(pose.joints.size());
    localToModel(skeleton, pose.joints.span(), m_model.span());
    const Transform head = character * m_model[m_rig.m_head];
    // Both eyes turn by the same angles, measured in the middle between them, plus what brings them together.
    Vec3 middle{};
    u32 eyes = 0;
    for (const u32 eye : m_rig.m_eyes) {
        if (eye >= pose.joints.size()) continue;
        middle += (character * m_model[eye]).translation;
        ++eyes;
    }
    if (eyes == 0) return;
    middle = middle / static_cast<f32>(eyes);
    const auto anglesTo = [&](Vec3 from) {
        const Vec3 way = conjugate(head.rotation).rotate(m_target - from);
        return Vec2{atan2(-way.x, -way.z), atan2(way.y, sqrt(way.x * way.x + way.z * way.z))};
    };
    Vec2 wanted{};
    if (m_looks && distanceSquared(m_target, middle) > 1e-6f) wanted = anglesTo(middle);
    // Behind the head there is nothing to see.
    if (abs(wanted.x) > 2.2f) wanted = {};
    wanted = Vec2{clamp(wanted.x, -m_rig.m_eyeLimit[0], m_rig.m_eyeLimit[0]), clamp(wanted.y, -m_rig.m_eyeLimit[1], m_rig.m_eyeLimit[1])};
    // Eyes jump: at up to about 500 degrees per second.
    const Vec2 way = wanted + m_drift - m_gaze;
    const f32 size = sqrt(way.x * way.x + way.y * way.y), step = 9.0f * dt;
    m_gaze = size <= step ? wanted + m_drift : m_gaze + way * (step / size);
    for (const u32 eye : m_rig.m_eyes) {
        if (eye >= pose.joints.size()) continue;
        Vec2 angles = m_gaze;
        if (m_looks) {
            const Vec2 own = anglesTo((character * m_model[eye]).translation) - anglesTo(middle);
            if (abs(own.x) < 0.35f) angles.x += own.x;
        }
        angles.x = clamp(angles.x, -m_rig.m_eyeLimit[0], m_rig.m_eyeLimit[0]);
        const Quat turn = Quat::fromAxisAngle({0, 1, 0}, angles.x) * Quat::fromAxisAngle({1, 0, 0}, angles.y);
        // The turn is about the head's axes; the joint's own may point anywhere.
        const Quat headModel = m_model[m_rig.m_head].rotation, rest = m_model[eye].rotation;
        const Quat turned = headModel * turn * conjugate(headModel) * rest;
        const i32 parent = skeleton.parents[eye];
        const Quat above = parent < 0 ? Quat{} : m_model[static_cast<u32>(parent)].rotation;
        pose.joints[eye].rotation = normalize(conjugate(above) * turned);
    }
}

} // namespace nt::animation
