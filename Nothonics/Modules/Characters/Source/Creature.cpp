#include <Nothonics/Characters/Creature.h>

#include <Nothonics/Animation/IK.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

using namespace runtime;

namespace {
constexpr Vec3 kX{1, 0, 0}, kY{0, 1, 0}, kZ{0, 0, 1};
Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }

struct Timing {
    f32 strikes, all, lunge; // seconds, seconds, m/s
};
Timing timingOf(Creature::Act act) {
    static constexpr Timing kTimings[] = {{0, 0, 0}, {0.42f, 0.8f, 2.6f}, {0.44f, 0.85f, 2.0f}, {0.66f, 1.2f, 1.4f}, {0.5f, 1.0f, 0.6f}, {0.7f, 1.7f, 0}, {0.6f, 1.05f, 0}, {0.55f, 1.0f, 5.0f}, {9, 0.32f, 0}, {9, 1e9f, 0}};
    return kTimings[static_cast<u32>(act)];
}
f32 approach(f32 rate, f32 dt) { return 1.0f - exp(-rate * dt); }
} // namespace

void Creature::create(Engine& engine, const CreatureKit& kit, Vec3 feet, f32 facingYaw, f32 size) {
    m_engine = &engine, m_kit = &kit, m_size = size;
    m_act = Act::Ready;
    m_clock = m_time = m_phase = m_looks = m_looking = m_flinch = m_speed = m_turned = 0.0f;
    m_time = 3.7f * feet.x + 1.3f * feet.z; // so that not all breathe together
    m_velocity = m_push = {};
    m_struck = m_other = false;
    yaw = m_shownYaw = facingYaw;
    m_radius = kit.rig.radius * size;
    m_halfHeight = max(0.5f * (kit.rig.height + kit.rig.hover * 0.6f) * size - m_radius, 0.02f);
    Character character;
    character.desc.radius = m_radius, character.desc.halfHeight = m_halfHeight, character.swimsAt = 0.6f;
    ecs::World& world = engine.world();
    entity = world.create(LocalTransform{Transform{feet + Vec3{0, m_halfHeight + m_radius, 0}, about(kY, yaw), Vec3{1.0f}}}, move(character));
    SkinnedMeshRenderer renderer;
    renderer.mesh = &kit.mesh, renderer.materials = kit.materials;
    AnimationPlayer player;
    player.skeleton = &kit.skeleton;
    body = world.create(LocalTransform{Transform{{0, -(m_halfHeight + m_radius), 0}, {}, Vec3{size}}}, move(renderer), move(player), PoseModifier{&Creature::posed, this});
    ecs::setParent(world, body, entity);
    m_pose = kit.skeleton.restPose();
    m_model.resize(kit.skeleton.jointCount());
    animation::localToModel(kit.skeleton, m_pose.joints.span(), m_model.span());
}

void Creature::destroy() {
    if (m_engine && m_engine->world().alive(entity)) m_engine->world().destroyRecursive(entity);
    m_engine = nullptr;
}

void Creature::walk(Vec3 wanted, f32 toYaw, f32 dt) {
    if (m_act == Act::Dead) return;
    Character& character = *m_engine->world().getMut<Character>(entity);
    yaw = wrapAngle(yaw + character.turned);
    wanted.y = 0.0f;
    const Timing timing = timingOf(m_act);
    const f32 clock = m_clock * m_pace;
    f32 turn = turns, quick = agility;
    if (m_act != Act::Ready) {
        wanted *= m_act == Act::Hurt ? 0.2f : 0.35f;
        if (clock > timing.strikes * 0.75f) turn *= 0.25f;
        if (clock > timing.strikes * 0.55f && clock < timing.strikes + 0.06f) wanted = facing() * (timing.lunge * sqrt(m_size)), quick = 40.0f;
    }
    if (length(m_push) > 0.3f) quick = max(quick, 40.0f);
    wanted += m_push;
    m_push *= exp(-6.0f * dt);
    const f32 off = wrapAngle(toYaw - yaw);
    yaw = wrapAngle(yaw + clamp(off * min(1.0f, dt * 12.0f), -turn * dt, turn * dt));
    const f32 change = quick * (character.grounded ? 1.0f : 0.4f) * dt;
    const Vec3 difference = wanted - m_velocity;
    const f32 far = length(difference);
    m_velocity = far <= change ? wanted : m_velocity + difference * (change / far);
    character.velocity = m_velocity;
    m_engine->world().getMut<LocalTransform>(entity)->value.rotation = about(kY, yaw);
}

void Creature::jump(f32 speed) {
    if (m_act == Act::Dead) return;
    Character& character = *m_engine->world().getMut<Character>(entity);
    if (character.grounded) character.jumpSpeed = speed;
}

void Creature::update(f32 dt) {
    m_clock += dt, m_time += dt;
    m_looks = max(m_looks - dt * 2.0f, 0.0f);
    if (m_act != Act::Ready && m_act != Act::Dead && m_clock * m_pace > timingOf(m_act).all) m_act = Act::Ready, m_clock = 0.0f;
}

bool Creature::act(Act what, f32 pace) {
    if (m_act != Act::Ready || what == Act::Ready) return false;
    m_act = what, m_pace = pace, m_clock = 0.0f, m_struck = false, m_other = !m_other;
    return true;
}

f32 Creature::untilStrike() const { return m_act == Act::Ready || m_act >= Act::Hurt || m_struck ? 9.0f : timingOf(m_act).strikes / m_pace - m_clock; }

bool Creature::strikes() {
    if (untilStrike() > 0.0f) return false;
    return m_struck = true;
}

Creature::Act Creature::favorite(u32 which) const {
    using Look = CreatureLook;
    const Look& look = m_kit->look;
    const bool second = which % 3 == 2;
    switch (look.plan) {
    case Look::Plan::Beast:
        switch (look.head) {
        case Look::Head::Bear:
        case Look::Head::Cat:
        case Look::Head::Lion:
        case Look::Head::Ape:
        case Look::Head::Man:
        case Look::Head::Owl:
        case Look::Head::Eagle: return second ? Act::Bite : Act::Claw;
        case Look::Head::Elephant:
        case Look::Head::Horse:
        case Look::Head::Centaur: return Act::Slam;
        case Look::Head::Boar:
        case Look::Head::Stag:
        case Look::Head::Rhino: return second ? Act::Slam : Act::Charge;
        case Look::Head::Lizard: return look.tail == Look::Tail::Sting || look.tail == Look::Tail::Spiked ? (second ? Act::Sting : Act::Bite) : (second ? Act::Claw : Act::Bite);
        default: return Act::Bite;
        }
    case Look::Plan::Scorpion: return second ? Act::Claw : Act::Sting;
    case Look::Plan::Crab:
    case Look::Plan::Spook: return Act::Claw;
    case Look::Plan::Insect: return look.form == Look::Form::Mantis ? Act::Claw : look.form == Look::Form::Beetle ? Act::Charge : Act::Bite;
    case Look::Plan::Kraken:
    case Look::Plan::Tree:
    case Look::Plan::Mound:
    case Look::Plan::Jelly: return second ? Act::Claw : Act::Slam;
    case Look::Plan::Floater:
    case Look::Plan::Swarm: return Act::Charge;
    case Look::Plan::Bird: return second ? Act::Bite : Act::Claw;
    default: return Act::Bite;
    }
}

void Creature::hurt(Vec3 push, bool flinches) {
    if (m_act == Act::Dead) return;
    m_flinch = 1.0f;
    m_push += push;
    if (flinches && m_act != Act::Breath) m_act = Act::Hurt, m_clock = 0.0f, m_pace = 1.0f;
}

void Creature::die() {
    if (m_act == Act::Dead) return;
    m_act = Act::Dead, m_clock = 0.0f;
    m_velocity = {};
    m_engine->world().remove<Character>(entity);
}

Vec3 Creature::feet() const { return m_engine->world().get<LocalTransform>(entity)->value.translation - Vec3{0, m_halfHeight + m_radius, 0}; }
Vec3 Creature::shownFeet() const { return m_engine->shownTransform(entity).translation - Vec3{0, m_halfHeight + m_radius, 0}; }

Vec3 Creature::mouth(u32 head) const {
    const Transform at = m_engine->shownTransform(entity);
    const Transform place{at.translation - Vec3{0, m_halfHeight + m_radius, 0}, at.rotation, Vec3{m_size}};
    if (m_kit->rig.necks.empty()) return place.transformPoint(m_model[0].transformPoint({0, 0, -m_kit->rig.radius}));
    const CreatureRig::Neck& neck = m_kit->rig.necks[head % m_kit->rig.necks.size()];
    return place.transformPoint(m_model[neck.joints.back()].transformPoint(neck.mouth));
}

Transform Creature::saddle() const {
    const Transform at = m_engine->shownTransform(entity);
    const Transform place{at.translation - Vec3{0, m_halfHeight + m_radius, 0}, at.rotation, Vec3{m_size}};
    return {place.transformPoint(m_model[0].transformPoint(m_kit->rig.saddle)), at.rotation * m_model[0].rotation, Vec3{1.0f}};
}

void Creature::posed(ecs::World&, ecs::Entity, const animation::Skeleton&, Span<Transform> local, void* user) {
    Creature& self = *static_cast<Creature*>(user);
    self.pose(local, static_cast<f32>(self.m_engine->time().delta));
}

void Creature::pose(Span<Transform> local, f32 dt) {
    const CreatureRig& rig = m_kit->rig;
    const animation::Skeleton& skeleton = m_kit->skeleton;
    using Look = CreatureLook;
    const Transform shown = m_engine->shownTransform(entity);
    const Vec3 ahead = shown.rotation.rotate({0, 0, -1});
    const f32 shownYaw = atan2(-ahead.x, -ahead.z);
    const bool dead = m_act == Act::Dead;
    if (dt > 0.0f) m_turned += (wrapAngle(shownYaw - m_shownYaw) / dt - m_turned) * approach(8.0f, dt);
    m_shownYaw = shownYaw;

    // How fast it goes, in its own measure, and how far it is in its steps
    const Vec3 going = conjugate(about(kY, shownYaw)).rotate(m_velocity) / m_size;
    const f32 speed = length(going);
    m_speed += (speed - m_speed) * approach(12.0f, dt);
    const f32 pivots = saturate(abs(m_turned) * 0.35f) * rig.stride * 0.7f; // steps to turn
    const f32 moving = max(m_speed, pivots), stance = m_speed > 3.4f ? 0.45f : 0.6f, stride = rig.stride * (0.62f + 0.13f * min(moving, 6.0f));
    const f32 last = m_phase;
    m_phase = m_phase + dt * stance * moving / max(stride, 0.05f);
    if (floor(m_phase * 2.0f) != floor(last * 2.0f)) ++m_steps;
    m_phase = modulo(m_phase, 64.0f);
    const f32 walks = saturate(moving * 3.0f);
    m_flinch *= exp(-7.0f * dt);

    // The attack: first it gathers itself, then it goes
    const Timing timing = timingOf(m_act);
    const f32 clock = m_clock * m_pace;
    f32 wind = 0.0f, hit = 0.0f;
    const bool fights = m_act > Act::Ready && m_act < Act::Hurt;
    if (fights) {
        wind = smoothstep(0.0f, timing.strikes * 0.7f, clock) * (1.0f - smoothstep(timing.strikes * 0.75f, timing.strikes, clock));
        hit = smoothstep(timing.strikes * 0.75f, timing.strikes, clock) * (1.0f - smoothstep(timing.strikes + (timing.all - timing.strikes) * 0.35f, timing.all, clock));
    }
    const f32 falls = dead ? smoothstep(0.0f, 0.55f, m_clock) : 0.0f, limp = dead ? smoothstep(0.1f, 0.8f, m_clock) : 0.0f, awake = 1.0f - falls;

    m_pose = skeleton.restPose();
    Array<Transform>& joint = m_pose.joints;
    const auto turn = [&](u32 j, Quat by) { joint[j].rotation = by * joint[j].rotation; };
    const bool flies = rig.hover > 0.0f && !rig.wings.empty();

    // The body
    Transform& root = joint[0];
    const f32 breath = sin(m_time * 1.9f), bob = sin(m_phase * 2.0f * kTwoPi) * walks;
    root.translation.y += (rig.hover * (1.0f + 0.1f * sin(m_time * 1.7f)) + bob * 0.018f + breath * 0.004f) * awake;
    f32 pitch = 0.02f * bob * (m_speed > 3.4f ? 4.0f : 1.0f), roll = clamp(-m_turned * 0.03f * m_speed, -0.25f, 0.25f) + m_flinch * 0.16f * (m_other ? 1.0f : -1.0f);
    if (rig.legs.size() == 4 && m_act == Act::Slam) pitch += 0.62f * wind - 0.12f * hit;
    if (m_act == Act::Bite || m_act == Act::Charge) root.translation.z += (0.12f * wind - 0.16f * hit) * rig.reach, pitch += 0.1f * wind - 0.12f * hit;
    if (flies) pitch -= clamp(m_speed * 0.06f, 0.0f, 0.35f);
    if (dead) {
        if (rig.upright) {
            const f32 flat = lerp(1.0f, 0.16f, limp);
            root.scale = Vec3{lerp(1.0f, 1.25f, limp), flat, lerp(1.0f, 1.25f, limp)};
            root.translation.y = lerp(root.translation.y + rig.hover, rig.lies * flat, limp);
        } else if (!rig.slithers) {
            roll += 1.5f * falls * (m_other ? 1.0f : -1.0f);
            root.translation.y = lerp(root.translation.y + rig.hover * (1.0f - falls), rig.lies, falls);
        } else root.translation.y = lerp(root.translation.y, rig.lies, falls), roll += 1.1f * falls;
    }
    root.rotation = about(kZ, roll) * about(kX, pitch);

    // Necks look at what they are after
    m_looking += ((m_looks > 0.0f && !dead ? 1.0f : 0.0f) - m_looking) * approach(6.0f, dt);
    if (m_looks > 0.0f) {
        const Vec3 eyes = shown.translation - Vec3{0, m_halfHeight + m_radius, 0} + Vec3{0, rig.height * 0.8f * m_size, 0};
        const Vec3 to = conjugate(shown.rotation).rotate(m_look - eyes);
        m_lookLocal = lerp(m_lookLocal, normalize(length(to) > 0.01f ? to : Vec3{0, 0, -1}), approach(9.0f, dt));
    }
    const f32 lookYaw = clamp(atan2(-m_lookLocal.x, -m_lookLocal.z), -1.0f, 1.0f) * m_looking, lookPitch = clamp(asin(clamp(m_lookLocal.y, -1.0f, 1.0f)), -0.6f, 0.6f) * m_looking;
    for (u32 k = 0; k < rig.necks.size(); ++k) {
        const CreatureRig::Neck& neck = rig.necks[k];
        const u32 count = neck.joints.size();
        // Of several heads one or two strike at a time
        const bool mine = rig.necks.size() == 1 || k % rig.necks.size() == (m_other ? 1u : 0u) % rig.necks.size() || (rig.necks.size() > 3 && k % 3 == (m_other ? 1u : 2u)) || m_act == Act::Breath;
        const f32 w = mine ? wind : 0.3f * wind, h = mine ? hit : 0.0f, part = 1.0f / static_cast<f32>(count);
        const bool bites = m_act == Act::Bite || m_act == Act::Charge || m_act == Act::Breath || m_act == Act::Cast;
        for (u32 i = 0; i < count; ++i) {
            const f32 sway = 0.05f * sin(m_time * 1.3f + static_cast<f32>(k) * 1.7f - static_cast<f32>(i) * 0.7f) * awake * (rig.slithers || count > 3 ? 1.8f : 0.6f);
            f32 up = lookPitch * part + 0.5f * sway + (rig.necks.size() > 1 ? 0.06f * sin(m_time * 1.1f + static_cast<f32>(k) * 2.1f) : 0.0f);
            if (bites) up += (i + 1 == count ? -0.35f * w + 0.42f * h : (0.42f * w - (count > 2 ? 0.95f : 0.5f) * h) / static_cast<f32>(count - 1));
            up -= limp * 0.35f * part + (rig.slithers && dead ? 1.2f * limp * part : 0.0f);
            turn(neck.joints[i], about(kY, lookYaw * part + sway - neck.aside * part * h) * about(kX, up));
        }
        if (neck.jaw >= 0) turn(static_cast<u32>(neck.jaw), about(kX, -(0.6f * w + (m_act == Act::Breath ? 0.62f * h : 0.0f) + 0.03f + 0.02f * breath + 0.2f * limp)));
    }

    // Tails
    for (const CreatureRig::Chain& tail : rig.tails) {
        const u32 count = tail.joints.size();
        const bool scorpion = m_kit->look.plan == Look::Plan::Scorpion;
        for (u32 i = 0; i < count; ++i) {
            const f32 t = static_cast<f32>(i);
            f32 aside, up = 0.0f;
            if (rig.slithers) aside = (0.05f + 0.34f * min(m_speed * 0.6f, 1.0f)) * sin(m_phase * kTwoPi * 1.1f - t * 0.75f) * awake + clamp(m_turned * 0.06f, -0.2f, 0.2f) + 0.12f * limp;
            else aside = (0.06f + 0.05f * walks) * sin(m_time * 2.1f + tail.phase - t * 0.55f) * awake + clamp(m_turned * 0.05f, -0.16f, 0.16f), up = 0.03f * sin(m_time * 1.4f + tail.phase - t * 0.5f) * awake;
            if (scorpion) up = lerp(-0.44f - 0.02f * breath - 0.06f * wind, 0.0f, limp) + (m_act == Act::Sting ? (i == 0 ? -0.75f : i > 3 ? 0.28f : -0.05f) * hit : 0.0f);
            else if (m_act == Act::Sting) up += -0.3f * wind - (i < 2 ? 0.45f : 0.3f) * hit;
            turn(tail.joints[i], about(kY, aside) * about(kX, up));
        }
    }

    // Arms, tentacles
    for (u32 k = 0; k < rig.arms.size(); ++k) {
        const CreatureRig::Chain& arm = rig.arms[k];
        const Vec3 out = arm.joints.size() > 1 ? joint[arm.joints[1]].translation : Vec3{0, 0, -1};
        const Vec3 flat{out.x, 0, out.z};
        const Vec3 axis = lengthSquared(flat) > 1e-6f ? normalize(cross(flat, kY)) : kX; // to raise it
        const bool forward = out.z < 0.0f, mine = m_act == Act::Slam || (k % 2 == 1) == m_other;
        const u32 count = arm.joints.size();
        for (u32 i = 0; i < count; ++i) {
            const f32 wave = sin(m_time * 1.8f + arm.phase * 1.3f - static_cast<f32>(i) * 0.7f), part = 1.0f / static_cast<f32>(count);
            f32 up = (0.09f + 0.06f * walks) * wave * awake - 0.5f * limp * part, in = 0.06f * sin(m_time * 1.2f + arm.phase) * awake;
            if (fights && forward && mine) up += (1.7f * wind - 0.75f * hit) * part, in += (out.x > 0.0f ? 1.0f : -1.0f) * (0.7f * hit - 0.35f * wind) * part;
            turn(arm.joints[i], about(kY, in) * about(axis, up));
        }
    }

    // Wings: folded, or on their way
    for (const CreatureRig::Wing& wing : rig.wings) {
        const f32 rate = m_kit->look.plan == Look::Plan::Insect ? 46.0f : m_kit->look.plan == Look::Plan::Fish ? 3.0f : 7.5f;
        const f32 open = flies ? awake : max(0.75f * wind, 0.55f * hit) * (fights ? 1.0f : 0.0f), beat = sin(m_time * rate) * open, late = sin(m_time * rate - 0.9f) * open;
        const f32 fold = 1.0f - open;
        turn(wing.inner, about(kY, -wing.side * 1.12f * fold) * about(kZ, wing.side * (0.12f + 0.55f * beat + 0.12f * fold)));
        turn(wing.outer, about(kY, -wing.side * 0.25f * fold) * about(kZ, wing.side * (0.42f * late - 0.18f * fold)));
    }

    // Those of a swarm go around
    for (u32 k = 0; k < rig.bits.size(); ++k) {
        Transform& bit = joint[rig.bits[k]];
        const f32 id = static_cast<f32>(k), rate = 0.9f + 0.7f * modulo(id * 0.37f, 1.0f), a = m_time * rate * (k % 2 ? 1.0f : -1.0f) * 1.7f + id * 2.4f;
        const f32 r = length(Vec3{bit.translation.x, 0, bit.translation.z}) * (1.0f - 0.45f * hit + 0.2f * wind);
        const Vec3 was = bit.translation;
        bit.translation = Vec3{sin(a) * r, was.y + (was.y > 0.2f ? 0.12f * sin(m_time * 2.3f + id) : 0.025f * abs(sin(m_time * 9.0f + id))), cos(a) * r - 0.35f * hit};
        if (dead) bit.translation.y = lerp(bit.translation.y, 0.04f, limp);
        const f32 along = m_speed > 0.4f ? 0.6f * sin(a) : a + (k % 2 ? -kHalfPi : kHalfPi);
        bit.rotation = about(kY, along) * about(kZ, dead ? 2.8f * limp : 0.25f * sin(m_time * 14.0f + id));
    }

    animation::localToModel(skeleton, joint.span(), m_model.span());

    // Legs reach for where their feet should be
    const Vec3 way = m_speed > 0.05f ? going * (1.0f / max(speed, 0.05f)) : Vec3{0, 0, -1};
    const bool gallops = m_speed > 3.4f && rig.legs.size() == 4;
    for (u32 k = 0; k < rig.legs.size(); ++k) {
        const CreatureRig::Leg& leg = rig.legs[k];
        const f32 phase = gallops ? (leg.front ? 0.0f : 0.45f) + (leg.side > 0 ? 0.12f : 0.0f) : leg.phase;
        const f32 t = modulo(m_phase + phase, 1.0f);
        f32 along, lift = 0.0f;
        if (t < stance) along = 0.5f - t / stance;
        else {
            const f32 s = (t - stance) / (1.0f - stance);
            along = -0.5f + smoothstep(0.0f, 1.0f, s), lift = sin(kPi * s) * leg.lifts * (0.7f + 0.12f * min(moving, 5.0f));
        }
        const f32 go = saturate(m_speed * 3.0f);
        Vec3 target = leg.stands + way * (along * stride * go) + Vec3{0, lift * walks, 0};
        target += cross(Vec3{0, 1, 0}, Vec3{leg.stands.x, 0, leg.stands.z}) * (along * clamp(m_turned * 0.18f, -0.35f, 0.35f) * (1.0f - 0.5f * go));
        const Vec3 rooted = m_model[0].transformPoint(leg.stands - (skeleton.rest[0].translation)); // as if it were stiff
        if (flies) target = rooted + Vec3{0, 0.16f, 0.1f};
        if (m_act == Act::Slam && leg.front && rig.legs.size() == 4) target = lerp(target, rooted + Vec3{0, 0.18f, 0.05f}, wind);
        if (m_act == Act::Claw && leg.front && (leg.side > 0) == m_other) target = lerp(target, leg.stands + Vec3{-leg.side * (0.24f * hit - 0.1f * wind), rig.height * (0.55f * wind + 0.3f * hit), -0.42f * hit - 0.05f * wind} * 1.0f, max(wind, hit));
        if (dead) target = lerp(target, rooted, falls);
        const Vec3 pole = lerp(leg.knees, m_model[0].transformPoint(leg.knees - skeleton.rest[0].translation), dead || flies ? 1.0f : 0.0f);
        const Quat flat = dead || flies ? m_model[0].rotation : Quat{};
        animation::applyTwoBone(skeleton, m_pose, m_model.span(), leg.foot, target, pole, 1.0f, &flat);
    }
    for (u32 i = 0; i < local.size(); ++i) local[i] = joint[i];
}

} // namespace nt::characters
