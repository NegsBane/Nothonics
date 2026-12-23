#include <Nothonics/Runtime/Engine.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::runtime {

namespace {
u32 largestOf(const physics::Destructible& parts) {
    u32 best = 0;
    for (u32 g = 1; g < parts.groupCount(); ++g) {
        if (parts.group(g).pieces.size() > parts.group(best).pieces.size()) best = g;
    }
    return best;
}
Vec3 level(Vec3 v) { return {v.x, 0.0f, v.z}; }
} // namespace

bool Smashing::wouldRuin(Entity entity, u32 weight) const {
    const Smashable* const thing = m_engine.world().get<Smashable>(entity);
    return thing && thing->taken + weight >= thing->blows;
}

bool Smashing::isDebris(Entity entity, physics::BodyId body) const {
    const physics::Destructible* const parts = m_engine.destructibleOf(entity);
    const Smashable* const thing = m_engine.world().get<Smashable>(entity);
    if (!parts || !thing) return false;
    if (thing->ruined) return true;
    for (u32 g = 0; g < parts->groupCount(); ++g) {
        if (parts->group(g).body == body) return g != largestOf(*parts) && !parts->group(g).anchored;
    }
    return false;
}

Vec3 Smashing::nearestOn(Entity entity, Vec3 to) const {
    const Transform at = m_engine.world().get<LocalTransform>(entity)->value;
    const physics::Destructible* const parts = m_engine.destructibleOf(entity);
    if (parts && !parts->intact() && parts->groupCount() > 0) {
        Vec3 best = middleOf(entity);
        f32 least = 1e9f;
        for (const u32 piece : parts->group(largestOf(*parts)).pieces) {
            const physics::DestructibleData::Piece& data = parts->data().pieces()[piece];
            const physics::Pose pose = parts->piecePose(piece);
            const Vec3 near = pose.position + pose.rotation.rotate(min(max(conjugate(pose.rotation).rotate(to - pose.position), data.bounds.min - data.center), data.bounds.max - data.center));
            if (const f32 away = distance(near, to); away < least) least = away, best = near;
        }
        return best;
    }
    const Breakable* const breakable = m_engine.world().get<Breakable>(entity);
    if (!breakable || !breakable->model) return at.translation;
    const Aabb box = breakable->model->data().bounds();
    return at.transformPoint(min(max(inverse(at).transformPoint(to), box.min), box.max));
}

Vec3 Smashing::middleOf(Entity entity) const {
    const Transform& at = m_engine.world().get<LocalTransform>(entity)->value;
    const physics::Destructible* const parts = m_engine.destructibleOf(entity);
    if (parts && !parts->intact() && parts->groupCount() > 0) return m_engine.physics().body(parts->group(largestOf(*parts)).body).bounds.center();
    const Breakable* const breakable = m_engine.world().get<Breakable>(entity);
    return breakable && breakable->model ? at.transformPoint(breakable->model->data().bounds().center()) : at.translation;
}

Entity Smashing::find(Vec3 feet, Vec3 ahead, f32 reach, f32 highest) const {
    Entity best;
    f32 least = 1e9f;
    ecs::Query all = m_engine.world().query(ecs::QueryDesc().read<Smashable>().read<LocalTransform>());
    all.each<const Smashable, const LocalTransform>([&](Entity entity, const Smashable& thing, const LocalTransform&) {
        if (thing.ruined) return;
        const Vec3 near = nearestOn(entity, feet + Vec3{0, 1.1f, 0}), to = level(near - feet);
        const f32 away = length(to), with = away > 0.05f ? dot(to / away, ahead) : 1.0f;
        if (away > reach || near.y - feet.y > highest || with < 0.35f) return;
        // What is straight ahead rather than what is near, and what is as high as the hands
        const f32 cost = away - 1.1f * with + 0.25f * max(near.y - feet.y - 1.4f, 0.0f);
        if (cost < least) least = cost, best = entity;
    });
    return best;
}

void Smashing::play(const SmashStyle& style, Vec3 at, f32 volume, f32 pitch, bool last, bool alone) {
    for (const SmashStyle::Noise& noise : style.noises) {
        if (noise.sounds.empty() || (alone && !noise.alone) || noise.when == (last ? SmashStyle::When::Early : SmashStyle::When::Last)) continue;
        const f32 varied = 0.92f + 0.16f * m_random.nextFloat();
        m_engine.audio().play(*noise.sounds[m_random.nextU32() % noise.sounds.size()], {.volume = volume * noise.volume, .pitch = pitch * noise.pitch * varied, .spatial = true, .position = at, .minDistance = 2.5f});
    }
    if (m_engine.headless()) return;
    for (const render::EffectDesc* const effect : style.effects) m_engine.effects().play(*effect, at);
    if (style.sparks && !alone) m_engine.effects().play(*style.sparks, at);
}

void Smashing::darken(const Smashable& thing) {
    ecs::World& world = m_engine.world();
    if (thing.light.isNull() || !world.alive(thing.light)) return;
    const LightFlicker* const flame = world.get<LightFlicker>(thing.light);
    if (flame && !flame->burns) return;
    const LocalTransform* const at = world.get<LocalTransform>(thing.light);
    if (at && thing.style && thing.style->lightOut && !m_engine.headless()) m_engine.effects().play(*thing.style->lightOut, at->value.translation);
    putOut(world, thing.light);
}

void Smashing::sweep(Entity entity, Vec3 at, Vec3 way) {
    const Smashable* const thing = m_engine.world().get<Smashable>(entity);
    physics::Destructible* const parts = m_engine.destructibleOf(entity);
    if (thing && parts) parts->strike({.point = at, .impulse = way * 4.0f, .radius = 0.35f, .scatter = 0.8f, .maxSpeed = thing->speed});
}

bool Smashing::strike(Entity entity, const Blow& blow) {
    ecs::World& world = m_engine.world();
    Smashable* const thing = world.getMut<Smashable>(entity);
    physics::Destructible* const parts = m_engine.destructibleOf(entity);
    if (!thing || !parts || thing->ruined || parts->groupCount() == 0) return false;
    thing->taken = blow.ruins ? max(thing->taken + blow.weight, thing->blows) : thing->taken + blow.weight;
    thing->since = 0.0f;
    const bool last = thing->taken >= thing->blows;
    physics::StrikeDesc strike;
    strike.point = blow.at;
    strike.maxSpeed = thing->speed * (blow.weight > 1 ? 1.35f : 1.0f);
    strike.scatter = 0.8f;
    // As much comes off with each blow as is left for the ones to come. The more there is of it, the harder it is thrown.
    const u32 largest = parts->group(largestOf(*parts)).pieces.size(), left = last ? 0 : thing->blows - thing->taken;
    strike.pieces = last ? 0 : max(largest * 7 / (10 * (left + 1)), 2u);
    strike.radius = last ? 1.1f : 0.45f;
    const Breakable* const breakable = world.get<Breakable>(entity);
    strike.impulse = blow.way * (60.0f + 1.2f * parts->data().volume() * (breakable ? breakable->desc.density : 1000.0f) * (last ? 2.0f : 1.0f));
    const u32 before = parts->groupCount();
    if (last) {
        if (thing->looseAtLast) parts->release();
        if (thing->collapse > 0.0f) strike.radius = thing->collapse, strike.point = lerp(blow.at, middleOf(entity), 0.6f);
        parts->shatter();
    }
    parts->strike(strike);
    if (Health* const health = world.getMut<Health>(entity)) health->now = health->most * (last ? 0.0f : static_cast<f32>(left) / static_cast<f32>(thing->blows));
    const u32 parted = parts->groupCount() - before;
    if (thing->style) {
        play(*thing->style, blow.at, last ? 1.3f : 1.0f, thing->pitch * (last ? 0.88f : 1.0f), last, false);
        if (last && thing->style->cloud && !m_engine.headless()) m_engine.effects().play(*thing->style->cloud, middleOf(entity));
    }
    if (last) ruin(entity, blow.at, parted, true);
    else world.send(SmashEvent{entity, blow.at, thing->taken, parted, true, false});
    return true;
}

void Smashing::ruin(Entity entity, Vec3 at, u32 parts, bool struck) {
    ecs::World& world = m_engine.world();
    Smashable& thing = *world.getMut<Smashable>(entity);
    if (thing.ruined) return;
    thing.ruined = true;
    if (Health* const health = world.getMut<Health>(entity)) health->now = 0.0f;
    darken(thing);
    world.send(SmashEvent{entity, at, thing.taken, parts, struck, true});
}

// Things also break by themselves: when they fall, or when something falls on them.
void Smashing::update(f32 dt) {
    ecs::World& world = m_engine.world();
    ecs::Query all = world.query(ecs::QueryDesc().write<Smashable>());
    all.each<Smashable>([dt](Entity, Smashable& thing) { thing.since += dt; });
    world.read(m_breaks, [&](const BreakEvent& event) {
        Smashable* const thing = world.alive(event.entity) ? world.getMut<Smashable>(event.entity) : nullptr;
        const physics::Destructible* const parts = thing ? m_engine.destructibleOf(event.entity) : nullptr;
        if (!parts) return;
        const Vec3 at = middleOf(event.entity);
        if (thing->since > 0.15f) {
            if (thing->style && (thing->since > 0.3f || event.first)) play(*thing->style, at, event.first ? 0.9f : 0.45f, thing->pitch, false, true);
            thing->since = 0.16f;
        }
        const f32 left = parts->largestPart();
        if (left < 0.75f) darken(*thing);
        if (thing->ruined) return;
        if (left < 0.25f) ruin(event.entity, at, event.parts, false);
        else world.send(SmashEvent{event.entity, at, thing->taken, event.parts, false, false});
    });
}

} // namespace nt::runtime
