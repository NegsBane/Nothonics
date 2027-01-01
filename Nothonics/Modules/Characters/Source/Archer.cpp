#include <Nothonics/Characters/Archer.h>

#include <Nothonics/Animation/IK.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

using namespace runtime;
using animation::Pose;
using animation::Skeleton;

namespace {

constexpr Vec3 kX{1, 0, 0}, kY{0, 1, 0}, kZ{0, 0, 1};
constexpr f32 kGravity = 9.81f, kFingers = 0.095f; // from the wrist to where the string is held
constexpr f32 kTaking = 0.75f, kLoosed = 0.34f;
Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }
f32 toward(f32 dt, f32 rate) { return 1.0f - exp(-rate * dt); }
// x, y and z are where these axes go
Quat frame(Vec3 x, Vec3 y, Vec3 z) { return normalize(Quat::fromMat3(Mat3::fromColumns(x, y, z))); }

// Turns a joint by a rotation in the space of the whole body.
void turn(const Skeleton& skeleton, Pose& pose, Span<Transform> model, u32 joint, Quat by) {
    const i32 parent = skeleton.parents[joint];
    const Quat above = parent < 0 ? Quat{} : model[static_cast<u32>(parent)].rotation;
    pose.joints[joint].rotation = normalize(conjugate(above) * by * above * pose.joints[joint].rotation);
    animation::updateModel(skeleton, pose.joints.span(), model, joint);
}

// The middle of an arrow whose end is here
Transform arrowAt(Vec3 nock, Quat turned, f32 length) { return {nock + turned.rotate({0, 0, -0.5f * length}), turned, Vec3{1.0f}}; }

// How far the string is back, for how long it is drawn
f32 pull(f32 drawn) { return smoothstep(0.0f, 1.0f, drawn) * 0.85f + drawn * 0.15f; }

struct Aim { // of a bow: where it is held, where the arrow points, and the upper limb
    Vec3 grip, ahead, up;
};
Aim mix(const Aim& a, const Aim& b, f32 t) {
    const Vec3 ahead = normalize(lerp(a.ahead, b.ahead, t)), up = lerp(a.up, b.up, t);
    return {lerp(a.grip, b.grip, t), ahead, normalize(up - ahead * dot(up, ahead))};
}

// A hand that reaches for a point with its fingers. It takes the rotation that it should have as far as its wrist can
// bend, and stays so far from the shoulder that the elbow can.
struct Reach {
    Vec3 wrist;
    Quat turned;
};
Reach reachFor(Span<const Transform> model, u32 wrist, Vec3 point, Quat turned, Vec3 pole) {
    constexpr f32 kWrist = 0.8f, kNearest = 0.215f;
    const Vec3 shoulder = model[wrist - 2].translation, elbow = model[wrist - 1].translation, hand = model[wrist].translation;
    Reach reach{point, turned};
    for (u32 i = 0; i < 4; ++i) {
        const Vec3 fingers = reach.turned.rotate(-kY);
        reach.wrist = point - fingers * kFingers;
        const Vec3 off = reach.wrist - shoulder;
        if (const f32 away = length(off); away < kNearest) reach.wrist = shoulder + (away > 1e-3f ? off * (kNearest / away) : -kZ * kNearest);
        Vec3 bent;
        const Vec3 goal = animation::solveTwoBone(shoulder, elbow, hand, reach.wrist, pole, bent), forearm = normalize(goal - bent);
        const f32 angle = acos(clamp(dot(forearm, fingers), -1.0f, 1.0f));
        if (angle <= kWrist) break;
        Vec3 axis = cross(fingers, forearm);
        axis = lengthSquared(axis) > 1e-6f ? normalize(axis) : reach.turned.rotate(kX);
        reach.turned = normalize(about(axis, angle - kWrist) * reach.turned);
    }
    return reach;
}

} // namespace

// --- The bow ------------------------------------------------------------------------------------------------------------------------

Skeleton makeBowSkeleton(Span<const Vec3> limb) {
    Skeleton skeleton;
    skeleton.addJoint(Name("grip"), -1, {});
    for (u32 side = 0; side < 2; ++side) {
        const Vec3 m{1, side ? -1.0f : 1.0f, 1};
        static constexpr const char* kNames[2][3] = {{"up1", "up2", "up3"}, {"down1", "down2", "down3"}};
        for (u32 i = 0; i < 3; ++i) skeleton.addJoint(Name(kNames[side][i]), i == 0 ? static_cast<i32>(kBowGrip) : static_cast<i32>(kLimbUp1 + side * 3 + i - 1), Transform::fromTranslation((limb[i] - (i ? limb[i - 1] : Vec3{})) * m));
    }
    const Vec3 tip = limb[3];
    skeleton.addJoint(Name("string.up"), kBowGrip, Transform::fromTranslation(tip));
    skeleton.addJoint(Name("string"), kBowGrip, Transform::fromTranslation({tip.x, 0, tip.z}));
    skeleton.addJoint(Name("string.down"), kBowGrip, Transform::fromTranslation({tip.x, -tip.y, tip.z}));
    return skeleton;
}

void bendBow(const Skeleton& skeleton, Vec3 nock, Span<Transform> local) {
    const Vec3 up = skeleton.rest[kStringUp].translation, down = skeleton.rest[kStringDown].translation;
    // Each joint of a limb gives way by the same angle
    const auto tip = [&](u32 side, f32 angle) {
        const u32 first = side ? kLimbDown1 : kLimbUp1;
        const Quat step = about(kX, side ? -angle : angle);
        Quat turned;
        Vec3 at{}, before{};
        for (u32 i = 0; i < 3; ++i) {
            at += turned.rotate(skeleton.rest[first + i].translation);
            before += skeleton.rest[first + i].translation;
            turned = turned * step;
        }
        return at + turned.rotate((side ? down : up) - before);
    };
    const f32 whole = length(up - down);
    f32 low = -0.2f, high = 0.9f;
    for (u32 i = 0; i < 22; ++i) {
        const f32 middle = 0.5f * (low + high);
        (length(tip(0, middle) - nock) + length(tip(1, middle) - nock) > whole ? low : high) = middle;
    }
    const f32 angle = 0.5f * (low + high);
    for (u32 i = 0; i < 3; ++i) {
        local[kLimbUp1 + i].rotation = about(kX, angle);
        local[kLimbDown1 + i].rotation = about(kX, -angle);
    }
    local[kStringUp].translation = tip(0, angle), local[kStringDown].translation = tip(1, angle), local[kStringMiddle].translation = nock;
}

// --- The archer ----------------------------------------------------------------------------------------------------------------------

void Archer::create(Engine& engine, Person& person, const ArcherGear& gear, const Settings& settings) {
    destroy();
    m_engine = &engine, m_person = &person, m_gear = &gear, m_settings = settings;
    m_settings.into = normalize(m_settings.into);
    m_phase = Phase::Idle;
    m_time = m_raised = m_ready = m_drawn = m_recoil = m_open = 0.0f, m_since = 100.0f;
    m_fromShot = false;
    m_nock = {0, 0, gear.brace};
    m_target = person.feet() + Vec3{0, 1.5f, 0} + person.facing() * 20.0f;
    ecs::World& world = engine.world();
    SkinnedMeshRenderer shape;
    shape.mesh = &gear.bow, shape.materials = gear.bowMaterials, shape.boundsScale = 1.3f;
    AnimationPlayer player;
    player.skeleton = &gear.skeleton;
    bow = world.create(LocalTransform{}, JointAttachment{kHips, {}}, move(shape), move(player), PoseModifier{&Archer::bent, this});
    ecs::setParent(world, bow, person.body);
    MeshRenderer stick;
    stick.mesh = gear.arrow, stick.materials = gear.arrowMaterials, stick.visible = false, stick.figure = true;
    arrow = world.create(LocalTransform{}, JointAttachment{kHips, {}}, move(stick));
    ecs::setParent(world, arrow, person.body);
    if (gear.quiverful != render::kInvalidMesh) {
        MeshRenderer many;
        many.mesh = gear.quiverful, many.materials = gear.arrowMaterials, many.figure = true;
        quiverful = world.create(LocalTransform{}, JointAttachment{kChest, Transform{m_settings.quiver, Quat::lookRotation(m_settings.into, kZ), Vec3{1.0f}}}, move(many));
        ecs::setParent(world, quiverful, person.body);
    }
    person.adjust = &Archer::posed, person.user = this;
}

void Archer::destroy() {
    if (!m_engine) return;
    ecs::World& world = m_engine->world();
    if (world.alive(bow)) world.destroyRecursive(bow);
    if (world.alive(arrow)) world.destroyRecursive(arrow);
    if (world.alive(quiverful)) world.destroyRecursive(quiverful);
    if (m_person->user == this) m_person->adjust = nullptr, m_person->user = nullptr;
    m_engine = nullptr;
}

void Archer::sound(const audio::Sound* what, f32 volume, f32 pitch) const {
    if (what) m_engine->playAt(m_person->shownFeet() + Vec3{0, 1.4f, 0}, *what, volume, pitch, 3.0f);
}

bool Archer::update(const Orders& orders, f32 dt, Shot* shot) {
    m_time += dt, m_clock += dt, m_since += dt;
    m_target = orders.target;
    if (orders.aim || orders.draw) m_since = 0.0f;
    const bool wants = m_since < m_settings.patience;
    const auto enter = [&](Phase phase) { m_phase = phase, m_time = 0.0f; };
    const f32 arm = m_settings.bowInRightHand ? 1.0f : -1.0f;
    bool looses = false;

    switch (m_phase) {
    case Phase::Idle:
        if (wants) enter(Phase::Taking), m_fromShot = false, sound(m_gear->sounds.take, 0.35f);
        break;
    case Phase::Taking:
        if (m_time >= kTaking) enter(Phase::Nocked);
        break;
    case Phase::Nocked:
        if (orders.rest) m_draws = false;
        else if (orders.draw && (m_draws || m_drawn < 0.05f)) m_draws = true;
        else if (m_draws && !orders.draw) looses = m_drawn > 0.3f, m_draws = false;
        if (!wants && m_drawn < 0.01f && m_raised < 0.05f) enter(Phase::Returning), m_fromShot = false;
        break;
    case Phase::Loosed:
        // The next one, from where the hand is
        if (m_time >= kLoosed) enter(Phase::Taking), m_from = m_hand, m_fromShot = true, sound(m_gear->sounds.take, 0.35f);
        break;
    case Phase::Returning:
        if (wants) m_phase = Phase::Taking, m_time = max(kTaking - m_time, 0.0f);
        else if (m_time >= kTaking) enter(Phase::Idle);
        break;
    }

    const bool up = orders.aim || orders.draw || m_draws || (m_phase == Phase::Loosed && m_since < 1.0f);
    m_raised += ((up ? 1.0f : 0.0f) - m_raised) * toward(dt, up ? 9.0f : 5.0f);
    m_ready += ((wants || m_phase != Phase::Idle ? 1.0f : 0.0f) - m_ready) * toward(dt, 7.0f);
    m_recoil *= exp(-9.0f * dt);
    if (m_draws && m_raised > 0.75f) {
        if (!m_creaked && m_drawn > 0.15f) m_creaked = true, sound(m_gear->sounds.creak, 0.25f);
        m_drawn = min(m_drawn + dt / m_gear->drawSeconds, 1.0f);
    } else if (!looses) {
        m_drawn = max(m_drawn - dt * 3.0f, 0.0f);
        m_creaked = m_creaked && m_drawn > 0.0f;
    }
    m_open = max(pull(m_drawn), m_phase == Phase::Loosed || looses ? m_open : m_open - dt * 1.8f);
    // They stand wide, with the foot of the bow's side in front
    m_person->gait.settings.stagger = -arm * 0.1f * m_raised, m_person->gait.settings.spread = 0.1f + 0.08f * m_raised;
    if (!looses) return false;

    const Transform place = m_person->shownPlace() * m_arrowPlace;
    const f32 power = smoothstep(0.0f, 1.0f, m_drawn), speed = m_gear->speed * lerp(0.45f, 1.0f, power);
    Vec3 way = place.rotation.rotate({0, 0, -1});
    Arrows::aimAt(place.translation, m_target, speed, way);
    if (shot) *shot = {place.translation, way * speed, Quat::lookRotation(way), power};
    sound(m_gear->sounds.loose, 0.5f + 0.4f * power, 0.9f + 0.15f * power);
    enter(Phase::Loosed);
    m_let = m_nock.z;
    m_recoil = power, m_drawn = 0.0f, m_creaked = false;
    ++m_shots;
    return true;
}

void Archer::posed(Person&, Pose& pose, Span<Transform> model, f32 dt, void* user) { static_cast<Archer*>(user)->pose(pose, model, dt); }
void Archer::bent(ecs::World&, ecs::Entity, const Skeleton& skeleton, Span<Transform> local, void* user) { bendBow(skeleton, static_cast<Archer*>(user)->m_nock, local); }

void Archer::pose(Pose& pose, Span<Transform> model, f32 dt) {
    const Skeleton& skeleton = m_person->kit().skeleton;
    const f32 s = m_settings.bowInRightHand ? 1.0f : -1.0f; // the side of the bow
    const u32 bowWrist = s > 0.0f ? kWristR : kWristL, bowShoulder = s > 0.0f ? kShoulderR : kShoulderL;
    const u32 wrist = s > 0.0f ? kWristL : kWristR, shoulder = s > 0.0f ? kShoulderL : kShoulderR;
    const f32 raised = smoothstep(0.0f, 1.0f, m_raised), ready = smoothstep(0.0f, 1.0f, m_ready);
    // On a ladder and in the water both hands have something else to do, and the bow is put away
    const f32 away = max(m_person->climbs(), m_person->afloat());
    Transform own[kJointCount];
    for (u32 i = 0; away > 0.001f && i < kJointCount; ++i) own[i] = pose.joints[i];

    // Where to, from the body
    const Transform place = m_person->shownPlace();
    const Lengths& lengths = m_person->lengths();
    const f32 head = lengths.head, drawn = m_gear->draw * min(lengths.arms(), 1.0f); // short arms do not draw it as far
    const Vec3 eyes = model[kHead].translation + Vec3{0, 0.08f * head, 0};
    Vec3 direct = inverse(place).transformPoint(m_target) - eyes;
    direct = lengthSquared(direct) > 0.01f ? normalize(direct) : -kZ;
    const f32 pitch = asin(clamp(direct.y, -1.0f, 1.0f)), aside = clamp(atan2(-direct.x, -direct.z), -2.0f, 2.0f);
    const Vec3 ahead = (about(kY, aside) * about(kX, clamp(pitch, -1.1f, 1.2f))).rotate(-kZ), right = normalize(cross(ahead, kY)), up = cross(right, ahead);

    // The bow's shoulder goes to the front
    const f32 twist = clamp(s * (0.22f * ready + lerp(0.72f, 1.0f, m_open) * raised) + aside * raised, -1.3f, 1.3f);
    turn(skeleton, pose, model, kHips, about(kY, twist * 0.4f));
    turn(skeleton, pose, model, kSpine, about(kY, twist * 0.32f) * slerp(Quat{}, about(right, pitch * 0.4f), raised));
    turn(skeleton, pose, model, kChest, about(kY, twist * 0.28f) * slerp(Quat{}, about(right, pitch * 0.45f), raised));
    if (abs(twist) > 1e-3f) m_person->poseLegs(skeleton, pose, model);
    if (raised > 0.01f) animation::applyLookAt(skeleton, pose, model, kHead, -kZ, model[kHead].translation + ahead * 10.0f, raised, 1.7f, 1);

    if (m_settings.room > 0.0f) {
        turn(skeleton, pose, model, shoulder, about(kZ, -s * m_settings.room * 0.8f));
        turn(skeleton, pose, model, bowShoulder, about(kZ, s * m_settings.room) * about(kX, 0.12f * (1.0f - ready)));
    }

    // The string comes to the corner of the mouth, and the bow stands an arrow's length in front of that. Before they draw it is
    // closer, where the other hand reaches the string with a bent arm: then they push and pull.
    const f32 breath = sin(m_clock * 1.7f) * 0.004f;
    const Vec3 anchor = model[kHead].translation + right * (-s * 0.048f * head) + up * (0.01f * head + breath) + ahead * (0.075f * head);
    const f32 cant = -s * 0.14f;
    const Aim aimed{anchor + ahead * lerp(m_gear->brace + 0.35f * min(lengths.arms(), 1.0f), drawn, m_open), ahead, about(ahead, -cant).rotate(up)};
    // At rest it lies across in front of them, with the arrow to the ground on the side of the bow
    const Vec3 lowAhead = normalize(Vec3{s * 0.42f, -0.4f, -0.78f}), lowUp = Vec3{s * 0.5f, 0.8f, 0.1f};
    const Aim low{model[kSpine].translation + Vec3{s * 0.14f, 0.03f + breath, -0.5f * lengths.arms() - 0.6f * lengths.belly}, lowAhead, normalize(lowUp - lowAhead * dot(lowUp, lowAhead))};
    Aim aim = mix(low, aimed, raised);
    // It leaps out of the hand a little
    aim.up = normalize(aim.up + aim.ahead * (0.35f * m_recoil));
    aim.grip += aim.ahead * (0.03f * m_recoil);

    // The hand that holds it: the fist goes around the bow, with its back to the outside
    const auto grasp = [](const Aim& a) { return frame(cross(a.ahead, a.up), -a.ahead, -a.up); };
    Quat holds = grasp({aim.grip, aim.ahead, aim.up});
    const Vec3 inFist = lengths.grip() + Vec3{-s * 0.02f, 0, 0};
    const Vec3 elbowOut = lerp(Vec3{s * 0.7f, -0.35f, 0.35f}, right * (s * 0.8f) - up * 0.4f, raised);
    {
        // It can turn around the bow, which makes it easier for the wrist
        Vec3 bent;
        const Vec3 goal = animation::solveTwoBone(model[bowShoulder].translation, model[bowWrist - 1].translation, model[bowWrist].translation, aim.grip - holds.rotate(inFist), model[bowShoulder].translation + elbowOut, bent), arm = goal - bent;
        const f32 off = atan2(dot(cross(aim.ahead, arm), aim.up), dot(aim.ahead, arm));
        holds = about(aim.up, clamp(off * 0.6f, -0.7f, 0.7f)) * holds;
    }
    animation::applyTwoBone(skeleton, pose, model, bowWrist, aim.grip - holds.rotate(inFist), model[bowShoulder].translation + elbowOut, ready, &holds);
    // Without anything to do it hangs from the hand, a little tilted
    turn(skeleton, pose, model, bowWrist, about(model[bowWrist].rotation.rotate(kX), 0.55f * (1.0f - ready)));
    const Transform hand = model[bowWrist];
    const Vec3 front = hand.rotation.rotate(-kZ), down = hand.rotation.rotate(-kY);
    const Vec3 limb = normalize(front * 0.8f - down * 0.55f + model[kChest].rotation.rotate(kX) * (s * 0.3f));
    Vec3 out = front * 0.5f + down * 0.86f;
    out = normalize(out - limb * dot(out, limb));
    const Quat hangs = frame(cross(limb, -out), limb, -out), stands = frame(cross(aim.up, -aim.ahead), aim.up, -aim.ahead);
    const Transform bowPlace{hand.transformPoint(inFist), slerp(hangs, stands, ready), Vec3{1.0f}};

    // The other hand: at the arrow's end, or on its way to the quiver and back
    const f32 back = lerp(m_gear->brace, drawn, pull(m_drawn));
    m_nock = {0, 0, back};
    const Vec3 bowUp = bowPlace.rotation.rotate(kY), bowAhead = bowPlace.rotation.rotate(-kZ);
    const Vec3 nock = bowPlace.translation - bowAhead * back;
    const Quat pulls = grasp({nock, bowAhead, bowUp});
    const Transform chest = model[kChest];
    const Vec3 mouth = chest.transformPoint(m_settings.quiver), into = chest.rotation.rotate(m_settings.into);
    const Vec3 sideways = chest.rotation.rotate(kX) * s;
    const Quat reaches = frame(normalize(cross(-into, cross(sideways, -into))), -into, normalize(cross(sideways, -into)));

    // The elbow, from the shoulder: beside the body while they wait, up and outward when they aim, and behind when it is drawn
    const Vec3 outward = -sideways, forth = chest.rotation.rotate(-kZ);
    const Vec3 waits = outward + kY * 0.05f + forth * 0.1f, aims = lerp(right * (-s * 0.8f) + up * 0.4f - ahead * 0.1f, right * (-s * 0.75f) - up * 0.2f - ahead * 0.75f, m_open);
    const Vec3 hung = model[wrist - 1].translation - model[shoulder].translation;
    Vec3 elbow = lerp(waits, aims, raised), point = nock, points = bowAhead;
    Quat turned = pulls;
    bool shows = false, busy = true;
    if (m_phase == Phase::Taking || m_phase == Phase::Returning) {
        const f32 t = saturate((m_phase == Phase::Taking ? m_time : kTaking - m_time) / kTaking);
        const f32 there = smoothstep(0.0f, 0.5f, t) * smoothstep(0.0f, 0.3f, t), over = smoothstep(0.54f, 1.0f, t);
        // Over the shoulder to the quiver, and with an arrow around to the bow; the elbow goes in front and up
        const Transform from = m_fromShot ? chest * m_from : model[wrist];
        const Vec3 begins = from.transformPoint({0, -kFingers, 0}), taken = mouth - into * (0.16f * smoothstep(0.46f, 0.68f, t));
        const Vec3 around = outward * 0.36f + forth * 0.22f;
        const Vec3 up1 = lerp(begins, taken, there) + around * (sin(there * kPi) * sin(there * kPi));
        point = lerp(up1, nock, over) + (around + kY * 0.05f) * (sin(over * kPi) * sin(over * kPi));
        turned = slerp(slerp(from.rotation, reaches, there), pulls, over);
        elbow = lerp(lerp(m_fromShot ? elbow : hung, outward * 0.6f + forth * 0.6f + kY * 0.25f, there), elbow, over);
        points = normalize(lerp(into, bowAhead, over) + bowAhead * 0.001f + outward * (0.5f * sin(over * kPi)));
        shows = t > 0.48f;
    } else if (m_phase == Phase::Nocked) {
        shows = true;
    } else if (m_phase == Phase::Loosed) {
        // The fingers open, and the hand flies back along the cheek
        const f32 t = smoothstep(0.0f, 0.5f, m_time / kLoosed);
        point = bowPlace.translation - bowAhead * (m_let + 0.07f * t) + right * (-s * 0.05f * t);
    } else {
        busy = false;
    }
    if (busy) {
        const Vec3 pole = model[shoulder].translation + elbow;
        const Reach reach = reachFor(model, wrist, point, turned, pole);
        animation::applyTwoBone(skeleton, pose, model, wrist, reach.wrist, pole, 1.0f, &reach.turned);
    }
    if (away > 0.001f) {
        for (u32 i = 0; i < kJointCount; ++i) pose.joints[i].rotation = slerp(pose.joints[i].rotation, own[i].rotation, away);
        animation::localToModel(skeleton, pose.joints.span(), model);
        if (m_person->climber.climbs() || m_person->inBoat()) m_person->holdOn(skeleton, pose, model);
    }
    m_hand = inverse(model[kChest]) * model[wrist];
    NT_UNUSED(dt);

    // What they hold, by their hips
    ecs::World& world = m_engine->world();
    const Transform root = inverse(model[kHips]);
    world.getMut<JointAttachment>(bow)->offset = root * Transform{bowPlace.translation, bowPlace.rotation, Vec3{max(1.0f - 1.6f * away, 0.001f)}};
    const Vec3 held = model[wrist].transformPoint({0, -kFingers, 0});
    m_arrowPlace = {m_phase == Phase::Nocked ? nock : held, Quat::lookRotation(points, abs(points.y) > 0.98f ? kX : kY), Vec3{1.0f}};
    world.getMut<JointAttachment>(arrow)->offset = root * arrowAt(m_arrowPlace.translation, m_arrowPlace.rotation, m_gear->arrowLength);
    world.getMut<MeshRenderer>(arrow)->visible = shows && away < 0.3f;
}

// --- The arrows ----------------------------------------------------------------------------------------------------------------------

bool Arrows::aimAt(Vec3 from, Vec3 to, f32 speed, Vec3& direction) {
    const Vec3 d = to - from, flat{d.x, 0, d.z};
    const f32 away = length(flat);
    if (away < 0.01f) return lengthSquared(d) > 1e-6f && (direction = normalize(d), true);
    const f32 v2 = speed * speed, under = v2 * v2 - kGravity * (kGravity * away * away + 2.0f * d.y * v2);
    const f32 slope = under >= 0.0f ? (v2 - sqrt(under)) / (kGravity * away) : 1.0f;
    direction = normalize(flat * (1.0f / away) + kY * slope);
    return under >= 0.0f;
}

void Arrows::clear() {
    if (!m_engine) return;
    for (const Flight& each : m_arrows) {
        if (m_engine->world().alive(each.entity)) m_engine->world().destroyRecursive(each.entity);
    }
    m_arrows.clear();
}

u32 Arrows::flying() const {
    u32 count = 0;
    for (const Flight& each : m_arrows) count += each.flies;
    return count;
}

ecs::Entity Arrows::shoot(const Archer::Shot& shot, const Person& by) {
    ecs::World& world = m_engine->world();
    if (m_arrows.size() >= kMost) {
        if (world.alive(m_arrows[0].entity)) world.destroyRecursive(m_arrows[0].entity);
        m_arrows.removeAt(0);
    }
    MeshRenderer shape;
    shape.mesh = m_gear->arrow, shape.materials = m_gear->arrowMaterials, shape.figure = true;
    Flight& flight = m_arrows.emplace();
    flight.entity = world.create(LocalTransform{arrowAt(shot.at, shot.turned, m_gear->arrowLength)}, move(shape));
    flight.at = flight.from = shot.at, flight.velocity = shot.velocity;
    flight.by = m_engine->bodyOf(by.entity);
    return flight.entity;
}

void Arrows::update(f32 dt, FunctionRef<ArrowEnd(const ArrowHit& hit)> hit) {
    if (dt <= 0.0f) return;
    ecs::World& world = m_engine->world();
    m_arrows.removeIf([&](const Flight& each) { return !world.alive(each.entity); }); // went with what they were in
    for (u32 i = 0; i < m_arrows.size(); ++i) {
        Flight flight = m_arrows[i];
        flight.time += dt;
        if (!flight.flies) {
            // It trembles
            if (flight.time < 0.6f && flight.trembles) {
                const f32 shake = 0.05f * exp(-7.0f * flight.time) * sin(flight.time * 95.0f);
                const Vec3 tip{0, 0, -0.5f * m_gear->arrowLength};
                const Quat bent = about(kX, shake);
                Transform at = flight.place;
                at.translation = flight.place.transformPoint(tip - bent.rotate(tip)), at.rotation = flight.place.rotation * bent;
                world.getMut<LocalTransform>(flight.entity)->value = at;
            }
            m_arrows[i] = flight;
            continue;
        }
        flight.velocity += (Vec3{0, -kGravity, 0} + wind * 0.12f) * dt;
        const Vec3 way = normalize(flight.velocity), tip = way * m_gear->arrowLength, step = flight.velocity * dt;
        // From the nock, so that it hits also what is nearer than its tip when it is shot
        physics::QueryFilter filter;
        filter.ignore = flight.by, filter.layers = ~ignoreLayers;
        physics::RayHit met;
        const bool meets = m_engine->physics().raycast(flight.at + (flight.time > dt * 1.5f ? tip * 0.7f : Vec3{}), way, length(step) + m_gear->arrowLength * (flight.time > dt * 1.5f ? 0.3f : 1.0f), met, filter);
        if (!meets) {
            flight.at += step;
            world.getMut<LocalTransform>(flight.entity)->value = arrowAt(flight.at, Quat::lookRotation(way), m_gear->arrowLength);
            m_arrows[i] = flight;
            if (flight.time > 12.0f || flight.at.y < -60.0f) world.destroyRecursive(flight.entity);
            continue;
        }
        const f32 speed = length(flight.velocity);
        ArrowHit event{m_engine->entityOf(met.body), flight.entity, met.body, met.position, met.normal, flight.velocity, flight.from};
        // A push that things feel, though an arrow weighs little
        const bool loose = m_engine->physics().body(met.body).type == physics::BodyType::Dynamic;
        if (loose) m_engine->physics().applyImpulseAt(met.body, flight.velocity * (kMass * 2.0f), met.position);
        const ArrowEnd end = hit(event);
        flight.flies = false, flight.time = 0.0f;
        // In as far as it is fast; at a flat angle it slides off
        const f32 deep = clamp(speed * 0.0024f, 0.02f, 0.12f);
        const Transform at = arrowAt(met.position + way * (deep - m_gear->arrowLength), Quat::lookRotation(way), m_gear->arrowLength);
        world.getMut<LocalTransform>(flight.entity)->value = at;
        const u32 any = static_cast<u32>(abs(met.position.x * 31.0f + met.position.z * 17.0f)) % 3;
        if (end == ArrowEnd::Breaks) {
            if (m_gear->sounds.breaks) m_engine->playAt(met.position, *m_gear->sounds.breaks, 0.5f, 1.4f, 5.0f);
            world.destroyRecursive(flight.entity);
        } else if (end == ArrowEnd::Falls || dot(way, met.normal) > -0.12f) {
            RigidBody body;
            body.mass = 0.3f; // heavier than it is, for calm contacts
            body.velocity = (flight.velocity - met.normal * (1.4f * dot(flight.velocity, met.normal))) * 0.12f + Vec3{0, 0.6f, 0};
            body.angularVelocity = cross(way, met.normal) * 9.0f + Vec3{2.0f, 1.0f, 3.0f};
            Collider shape;
            shape.shape = physics::Shape::makeBox({0.012f, 0.012f, m_gear->arrowLength * 0.48f});
            shape.filter.layers = ignoreLayers ? ignoreLayers : shape.filter.layers;
            world.getMut<LocalTransform>(flight.entity)->value.translation += met.normal * 0.06f;
            world.add(flight.entity, move(shape));
            world.add(flight.entity, move(body));
            if (const audio::Sound* const s = m_gear->sounds.hits[any]) m_engine->playAt(met.position, *s, 0.35f, 1.5f, 4.0f);
        } else {
            if (const audio::Sound* const s = m_gear->sounds.hits[any]) m_engine->playAt(met.position, *s, 0.7f, 0.95f + 0.05f * static_cast<f32>(any), 7.0f);
            flight.place = at, flight.trembles = true;
            if (!event.entity.isNull() && world.alive(event.entity)) {
                const Transform under = m_engine->shownTransform(event.entity);
                flight.place = inverse(under) * at;
                ecs::setParent(world, flight.entity, event.entity);
                world.getMut<LocalTransform>(flight.entity)->value = flight.place;
            }
        }
        m_arrows[i] = flight;
    }
}

} // namespace nt::characters
