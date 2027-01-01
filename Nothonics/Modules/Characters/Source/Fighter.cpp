#include <Nothonics/Characters/Fighter.h>

#include <Nothonics/Animation/IK.h>
#include <Nothonics/Math/Intersection.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

using namespace runtime;

namespace {
constexpr Vec3 kX{1, 0, 0}, kY{0, 1, 0}, kZ{0, 0, 1};
Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }

// --- Stances ------------------------------------------------------------------------------------------------------------------------

constexpr Stance kReady{.hand = {0.22f, -0.2f, -0.31f}, .blade = {-0.16f, 0.8f, -0.58f}, .shield = {-0.2f, -0.2f, -0.35f}, .normal = {-0.3f, 0.08f, -1}, .twist = -0.38f, .bend = 0.08f, .sink = 0.035f};
constexpr Stance kBlock{.hand = {0.27f, -0.24f, -0.16f}, .blade = {0.05f, 0.8f, -0.45f}, .shield = {-0.05f, 0.06f, -0.44f}, .normal = {0, 0.05f, -1}, .twist = -0.3f, .bend = 0.14f, .sink = 0.07f};
constexpr Stance kRunning{.hand = {0.3f, -0.36f, -0.12f}, .blade = {0.1f, 0.35f, -0.9f}, .shield = {-0.33f, -0.22f, -0.18f}, .normal = {-0.9f, 0.1f, -0.5f}, .twist = -0.05f, .bend = 0.1f};
constexpr Stance kDodging{.hand = {0.27f, -0.18f, -0.2f}, .blade = {0.2f, 0.75f, -0.4f}, .shield = {-0.1f, 0.0f, -0.4f}, .normal = {-0.15f, 0.05f, -1}, .twist = -0.25f, .bend = 0.26f, .sink = 0.17f};
constexpr Stance kStaggered{.hand = {0.46f, -0.2f, 0.02f}, .blade = {0.7f, 0.1f, 0.25f}, .shield = {-0.42f, -0.2f, 0.0f}, .normal = {-1, 0.1f, -0.2f}, .twist = 0.25f, .bend = -0.24f, .sink = 0.1f};

struct Key {
    f32 time;
    Stance stance;
};
constexpr Vec3 kAway{-0.42f, -0.12f, -0.1f}, kAside{-0.88f, 0.05f, -0.45f}; // the shield while the sword swings

// From the right shoulder down to the left
constexpr Key kSlash[] = {
    {0.0f, kReady},
    {0.24f, {.hand = {0.42f, 0.2f, 0.03f}, .blade = {0.35f, 0.75f, 0.55f}, .edge = {0.5f, 0.3f, 0.8f}, .shield = {-0.2f, -0.02f, -0.36f}, .normal = {-0.3f, 0, -1}, .twist = -0.75f, .bend = -0.03f, .side = 0.08f, .sink = 0.06f}},
    {0.31f, {.hand = {0.46f, 0.19f, -0.12f}, .blade = {0.75f, 0.6f, -0.05f}, .edge = {0.6f, 0.3f, 0.7f}, .shield = {-0.3f, -0.06f, -0.28f}, .normal = {-0.6f, 0, -0.8f}, .twist = -0.55f, .bend = 0.02f, .side = 0.04f, .sink = 0.07f}},
    {0.38f, {.hand = {0.26f, 0.13f, -0.46f}, .blade = {0.42f, 0.2f, -0.88f}, .edge = {0.9f, 0.3f, 0.2f}, .shield = kAway, .normal = kAside, .twist = -0.05f, .bend = 0.1f, .sink = 0.08f}},
    {0.44f, {.hand = {0.02f, 0.05f, -0.52f}, .blade = {-0.36f, 0.0f, -0.93f}, .edge = {0.9f, 0.3f, 0.1f}, .shield = kAway, .normal = kAside, .twist = 0.3f, .bend = 0.14f, .side = -0.04f, .sink = 0.08f}},
    {0.51f, {.hand = {-0.2f, -0.06f, -0.4f}, .blade = {-0.88f, -0.2f, -0.42f}, .edge = {0.5f, 0.4f, -0.6f}, .shield = kAway, .normal = kAside, .twist = 0.55f, .bend = 0.14f, .side = -0.05f, .sink = 0.07f}},
    {0.66f, {.hand = {-0.2f, -0.05f, -0.36f}, .blade = {-0.85f, 0.15f, -0.3f}, .edge = {0.3f, 0.5f, -0.6f}, .shield = kAway, .normal = kAside, .twist = 0.5f, .bend = 0.1f, .sink = 0.05f}},
    {1.0f, kReady},
};
// Back from the left to the right
constexpr Key kBackhand[] = {
    {0.0f, {.hand = {-0.2f, -0.03f, -0.36f}, .blade = {-0.85f, 0.1f, -0.3f}, .edge = {0.3f, 0.5f, -0.6f}, .shield = kAway, .normal = kAside, .twist = 0.5f, .bend = 0.1f, .sink = 0.05f}},
    {0.17f, {.hand = {-0.22f, 0.1f, -0.3f}, .blade = {-0.8f, 0.5f, 0.15f}, .edge = {-0.3f, -0.2f, -0.9f}, .shield = kAway, .normal = kAside, .twist = 0.62f, .bend = 0.04f, .sink = 0.07f}},
    {0.25f, {.hand = {-0.16f, 0.12f, -0.42f}, .blade = {-0.8f, 0.2f, -0.55f}, .edge = {-0.7f, -0.2f, -0.2f}, .shield = kAway, .normal = kAside, .twist = 0.42f, .bend = 0.08f, .sink = 0.08f}},
    {0.31f, {.hand = {0.08f, 0.13f, -0.53f}, .blade = {-0.15f, 0.08f, -0.98f}, .edge = {-0.8f, -0.4f, 0.2f}, .shield = kAway, .normal = kAside, .twist = 0.0f, .bend = 0.12f, .sink = 0.08f}},
    {0.37f, {.hand = {0.34f, 0.1f, -0.44f}, .blade = {0.6f, 0.05f, -0.78f}, .edge = {-0.6f, -0.5f, -0.1f}, .shield = kAway, .normal = kAside, .twist = -0.4f, .bend = 0.1f, .sink = 0.07f}},
    {0.45f, {.hand = {0.5f, 0.05f, -0.2f}, .blade = {0.97f, 0.1f, 0.1f}, .edge = {-0.1f, -0.5f, -0.8f}, .shield = {-0.32f, -0.12f, -0.26f}, .normal = {-0.6f, 0.05f, -0.8f}, .twist = -0.65f, .bend = 0.04f, .sink = 0.05f}},
    {0.88f, kReady},
};
// Over the head and down
constexpr Key kOverhead[] = {
    {0.0f, kReady},
    {0.3f, {.hand = {0.18f, 0.42f, -0.04f}, .blade = {0.12f, 0.45f, 0.88f}, .edge = {0.05f, -0.4f, 0.6f}, .shield = {-0.2f, 0.04f, -0.36f}, .normal = {-0.2f, 0, -1}, .twist = -0.5f, .bend = -0.12f, .sink = 0.02f}},
    {0.38f, {.hand = {0.16f, 0.45f, -0.22f}, .blade = {0.04f, 0.98f, 0.15f}, .edge = {0.05f, -0.1f, 1}, .shield = {-0.3f, -0.05f, -0.28f}, .normal = {-0.6f, 0, -0.8f}, .twist = -0.3f, .bend = 0.0f, .sink = 0.04f}},
    {0.45f, {.hand = {0.1f, 0.24f, -0.5f}, .blade = {-0.02f, 0.45f, -0.9f}, .edge = {0.05f, 0.9f, 0.4f}, .shield = kAway, .normal = kAside, .twist = 0.05f, .bend = 0.16f, .sink = 0.09f}},
    {0.51f, {.hand = {0.05f, -0.04f, -0.53f}, .blade = {-0.05f, -0.22f, -0.97f}, .edge = {0.05f, 0.95f, 0.1f}, .shield = kAway, .normal = kAside, .twist = 0.22f, .bend = 0.3f, .sink = 0.14f}},
    {0.58f, {.hand = {0.0f, -0.26f, -0.42f}, .blade = {-0.12f, -0.7f, -0.7f}, .edge = {0.05f, 0.8f, -0.4f}, .shield = kAway, .normal = kAside, .twist = 0.3f, .bend = 0.36f, .sink = 0.15f}},
    {0.74f, {.hand = {0.02f, -0.28f, -0.38f}, .blade = {-0.1f, -0.6f, -0.75f}, .edge = {0.05f, 0.8f, -0.3f}, .shield = kAway, .normal = kAside, .twist = 0.2f, .bend = 0.3f, .sink = 0.12f}},
    {1.15f, kReady},
};
// Straight ahead
constexpr Key kThrust[] = {
    {0.0f, kReady},
    {0.26f, {.hand = {0.3f, -0.06f, 0.0f}, .blade = {-0.12f, 0.1f, -0.99f}, .edge = {0.5f, -0.8f, 0.2f}, .shield = {-0.14f, -0.02f, -0.4f}, .normal = {-0.2f, 0, -1}, .twist = -0.8f, .bend = 0.04f, .sink = 0.09f}},
    {0.33f, {.hand = {0.26f, 0.0f, -0.2f}, .blade = {-0.1f, 0.06f, -0.99f}, .edge = {0.5f, -0.8f, 0.2f}, .shield = {-0.3f, -0.06f, -0.28f}, .normal = {-0.6f, 0, -0.8f}, .twist = -0.45f, .bend = 0.08f, .sink = 0.1f}},
    {0.41f, {.hand = {0.08f, 0.08f, -0.6f}, .blade = {-0.04f, 0.02f, -1.0f}, .edge = {0.4f, -0.9f, 0.1f}, .shield = kAway, .normal = kAside, .twist = 0.35f, .bend = 0.2f, .sink = 0.12f}},
    {0.5f, {.hand = {0.07f, 0.08f, -0.62f}, .blade = {-0.04f, 0.02f, -1.0f}, .edge = {0.4f, -0.9f, 0.1f}, .shield = kAway, .normal = kAside, .twist = 0.4f, .bend = 0.22f, .sink = 0.12f}},
    {0.7f, {.hand = {0.24f, -0.06f, -0.24f}, .blade = {-0.12f, 0.3f, -0.95f}, .edge = {0.5f, -0.7f, 0.2f}, .shield = {-0.3f, -0.1f, -0.28f}, .normal = {-0.6f, 0, -0.8f}, .twist = -0.2f, .bend = 0.1f, .sink = 0.07f}},
    {1.0f, kReady},
};
struct Move {
    Span<const Key> keys;
    f32 from, to; // when the blade is on its way
    f32 chain;    // from here the next attack may begin
    f32 lunge;    // meters
    f32 damage, stamina;
};
const Move& moveOf(Attack attack) {
    static constexpr Move kMoves[] = {
        {kSlash, 0.29f, 0.54f, 0.52f, 0.42f, 21.0f, 13.0f},
        {kBackhand, 0.2f, 0.44f, 0.5f, 0.32f, 19.0f, 12.0f},
        {kOverhead, 0.36f, 0.6f, 0.8f, 0.5f, 31.0f, 19.0f},
        {kThrust, 0.3f, 0.5f, 0.68f, 0.7f, 27.0f, 17.0f},
    };
    return kMoves[static_cast<u32>(attack)];
}

// Gathers it at the side, and lets it go straight ahead: the hand of the shield is the one that casts
constexpr Key kCast[] = {
    {0.0f, kReady},
    {0.28f, {.hand = {0.24f, -0.12f, -0.22f}, .blade = {-0.05f, 0.95f, -0.25f}, .edge = {0.5f, -0.6f, 0.3f}, .shield = {-0.26f, 0.02f, -0.16f}, .normal = {-0.5f, 0.2f, -0.8f}, .twist = 0.45f, .bend = -0.04f, .sink = 0.05f}},
    {0.42f, {.hand = {0.22f, 0.02f, -0.4f}, .blade = {-0.05f, 0.75f, -0.65f}, .edge = {0.5f, -0.6f, 0.3f}, .shield = {-0.05f, 0.16f, -0.56f}, .normal = {0, 0.1f, -1}, .twist = -0.35f, .bend = 0.14f, .sink = 0.08f}},
    {0.58f, {.hand = {0.22f, 0.02f, -0.38f}, .blade = {-0.05f, 0.8f, -0.6f}, .edge = {0.5f, -0.6f, 0.3f}, .shield = {-0.05f, 0.16f, -0.55f}, .normal = {0, 0.1f, -1}, .twist = -0.32f, .bend = 0.13f, .sink = 0.08f}},
    {0.85f, kReady},
};

// The left arm holds the bow out, and the right one draws to the cheek
constexpr Key kLoose[] = {
    {0.0f, kReady},
    {0.16f, {.hand = {-0.02f, 0.14f, -0.48f}, .blade = {-0.6f, 0.1f, -0.75f}, .edge = {0.6f, -0.2f, 0.5f}, .shield = {-0.12f, 0.17f, -0.56f}, .normal = {0, 0, -1}, .twist = -0.4f, .bend = 0.0f, .sink = 0.03f}},
    {0.36f, {.hand = {0.12f, 0.2f, -0.1f}, .blade = {-0.6f, 0.1f, -0.75f}, .edge = {0.6f, -0.2f, 0.5f}, .shield = {-0.1f, 0.19f, -0.6f}, .normal = {0, 0, -1}, .twist = -0.7f, .bend = -0.02f, .sink = 0.04f}},
    {0.43f, {.hand = {0.16f, 0.19f, -0.03f}, .blade = {-0.6f, 0.1f, -0.75f}, .edge = {0.6f, -0.2f, 0.5f}, .shield = {-0.1f, 0.19f, -0.6f}, .normal = {0, 0, -1}, .twist = -0.72f, .bend = -0.02f, .sink = 0.04f}},
    {0.6f, {.hand = {0.24f, 0.14f, -0.02f}, .blade = {-0.6f, 0.2f, -0.7f}, .edge = {0.6f, -0.2f, 0.5f}, .shield = {-0.12f, 0.14f, -0.56f}, .normal = {0, 0, -1}, .twist = -0.6f, .bend = 0.0f, .sink = 0.03f}},
    {0.85f, kReady},
};

// In a row, each begins where the one before has ended
Attack after(Attack attack) { return attack == Attack::Slash ? Attack::Backhand : attack == Attack::Backhand ? Attack::Overhead : Attack::Slash; }

// One function of all numbers in stances
template <typename F>
Stance combine(const Stance& a, const Stance& b, F&& f) {
    const auto each = [&](Vec3 p, Vec3 q) { return Vec3{f(p.x, q.x), f(p.y, q.y), f(p.z, q.z)}; };
    return {.hand = each(a.hand, b.hand), .blade = each(a.blade, b.blade), .edge = each(a.edge, b.edge), .shield = each(a.shield, b.shield), .normal = each(a.normal, b.normal),
            .twist = f(a.twist, b.twist), .bend = f(a.bend, b.bend), .side = f(a.side, b.side), .sink = f(a.sink, b.sink)};
}
Stance lerp(const Stance& a, const Stance& b, f32 t) {
    return combine(a, b, [t](f32 p, f32 q) { return p + (q - p) * t; });
}

// A smooth way through the keys, without stops: cubic curves whose slopes come from the neighbors.
Stance sample(Span<const Key> keys, f32 time) {
    u32 k = 0;
    while (k + 2 < keys.size() && keys[k + 1].time <= time) ++k;
    const Key &a = keys[k], &b = keys[k + 1];
    const f32 length = b.time - a.time, t = saturate((time - a.time) / length);
    const auto slope = [&](u32 i) {
        const u32 p = i > 0 ? i - 1 : i, q = min(i + 1, static_cast<u32>(keys.size()) - 1);
        const f32 span = keys[q].time - keys[p].time;
        const f32 scale = i == 0 || i + 1 == keys.size() ? 0.0f : 1.0f / span; // rests at both ends
        return combine(keys[p].stance, keys[q].stance, [scale](f32 u, f32 v) { return (v - u) * scale; });
    };
    const Stance from = slope(k), to = slope(k + 1);
    const f32 t2 = t * t, t3 = t2 * t;
    const Stance places = combine(a.stance, b.stance, [&](f32 p, f32 q) { return p * (2 * t3 - 3 * t2 + 1) + q * (3 * t2 - 2 * t3); });
    const Stance slopes = combine(from, to, [&](f32 p, f32 q) { return (p * (t3 - 2 * t2 + t) + q * (t3 - t2)) * length; });
    return combine(places, slopes, [](f32 p, f32 q) { return p + q; });
}

Vec3 unit(Vec3 v, Vec3 otherwise = {0, 0, -1}) {
    const f32 size = length(v);
    return size > 1e-4f ? v * (1.0f / size) : otherwise;
}
} // namespace

// --- Shapes -------------------------------------------------------------------------------------------------------------------------

const char* partName(BodyPart part) {
    static constexpr const char* kNames[kBodyParts] = {"Head", "Neck", "Chest", "Belly", "Upper arm", "Upper arm", "Forearm", "Forearm", "Thigh", "Thigh", "Shin", "Shin", "Foot", "Foot"};
    return kNames[static_cast<u32>(part)];
}

f32 partDamage(BodyPart part) {
    static constexpr f32 kFactors[kBodyParts] = {1.5f, 1.6f, 1.0f, 1.1f, 0.65f, 0.65f, 0.55f, 0.55f, 0.75f, 0.75f, 0.6f, 0.6f, 0.4f, 0.4f};
    return kFactors[static_cast<u32>(part)];
}

FighterShape lerp(const FighterShape& a, const FighterShape& b, f32 t) {
    FighterShape shape = b; // the axes of the boxes turn little between frames
    for (u32 i = 0; i < kBodyParts; ++i) {
        HitBox& part = shape.parts[i];
        part.obb.center = nt::lerp(a.parts[i].obb.center, b.parts[i].obb.center, t);
        part.capsule.a = nt::lerp(a.parts[i].capsule.a, b.parts[i].capsule.a, t);
        part.capsule.b = nt::lerp(a.parts[i].capsule.b, b.parts[i].capsule.b, t);
    }
    shape.blade = {nt::lerp(a.blade.a, b.blade.a, t), nt::lerp(a.blade.b, b.blade.b, t)};
    shape.shield = {nt::lerp(a.shield.at, b.shield.at, t), unit(nt::lerp(a.shield.normal, b.shield.normal, t))};
    return shape;
}

bool touches(const Segment& blade, const HitBox& part, Vec3& at) {
    if (!part.box) {
        f32 s, t;
        Vec3 onBlade, onBone;
        closestPoints(blade, part.capsule.segment(), s, t, onBlade, onBone);
        const f32 reach = part.capsule.radius + kBladeRadius;
        if (lengthSquared(onBlade - onBone) > reach * reach) return false;
        at = onBone + unit(onBlade - onBone) * part.capsule.radius;
        return true;
    }
    // What is left of the blade between the sides of the box
    const Vec3 a = part.obb.toLocal(blade.a), d = part.obb.toLocal(blade.b) - a, half = part.obb.halfExtents + Vec3{kBladeRadius};
    f32 from = 0.0f, to = 1.0f;
    for (u32 axis = 0; axis < 3; ++axis) {
        if (abs(d[axis]) < 1e-6f) {
            if (abs(a[axis]) > half[axis]) return false;
            continue;
        }
        const f32 p = (-half[axis] - a[axis]) / d[axis], q = (half[axis] - a[axis]) / d[axis];
        from = max(from, min(p, q));
        to = min(to, max(p, q));
    }
    if (from > to) return false;
    at = blade.at(from);
    return true;
}

bool touches(const Segment& blade, const Shield& shield, Vec3& at) {
    const Vec3 a = blade.a - shield.at, d = blade.b - blade.a;
    const f32 height = dot(a, shield.normal), rise = dot(d, shield.normal), half = Shield::kThickness * 0.5f + kBladeRadius;
    f32 from = 0.0f, to = 1.0f;
    if (abs(rise) < 1e-6f) {
        if (abs(height) > half) return false;
    } else {
        const f32 p = (-half - height) / rise, q = (half - height) / rise;
        from = max(from, min(p, q));
        to = min(to, max(p, q));
        if (from > to) return false;
    }
    // Between the two faces: how near to the middle?
    const Vec3 flat = a - shield.normal * height, along = d - shield.normal * rise;
    const f32 size = lengthSquared(along), t = clamp(size > 1e-8f ? -dot(flat, along) / size : from, from, to);
    if (lengthSquared(flat + along * t) > Shield::kRadius * Shield::kRadius) return false;
    at = blade.at(t);
    return true;
}

void Fighter::create(Engine& engine, const PersonKit& kit, const Gear& gear, render::MaterialId colors, Vec3 feet, f32 yaw) {
    Arms arms;
    arms.weapon = gear.sword, arms.other = gear.shield, arms.shield = true;
    arms.materials.pushAll(gear.steel, gear.iron, gear.grip);
    arms.otherMaterials.pushAll(colors, gear.wood, gear.wood, gear.iron);
    create(engine, kit, arms, feet, yaw);
}

void Fighter::equip(const Arms& arms) {
    m_arms = arms;
    hold();
}

// Shows what is in the hands
void Fighter::hold() {
    ecs::World& world = m_engine->world();
    const auto show = [&](ecs::Entity& entity, render::MeshId mesh, const Array<render::MaterialId>& materials) {
        if (world.alive(entity)) world.destroy(entity);
        entity = world.create(LocalTransform{});
        if (mesh == render::kInvalidMesh) return;
        MeshRenderer shown;
        shown.mesh = mesh, shown.materials = materials, shown.figure = true;
        world.add(entity, move(shown));
    };
    show(sword, m_arms.weapon, m_arms.materials);
    show(shield, m_arms.other, m_arms.otherMaterials);
}

void Fighter::create(Engine& engine, const PersonKit& kit, const Arms& arms, Vec3 feet, f32 yaw, f32 size) {
    m_engine = &engine;
    m_kit = &kit;
    m_arms = arms;
    person.create(engine, kit, feet, yaw, size);
    person.adjust = &Fighter::adjust;
    person.user = this;
    hold();
    m_sprint = m_crouch = m_jump = m_released = false;
    health = stamina = shownHealth = 100.0f;
    engine.world().add(person.entity, Health{});
    m_act = Act::Ready;
    m_shown = kReady;
    m_offset = {};
    m_block = m_queued = m_threatened = landed = false;
    m_fresh = true;
    m_rival = nullptr;
    m_contact = {};
    m_since = 1.0f, m_clock = 0.0f, m_rest = 0.0f, m_guard = 0.0f, spent = 0.0f, m_limp = 0.0f, m_raised = 1.0f;
    m_push = m_shake = m_shakeSpeed = m_avoid = m_move = {};
    m_stop = m_asked = m_askedDodge = m_lunge = m_stride = m_strideTime = 0.0f, m_parried = 9.0f, m_reels = false;
    m_works = false, m_gripped = 0.0f;
    m_opponent = feet + person.facing() * 3.0f;
    m_gaze = m_opponent + Vec3{0, 1.45f, 0};
    m_attention = 0.0f;
    for (f32& since : struck) since = 9.0f;
    person.gait.settings.stagger = 0.3f;
    person.gait.settings.spread = 0.13f;
    person.gait.settings.turnOut = 0.3f;
}

void Fighter::destroy() {
    person.destroy();
    if (!m_engine) return;
    if (m_engine->world().alive(sword)) m_engine->world().destroy(sword);
    if (m_engine->world().alive(shield)) m_engine->world().destroy(shield);
    m_engine = nullptr;
}

// --- What it does -------------------------------------------------------------------------------------------------------------------

bool Fighter::striking() const {
    const Move& move = moveOf(m_attack);
    return m_act == Act::Attack && m_clock >= move.from && m_clock <= move.to;
}
bool Fighter::halfway() const { return striking() && m_clock >= 0.5f * (moveOf(m_attack).from + moveOf(m_attack).to); }
f32 Fighter::untilStrike() const { return m_act == Act::Attack ? moveOf(m_attack).from - m_clock : 9.0f; }
f32 Fighter::power() const { return moveOf(m_attack).damage * m_arms.power; }
Vec3 Fighter::chest() const { return person.shownPlace().transformPoint(person.joints()[kChest].translation); }
bool Fighter::stopsFrom(Vec3 from) const {
    const Vec3 to = from - person.feet();
    return blocks() && dot(unit(Vec3{to.x, 0, to.z}), facing()) > 0.25f;
}
Vec3 Fighter::castsFrom() const {
    if (m_arms.twoHanded && m_engine->world().alive(sword)) return m_engine->world().get<LocalTransform>(sword)->value.transformPoint({0, 0, -m_arms.from - m_arms.reach});
    return person.shownPlace().transformPoint(person.joints()[kWristL].transformPoint({0, -0.1f, 0}));
}

bool Fighter::cast(bool arrow) {
    if ((m_act != Act::Ready && m_act != Act::Rebound) || person.onLadder()) return false;
    m_blend = 0.18f, m_released = false, m_arrow = arrow;
    begin(Act::Cast);
    return true;
}
bool Fighter::released() {
    if (m_act != Act::Cast || m_released || m_clock < 0.42f) return false;
    return m_released = true;
}

bool Fighter::work(StringView clip, f32 toYaw, f32 times, f32 speed, Quat grip) {
    if (!person.walks() || m_act != Act::Ready || person.sits() || person.lies() || person.swims() || person.onLadder()) return false;
    const MotionSet& set = *person.kit().motions;
    const u32 found = set.find(clip);
    if (found == MotionSet::kNone) return false;
    person.motion.act(found, 0.2f, 0.3f, speed);
    // One that goes round is let go a moment before its last round is over
    m_works = true, m_workYaw = toYaw, m_grip = grip;
    m_workLeft = set.clip(found).loops ? max(times, 0.5f) * set.seconds(found) / max(speed, 0.05f) - 0.3f : 1e9f;
    return true;
}

void Fighter::rest() {
    if (m_works && m_act == Act::Ready) person.motion.end(0.2f); // a blow that is taken has its own motion by now
    m_works = false;
}

// With recorded motion the whole body shows what happens to it
void Fighter::show(Act next) {
    if (!person.walks()) return;
    const MotionSet& set = *person.kit().motions;
    const auto play = [&](const char* name, f32 seconds, f32 in, f32 out) {
        if (const u32 clip = set.find(name); clip != MotionSet::kNone) person.motion.act(clip, in, out, set.seconds(clip) / seconds);
    };
    switch (next) {
    case Act::Dodge: play("Roll", 0.9f, 0.05f, 0.2f); break;
    case Act::Hurt:
        if (m_reels) play("Idle_Shield_Break", 0.66f, 0.04f, 0.2f); // back on their heels, arms wide
        else play(m_hitHigh ? "Hit_Head" : "Hit_Chest", 0.45f, 0.03f, 0.2f);
        break;
    // Thrown off balance, but still standing: the clip in which somebody is knocked back ends on the ground
    case Act::Stagger: play("Idle_Shield_Break", 1.05f, 0.05f, 0.3f); break;
    default: break;
    }
}

void Fighter::begin(Act next) {
    show(next);
    m_act = next;
    m_clock = 0.0f;
    m_since = 0.0f;
    // From what is shown now to what the act wants, without a jump
    m_offset = combine(m_shown, wanted(), [](f32 a, f32 b) { return a - b; });
}

void Fighter::beginAttack(Attack next) {
    const f32 cost = moveOf(next).stamina;
    if (stamina < cost * 0.6f) return;
    stamina = max(stamina - cost, 0.0f);
    m_rest = 0.0f;
    m_attack = next;
    ++m_attacks;
    m_asked = 0.0f;
    // One step into it; a longer one if that is what it takes to reach them
    m_lunge = moveOf(next).lunge * person.size(), m_went = 0.0f;
    if (const Vec3 to = m_opponent - person.feet(); m_opponentStands && abs(to.y) < 1.5f) m_lunge = clamp(length(Vec3{to.x, 0, to.z}) - strikesFrom(), m_lunge, m_lunge + 0.9f * person.size());
    landed = m_queued = false;
    m_met.clear();
    m_setsOut = true;
    m_blend = 0.16f;
    begin(Act::Attack);
}

void Fighter::blocked(bool parried) {
    landed = true;
    m_blend = 0.4f;
    if (parried) {
        m_shakeSpeed += Vec3{-5.0f, 3.0f, 0.0f};
        m_push += -facing() * 1.4f;
        begin(Act::Stagger);
    } else {
        begin(Act::Rebound);
    }
}

void Fighter::strikes() {
    landed = true;
    m_blend = 0.42f;
    begin(Act::Rebound);
}

void Fighter::defends(f32 force, bool parry) {
    m_shakeSpeed += Vec3{parry ? 1.0f : -2.5f, 0.0f, 0.0f};
    if (parry) {
        stamina = min(stamina + 12.0f, 100.0f);
        m_parried = 0.0f;
        return;
    }
    m_rest = 0.0f;
    stamina -= force * (m_block ? 0.75f : 1.4f);
    m_push += -facing() * 1.1f;
    if (stamina > 0.0f) return;
    stamina = 0.0f;
    spent = 1.0f;
    m_blend = 0.25f;
    begin(Act::Stagger);
}

void Fighter::hurt(BodyPart part, f32 damage, Vec3 at, Vec3 push) {
    m_hitHigh = part == BodyPart::Head || part == BodyPart::Neck;
    health = max(health - damage, 0.0f);
    if (Health* const shown = m_engine->world().getMut<Health>(person.entity)) shown->now = health;
    struck[static_cast<u32>(part)] = 0.0f;
    // A heavy blow drives them back, and it takes longer to find their feet again
    const bool heavy = length(push) > 2.5f || damage > 34.0f;
    m_push += push * ((heavy ? 0.95f : 0.7f) + damage * 0.03f);
    // The torso gives way, more so the higher it is hit
    const Vec3 local = about(kY, -person.yaw).rotate(push);
    const f32 lever = clamp((at.y - person.feet().y - 0.9f) * 2.2f, -0.5f, 1.2f), strength = 3.0f + damage * 0.2f;
    m_shakeSpeed += Vec3{-local.z * lever, -local.x * 0.7f, local.x * lever} * strength;
    if (part >= BodyPart::ThighL) m_limp = 1.6f;
    if (m_act == Act::Stagger && m_clock < 0.5f) return; // is out of it already
    m_blend = 0.14f;
    m_reels = heavy;
    begin(Act::Hurt);
}

void Fighter::update(f32 dt, const Command& asked, Vec3 opponent, bool opponentStands) {
    // Both hands are on the ladder: they go up or down, or let go with a jump
    Command command = asked;
    if (person.onLadder()) {
        command.attack = command.thrust = command.heavy = command.dodge = command.block = command.crouch = false;
        if (m_act == Act::Attack || m_act == Act::Cast) m_queued = false, m_blend = 0.12f, begin(Act::Ready);
    }
    if (Health* const shown = m_engine->world().getMut<Health>(person.entity)) shown->now = health;
    m_opponent = opponent;
    m_opponentStands = opponentStands;
    // A blade that bites holds for a moment, and so does whoever it bites
    const f32 flow = m_stop > 0.0f ? 0.05f : 1.0f;
    m_stop = max(m_stop - dt, 0.0f);
    m_clock += dt * pace() * flow, m_since += dt * flow, m_raised += dt, m_rest += dt, m_parried += dt;
    m_limp = max(m_limp - dt, 0.0f), spent = max(spent - dt, 0.0f);
    for (f32& since : struck) since += dt;
    shownHealth += (health - shownHealth) * (1.0f - exp(-(shownHealth - health < 1.0f ? 9.0f : 3.0f) * dt));
    if (m_rest > 0.55f) stamina = min(stamina + (m_block ? 14.0f : 34.0f) * dt, 100.0f);

    if (m_works) { // work is over when it is done, and when they do anything else
        const bool other = length(command.move) > 0.15f || command.attack || command.thrust || command.heavy || command.dodge || command.jump || command.block || command.crouch;
        if (other || m_act != Act::Ready || !person.motion.acts() || person.swims() || person.sits() || person.lies()) rest();
        else if ((m_workLeft -= dt) <= 0.0f) person.motion.end(0.3f), m_workLeft = 1e9f;
    }
    m_move = command.move;
    if (m_act != Act::Attack || m_clock < moveOf(m_attack).from) m_face = command.face;
    const bool raised = command.block && stamina > 1.0f;
    if (raised && !m_block) m_raised = 0.0f;
    m_block = raised;
    m_crouch = command.crouch && m_act == Act::Ready;
    m_jump |= command.jump && m_act == Act::Ready && stamina > 6.0f;
    m_run = (command.run || command.sprint) && !m_crouch && !m_block && stamina > 5.0f && length(command.move) > 0.3f;
    m_sprint = m_run && command.sprint;
    if (const f32 cost = m_sprint ? speeds.sprintCost : speeds.runCost; m_run && cost > 0.0f && m_act == Act::Ready) stamina = max(stamina - cost * dt, 0.0f), m_rest = 0.4f;

    // What is asked for a moment too early is remembered, and done as soon as it can be
    constexpr f32 kRemembers = 0.35f;
    if (command.attack || command.thrust || command.heavy) m_asked = kRemembers, m_askedThrust = command.thrust, m_askedHeavy = command.heavy && !command.thrust;
    else m_asked = max(m_asked - dt, 0.0f);
    if (command.dodge) m_askedDodge = kRemembers, m_askedWay = command.move;
    else m_askedDodge = max(m_askedDodge - dt, 0.0f);
    const bool asksThrust = m_asked > 0.0f && m_askedThrust, asksHeavy = m_asked > 0.0f && m_askedHeavy, asksAttack = m_asked > 0.0f && !m_askedThrust && !m_askedHeavy, asksDodge = m_askedDodge > 0.0f;

    const auto dodge = [&] {
        if (stamina < 12.0f) return false;
        stamina -= 19.0f;
        stamina = max(stamina, 0.0f);
        m_rest = 0.0f;
        m_asked = m_askedDodge = 0.0f;
        const Vec3 way = length(command.move) > 0.2f ? command.move : m_askedWay;
        m_dodge = length(way) > 0.2f ? unit(way) : -facing();
        m_blend = 0.12f;
        person.gait.leap(0.3f, 0.07f);
        begin(Act::Dodge);
        return true;
    };
    const Move& move = moveOf(m_attack);
    switch (m_act) {
    case Act::Ready:
        if (asksDodge && dodge()) break;
        if (asksThrust) beginAttack(Attack::Thrust);
        else if (asksHeavy) beginAttack(Attack::Overhead);
        else if (asksAttack) beginAttack(m_arms.thrusts ? Attack::Thrust : m_run ? Attack::Overhead : Attack::Slash);
        break;
    case Act::Attack:
        if (m_clock < move.from) m_aim += (command.aim - m_aim) * (1.0f - exp(-14.0f * dt));
        // Thinks better of it while the arm still goes back: the guard comes up instead, and half of the breath is back
        if (m_block && m_raised <= 0.0f && m_clock < move.from * 0.8f) {
            stamina = min(stamina + move.stamina * 0.5f, 100.0f);
            m_blend = 0.16f, m_queued = false, m_asked = 0.0f;
            begin(Act::Ready);
            break;
        }
        if ((asksAttack || asksThrust || asksHeavy) && m_clock > move.from * 0.6f) {
            m_queued = true;
            m_next = asksThrust || (m_arms.thrusts && !asksHeavy) ? Attack::Thrust : asksHeavy ? Attack::Overhead : after(m_attack);
        }
        if (asksDodge && (m_clock < move.from * 0.7f || m_clock > move.to) && dodge()) break; // not in the middle of it
        if (m_queued && m_clock >= move.chain) beginAttack(m_next);
        else if (m_clock >= move.keys.back().time || (m_block && m_clock > move.to + 0.08f)) m_blend = 0.25f, begin(Act::Ready);
        break;
    case Act::Rebound:
        if (asksDodge && m_clock > 0.18f && dodge()) break;
        if (asksAttack || asksThrust || asksHeavy) m_queued = true, m_next = asksThrust ? Attack::Thrust : asksHeavy ? Attack::Overhead : after(m_attack);
        if (m_queued && m_clock > 0.24f) {
            const u32 count = m_attacks;
            beginAttack(m_next);
            m_queued = false;
            if (m_attacks != count) break;
        }
        if (m_clock > 0.42f || (m_block && m_clock > 0.2f)) {
            const f32 left = max(m_blend - m_since, 0.12f);
            m_blend = left;
            begin(Act::Ready);
        }
        break;
    case Act::Dodge:
        if (m_clock > dodgeTime()) m_blend = 0.22f, begin(Act::Ready);
        else if (asksAttack && m_clock > 0.68f * dodgeTime()) beginAttack(Attack::Slash);
        else if (asksThrust && m_clock > 0.68f * dodgeTime()) beginAttack(Attack::Thrust);
        break;
    case Act::Hurt:
        if (asksDodge && m_clock > (m_reels ? 0.34f : 0.18f) && dodge()) break;
        if (m_clock > (m_reels ? 0.62f : 0.36f)) m_blend = 0.25f, begin(Act::Ready);
        break;
    case Act::Stagger:
        if (m_clock > 1.05f) m_blend = 0.35f, begin(Act::Ready);
        break;
    case Act::Cast:
        // First around, then let go: whoever looked back at the camera shot over their own shoulder
        if (!m_released && m_clock > 0.38f && m_since < 1.0f && length(m_face) > 0.1f && dot(unit(Vec3{m_face.x, 0, m_face.z}), facing()) < 0.94f) m_clock = 0.38f;
        if (asksDodge && m_clock < 0.3f && dodge()) break;
        if (m_clock > 0.8f) m_blend = 0.3f, begin(Act::Ready);
        break;
    case Act::Fallen: break;
    }
    stride(dt);
}

bool Fighter::withShaft(Vec3 at, Vec3 hilt, Vec3 tip) const {
    const Vec3 along = tip - hilt;
    const f32 far = m_arms.from + m_arms.reach * saturate(dot(at - hilt, along) / max(lengthSquared(along), 1e-6f));
    return far < m_arms.point;
}
// Where the middle of the blade meets somebody, from their middle to the own one
// Its last quarter of a meter at least: with something short the middle of it was hardly there
f32 Fighter::strikesFrom() const { return (0.5f + m_arms.from + min(0.7f * m_arms.reach, m_arms.reach - 0.25f)) * person.size() + opponentRadius; }

// With recorded motion the legs and the hips take part in a blow: back, a long step into it, low, and up again. The clip
// goes at the pace of the blow, so both stop together where a blade bites.
void Fighter::stride(f32 dt) {
    if (!person.walks()) return;
    const MotionSet& set = *person.kit().motions;
    if (m_strideClip == 0xFFFFFFFEu) m_strideClip = set.find("Sword_Attack");
    if (m_strideClip == MotionSet::kNone) return;
    struct Beat {
        f32 clock, time;
    };
    // When in the blow the clip is where: it draws back until 0.3 s, is down at 0.5 s and up again at 1.2 s
    static constexpr Beat kSlashBeats[] = {{0.0f, 0.0f}, {0.26f, 0.3f}, {0.5f, 0.5f}, {0.66f, 0.78f}, {1.0f, 1.2f}};
    static constexpr Beat kBackhandBeats[] = {{0.0f, 0.56f}, {0.45f, 0.8f}, {0.88f, 1.2f}}; // stays down from the blow before
    static constexpr Beat kOverheadBeats[] = {{0.0f, 0.0f}, {0.34f, 0.3f}, {0.58f, 0.5f}, {0.8f, 0.8f}, {1.15f, 1.2f}};
    static constexpr Beat kThrustBeats[] = {{0.0f, 0.0f}, {0.28f, 0.3f}, {0.46f, 0.5f}, {0.62f, 0.76f}, {1.0f, 1.2f}};
    static constexpr Span<const Beat> kBeats[] = {kSlashBeats, kBackhandBeats, kOverheadBeats, kThrustBeats};
    static constexpr f32 kWeights[] = {0.42f, 0.42f, 0.36f, 0.44f}; // all of it would be a lunge down to the knee
    f32 weight = 0.0f;
    if (m_act == Act::Attack) {
        const Span<const Beat> beats = kBeats[static_cast<u32>(m_attack)];
        u32 k = 0;
        while (k + 2 < beats.size() && beats[k + 1].clock <= m_clock) ++k;
        m_strideTime = nt::lerp(beats[k].time, beats[k + 1].time, saturate((m_clock - beats[k].clock) / (beats[k + 1].clock - beats[k].clock)));
        // A blow at a wall or a box needs no long step
        weight = kWeights[static_cast<u32>(m_attack)] * (m_opponentStands ? 1.0f : 0.6f);
    } else m_strideTime += dt; // goes on to its end while the legs come back
    m_stride += (weight - m_stride) * (1.0f - exp(-(weight > m_stride ? 18.0f : 8.0f) * dt));
    person.motion.hold(m_strideClip, m_strideTime, m_stride, 0.3f);
}

void Fighter::step(f32 dt) {
    if (m_act == Act::Fallen || person.sits()) return;
    if (m_jump) person.jump(4.4f * sqrt(person.size())), stamina = max(stamina - 6.0f, 0.0f), m_rest = 0.0f;
    m_jump = false;
    person.crouch(m_crouch);
    const f32 slow = m_limp > 0.0f ? 0.7f : 1.0f;
    const Vec3 to = m_opponent - person.feet();
    const f32 distance = length(Vec3{to.x, 0, to.z});
    Vec3 wanted{};
    f32 agility = 16.0f, turn = 7.0f;
    const Vec3 ahead = person.facing();
    switch (m_act) {
    case Act::Ready: {
        const f32 back = dot(m_move, ahead);
        const f32 speed = person.crouches() ? speeds.crouch : m_sprint ? speeds.sprint : m_run ? speeds.run : m_block ? speeds.block : back < -0.3f ? speeds.back : speeds.walk;
        wanted = m_move * (speed * slow);
        break;
    }
    case Act::Attack: {
        // The step comes before the swing: the foot is down when the blade is half way. Not into somebody
        const Move& move = moveOf(m_attack);
        // Longer yet when they get away meanwhile, as far as one step goes
        if (m_opponentStands && m_clock < move.to && abs(to.y) < 1.5f) m_lunge = clamp(m_went + distance - strikesFrom(), m_lunge, (move.lunge + 0.9f) * person.size());
        const f32 begins = move.from * 0.5f, lasts = move.from + (move.to - move.from) * 0.5f - begins;
        const f32 t = saturate((m_clock - begins) / lasts), bump = sin(kPi * t);
        // With something short in the hand it has to go nearer than that: a dagger stopped where a sword does, and cut the air
        const f32 stops = max(min(apart() + 0.1f, strikesFrom() - 0.35f), person.radius() + opponentRadius);
        const f32 room = m_opponentStands ? saturate((distance - stops) / 0.3f) : 1.0f;
        // Toward them, also when they step aside meanwhile: only with a long blade does the swing make up for it
        const Vec3 way = distance > 0.1f ? Vec3{to.x, 0, to.z} * (1.0f / distance) : ahead;
        wanted = (m_opponentStands && dot(way, ahead) > 0.6f ? way : ahead) * (m_lunge * m_arms.pace * 0.5f * kPi / lasts * bump * room) + m_move * (0.6f * (1.0f - bump));
        m_went += length(wanted) * dt;
        agility = m_lunge > 0.8f * person.size() ? 70.0f : 30.0f;
        // Toward them while the arm goes back; a blade on its way goes where it goes
        turn = m_clock < move.from * 0.7f ? 13.0f : m_clock < move.from ? 6.0f : 1.2f;
        break;
    }
    case Act::Dodge: {
        const f32 t = saturate(m_clock / dodgeTime());
        wanted = m_dodge * (5.6f * sqrt(sin(kPi * min(0.12f + t * 0.88f, 1.0f))));
        agility = 75.0f;
        break;
    }
    case Act::Rebound: wanted = m_move * 0.8f; break;
    case Act::Cast: wanted = m_move * 1.1f; break;
    case Act::Hurt:
    case Act::Stagger: turn = 1.5f; break;
    case Act::Fallen: break;
    }
    // Pushed by blows, and never closer to each other than bodies can be
    if (m_stop > 0.0f) wanted *= 0.1f; // held for a moment: the push comes after it
    else wanted += m_push, m_push *= exp(-6.0f * dt);
    if (length(m_push) > 0.3f) agility = max(agility, 40.0f);
    if (m_opponentStands && distance < apart() && distance > 0.01f && abs(to.y) < 1.5f) {
        const Vec3 away = -Vec3{to.x, 0, to.z} * (1.0f / distance);
        const f32 closing = -dot(wanted, away);
        if (closing > 0.0f) wanted += away * closing;
        wanted += away * ((apart() - distance) * 7.0f);
        agility = max(agility, 40.0f);
    }
    // Eyes on the other, unless running somewhere else
    const bool turns = !m_run || dot(m_move, to) > 0.0f;
    if (m_works) person.turn(m_workYaw, 9.0f, dt); // to what they work on
    else if (m_act == Act::Dodge && person.walks() && length(m_dodge) > 0.1f) person.turn(atan2(-m_dodge.x, -m_dodge.z), 22.0f, dt); // rolls head first
    else if (m_act == Act::Cast && length(m_face) > 0.1f) person.turn(atan2(-m_face.x, -m_face.z), 15.0f, dt); // to where it is meant to fly, also while they walk another way
    else if (m_opponentStands && distance < 9.0f && turns) person.turn(atan2(-to.x, -to.z), turn, dt);
    else if (m_act == Act::Attack && length(m_face) > 0.1f) person.turn(atan2(-m_face.x, -m_face.z), m_clock < moveOf(m_attack).from ? 11.0f : 1.2f, dt);
    else if (length(m_move) > 0.2f) person.turn(atan2(-m_move.x, -m_move.z), turn, dt);
    person.agility = agility;
    person.walk(wanted, dt);
}

// --- How it looks -------------------------------------------------------------------------------------------------------------------

Stance Fighter::wanted() const {
    switch (m_act) {
    case Act::Attack: {
        Stance stance = sample(moveOf(m_attack).keys, m_clock);
        // Higher or lower, while the blade is on its way
        const Move& move = moveOf(m_attack);
        const f32 much = smoothstep(move.from * 0.6f, move.from, m_clock) * (1.0f - smoothstep(move.to, move.to + 0.15f, m_clock)) * m_aim;
        stance.hand.y += much * (much > 0.0f ? 0.1f : 0.26f);
        stance.blade.y += much * (much > 0.0f ? 0.24f : 0.42f) * abs(stance.blade.z);
        stance.sink += max(-much, 0.0f) * 0.1f;
        stance.bend += max(-much, 0.0f) * 0.16f;
        return stance;
    }
    case Act::Dodge: return kDodging;
    case Act::Hurt: {
        Stance stance = lerp(kReady, kBlock, 0.4f);
        stance.sink += 0.05f;
        return stance;
    }
    case Act::Stagger: return lerp(kStaggered, kReady, smoothstep(0.55f, 1.05f, m_clock));
    case Act::Ready: {
        Stance stance = lerp(kReady, kBlock, m_guard);
        if (m_run) stance = kRunning;
        // The shield goes where the blade comes from
        if (m_threatened && m_guard > 0.01f) {
            const Vec3 to = unit(m_threat), across = to * (0.42f + 0.05f * to.y) + Vec3{0, 0.04f, 0};
            stance.shield = nt::lerp(stance.shield, Vec3{clamp(across.x, -0.42f, 0.24f), clamp(across.y, -0.45f, 0.38f), min(across.z, -0.28f)}, m_threatPart * m_guard);
            stance.normal = nt::lerp(stance.normal, to + Vec3{0, 0, -0.35f}, m_threatPart * m_guard);
        }
        // A blade that was caught in time is thrown aside: the shield goes out to meet it, or the own blade does
        if (m_parried < 0.34f) {
            const f32 shove = sin(kPi * sqrt(m_parried / 0.34f));
            if (m_arms.shield) stance.shield += Vec3{0.1f, 0.07f, -0.2f} * shove, stance.normal = nt::lerp(stance.normal, Vec3{0.45f, 0.1f, -1}, shove * 0.7f);
            else stance.hand += Vec3{-0.1f, 0.1f, -0.16f} * shove;
            stance.twist -= 0.3f * shove, stance.bend += 0.08f * shove;
        }
        return stance;
    }
    case Act::Cast: return m_arms.bow ? sample(kLoose, m_clock) : sample(kCast, m_clock);
    case Act::Rebound:
    case Act::Fallen: break;
    }
    return kReady;
}

void Fighter::adjust(Person& person, animation::Pose& pose, Span<Transform> model, f32 dt, void* user) {
    static_cast<void>(person);
    static_cast<Fighter*>(user)->solve(pose, model, dt);
}

void Fighter::solve(animation::Pose& pose, Span<Transform> model, f32 dt) {
    m_guard += ((m_block && m_act == Act::Ready ? 1.0f : 0.0f) - m_guard) * (1.0f - exp(-22.0f * dt));
    m_threatPart += ((m_threatened ? 1.0f : 0.0f) - m_threatPart) * (1.0f - exp(-16.0f * dt));
    // Between standing, blocking and running there are no acts: what is shown follows
    m_shown = m_act == Act::Ready ? lerp(m_shown, faded(), 1.0f - exp(-24.0f * dt)) : faded();
    // Blows shake the torso like a spring
    m_shakeSpeed += (m_shake * -130.0f - m_shakeSpeed * 13.0f) * dt;
    m_shake += m_shakeSpeed * dt;
    m_shake = {clamp(m_shake.x, -0.5f, 0.5f), clamp(m_shake.y, -0.5f, 0.5f), clamp(m_shake.z, -0.45f, 0.45f)};

    // The eyes follow the opponent, who moves in steps, and the head turns to them and away without a jerk
    m_gaze = m_gaze + (m_opponent + Vec3{0, 1.45f, 0} - m_gaze) * (1.0f - exp(-10.0f * dt));
    m_attention += ((!m_opponentStands ? 0.0f : m_act == Act::Stagger ? 0.3f : 0.9f) - m_attention) * (1.0f - exp(-7.0f * dt));

    // With nobody to fight the arms swing as the motion has them, and so does all of the body while it rolls or reels
    const bool whole = (person.walks() && person.motion.acts() && (m_act == Act::Dodge || m_act == Act::Hurt || m_act == Act::Stagger)) || person.swims() || person.climbs() > 0.0f || m_works; // arms that swim, climb or work do not guard
    m_calm = m_opponentStands || m_act != Act::Ready || m_block ? 0.0f : m_calm + dt;
    const bool calm = person.walks() && !m_arms.twoHanded && m_calm > 1.2f;
    m_loose += ((whole || calm ? 1.0f : 0.0f) - m_loose) * (1.0f - exp(-(person.climbs() > 0.0f ? 10.0f : whole ? 22.0f : 5.0f) * dt));
    m_gripped += ((m_works ? 1.0f : 0.0f) - m_gripped) * (1.0f - exp(-14.0f * dt));
    m_base = pose;
    compose(pose, model);
    if (striking() && !landed && m_rival && !m_fresh && dt > 0.0f) {
        // The blade stops where it meets something: back to that moment, and the pose again
        FighterShape next;
        fill(next);
        const Contact contact = sweep(next, dt);
        if (contact.kind != Contact::Kind::None) {
            m_contact = contact;
            landed = true;
            m_clock = m_clockBefore + (m_clock - m_clockBefore) * max(contact.when - 0.03f, 0.0f);
            m_shown = faded();
            pose = m_base;
            compose(pose, model);
        }
    }
    if (striking() && !landed && meets && !m_fresh && dt > 0.0f) {
        FighterShape next;
        fill(next);
        if (const f32 when = sweepWorld(next, dt); when < 1.0f) {
            m_clock = m_clockBefore + (m_clock - m_clockBefore) * max(when - 0.03f, 0.0f);
            m_shown = faded();
            pose = m_base;
            compose(pose, model);
            strikes(); // and back
        }
    }
    m_clockBefore = m_clock;
}

f32 Fighter::sweepWorld(const FighterShape& next, f32 dt) {
    const physics::World& bodies = m_engine->physics();
    physics::QueryFilter filter;
    filter.ignore = m_engine->bodyOf(person.entity);
    const Vec3 hilt = next.blade.a - now.blade.a, tip = next.blade.b - now.blade.b;
    // A little thicker than it is: what is nearly hit is hit
    const f32 kRadius = m_arms.thick * person.size();
    const u32 steps = static_cast<u32>(clamp(ceil(max(length(hilt), length(tip)) / (1.6f * kRadius)), 1.0f, 24.0f));
    f32 stopped = 1.0f;
    for (u32 i = m_setsOut ? 0 : 1; i <= steps && stopped >= 1.0f; ++i) {
        const f32 t = static_cast<f32>(i) / static_cast<f32>(steps);
        const Vec3 a = now.blade.a + hilt * t, b = now.blade.b + tip * t, along = b - a;
        const physics::Shape blade = physics::Shape::makeCapsule(max(0.5f * length(along) - kRadius, 0.01f), kRadius);
        bodies.overlap(blade, physics::Pose{(a + b) * 0.5f, Quat::fromTo(kY, unit(along))}, [&](const physics::OverlapHit& hit) {
            for (const physics::BodyId met : m_met) {
                if (met == hit.body) return;
            }
            m_met.push(hit.body);
            BladeHit found;
            found.body = hit.body;
            found.at = hit.position;
            found.velocity = nt::lerp(hilt, tip, saturate(length(hit.position - a) / max(length(along), 1e-3f))) * (1.0f / dt);
            found.first = m_setsOut && i == 0;
            found.shaft = withShaft(hit.position, a, b);
            BladePasses passes = BladePasses::Through;
            meets(meetsUser, found, passes);
            if (passes == BladePasses::Stops) stopped = t;
        }, filter);
    }
    m_setsOut = false;
    return stopped;
}

Stance Fighter::faded() const {
    // A blade that was stopped waits for a moment before it goes back.
    const f32 fade = 1.0f - smoothstep(0.0f, m_blend, m_since - (m_act == Act::Rebound ? 0.05f : 0.0f));
    return combine(wanted(), m_offset, [fade](f32 a, f32 b) { return a + b * fade; });
}

Contact Fighter::take() {
    const Contact contact = m_contact;
    m_contact = {};
    return contact;
}

Contact Fighter::sweep(const FighterShape& next, f32 dt) const {
    Contact contact;
    const FighterShape& other = m_rival->now;
    const Vec3 hilt = next.blade.a - now.blade.a, tip = next.blade.b - now.blade.b;
    const u32 steps = static_cast<u32>(clamp(ceil(max(length(hilt), length(tip)) / 0.02f), 1.0f, 48.0f));
    for (u32 i = 1; i <= steps; ++i) {
        const f32 t = static_cast<f32>(i) / static_cast<f32>(steps);
        const Segment blade{now.blade.a + hilt * t, now.blade.b + tip * t};
        const auto met = [&](Contact::Kind kind) {
            const f32 part = saturate(length(contact.at - blade.a) / max(length(blade.b - blade.a), 1e-3f));
            contact.kind = kind;
            contact.shaft = withShaft(contact.at, blade.a, blade.b);
            contact.when = t;
            contact.velocity = nt::lerp(hilt, tip, part) * (1.0f / dt);
            return contact;
        };
        if (touches(blade, other.shield, contact.at)) return met(Contact::Kind::Shield);
        if (m_rival->striking() && !m_rival->landed) {
            f32 s, u;
            Vec3 p, q;
            closestPoints(blade, other.blade, s, u, p, q);
            if (length(p - q) < 2.2f * kBladeRadius) {
                contact.at = (p + q) * 0.5f;
                return met(Contact::Kind::Blade);
            }
        }
        for (u32 part = 0; part < kBodyParts; ++part) {
            if (!touches(blade, other.parts[part], contact.at)) continue;
            contact.part = static_cast<BodyPart>(part);
            return met(Contact::Kind::Body);
        }
    }
    return contact;
}

void Fighter::compose(animation::Pose& pose, Span<Transform> model) {
    const animation::Skeleton& skeleton = m_kit->skeleton;
    const Stance& s = m_shown;
    const f32 speed = length(person.velocity()), breath = sin(m_engine->time().elapsed > 0.0 ? static_cast<f32>(m_engine->time().elapsed) * 2.1f + person.yaw : 0.0f) * 0.008f;
    const f32 firm = 1.0f - m_loose;
    person.gait.settings.crouch = max(s.sink, 0.0f) * firm * (1.0f - m_stride); // the step of a blow takes the hips down already
    person.gait.settings.stagger = 0.3f * (1.0f - saturate((speed - 2.6f) / 1.5f));
    // Where recorded motion turns the hips into a blow, less of the own turn is left to do
    // A blow shakes the torso whatever else it does, also over a recorded flinch
    const f32 twist = s.twist * (1.0f - 0.45f * m_stride) * firm + m_shake.y, bend = s.bend * (1.0f - 0.5f * m_stride) * firm - m_shake.x, side = s.side * firm + m_shake.z;
    pose.joints[kHips].rotation = about(kY, twist * 0.28f) * pose.joints[kHips].rotation;
    pose.joints[kSpine].rotation = about(kY, twist * 0.34f) * about(kX, -bend * 0.5f) * about(kZ, -side * 0.5f) * pose.joints[kSpine].rotation;
    pose.joints[kChest].rotation = about(kY, twist * 0.38f) * about(kX, -bend * 0.5f) * about(kZ, -side * 0.5f) * pose.joints[kChest].rotation;
    animation::localToModel(skeleton, pose.joints.span(), model);
    if (!person.sits() && (person.walks() || !person.swims())) person.poseLegs(skeleton, pose, model); // legs that kick by a formula stand nowhere, and those of a rider hang beside the saddle

    const Transform place = person.shownPlace();
    const Quat toModel = conjugate(place.rotation);
    const Vec3 eyes = toModel.rotate(m_gaze - place.translation) / person.size();
    animation::applyLookAt(skeleton, pose, model, kHead, {0, 0, -1}, eyes, m_attention, 1.1f, 1);

    const Vec3 chest = model[kChest].translation;
    const Lengths& lengths = person.lengths(); // stances are those of a grown human: others hold their hands as far from their own shoulders
    const f32 arms = lengths.arms();
    const Vec3 grip = lengths.grip();
    // An arm whose fist is there, and holds something that points along `out`. The wrist comes from `from`, if it can.
    const auto arm = [&](u32 shoulder, u32 elbow, u32 wrist, Vec3 fist, Vec3 out, Vec3 from, Vec3 pole, f32 least) {
        const Vec3 root = model[shoulder].translation;
        if (const Vec3 reach = fist - root; length(reach) > 0.61f * arms) fist = root + reach * (0.61f * arms / length(reach));
        Quat turned{};
        for (u32 round = 0; round < 3; ++round) {
            const Vec3 joint = round ? model[elbow].translation : root + (fist - root) * 0.5f + unit(pole - root) * 0.2f;
            const Vec3 bone = unit(fist - joint);
            // A wrist cannot be bent so far that the grip goes along the arm
            if (const f32 with = dot(out, bone); with > least) out = bone * least + unit(out - bone * with, kY) * sqrt(1.0f - least * least);
            turned = Quat::lookRotation(out, unit(unit(from, {}) * 0.8f - bone * 1.2f - out * dot(unit(from, {}) * 0.8f - bone * 1.2f, out), kY));
            animation::applyTwoBone(skeleton, pose, model, wrist, fist - turned.rotate(grip), pole, 1.0f, &turned);
        }
        // Half of the wrist's turn happens in the forearm, as in real ones
        const Quat bone = model[elbow].rotation, local = conjugate(bone) * turned;
        const f32 roll = wrapAngle(2.0f * atan2(local.y, local.w));
        const Quat rolled = bone * about(kY, roll * 0.55f);
        const u32 above = shoulder;
        pose.joints[elbow].rotation = conjugate(model[above].rotation) * rolled;
        pose.joints[wrist].rotation = conjugate(rolled) * turned;
        model[elbow].rotation = rolled;
        model[wrist].rotation = turned;
    };
    const Vec3 right = chest + lengths.reach(s.hand) + m_avoid + Vec3{0, breath, 0}, normal = unit(s.normal);
    Vec3 middle = chest + lengths.reach(s.shield) + Vec3{0, breath * 0.7f, 0};
    arm(kShoulderR, kElbowR, kWristR, right, unit(s.blade), s.edge, model[kShoulderR].translation + Vec3{0.55f, -0.6f, 0.35f}, 0.88f);
    // The own sword and shield keep apart too: the shield makes room
    const Transform held{model[kWristR].translation + model[kWristR].rotation.rotate(grip), model[kWristR].rotation, Vec3{1.0f}};
    f32 room = 0.0f;
    for (u32 i = 0; m_arms.shield && i <= 16; ++i) {
        const Vec3 off = held.transformPoint({0, 0, 0.1f - (kBlade + 0.18f) * static_cast<f32>(i) / 16.0f}) - middle;
        const f32 height = dot(off, normal), least = Shield::kThickness * 0.5f + kBladeRadius + 0.02f;
        if (length(off - normal * height) > Shield::kRadius + 0.02f || abs(height) > least) continue;
        const f32 push = height > 0.0f ? height - least : height + least;
        if (abs(push) > abs(room)) room = push;
    }
    middle += normal * room;
    const Vec3 up = unit(kY - normal * normal.y, kX);
    const Transform weapon{held.translation, held.rotation, Vec3{1.0f}};
    if (m_arms.twoHanded && m_act != Act::Cast) arm(kShoulderL, kElbowL, kWristL, weapon.transformPoint({0, 0, -m_arms.second}), weapon.rotation.rotate({0, 0, -1}), {}, model[kShoulderL].translation + Vec3{-0.6f, -0.7f, 0.3f - 4.0f * lengths.belly}, 0.9f); // the elbow before a round belly
    else if (!m_arms.shield) { // the fist guards, or holds something of its own
        const Vec3 fist = m_act == Act::Cast ? middle : m_act == Act::Attack ? chest + lengths.reach(nt::lerp(Vec3{-0.24f, -0.12f, -0.26f}, s.shield, 0.35f)) : chest + lengths.reach(m_run ? s.shield : nt::lerp(Vec3{-0.2f, -0.2f, -0.24f}, Vec3{-0.08f, 0.1f, -0.36f}, m_guard));
        const Vec3 points = m_arms.bow ? (m_act == Act::Cast ? kY : unit(Vec3{0.35f, 0.9f, -0.25f})) : m_arms.other != render::kInvalidMesh ? unit(Vec3{0.25f, 0.6f, -0.7f}) : unit(Vec3{0.5f, 0.75f, -0.3f});
        arm(kShoulderL, kElbowL, kWristL, fist + Vec3{0, breath * 0.7f, 0}, points, {}, model[kShoulderL].translation + Vec3{-0.6f, -0.7f, 0.3f}, 0.8f);
    } else arm(kShoulderL, kElbowL, kWristL, middle - normal * 0.062f, up, {}, model[kShoulderL].translation + Vec3{-0.6f, -0.7f, 0.3f}, 0.8f);
    if (m_loose > 0.001f) { // back to the arms that the motion has
        static constexpr u32 kArms[] = {kShoulderL, kElbowL, kWristL, kShoulderR, kElbowR, kWristR};
        // An arm that carries something swings less at the elbow: a blade stays low, and does not wave about
        const bool whole = person.motion.acts() || person.swims() || person.climbs() > 0.0f;
        for (const u32 joint : kArms) {
            const bool carries = !whole && (joint == kElbowR ? m_arms.weapon != render::kInvalidMesh : joint == kElbowL && m_arms.other != render::kInvalidMesh);
            const Quat free = carries ? nlerp(Quat{}, m_base.joints[joint].rotation, 0.4f) : m_base.joints[joint].rotation;
            pose.joints[joint].rotation = nlerp(pose.joints[joint].rotation, free, m_loose);
        }
        animation::localToModel(skeleton, pose.joints.span(), model);
        // Less of its bend leaves less of the turn that brings the hand before the hip
        if (const f32 inward = whole ? 0.0f : m_loose * person.motion.inward(); inward > 1e-3f) {
            for (u32 hand = 0; hand < 2; ++hand) {
                if ((hand ? m_arms.weapon : m_arms.other) == render::kInvalidMesh) continue;
                const u32 elbow = hand ? kElbowR : kElbowL;
                const Quat above = model[elbow - 1].rotation;
                const f32 outside = hand ? 1.0f : -1.0f;
                const Quat turned = forearmInward(model[elbow + 1].translation - model[elbow].translation, outside, !hand && m_arms.shield ? inward * 0.65f : inward); // room for the shield
                pose.joints[elbow].rotation = conjugate(above) * turned * above * pose.joints[elbow].rotation;
                if (!hand && m_arms.shield) continue;
                // What they hold would then point across them, through skirt and thighs: the forearm rolls until it points ahead
                const Quat fist = turned * model[elbow + 1].rotation;
                const Vec3 along = unit(turned.rotate(model[elbow + 1].translation - model[elbow].translation)), points = fist.rotate(-kZ), across = cross(along, points);
                const f32 a = outside * points.x, b = outside * across.x, far = sqrt(a * a + b * b), ahead = 0.06f;
                if (a >= ahead || far <= ahead) continue;
                const f32 first = atan2(b, a), open = acos(ahead / far), one = wrapAngle(first - open), other = wrapAngle(first + open), roll = inward * (abs(one) < abs(other) ? one : other);
                // Half of it in the forearm, as in real ones
                const Quat half = Quat::fromAxisAngle(along, roll * 0.5f), bone = half * turned * model[elbow].rotation;
                pose.joints[elbow].rotation = conjugate(above) * bone, pose.joints[elbow + 1].rotation = conjugate(bone) * half * half * fist;
            }
            animation::localToModel(skeleton, pose.joints.span(), model);
        }
    }
    person.holdOn(skeleton, pose, model);
    for (u32 i = 0; i < kJointCount; ++i) m_model[i] = model[i];
    // What is held goes with the hands
    ecs::World& world = m_engine->world();
    const Transform hand = m_model[kWristR];
    const Vec3 shownSize{person.size() * max(1.0f - 1.6f * max(person.afloat(), person.climbs()), 0.001f)}; // whoever swims or climbs has put away what they held
    // A tool lies in the hand as the work wants it
    const Quat gripped = m_gripped > 0.001f ? hand.rotation * slerp(Quat{}, m_grip, m_gripped) : hand.rotation;
    world.getMut<LocalTransform>(sword)->value = Transform{place.transformPoint(hand.translation + hand.rotation.rotate(grip)), place.rotation * gripped, shownSize};
    const Transform left = m_model[kWristL];
    const Vec3 fist = left.translation + left.rotation.rotate(grip);
    // A shield on an arm that hangs faces away from the body
    // One that stays upright leans outward: a tall one would go through the shoulder, and the forearm through the rim of a deep one
    const Vec3 hangs = unit(nt::lerp(normal, left.rotation.rotate({-1, 0, 0}), m_loose), normal), faces = m_arms.upright ? unit(hangs - kY * (hangs.y + m_arms.lean) * m_loose, hangs) : hangs, top = m_arms.upright ? up : unit(nt::lerp(up, left.rotation.rotate({0, 0, -1}), m_loose), up);
    if (m_arms.shield) world.getMut<LocalTransform>(shield)->value = Transform{place.transformPoint(fist + faces * (0.062f + m_arms.away * m_loose)), place.rotation * Quat::lookRotation(faces, unit(top - faces * dot(top, faces), up)), shownSize};
    else world.getMut<LocalTransform>(shield)->value = Transform{place.transformPoint(fist), place.rotation * left.rotation, shownSize};
}

void Fighter::fill(FighterShape& shape) const {
    const ecs::World& world = m_engine->world();
    const Transform place = person.shownPlace();
    const auto point = [&](u32 joint, Vec3 offset) { return place.transformPoint(m_model[joint].transformPoint(offset)); };
    const auto limb = [&](BodyPart part, u32 joint, Vec3 from, Vec3 to, f32 radius) {
        HitBox& hit = shape.parts[static_cast<u32>(part)];
        hit.box = false;
        hit.capsule = {point(joint, from), point(joint, to), radius};
    };
    const auto trunk = [&](BodyPart part, u32 joint, Vec3 middle, Vec3 half) {
        HitBox& hit = shape.parts[static_cast<u32>(part)];
        const Quat turned = place.rotation * m_model[joint].rotation;
        hit.box = true;
        hit.obb = {point(joint, middle), half, Mat3::fromColumns(turned.rotate(kX), turned.rotate(kY), turned.rotate(kZ))};
    };
    // What they hold
    const auto arms = [&] {
        const Transform& grip = world.get<LocalTransform>(sword)->value;
        shape.blade = {grip.transformPoint({0, 0, -m_arms.from}), grip.transformPoint({0, 0, -m_arms.from - m_arms.reach})};
        const Transform& round = world.get<LocalTransform>(shield)->value;
        shape.shield = {round.translation, round.rotation.rotate({0, 0, -1})};
    };
    const Proportions& built = person.kit().built;
    if (!person.lengths().usual) { // as thick as they are
        const Lengths& l = person.lengths();
        limb(BodyPart::Head, kHead, Vec3{0, 0.055f, -0.005f} * built.head, Vec3{0, 0.125f, 0.0f} * built.head, 0.1f * built.head);
        limb(BodyPart::Neck, kNeck, {0, 0.0f, 0}, {0, 0.08f * built.neck, 0}, 0.055f * built.chest);
        trunk(BodyPart::Chest, kChest, {0, 0.055f * built.torso, 0.0f}, {0.155f * built.chest, 0.15f * built.torso, 0.115f * built.chest});
        trunk(BodyPart::Belly, kHips, {0, 0.065f * built.torso, -0.5f * built.belly}, {0.142f * built.waist, 0.14f * built.torso, 0.108f * built.waist + 0.5f * built.belly});
        for (u32 side = 0; side < 2; ++side) {
            const auto of = [side](BodyPart left) { return static_cast<BodyPart>(static_cast<u32>(left) + side); };
            const Vec3 knee = m_kit->skeleton.rest[side ? kKneeR : kKneeL].translation, ankle = m_kit->skeleton.rest[side ? kAnkleR : kAnkleL].translation;
            limb(of(BodyPart::UpperArmL), side ? kShoulderR : kShoulderL, {0, -0.01f, 0}, {0, -0.88f * l.upperArm, 0}, 0.056f * built.arm);
            limb(of(BodyPart::ForearmL), side ? kElbowR : kElbowL, {0, -0.02f, 0}, {0, -l.forearm - 0.045f * built.hand, 0}, 0.045f * built.arm);
            limb(of(BodyPart::ThighL), side ? kThighR : kThighL, knee * 0.14f, knee * 0.86f, 0.078f * built.leg);
            limb(of(BodyPart::ShinL), side ? kKneeR : kKneeL, {}, ankle * 0.87f, 0.058f * built.leg);
            limb(of(BodyPart::FootL), side ? kAnkleR : kAnkleL, {0, -0.4f * l.ankle, 0}, {0, -l.ankle * 0.75f, -l.ball * 1.2f}, 0.036f * built.foot);
        }
        return arms();
    }
    limb(BodyPart::Head, kHead, {0, 0.055f, -0.005f}, {0, 0.125f, 0.0f}, 0.1f);
    limb(BodyPart::Neck, kNeck, {0, 0.0f, 0}, {0, 0.08f, 0}, 0.055f);
    trunk(BodyPart::Chest, kChest, {0, 0.055f, 0.0f}, {0.155f, 0.15f, 0.115f});
    trunk(BodyPart::Belly, kHips, {0, 0.065f, 0.0f}, {0.142f, 0.14f, 0.108f});
    for (u32 side = 0; side < 2; ++side) {
        const auto of = [side](BodyPart left) { return static_cast<BodyPart>(static_cast<u32>(left) + side); };
        limb(of(BodyPart::UpperArmL), side ? kShoulderR : kShoulderL, {0, -0.01f, 0}, {0, -0.25f, 0}, 0.056f);
        limb(of(BodyPart::ForearmL), side ? kElbowR : kElbowL, {0, -0.02f, 0}, {0, -0.3f, 0}, 0.045f);
        limb(of(BodyPart::ThighL), side ? kThighR : kThighL, {0, -0.06f, 0}, {0, -0.36f, 0}, 0.078f);
        limb(of(BodyPart::ShinL), side ? kKneeR : kKneeL, {0, 0.0f, 0}, {0, -0.36f, 0}, 0.058f);
        limb(of(BodyPart::FootL), side ? kAnkleR : kAnkleL, {0, -0.045f, 0.01f}, {0, -0.05f, -0.12f}, 0.036f);
    }
    arms();
}

void Fighter::bonePoses(const animation::RagdollBinding& binding, Span<physics::Pose> bones) const {
    binding.toBones(Span<const Transform>(m_model, kJointCount), person.shownPlace(), bones);
}

void Fighter::fall(Vec3 push) {
    if (m_act == Act::Fallen) return;
    health = 0.0f;
    m_block = m_queued = false;
    m_act = Act::Fallen;
    person.lie(true, dot(push, facing()) > 0.0f);
    ecs::World& world = m_engine->world();
    if (Health* const shown = world.getMut<Health>(person.entity)) shown->now = 0.0f;
    // Out of the hands
    const Vec3 feet = person.feet(), right = Vec3{-facing().z, 0, facing().x};
    const f32 size = person.size();
    world.getMut<LocalTransform>(sword)->value = Transform{feet + right * (0.6f * size) + Vec3{0, 0.03f, 0}, about(kY, person.yaw + 0.7f) * about(kZ, kHalfPi), Vec3{size}};
    world.getMut<LocalTransform>(shield)->value = Transform{feet - right * (0.7f * size) + Vec3{0, 0.05f, 0}, about(kY, person.yaw - 0.4f) * (m_arms.shield ? about(kX, kHalfPi) : about(kZ, kHalfPi)), Vec3{size}};
}

void Fighter::rise(f32 withHealth) {
    if (m_act != Act::Fallen || !person.exists()) return;
    person.lie(false);
    health = withHealth;
    m_fresh = true;
    m_blend = 0.6f;
    begin(Act::Ready);
}

void Fighter::fallDown() {
    destroy();
    m_act = Act::Fallen;
}

void Fighter::place(const Fighter* rival) {
    if (m_act == Act::Fallen) return;
    const f32 dt = static_cast<f32>(m_engine->time().delta);
    before = now;
    fill(now);
    if (m_fresh) before = now;
    m_fresh = false;
    if (dt > 0.0f) tipVelocity = (now.blade.b - before.blade.b) * (1.0f / dt);
    const Quat back = about(kY, -person.yaw);

    m_threatened = false;
    if (!rival) return;
    const Fighter& other = *rival;
    // Is a blade on its way here?
    m_threatened = other.act() == Act::Attack && other.untilStrike() < 0.14f && other.clock() < moveOf(other.attack()).to;
    if (m_threatened) m_threat = back.rotate(other.now.blade.at(0.62f) - chest());

    // While the own blade is not meant to hit, it stays out of the other one: the hand gives way
    Vec3 away{};
    if (!striking() && dt > 0.0f) {
        for (const HitBox& part : other.now.parts) {
            if (part.box) {
                // Out through the nearest side of the box, from where the blade is deepest
                f32 deepest = 0.0f;
                Vec3 out{};
                for (u32 i = 0; i <= 24; ++i) {
                    const Vec3 local = part.obb.toLocal(now.blade.at(static_cast<f32>(i) / 24.0f)), left = part.obb.halfExtents + Vec3{0.03f} - Vec3{abs(local.x), abs(local.y), abs(local.z)};
                    const u32 axis = left.x < left.y && left.x < left.z ? 0 : left.y < left.z ? 1 : 2;
                    if (left[axis] <= deepest) continue;
                    deepest = left[axis];
                    out = part.obb.axes.columns[axis] * (local[axis] < 0.0f ? -deepest : deepest);
                }
                away += out;
                continue;
            }
            f32 s, t;
            Vec3 p, q;
            closestPoints(now.blade, part.capsule.segment(), s, t, p, q);
            const f32 gap = length(p - q) - part.capsule.radius - 0.03f;
            if (gap < 0.0f) away += unit(p - q) * -gap;
        }
        Vec3 at;
        if (touches(now.blade, other.now.shield, at)) away += other.now.shield.normal * 0.08f;
        f32 s, t;
        Vec3 p, q;
        closestPoints(now.blade, other.now.blade, s, t, p, q);
        if (const f32 gap = length(p - q) - 0.04f; gap < 0.0f && !other.striking()) away += unit(p - q) * -gap;
    }
    m_avoid = m_avoid * exp(-5.0f * dt) + back.rotate(away);
    if (const f32 size = length(m_avoid); size > 0.3f) m_avoid *= 0.3f / size;
}

} // namespace nt::characters
