#include <Nothonics/Characters/Melee.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

using namespace runtime;

namespace {
Vec3 level(Vec3 v) { return {v.x, 0, v.z}; }
Vec3 unit(Vec3 v, Vec3 otherwise = {0, 0, -1}) {
    const f32 size = length(v);
    return size > 1e-4f ? v * (1.0f / size) : otherwise;
}
} // namespace

Exchange settle(Fighter& by, Fighter& to, const Contact& contact, f32 harm) {
    using What = Exchange::What;
    Exchange result;
    const Vec3 way = unit(level(to.person.feet() - by.person.feet()));
    result.part = contact.part;
    result.push = way;
    if (contact.kind == Contact::Kind::Shield) {
        const bool parried = to.parries(), open = to.open();
        to.defends(by.power(), parried);
        by.blocked(parried);
        by.stop(parried ? 0.1f : 0.04f), to.stop(parried ? 0.1f : 0.04f);
        result.what = parried ? What::Parried : to.open() && !open ? What::GuardBroken : What::Blocked;
    } else if (contact.kind == Contact::Kind::Blade) {
        by.blocked(false);
        to.blocked(false);
        by.push(-way * 0.9f);
        to.push(way * 0.9f);
        result.what = What::Clash;
    } else {
        // The faster the blade is where it hits, the worse
        const f32 strength = clamp(length(contact.velocity) / 9.0f, 0.55f, 1.15f), open = to.open() ? 1.5f : 1.0f;
        result.damage = by.power() * partDamage(contact.part) * strength * open * harm * (contact.shaft ? 0.5f : 1.0f);
        result.push = unit(level(contact.velocity) * 0.12f + way, way);
        to.hurt(contact.part, result.damage, contact.at, result.push);
        by.strikes();
        const f32 held = by.attack() == Attack::Overhead ? 0.11f : 0.065f; // a blade that bites holds for a moment
        by.stop(held), to.stop(held);
        result.what = What::Hit;
    }
    return result;
}

FighterSounds::Heard FighterSounds::play(Engine& engine, const Fighter& fighter) {
    Heard heard;
    if (fighter.attacks() < m_swings) m_swings = 0; // somebody else
    if (fighter.attacks() != m_swings && fighter.striking()) {
        m_swings = fighter.attacks();
        heard.swing = true;
        const audio::Sound* const sound = fighter.attack() == Attack::Overhead && greatSwing ? greatSwing : swing;
        if (sound) engine.playAt(fighter.chest(), *sound, 0.5f * volume, 0.9f + 0.08f * static_cast<f32>(m_swings % 4));
    }
    if (const u32 taken = fighter.person.steps(); taken != m_steps) {
        m_steps = taken;
        heard.step = true;
        const f32 speed = length(fighter.person.velocity());
        const audio::Sound* const sound = steps[taken % 2] ? steps[taken % 2] : steps[0];
        if (sound && speed > 0.3f) engine.playAt(fighter.person.feet(), *sound, min(0.12f + speed * 0.07f, 0.5f) * volume, 0.9f + 0.06f * static_cast<f32>(taken % 5));
    }
    return heard;
}

void drawHitBoxes(render::DebugDraw& draw, const Fighter& fighter) {
    const auto capsule = [&](const Capsule& c, LinearColor color) {
        const Vec3 along = unit(c.b - c.a, {0, 1, 0}), u = unit(cross(along, abs(along.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0})), v = cross(along, u);
        const auto around = [&](Vec3 middle, f32 angle) { return middle + (u * cos(angle) + v * sin(angle)) * c.radius; };
        for (u32 k = 0; k < 16; ++k) {
            const f32 a = kTwoPi * static_cast<f32>(k) / 16.0f, b = a + kTwoPi / 16.0f;
            draw.line(around(c.a, a), around(c.a, b), color, 0.0f, false);
            draw.line(around(c.b, a), around(c.b, b), color, 0.0f, false);
            if (k % 4 == 0) draw.line(around(c.a, a), around(c.b, a), color, 0.0f, false);
            if (k >= 8) continue;
            // The round ends, in two planes
            const f32 p = kPi * static_cast<f32>(k) / 8.0f, q = p + kPi / 8.0f;
            const Vec3 sides[] = {u, v};
            for (const Vec3 side : sides) {
                draw.line(c.a + (side * cos(p) - along * sin(p)) * c.radius, c.a + (side * cos(q) - along * sin(q)) * c.radius, color, 0.0f, false);
                draw.line(c.b + (side * cos(p) + along * sin(p)) * c.radius, c.b + (side * cos(q) + along * sin(q)) * c.radius, color, 0.0f, false);
            }
        }
    };
    for (u32 i = 0; i < kBodyParts; ++i) {
        const HitBox& part = fighter.now.parts[i];
        const LinearColor color = fighter.struck[i] < 0.5f ? LinearColor{1, 0.1f, 0.05f, 1} : LinearColor{0.2f, 0.9f, 0.4f, 1};
        if (part.box) draw.box(Mat4::fromMat3(part.obb.axes, part.obb.center) * Mat4::scale(part.obb.halfExtents * 2.0f), color, 0.0f, false);
        else capsule(part.capsule, color);
    }
    capsule({fighter.now.blade.a, fighter.now.blade.b, kBladeRadius}, fighter.striking() ? LinearColor{1, 0.6f, 0.1f, 1} : LinearColor{0.9f, 0.9f, 0.9f, 1});
    const Shield& shield = fighter.now.shield;
    const Vec3 u = unit(cross(shield.normal, Vec3{0, 1, 0}), {1, 0, 0}), v = cross(shield.normal, u);
    for (u32 i = 0; i < 24; ++i) {
        const auto at = [&](u32 k) { return shield.at + (u * cos(kTwoPi * static_cast<f32>(k) / 24.0f) + v * sin(kTwoPi * static_cast<f32>(k) / 24.0f)) * Shield::kRadius; };
        const Vec3 half = shield.normal * (Shield::kThickness * 0.5f);
        draw.line(at(i) + half, at(i + 1) + half, {0.3f, 0.6f, 1, 1}, 0.0f, false);
        draw.line(at(i) - half, at(i + 1) - half, {0.3f, 0.6f, 1, 1}, 0.0f, false);
    }
}

// --- Somebody who fights by themselves ----------------------------------------------------------------------------------------------

Command FighterMind::think(const Fighter& me, const Fighter& other, f32 dt) {
    Command command;
    if (other.act() == Fighter::Act::Fallen) return command;
    const Vec3 to = level(other.person.feet() - me.person.feet());
    const f32 away = length(to);
    const Vec3 ahead = unit(to), right{-ahead.z, 0, ahead.x};
    const auto chance = [&](f32 part) { return m_random.nextFloat() < part; };

    // An attack is coming: does it notice in time, and what then?
    if (other.act() == Fighter::Act::Attack && other.attacks() != m_seen && away < 2.4f) {
        m_seen = other.attacks();
        m_react = 0.24f - 0.13f * skill + 0.1f * m_random.nextFloat();
        m_plan = me.act() == Fighter::Act::Stagger ? Plan::None : chance(skill * 0.72f) ? Plan::Block : chance(skill * 0.55f) ? Plan::Dodge : Plan::None;
        m_dodge = chance(0.45f) ? -ahead : right * (chance(0.5f) ? 1.0f : -1.0f) - ahead * 0.3f;
    }
    m_hold -= dt;
    if (m_plan != Plan::None && (m_react -= dt) <= 0.0f) {
        if (m_plan == Plan::Block) m_hold = 0.42f, rest = min(rest, 0.5f); // and then back at them
        else command.dodge = true, command.move = m_dodge;
        m_plan = Plan::None;
    }
    command.block = m_hold > 0.0f;

    // Around each other, now to this side and then to that
    if ((m_turn -= dt) <= 0.0f) {
        m_turn = 0.8f + 1.8f * m_random.nextFloat();
        m_circle = chance(0.3f) ? 0.0f : chance(0.5f) ? 1.0f : -1.0f;
    }
    rest -= dt;
    const bool tired = me.stamina < 34.0f, attacks = rest <= 0.0f && !tired;
    const f32 wanted = other.open() || attacks ? 1.3f : tired ? 2.7f : 2.0f;
    if (!command.dodge) {
        const f32 closer = clamp((away - wanted) * 2.5f, -1.0f, 1.0f);
        command.move = ahead * closer + right * (m_circle * (attacks ? 0.15f : 0.65f));
        if (const Vec3 out = level(me.person.feet() - middle); length(out) > radius) command.move += unit(-out) * 0.8f;
        if (const f32 size = length(command.move); size > 1.0f) command.move *= 1.0f / size;
        command.run = away > 4.0f && !tired;
    }
    // Attacks, alone or several in a row
    if (me.attacks() != m_done) m_done = me.attacks(), m_combo -= m_combo > 0 ? 1u : 0u;
    command.aim = m_aim;
    if (command.block || command.dodge) return command;
    const bool coming = other.act() == Fighter::Act::Attack && other.untilStrike() > -0.1f && away < 2.2f; // not now
    if (me.act() == Fighter::Act::Attack || me.act() == Fighter::Act::Rebound) {
        if (m_combo > 0 && me.untilStrike() < 0.0f && away < 2.1f && !tired) command.attack = true;
        if (me.act() == Fighter::Act::Rebound && m_combo > 0 && !coming && !tired) command.attack = true;
    } else if (!coming && (attacks || (other.open() && me.stamina > 20.0f)) && away < 1.72f && me.act() == Fighter::Act::Ready) {
        m_aim = m_random.nextFloat() * 1.9f - 1.0f;
        command.aim = m_aim;
        if (chance(0.28f)) command.thrust = true, m_combo = 0;
        else command.attack = true, m_combo = 1 + static_cast<u32>(m_random.nextFloat() * 2.9f);
        rest = (1.5f - 0.8f * skill) * (0.5f + m_random.nextFloat());
    }
    return command;
}

// --- A blade that smashes things ----------------------------------------------------------------------------------------------------

void SmashingBlade::hold(Engine& engine, Fighter& fighter) {
    m_engine = &engine;
    m_fighter = &fighter;
    m_aimed = {};
    m_attack = fighter.attacks();
    m_struck.clear(), m_met.clear(), m_landed.clear();
    fighter.meets = &SmashingBlade::meets;
    fighter.meetsUser = this;
}

bool SmashingBlade::strikesNew(ecs::Entity entity) {
    for (const ecs::Entity struck : m_struck) {
        if (struck == entity) return false;
    }
    m_struck.push(entity);
    return true;
}

ecs::Entity SmashingBlade::aim(Command& command, Vec3 ahead, f32 reach) {
    const Vec3 feet = m_fighter->person.feet();
    // Rather where they go than where they look
    m_aimed = m_engine->smashing().find(feet, length(command.move) > 0.3f ? unit(level(command.move)) : ahead, reach);
    if (m_aimed.isNull()) m_aimed = m_engine->smashing().find(feet, ahead, reach);
    if (!m_aimed.isNull()) aimAt(command, m_aimed);
    return m_aimed;
}

void SmashingBlade::aimAt(Command& command, ecs::Entity thing) {
    const Smashing& smashing = m_engine->smashing();
    m_aimed = thing;
    const Vec3 feet = m_fighter->person.feet(), near = smashing.nearestOn(thing, feet + Vec3{0, 1.1f, 0});
    Vec3 to = level(near - feet);
    if (length(to) < 0.1f) to = level(smashing.middleOf(thing) - feet);
    command.face = unit(to, m_fighter->facing());
    // A blade at the height of the chest goes over a box
    command.aim = clamp((near.y - feet.y - 1.16f) * 2.2f, -1.45f, 1.0f);
}

void SmashingBlade::meets(void* user, const BladeHit& hit, BladePasses& passes) {
    SmashingBlade& blade = *static_cast<SmashingBlade*>(user);
    Engine& engine = *blade.m_engine;
    const Smashing& smashing = engine.smashing();
    if (blade.m_fighter->attacks() != blade.m_attack) blade.m_attack = blade.m_fighter->attacks(), blade.m_struck.clear();
    const auto standing = [&](ecs::Entity entity) {
        const Smashable* const thing = !entity.isNull() && engine.world().alive(entity) ? engine.world().get<Smashable>(entity) : nullptr;
        return thing && !thing->ruined;
    };
    Met met;
    met.hit = hit;
    met.heavy = blade.m_fighter->attack() == Attack::Overhead;
    met.entity = engine.entityOf(hit.body);
    if (met.entity.isNull() || !engine.world().has<Smashable>(met.entity)) {
        met.entity = {};
        if (standing(blade.m_aimed)) {
            // The wall beside a torch: that was meant for the torch
            const Vec3 near = smashing.nearestOn(blade.m_aimed, hit.at);
            if (distance(near, hit.at) <= 1.3f && blade.strikesNew(blade.m_aimed)) met.entity = blade.m_aimed, met.hit.at = near;
        }
        // Masonry throws the blade back, except where it stood in it already
        const physics::Body& body = engine.physics().body(hit.body);
        if (met.entity.isNull() && (hit.first || (body.type == physics::BodyType::Dynamic && body.mass() < 100.0f))) return;
        met.ruins = blade.ruins;
        passes = BladePasses::Stops;
        blade.m_met.push(met);
        return;
    }
    // What came off lies in the way, but does not stop anything
    met.debris = smashing.isDebris(met.entity, hit.body);
    if (!met.debris) {
        if (!blade.strikesNew(met.entity)) return;
        met.ruins = blade.ruins;
        if (!blade.ruins && !smashing.wouldRuin(met.entity, met.heavy ? 2 : 1)) passes = BladePasses::Stops; // it takes another one
    }
    blade.m_met.push(met);
}

Span<const SmashingBlade::Landed> SmashingBlade::land() {
    m_landed.clear();
    Smashing& smashing = m_engine->smashing();
    const Vec3 ahead = m_fighter->facing();
    // Right in front of a thing the end of a weapon passes over it, or beyond. The blow was meant for it all the same.
    const bool strikes = m_fighter->striking();
    if (m_strikes && !strikes && m_fighter->act() == Fighter::Act::Attack && !m_fighter->landed && (m_attack != m_fighter->attacks() || m_struck.empty())) {
        const Smashable* const thing = !m_aimed.isNull() && m_engine->world().alive(m_aimed) ? m_engine->world().get<Smashable>(m_aimed) : nullptr;
        const Vec3 feet = m_fighter->person.feet(), near = thing ? smashing.nearestOn(m_aimed, feet + Vec3{0, 1.1f, 0}) : Vec3{}, to = level(near - feet);
        if (thing && !thing->ruined && length(to) < 1.5f && near.y - feet.y < 2.3f && (length(to) < 0.1f || dot(unit(to, ahead), ahead) > 0.4f)) {
            Met met;
            met.entity = m_aimed, met.hit.at = near, met.hit.velocity = ahead * 6.0f, met.heavy = m_fighter->attack() == Attack::Overhead, met.ruins = ruins;
            m_met.push(met);
        }
    }
    m_strikes = strikes;
    for (const Met& met : m_met) {
        const Vec3 way = unit(unit(met.hit.velocity, ahead) + ahead * 0.9f + Vec3{0, 0.55f, 0}, ahead);
        Landed landed{met.entity, met.hit.at, met.heavy, false, met.debris};
        if (met.entity.isNull()) {
            if (masonry) smashing.show(*masonry, met.hit.at);
        } else if (met.debris) {
            smashing.sweep(met.entity, met.hit.at, way);
        } else {
            const Smashable* const thing = m_engine->world().get<Smashable>(met.entity);
            if (!thing || !smashing.strike(met.entity, {.at = met.hit.at, .way = way, .weight = met.heavy ? 2u : 1u, .ruins = met.ruins})) continue;
            landed.ruined = thing->ruined;
        }
        m_landed.push(landed);
    }
    m_met.clear();
    return m_landed.span();
}

} // namespace nt::characters
