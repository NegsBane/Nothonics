#include <Nothonics/Characters/Creature.h>

#include <Nothonics/Animation/IK.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

using namespace runtime;

namespace {
constexpr Vec3 kX{1, 0, 0}, kY{0, 1, 0}, kZ{0, 0, 1};
Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }

// How a body attacks. The same act looks different on a wolf and on a snake:
//   Lunge     it crouches, springs and snaps its jaws        Swipe     it rears and strikes across with a paw
//   Stomp     it rears and comes down with both forelegs     Gore      head down, it paws the ground, and tosses the head up
//   Stab      the tail arcs over the back, or under          Lash      the tail whips around from the side
//   Legs      it rears and stabs with its front legs         Pincer    a pincer opens wide and snaps shut ahead
//   Hammer    both pincers come down                         Scythe    folded arms shoot forward
//   Whip      the neck coils back and cracks forward         Crash     it towers and falls on what is ahead
//   Stretch   it bunches up and shoots out                   Tentacle  an arm rises high and comes down like a whip
//   Sweep     an arm swings around from the side             Overhead  both arms come down from above
//   Dive      it pulls up and swoops, claws first            Peck      the head stabs
//   Kick      a leg strikes forward                          Dart      it draws itself together and shoots forward
//   Surge     they gather and pour forward                   Rake      a raised arm tears downward
//   Tendrils  the bell tilts and flings what hangs below it  Spit      the neck rears and the mouth stays open
//   Pulse     it swells and snaps back
enum class Manner : u8 { None, Lunge, Swipe, Stomp, Gore, Stab, Lash, Legs, Pincer, Hammer, Scythe, Whip, Crash, Stretch, Tentacle, Sweep, Overhead, Dive, Peck, Kick, Dart, Surge, Rake, Tendrils, Spit, Pulse, Count };

struct Timing {
    f32 strikes, all, lunge; // seconds, seconds, m/s: of a body about as large as a wolf
};
constexpr Timing kTimings[] = {{0, 0, 0},           {0.42f, 0.85f, 2.6f}, {0.46f, 0.95f, 1.6f}, {0.7f, 1.3f, 1.2f},  {0.6f, 1.1f, 5.0f},   {0.5f, 1.0f, 0.8f},   {0.56f, 1.15f, 0},    {0.5f, 1.0f, 1.4f},   {0.42f, 0.85f, 1.0f},
                               {0.62f, 1.2f, 0.8f}, {0.52f, 0.95f, 1.0f}, {0.5f, 1.0f, 1.0f},   {0.76f, 1.45f, 0.8f}, {0.52f, 1.05f, 0.8f}, {0.7f, 1.35f, 0},     {0.6f, 1.2f, 0.4f},   {0.8f, 1.5f, 0.5f},   {0.6f, 1.2f, 3.6f},
                               {0.36f, 0.75f, 1.6f}, {0.45f, 0.92f, 1.4f}, {0.55f, 1.1f, 5.0f}, {0.55f, 1.15f, 4.0f}, {0.5f, 1.0f, 1.6f},   {0.56f, 1.1f, 1.6f},  {0.7f, 1.7f, 0},      {0.6f, 1.05f, 0}};
static_assert(sizeof(kTimings) / sizeof(kTimings[0]) == static_cast<usize>(Manner::Count));
constexpr f32 kFlinches = 0.32f; // seconds

Manner mannerOf(const CreatureKit& kit, Creature::Act act) {
    using Act = Creature::Act;
    using Plan = CreatureLook::Plan;
    const CreatureRig& rig = kit.rig;
    const Plan plan = kit.look.plan;
    const bool pincers = plan == Plan::Scorpion || plan == Plan::Crab, limbs = plan == Plan::Tree || plan == Plan::Mound;
    switch (act) {
    case Act::Bite:
        if (plan == Plan::Serpent || plan == Plan::Centipede || plan == Plan::Bloom) return Manner::Whip;
        if (plan == Plan::Worm) return Manner::Crash;
        if (plan == Plan::Slug) return Manner::Stretch;
        if (plan == Plan::Bird) return Manner::Peck;
        if (plan == Plan::Swarm) return Manner::Surge;
        if (plan == Plan::Jelly) return Manner::Tendrils;
        return rig.necks.empty() ? Manner::Dart : Manner::Lunge;
    case Act::Claw:
        if (plan == Plan::Beast) return Manner::Swipe;
        if (pincers) return Manner::Pincer;
        if (plan == Plan::Insect && !rig.arms.empty()) return Manner::Scythe;
        if (plan == Plan::Spider || plan == Plan::Insect) return Manner::Legs;
        if (plan == Plan::Kraken || limbs) return Manner::Sweep;
        if (plan == Plan::Bird) return rig.hover > 0.0f ? Manner::Dive : Manner::Kick;
        if (plan == Plan::Spook && !rig.arms.empty()) return Manner::Rake;
        return mannerOf(kit, Act::Bite);
    case Act::Slam:
        if (plan == Plan::Beast) return Manner::Stomp;
        if (pincers) return Manner::Hammer;
        if (plan == Plan::Kraken) return Manner::Tentacle;
        if (limbs) return Manner::Overhead;
        if (plan == Plan::Swarm || plan == Plan::Jelly) return mannerOf(kit, Act::Bite);
        return Manner::Crash;
    case Act::Sting:
        if (rig.tails.empty() || (plan != Plan::Beast && plan != Plan::Scorpion && plan != Plan::Insect)) return mannerOf(kit, Act::Bite);
        return plan == Plan::Beast && kit.look.tail == CreatureLook::Tail::Spiked ? Manner::Lash : Manner::Stab;
    case Act::Charge:
        if (plan == Plan::Beast || plan == Plan::Insect) return Manner::Gore;
        return plan == Plan::Swarm ? Manner::Surge : plan == Plan::Jelly ? Manner::Tendrils : Manner::Dart;
    case Act::Breath: return Manner::Spit;
    case Act::Cast: return Manner::Pulse;
    default: return Manner::None;
    }
}
f32 approach(f32 rate, f32 dt) { return 1.0f - exp(-rate * dt); }

// Of several heads one or two strike at a time, by turns
bool headStrikes(u32 heads, u32 head, bool other) { return heads == 1 || head % heads == (other ? 1u : 0u) % heads || (heads > 3 && head % 3 == (other ? 1u : 2u)); }

// The part an arm has in an attack: 1 leads, less follows, 0 stays out of it. out: where it points, from the body
f32 armPlays(const CreatureRig& rig, Manner manner, Vec3 out, bool other) {
    const Vec3 flat{out.x, 0, out.z};
    if (lengthSquared(flat) < 0.04f * lengthSquared(out)) return 0.0f; // it hangs
    const f32 front = -flat.z / length(flat);
    const bool own = (flat.x > 0.0f) == other;
    switch (manner) {
    case Manner::Pincer: return own ? 1.0f : 0.0f;
    case Manner::Rake: return own ? 1.0f : 0.6f;
    case Manner::Hammer:
    case Manner::Overhead:
    case Manner::Scythe: return front > 0.0f ? 1.0f : 0.0f;
    case Manner::Tentacle: return front > 0.7f ? (own ? 1.0f : 0.45f) : 0.0f;
    case Manner::Sweep: return front > 0.0f && own && (rig.arms.size() <= 2 || front < 0.7f) ? 1.0f : 0.0f; // of many, one at the side
    default: return 0.0f;
    }
}
} // namespace

void Creature::create(Engine& engine, const CreatureKit& kit, Vec3 feet, f32 facingYaw, f32 size) {
    m_engine = &engine, m_kit = &kit, m_size = size;
    m_act = Act::Ready, m_manner = 0;
    m_clock = m_time = m_phase = m_looks = m_looking = m_flinch = m_speed = m_turned = m_strikeAt = m_ends = m_lunge = 0.0f;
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
    const f32 clock = m_clock * m_pace;
    f32 turn = turns, quick = agility;
    if (m_act != Act::Ready) {
        wanted *= m_act == Act::Hurt ? 0.2f : 0.35f;
        if (clock > m_strikeAt * 0.75f) turn *= 0.25f;
        if (m_act < Act::Hurt && clock > m_strikeAt * 0.55f && clock < m_strikeAt + 0.06f) {
            f32 speed = m_lunge * sqrt(m_size);
            // Up to what it is after, not through it: the body itself reaches the rest of the way
            const Vec3 to = m_look - feet();
            if (m_looks > 0.0f) speed = min(speed, max(length(Vec3{to.x, 0, to.z}) - reach() - 0.3f, 0.0f) * 10.0f);
            wanted = facing() * speed, quick = 40.0f;
        }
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
    if (m_act != Act::Ready && m_act != Act::Dead && m_clock * m_pace > m_ends) m_act = Act::Ready, m_clock = 0.0f;
}

bool Creature::act(Act what, f32 pace) {
    if (m_act != Act::Ready || what == Act::Ready) return false;
    const Manner manner = mannerOf(*m_kit, what);
    const Timing timing = kTimings[static_cast<u32>(manner)];
    // What is large is slow and heavy: a rat snaps in a third of a second, a dragon takes twice as long
    const f32 heavy = clamp(0.55f + 0.45f * sqrt(reach()), 0.8f, 1.8f);
    m_act = what, m_manner = static_cast<u8>(manner), m_pace = pace / heavy, m_clock = 0.0f, m_struck = false, m_other = !m_other;
    m_strikeAt = timing.strikes, m_ends = timing.all, m_lunge = timing.lunge;
    return true;
}

f32 Creature::untilStrike() const { return m_act == Act::Ready || m_act >= Act::Hurt || m_struck ? 9.0f : m_strikeAt / m_pace - m_clock; }

bool Creature::strikes() {
    if (untilStrike() > 0.0f) return false;
    return m_struck = true;
}

Creature::Act Creature::favorite(u32 which) const {
    using Look = CreatureLook;
    const Look& look = m_kit->look;
    const bool second = which % 3 == 2, flies = m_kit->rig.hover > 0.0f;
    switch (look.plan) {
    case Look::Plan::Beast:
        switch (look.head) {
        case Look::Head::Bear:
        case Look::Head::Cat:
        case Look::Head::Lion:
        case Look::Head::Ape:
        case Look::Head::Man:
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
    case Look::Plan::Spider: return second ? Act::Bite : Act::Claw;
    case Look::Plan::Scorpion: return second ? Act::Claw : Act::Sting;
    case Look::Plan::Crab: return second ? Act::Slam : Act::Claw;
    case Look::Plan::Spook: return m_kit->rig.arms.empty() ? Act::Charge : second ? Act::Charge : Act::Claw;
    case Look::Plan::Insect: return look.form == Look::Form::Mantis ? Act::Claw : look.form == Look::Form::Beetle ? Act::Charge : flies && !second ? Act::Sting : Act::Bite;
    case Look::Plan::Kraken:
    case Look::Plan::Tree:
    case Look::Plan::Mound: return second ? Act::Claw : Act::Slam;
    case Look::Plan::Worm: return second ? Act::Bite : Act::Slam;
    case Look::Plan::Jelly: return Act::Sting;
    case Look::Plan::Floater: return look.form == Look::Form::Wave ? Act::Slam : Act::Charge;
    case Look::Plan::Swarm: return Act::Charge;
    case Look::Plan::Bird: return flies == second ? Act::Bite : Act::Claw; // in the air the claws come first, on the ground the beak
    case Look::Plan::Fish: return look.form == Look::Form::Whale || look.form == Look::Form::Ray ? Act::Slam : Act::Bite;
    default: return Act::Bite;
    }
}

void Creature::hurt(Vec3 push, bool flinches) {
    if (m_act == Act::Dead) return;
    m_flinch = 1.0f;
    m_push += push;
    if (flinches && m_act != Act::Breath) m_act = Act::Hurt, m_clock = 0.0f, m_pace = 1.0f, m_strikeAt = 9.0f, m_ends = kFlinches;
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

Vec3 Creature::striker() const {
    const CreatureRig& rig = m_kit->rig;
    const Transform at = m_engine->shownTransform(entity);
    const Transform place{at.translation - Vec3{0, m_halfHeight + m_radius, 0}, at.rotation, Vec3{m_size}};
    const auto of = [&](u32 joint) { return place.transformPoint(m_model[joint].translation); };
    const Manner manner = static_cast<Manner>(m_manner);
    switch (manner) {
    case Manner::Swipe:
    case Manner::Stomp:
    case Manner::Legs:
    case Manner::Kick:
    case Manner::Dive:
        for (const CreatureRig::Leg& leg : rig.legs) {
            if ((leg.front || manner == Manner::Kick || manner == Manner::Dive) && (leg.side > 0.0f) == m_other) return of(leg.foot);
        }
        break;
    case Manner::Stab:
    case Manner::Lash:
        if (!rig.tails.empty()) return of(rig.tails[0].joints.back());
        break;
    case Manner::Pincer:
    case Manner::Hammer:
    case Manner::Scythe:
    case Manner::Tentacle:
    case Manner::Sweep:
    case Manner::Overhead:
    case Manner::Rake:
    case Manner::Tendrils: {
        const CreatureRig::Chain* best = nullptr;
        f32 most = 0.0f;
        for (const CreatureRig::Chain& arm : rig.arms) {
            const Vec3 out = arm.joints.size() > 1 ? m_kit->skeleton.rest[arm.joints[1]].translation : Vec3{0, 0, -1};
            // Of those that hang, the one in front
            const f32 plays = manner == Manner::Tendrils ? 1.0f - m_kit->skeleton.rest[arm.joints[0]].translation.z : armPlays(rig, manner, out, m_other) + ((out.x > 0.0f) == m_other ? 0.1f : 0.0f);
            if (plays > most) most = plays, best = &arm;
        }
        if (best) return of(best->joints.back());
        break;
    }
    case Manner::Surge: {
        Vec3 sum{};
        for (const u32 bit : rig.bits) sum += m_model[bit].translation;
        if (!rig.bits.empty()) return place.transformPoint(sum / static_cast<f32>(rig.bits.size()));
        break;
    }
    default: break;
    }
    const bool whole = manner == Manner::Dart || manner == Manner::Pulse || (manner == Manner::Crash && !rig.necks.empty() && rig.necks[0].joints.size() <= 2); // the body itself
    if (rig.necks.empty() || whole) return place.transformPoint(m_model[0].transformPoint({0, 0, -rig.radius}));
    for (u32 k = 0; k < rig.necks.size(); ++k) {
        if (headStrikes(rig.necks.size(), k, m_other)) return mouth(k);
    }
    return mouth(0);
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

    // The attack: it gathers itself, it goes, and it comes back
    const Manner manner = m_act > Act::Ready && m_act < Act::Hurt ? static_cast<Manner>(m_manner) : Manner::None;
    const bool fights = manner != Manner::None;
    const f32 clock = m_clock * m_pace, lands = m_strikeAt, ends = m_ends;
    // `sooner`: seconds ahead of the rest. The root of a neck or an arm leads and its end follows, as a whip does
    const auto winds = [&](f32 sooner) {
        const f32 c = clock + sooner;
        return fights ? smoothstep(0.0f, lands * 0.6f, c) * (1.0f - smoothstep(lands * 0.74f, lands * 0.97f, c)) : 0.0f;
    };
    const auto hits = [&](f32 sooner) {
        const f32 c = clock + sooner, from = lands * 0.74f;
        if (!fights || c <= from) return 0.0f;
        if (c < lands) return square((c - from) / (lands - from)); // fastest where it lands
        const f32 after = (c - lands) / max(ends - lands, 0.01f);
        if (manner == Manner::Spit) return 1.0f - smoothstep(0.45f, 1.0f, after); // holds
        return after < 0.22f ? 1.0f + 0.1f * sin(kPi * after / 0.22f) : 1.0f - smoothstep(0.3f, 1.0f, after); // goes on through, then back
    };
    const f32 wind = winds(0.0f), hit = hits(0.0f), landed = min(hit, 1.0f), side = m_other ? 1.0f : -1.0f;
    const f32 toss = fights ? smoothstep(lands, lands + 0.18f * (ends - lands), clock) * (1.0f - smoothstep(lands + 0.45f * (ends - lands), ends, clock)) : 0.0f; // of a head, right after
    const f32 gape = fights ? smoothstep(lands * 0.3f, lands * 0.68f, clock) * (1.0f - smoothstep(lands * 0.9f, lands, clock)) : 0.0f; // jaws open wide, and snap
    const f32 falls = dead ? smoothstep(0.0f, 0.55f, m_clock) : 0.0f, limp = dead ? smoothstep(0.1f, 0.8f, m_clock) : 0.0f, awake = 1.0f - falls;

    m_pose = skeleton.restPose();
    Array<Transform>& joint = m_pose.joints;
    const auto turn = [&](u32 j, Quat by) { joint[j].rotation = by * joint[j].rotation; };
    const bool flies = rig.hover > 0.0f && !rig.wings.empty();
    const Look::Plan plan = m_kit->look.plan;
    const bool towers = !rig.necks.empty() && rig.necks[0].joints.size() > 2; // a neck long enough to fall on somebody

    // The body
    Transform& root = joint[0];
    const f32 breath = sin(m_time * 1.9f), bob = sin(m_phase * 2.0f * kTwoPi) * walks;
    root.translation.y += (rig.hover * (1.0f + 0.1f * sin(m_time * 1.7f)) + bob * 0.018f + breath * 0.004f) * awake;
    f32 pitch = 0.02f * bob * (m_speed > 3.4f ? 4.0f : 1.0f), roll = clamp(-m_turned * 0.03f * m_speed, -0.25f, 0.25f) + m_flinch * 0.16f * (m_other ? 1.0f : -1.0f);
    f32 leans = 0.0f, twist = 0.0f; // how the attack tips and turns it
    Vec3 shift{}, swell{1.0f};
    const f32 far = rig.reach, low = skeleton.rest[0].translation.y, quiver = 0.012f * sin(m_time * 52.0f) * wind;
    switch (manner) {
    case Manner::Lunge: shift = Vec3{0, (0.05f * hit - 0.12f * wind) * low - 0.45f * hit * rig.hover, (0.14f * wind - 0.3f * hit) * far}, leans = 0.13f * hit - 0.1f * wind; break; // what flies comes down to it
    case Manner::Swipe: {
        const Look::Head head = m_kit->look.head;
        const f32 rears = head == Look::Head::Bear || head == Look::Head::Ape ? 0.5f : 0.28f;
        shift = Vec3{0, 0.03f * wind * low, (0.1f * wind - 0.06f * hit) * far}, leans = rears * (wind + 0.3f * hit), twist = side * (0.28f * hit - 0.2f * wind); // the paw reaches, the body stays back
        break;
    }
    case Manner::Stomp: shift = Vec3{0, (0.1f * wind + 0.04f * hit) * low, (0.05f * wind - 0.16f * hit) * far}, leans = 0.66f * wind + 0.22f * hit; break; // still half up when the hooves land on it
    case Manner::Gore: shift = Vec3{0, -0.08f * wind * low, (0.16f * wind - 0.3f * hit) * far}, leans = 0.16f * hit - 0.14f * wind; break;
    case Manner::Stab:
        if (plan == Look::Plan::Insect) shift = Vec3{0, 0.15f * wind * low - 0.35f * hit * rig.hover, (0.15f * wind - 0.6f * hit) * far}, leans = 0.6f * hit - 0.25f * wind; // the sting comes from below
        else shift = Vec3{0, -0.1f * wind * low, (0.12f * wind - 0.26f * hit) * far}, leans = 0.08f * wind - 0.26f * hit;
        break;
    case Manner::Lash: shift.z = -0.06f * hit * far, twist = side * (0.35f * wind - 0.65f * hit), roll += side * 0.08f * hit; break;
    case Manner::Legs: shift = Vec3{0, (0.2f * wind - 0.1f * hit) * low, (0.12f * wind - 0.32f * hit) * far}, leans = 0.5f * wind - 0.22f * hit; break;
    case Manner::Pincer: shift.z = (0.08f * wind - 0.24f * hit) * far, twist = side * (0.25f * hit - 0.15f * wind); break;
    case Manner::Hammer: shift = Vec3{0, (0.25f * wind - 0.12f * hit) * low, (0.06f * wind - 0.2f * hit) * far}, leans = 0.4f * wind - 0.18f * hit; break;
    case Manner::Scythe: shift = Vec3{0.03f * sin(clock * 9.0f) * wind, 0, (0.14f * wind - 0.3f * hit) * far}, leans = 0.12f * wind - 0.2f * hit; break;
    case Manner::Whip: shift.z = (0.1f * wind - (plan == Look::Plan::Centipede ? 0.42f : 0.15f) * hit) * far; break;
    case Manner::Crash:
        if (towers) shift.z = (0.06f * wind - 0.15f * hit) * far;
        else {
            shift = Vec3{0, (0.45f * wind - 0.14f * hit) * (low + 0.8f * rig.hover), (0.1f * wind - 0.55f * hit) * far}, leans = 0.55f * wind - 0.45f * hit;
            swell = Vec3{1.0f - 0.1f * wind + 0.12f * hit, 1.0f + 0.3f * wind - 0.25f * hit, 1.0f - 0.1f * wind + 0.2f * hit};
        }
        break;
    case Manner::Stretch: shift.z = (0.1f * wind - 0.3f * hit) * far, swell = Vec3{1.0f + 0.12f * wind - 0.1f * hit, 1.0f + 0.14f * wind - 0.1f * hit, 1.0f - 0.2f * wind + 0.3f * hit}; break;
    case Manner::Tentacle: shift.y = (0.1f * wind - 0.08f * hit) * low, leans = 0.2f * wind - 0.08f * hit; break;
    case Manner::Sweep: shift.z = -0.1f * hit * far, twist = side * (0.45f * hit - 0.32f * wind); break;
    case Manner::Overhead:
        shift.z = (0.06f * wind - (rig.legs.empty() ? 0.18f : 0.08f) * hit) * far, leans = 0.24f * wind - 0.2f * hit; // what stands on legs does not fall after its arms
        swell = Vec3{1.0f - 0.06f * wind + 0.1f * hit, 1.0f + 0.2f * wind - 0.16f * hit, 1.0f - 0.06f * wind + 0.1f * hit};
        break;
    case Manner::Dive: shift = Vec3{0, (0.3f * wind - 0.7f * hit) * rig.hover, (0.2f * wind - 0.45f * hit) * far}, leans = 0.5f * wind + 0.45f * hit; break;
    case Manner::Peck: shift = Vec3{0, 0.05f * wind * low - (flies ? 0.4f * rig.hover : 0.02f * low) * hit, (0.12f * wind - 0.42f * hit) * far}, leans = 0.18f * wind - (flies ? 0.42f : 0.26f) * hit; break;
    case Manner::Kick: shift = Vec3{0, 0.04f * wind * low, (0.08f * wind - 0.12f * hit) * far}, leans = 0.3f * wind + 0.22f * hit; break;
    case Manner::Dart:
        shift = Vec3{quiver, (0.14f * wind - 0.1f * hit) * low, (0.22f * wind - 0.45f * hit) * far}, leans = 0.25f * wind - 0.35f * hit;
        swell = Vec3{1.0f - 0.18f * wind - 0.12f * hit, 1.0f - 0.18f * wind - 0.12f * hit, 1.0f - 0.18f * wind + 0.4f * hit};
        break;
    case Manner::Rake: shift = Vec3{0, 0.08f * wind * low, (0.1f * wind - 0.3f * hit) * far}, leans = 0.28f * wind - 0.42f * hit, twist = side * (0.3f * hit - 0.25f * wind); break;
    case Manner::Tendrils:
        shift = Vec3{0, (0.15f * wind - 0.05f * hit) * low, (0.14f * wind - 0.36f * hit) * far}, leans = 0.4f * wind + 0.6f * hit;
        swell = Vec3{1.0f + 0.16f * wind - 0.14f * hit, 1.0f - 0.2f * wind + 0.2f * hit, 1.0f + 0.16f * wind - 0.14f * hit};
        break;
    case Manner::Spit: shift.z = (0.1f * wind - 0.12f * hit) * far, leans = 0.12f * wind - 0.08f * hit, swell = Vec3{1.0f + 0.05f * wind}; break;
    case Manner::Pulse: shift = Vec3{quiver, 0.1f * wind * low, (0.06f * wind - 0.14f * hit) * far}, swell = Vec3{1.0f - 0.2f * wind * (1.0f + 0.08f * sin(m_time * 40.0f)) + 0.26f * hit}; break; // it gathers, and bursts
    case Manner::Surge:
    case Manner::None:
    case Manner::Count: break;
    }
    if (!rig.legs.empty() || !rig.bits.empty()) swell = Vec3{1.0f}; // legs hold on to the ground
    root.translation += shift, pitch += leans;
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
    } else if (fights) root.scale = swell;
    root.rotation = about(kY, twist) * about(kZ, roll) * about(kX, pitch);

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
        const bool mine = manner == Manner::Spit || headStrikes(rig.necks.size(), k, m_other);
        const bool man = m_kit->look.head == Look::Head::Centaur; // his neck joints are a back: he turns his head, not his belly
        const f32 share = mine ? 1.0f : 0.3f, part = 1.0f / static_cast<f32>(count), between = 1.0f / static_cast<f32>(max(count, 2u) - 1);
        for (u32 i = 0; i < count; ++i) {
            const bool tip = i + 1 == count;
            const f32 along = static_cast<f32>(i) * between; // 0 at the body, 1 at the head
            const f32 sway = 0.05f * sin(m_time * 1.3f + static_cast<f32>(k) * 1.7f - static_cast<f32>(i) * 0.7f) * awake * (rig.slithers || count > 3 ? 1.8f : 0.6f);
            const f32 looks = man ? (tip ? 0.85f : 0.15f * between) : part;
            f32 up = lookPitch * looks + 0.5f * sway + (rig.necks.size() > 1 ? 0.06f * sin(m_time * 1.1f + static_cast<f32>(k) * 2.1f) : 0.0f);
            // The head stays on what it is after while the body rears and turns
            f32 aside = lookYaw * (man ? (tip ? 0.65f : 0.35f * between) : part) + sway - 0.7f * twist * part, bend = -0.6f * leans * part;
            switch (manner) {
            case Manner::Lunge: bend += tip ? 0.42f * hit - 0.35f * wind : (0.42f * wind - (count > 2 ? 0.95f : 0.5f) * hit) * between; break;
            case Manner::Spit: bend += tip ? 0.3f * hit - 0.35f * wind : (0.42f * wind - 0.5f * hit) * between; break;
            case Manner::Stretch: bend += tip ? 0.1f * hit : (0.3f * wind - 0.2f * hit) * between; break;
            case Manner::Gore: bend += (tip ? 0.5f : 0.75f * between) * toss - (tip ? 0.3f : 0.5f * between) * (wind + 0.6f * landed); break; // down and into it, and tossed up
            case Manner::Peck: bend += tip ? 0.3f * hit - 0.25f * wind : (0.55f * wind - (flies ? 1.0f : 0.6f) * hit) * between; break;
            case Manner::Crash:
                if (!towers) break;
                [[fallthrough]];
            case Manner::Whip: {
                // An S that straightens: the root goes first
                const f32 lead = 0.07f * (1.0f - along), coils = winds(lead), cracks = hits(lead);
                const f32 lift = plan == Look::Plan::Centipede ? 0.85f : plan == Look::Plan::Bloom ? 0.3f : 0.48f;
                const f32 drop = plan == Look::Plan::Centipede ? 0.3f : plan == Look::Plan::Bloom ? 1.1f : manner == Manner::Crash ? 0.9f : 0.7f;
                bend += lift * coils * (i == 0 ? 1.0f : tip ? -0.45f : along < 0.4f ? 0.22f : -0.78f) - drop * cracks * (i == 0 ? 0.55f : tip ? -0.32f : along < 0.4f ? 0.3f : along < 0.7f ? 0.15f : 0.0f);
                if (i == 0) aside += side * 0.3f * coils * share; // it comes in from the side
                break;
            }
            default: break;
            }
            up += bend * share - limp * 0.35f * part - (rig.slithers && dead ? 1.2f * limp * part : 0.0f);
            turn(neck.joints[i], about(kY, aside - (mine ? neck.aside * part * landed : 0.0f)) * about(kX, up));
        }
        if (neck.jaw >= 0) {
            const bool snaps = manner == Manner::Lunge || manner == Manner::Whip || manner == Manner::Crash || manner == Manner::Peck || manner == Manner::Stretch;
            const f32 open = manner == Manner::Spit ? 0.5f * wind + 0.62f * hit : snaps ? 0.85f * gape * share : 0.25f * wind;
            turn(static_cast<u32>(neck.jaw), about(kX, -(open + 0.03f + 0.02f * breath + 0.2f * limp)));
        }
    }

    // Tails
    for (const CreatureRig::Chain& tail : rig.tails) {
        const u32 count = tail.joints.size();
        const bool scorpion = plan == Look::Plan::Scorpion, hangs = count > 1 && joint[tail.joints[1]].translation.y < -0.7f * length(joint[tail.joints[1]].translation);
        const f32 between = 1.0f / static_cast<f32>(max(count, 2u) - 1);
        for (u32 i = 0; i < count; ++i) {
            const f32 t = static_cast<f32>(i), lead = 0.06f * (1.0f - t * between);
            f32 aside, up = 0.0f;
            if (rig.slithers) aside = (0.05f + 0.34f * min(m_speed * 0.6f, 1.0f)) * sin(m_phase * kTwoPi * 1.1f - t * 0.75f) * awake + clamp(m_turned * 0.06f, -0.2f, 0.2f) + 0.12f * limp;
            else aside = (0.06f + 0.05f * walks) * sin(m_time * 2.1f + tail.phase - t * 0.55f) * awake + clamp(m_turned * 0.05f, -0.16f, 0.16f), up = 0.03f * sin(m_time * 1.4f + tail.phase - t * 0.5f) * awake;
            if (scorpion) up = lerp(-0.44f - 0.02f * breath, 0.0f, limp);
            switch (manner) {
            case Manner::Stab: {
                const f32 cocks = winds(lead), stabs = hits(lead);
                if (scorpion) up += 0.14f * cocks + (i == 0 ? -0.9f : i < 3 ? -0.1f : 0.3f) * stabs; // it opens, and the whole of it comes over
                else if (plan == Look::Plan::Insect) up += 0.75f * stabs - 0.2f * cocks;
                else up -= 0.42f * cocks + (i < 3 ? 0.75f : 0.3f) * stabs;
                break;
            }
            case Manner::Lash: aside += side * (0.3f * winds(lead) - 0.5f * hits(lead)), up -= 0.1f * landed; break;
            case Manner::Whip:
            case Manner::Crash:
                if (rig.slithers) aside += 0.3f * wind * sin(t * 1.4f + 1.0f); // it coils
                break;
            case Manner::Dive: up += i == 0 ? 0.3f * (wind + landed) : 0.0f; break; // the tail brakes
            case Manner::Lunge:
            case Manner::Peck:
            case Manner::Gore:
                if (!rig.slithers && !hangs) aside += side * (0.9f * wind - hit) * between, up -= 0.3f * wind * between;
                break;
            case Manner::Rake:
            case Manner::Dart:
                if (hangs) up += 0.08f * wind - 0.22f * hit; // what hangs trails behind
                break;
            default: break;
            }
            turn(tail.joints[i], about(kY, aside) * about(kX, up));
        }
    }

    // Arms, tentacles
    for (u32 k = 0; k < rig.arms.size(); ++k) {
        const CreatureRig::Chain& arm = rig.arms[k];
        const u32 count = arm.joints.size();
        const Vec3 out = count > 1 ? joint[arm.joints[1]].translation : Vec3{0, 0, -1}, at = joint[arm.joints[0]].translation;
        const Vec3 flat{out.x, 0, out.z}, around{at.x, 0, at.z};
        const bool hangs = lengthSquared(flat) < 0.04f * lengthSquared(out); // straight down, or up
        // To raise it; what hangs spreads
        const Vec3 axis = !hangs ? normalize(cross(flat, kY)) : lengthSquared(around) > 1e-6f ? normalize(cross(around, kY)) * (out.y < 0.0f ? 1.0f : -1.0f) : kX;
        const f32 across = hangs ? 0.0f : acos(clamp(-flat.z / length(flat), -1.0f, 1.0f)); // how far it points away from straight ahead
        const f32 to = flat.x > 0.0f ? 1.0f : -1.0f, plays = armPlays(rig, manner, out, m_other), late = plays > 0.0f && plays < 1.0f ? 0.08f : 0.0f; // who follows comes a moment later
        const bool forward = !hangs && flat.z < 0.0f;
        const f32 part = 1.0f / static_cast<f32>(count), between = 1.0f / static_cast<f32>(max(count, 2u) - 1);
        for (u32 i = 0; i < count; ++i) {
            const f32 wave = sin(m_time * 1.8f + arm.phase * 1.3f - static_cast<f32>(i) * 0.7f) + (plan == Look::Plan::Kraken ? 0.7f : 0.0f); // what lies on the ground only rises
            f32 up = (0.09f + 0.06f * walks) * wave * awake - 0.5f * limp * part, in = 0.06f * sin(m_time * 1.2f + arm.phase) * awake, fling = 0.0f;
            const f32 lead = 0.07f * (1.0f - static_cast<f32>(i) * between) - late, w = winds(lead), h = hits(lead);
            switch (manner) {
            case Manner::Pincer: // one opens wide and snaps shut ahead, the other guards
                if (plays > 0.0f) up += (0.45f * w - 0.1f * h) * part, in += to * (0.95f * h - 0.5f * w) * part;
                else up += 0.2f * w * part, in -= to * 0.2f * w * part;
                break;
            case Manner::Hammer: up += plays * (1.3f * w - 0.45f * h) * part, in += to * plays * 1.2f * across * h * part; break;
            case Manner::Scythe: // folded high, and out: the blade at the end comes down last
                up += plays * (i + 1 == count ? 0.25f * h - w : i == 0 ? 0.7f * w - 0.35f * h : 0.5f * w - 0.3f * h);
                break;
            case Manner::Tentacle:
                if (plays > 0.0f) up += plays * ((2.0f * w + 0.1f * h) * part + (i * 2 > count ? 0.15f * w : 0.0f)), in += to * plays * 1.9f * across * h * part; // down in the middle
                else up -= 0.02f * landed; // the others brace
                break;
            case Manner::Sweep:
                if (plays > 0.0f) up += (0.5f * w + (plan == Look::Plan::Tree ? 0.0f : 0.3f) * h) * part, in += to * (1.35f * h - 0.75f * w) * part;
                else if (forward) in -= to * 0.3f * h * part; // the other one swings back
                break;
            case Manner::Overhead: up += plays * (2.1f * w - 0.2f * h) * part, in += to * plays * (0.25f * w + 2.0f * across * h) * part; break;
            case Manner::Rake: up += plays * (1.6f * w - 0.35f * h) * part, in += to * plays * (0.6f * h - 0.2f * w) * part; break;
            case Manner::Tendrils: fling = (out.y < 0.0f ? 1.0f : -1.0f) * (0.24f * h - 0.15f * w); break; // what hangs is flung forward
            case Manner::Dart:
                if (hangs) up += 0.5f * w * part, fling = (out.y < 0.0f ? -1.0f : 1.0f) * 0.3f * h; // and trails behind
                else if (forward) up += (0.5f * w + 0.2f * h) * part, in += to * (0.5f * h - 0.4f * w) * part; // wide open, and shut
                break;
            case Manner::Pulse:
            case Manner::Crash: up += (0.7f * w - 0.25f * h) * part + (manner == Manner::Crash ? 0.5f * h * part : 0.0f); break;
            case Manner::Whip: up += (0.5f * w - 0.4f * h) * part * (forward ? 1.0f : 0.6f); break; // leaves rise and slap down
            case Manner::None: break;
            default: // they threaten
                if (forward) up += 0.25f * w * part, in -= to * 0.3f * w * part;
                break;
            }
            turn(arm.joints[i], about(kY, in) * about(kX, fling) * about(axis, up));
        }
    }

    // Wings: folded, or on their way
    for (const CreatureRig::Wing& wing : rig.wings) {
        const f32 rate = plan == Look::Plan::Insect ? 46.0f : plan == Look::Plan::Fish ? 3.0f : 7.5f;
        const f32 open = flies ? awake : max(0.75f * wind, 0.55f * landed) * (fights ? 1.0f : 0.0f);
        f32 beat = sin(m_time * rate), late = sin(m_time * rate - 0.9f);
        if (manner == Manner::Dive) beat = lerp(lerp(beat, 0.95f, wind), -0.8f, landed), late = lerp(lerp(late, 0.7f, wind), -0.6f, landed); // held high, and swept down
        beat *= open, late *= open;
        const f32 fold = 1.0f - open;
        if (wing.tucked >= 0) { // one shape gives way to the other at the shoulder
            const f32 spread = smoothstep(0.1f, 0.7f, open), rests = 1.0f - smoothstep(0.3f, 0.8f, open);
            joint[wing.inner].scale = Vec3{max(spread, 0.001f)}, joint[static_cast<u32>(wing.tucked)].scale = Vec3{max(rests, 0.001f)};
        }
        if (wing.hang != 0.0f) { // along the flank, the feathers down
            turn(wing.inner, about(kX, -(0.1f + wing.raised) * fold) * about(kY, -wing.side * wing.turns * fold) * about(kZ, wing.side * (0.12f * open + 0.42f * fold + 0.55f * beat)) * about(kX, wing.hang * fold));
            turn(wing.outer, about(kY, -wing.side * wing.wrist * fold) * about(kZ, wing.side * 0.42f * late));
            continue;
        }
        turn(wing.inner, about(kY, -wing.side * 1.12f * fold) * about(kZ, wing.side * (0.12f + 0.55f * beat + 0.12f * fold)));
        turn(wing.outer, about(kY, -wing.side * 0.25f * fold) * about(kZ, wing.side * (0.42f * late - 0.18f * fold)));
    }

    // Those of a swarm go around. To attack they draw together and pour forward, not all at once, and scatter
    const f32 scatter = fights && clock > lands ? sin(kPi * saturate((clock - lands) / max(ends - lands, 0.01f))) : 0.0f;
    for (u32 k = 0; k < rig.bits.size(); ++k) {
        Transform& bit = joint[rig.bits[k]];
        const f32 id = static_cast<f32>(k), rate = 0.9f + 0.7f * modulo(id * 0.37f, 1.0f), a = m_time * rate * (k % 2 ? 1.0f : -1.0f) * 1.7f + id * 2.4f;
        const f32 lot = modulo(id * 0.618f, 1.0f), goes = hits(0.09f * lot), went = min(goes, 1.0f); // the last of them when it counts
        const Vec3 was = bit.translation;
        f32 r = length(Vec3{was.x, 0, was.z}), y = was.y + (was.y > 0.2f ? 0.12f * sin(m_time * 2.3f + id) : 0.025f * abs(sin(m_time * 9.0f + id))), forth = 0.0f;
        if (manner == Manner::Pulse) r *= 1.0f + 0.35f * wind - 0.3f * landed;
        else if (fights) {
            r *= 1.0f - 0.55f * wind - 0.45f * went + 0.5f * scatter;
            forth = ((0.8f + 0.5f * lot) * goes - 0.3f * wind) * far;
            // Those in the air close in; those on the ground leap
            if (was.y > 0.2f) y = lerp(y, 0.8f, 0.6f * went);
            else y += 0.45f * sin(kPi * saturate((clock - lands * 0.74f) / max(ends * 0.9f - lands * 0.74f, 0.01f)));
        }
        bit.translation = Vec3{sin(a) * r, y, cos(a) * r - forth};
        if (dead) bit.translation.y = lerp(bit.translation.y, 0.04f, limp);
        const f32 along = m_speed > 0.4f ? 0.6f * sin(a) : wrapAngle(a + (k % 2 ? -kHalfPi : kHalfPi));
        bit.rotation = about(kY, along * (1.0f - saturate(wind + went))) * about(kZ, dead ? 2.8f * limp : 0.25f * sin(m_time * 14.0f + id));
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
        // Where the leg begins now, and how long it is
        const Vec3 hip = m_model[leg.hip].translation;
        const f32 longs = distance(leg.stands, skeleton.rest[0].translation + skeleton.rest[leg.hip].translation);
        const bool own = (leg.side > 0.0f) == m_other;
        switch (manner) {
        case Manner::Stomp: // both tucked up, pawing, and out at what is ahead
            if (leg.front) target = lerp(lerp(target, rooted + Vec3{0, 0.18f + 0.05f * sin(clock * 16.0f + leg.side), 0.05f}, wind), leg.stands + Vec3{0, 0.45f * low, -0.32f * far}, landed);
            break;
        case Manner::Swipe:
        case Manner::Kick:
            if ((leg.front || manner == Manner::Kick) && own) { // drawn up to the shoulder, and out across what is ahead
                const Vec3 cocked = hip + (manner == Manner::Swipe ? Vec3{leg.side * 0.3f, 0.05f, -0.1f} : Vec3{0, -0.35f, -0.25f}) * longs;
                const Vec3 struck = hip + (manner == Manner::Swipe ? Vec3{-leg.side * 0.25f, -0.45f, -0.85f} : Vec3{0, -0.3f, -0.95f}) * longs;
                target = lerp(target, cocked + (struck - cocked) * hit, max(wind, landed));
            }
            break;
        case Manner::Legs:
            if (leg.front) { // high and wide, and down on it
                const Vec3 cocked = hip + Vec3{leg.side * 0.4f, 0.6f, -0.4f} * longs, struck = hip + Vec3{leg.side * 0.08f, -0.08f, -0.98f} * longs;
                target = lerp(target, cocked + (struck - cocked) * (hit * (own ? 1.0f : 0.85f)), max(wind, landed));
            } else if (k < 4) target += Vec3{leg.side * 0.1f, 0.22f, -0.1f} * (wind * longs); // the next pair threatens too
            break;
        case Manner::Dive: target = lerp(target + Vec3{0, 0.05f * wind, 0}, rooted + Vec3{leg.side * 0.04f, -0.02f, -0.12f}, landed); break; // claws out
        case Manner::Gore:
            if (leg.front && own) target += Vec3{0, 0.2f * abs(sin(clock * 13.0f)), 0.17f * sin(clock * 13.0f)} * (wind * longs); // it paws the ground
            break;
        default: break;
        }
        if (dead) target = lerp(target, rooted, falls);
        const Vec3 pole = lerp(leg.knees, m_model[0].transformPoint(leg.knees - skeleton.rest[0].translation), dead || flies ? 1.0f : 0.0f);
        const Quat flat = dead || flies ? m_model[0].rotation : Quat{};
        animation::applyTwoBone(skeleton, m_pose, m_model.span(), leg.foot, target, pole, 1.0f, &flat);
    }
    for (u32 i = 0; i < local.size(); ++i) local[i] = joint[i];
}

} // namespace nt::characters
