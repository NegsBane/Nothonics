#include <Nothonics/Characters/Fray.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

using namespace runtime;

namespace {
Vec3 flat(Vec3 v) { return {v.x, 0, v.z}; }
Vec3 unit(Vec3 v, Vec3 otherwise = {0, 0, -1}) {
    const f32 size = length(v);
    return size > 1e-4f ? v * (1.0f / size) : otherwise;
}
f32 yawOf(Vec3 way) { return atan2(-way.x, -way.z); }
} // namespace

bool FrayRules::sees(Vec3 from, Vec3 to) const {
    physics::QueryFilter filter;
    filter.kinematics = filter.dynamics = false;
    if (fray) filter.layers = ~fray->engine()->unseenLayers;
    physics::RayHit hit;
    const Vec3 way = to - from;
    const f32 far = length(way);
    return far < 0.01f || !fray || !fray->engine()->physics().raycast(from, way * (1.0f / far), far, hit, filter);
}

// --- Members ------------------------------------------------------------------------------------------------------------------------

void Fray::create(Engine& engine, FrayRules& rules, u32 seed) {
    clear();
    m_engine = &engine, m_rules = &rules;
    rules.fray = this;
    m_random = Pcg32{seed};
}

void Fray::clear() {
    if (m_engine) {
        for (Shot& shot : m_shots) {
            if (m_engine->world().alive(shot.shown)) m_engine->world().destroyRecursive(shot.shown);
            if (shot.trail != render::kInvalidEffect && !m_engine->headless()) m_engine->effects().stop(shot.trail);
        }
        for (Stuck& s : m_stuck) {
            if (m_engine->world().alive(s.shown)) m_engine->world().destroyRecursive(s.shown);
        }
    }
    m_shots.clear(), m_stuck.clear(), m_strikes.clear(), m_landed.clear(), m_members.clear();
    m_last = 0;
}

u32 Fray::add(Fighter& fighter, u32 side) {
    UniquePtr<FrayMember> member = makeUnique<FrayMember>();
    member->id = ++m_last, member->side = side, member->fighter = &fighter, member->fray = this;
    member->smash.hold(*m_engine, fighter);
    fighter.meets = &Fray::meets, fighter.meetsUser = member.get();
    member->post = member->was = member->goal = fighter.person.feet();
    member->rest = 0.3f + chance(), member->circle = chance() < 0.5f ? -1.0f : 1.0f;
    m_members.push(move(member));
    return m_last;
}

u32 Fray::add(Creature& creature, u32 side) {
    UniquePtr<FrayMember> member = makeUnique<FrayMember>();
    member->id = ++m_last, member->side = side, member->creature = &creature, member->fray = this;
    member->post = member->was = member->goal = creature.feet();
    member->rest = 0.3f + chance(), member->circle = chance() < 0.5f ? -1.0f : 1.0f;
    m_members.push(move(member));
    return m_last;
}

void Fray::remove(u32 id) {
    for (u32 i = 0; i < m_members.size(); ++i) {
        if (m_members[i]->id != id) continue;
        if (Fighter* const f = m_members[i]->fighter) f->meets = nullptr;
        for (u32 k = i; k + 1 < m_members.size(); ++k) m_members[k] = move(m_members[k + 1]);
        m_members.pop();
        return;
    }
}

FrayMember* Fray::find(u32 id) {
    for (UniquePtr<FrayMember>& member : m_members) {
        if (member->id == id) return member.get();
    }
    return nullptr;
}

FrayMember* Fray::memberOf(ecs::Entity entity) {
    if (entity.isNull()) return nullptr;
    for (UniquePtr<FrayMember>& member : m_members) {
        if (member->entity() == entity) return member.get();
    }
    return nullptr;
}

FrayMember* Fray::nearest(const FrayMember& to, f32 far, bool awakeOnly) {
    FrayMember* best = nullptr;
    for (UniquePtr<FrayMember>& other : m_members) {
        if (other->down || !hostile(to.side, other->side) || (awakeOnly && !other->awake)) continue;
        const f32 off = distance(other->feet(), to.feet()) - other->radius();
        if (off < far) far = off, best = other.get();
    }
    return best;
}

FrayMember* Fray::aimed(const FrayMember& by, Vec3 from, Vec3 way, f32 far, f32 narrow) {
    FrayMember* best = nullptr;
    f32 most = 0.0f;
    for (UniquePtr<FrayMember>& other : m_members) {
        if (other->down || !hostile(by.side, other->side)) continue;
        const Vec3 to = other->middle() - from;
        const f32 off = length(to), straight = dot(to, way) / max(off, 0.01f);
        // The wider somebody is and the nearer, the easier
        if (off > far + other->radius() || straight < narrow - 0.35f * other->radius() / max(off, 0.5f)) continue;
        const f32 score = straight - 0.35f * off / far;
        if ((!best || score > most) && m_rules->sees(from, other->middle())) most = score, best = other.get();
    }
    return best;
}

bool Fray::fighting(u32 side) const {
    for (const UniquePtr<FrayMember>& member : m_members) {
        if (!member->down && member->awake && hostile(side, member->side)) return true;
    }
    return false;
}

bool Fray::roomAt(const FrayMember& near, Vec3& at, f32 clear) const {
    const physics::World& bodies = m_engine->physics();
    const Vec3 from = near.feet();
    // Ground to stand on, about as high as theirs
    physics::QueryFilter ground;
    ground.kinematics = false, ground.layers = ~m_engine->unseenLayers;
    physics::RayHit hit;
    if (!bodies.raycast({at.x, from.y + 1.3f, at.z}, {0, -1, 0}, 2.6f, hit, ground) || hit.normal.y < 0.7f) return false;
    const Vec3 feet = hit.position;
    // Nobody stands or lies there, and no enemy is near
    for (const UniquePtr<FrayMember>& other : m_members) {
        const Vec3 theirs = other->feet();
        const f32 far = length(flat(theirs - feet));
        if (abs(theirs.y - feet.y) > 2.5f) continue;
        if (far < other->radius() + 0.6f || (!other->down && hostile(near.side, other->side) && far < clear + other->radius())) return false;
    }
    // Room for a body
    if (bodies.overlaps(physics::Shape::makeCapsule(0.5f, 0.3f), physics::Pose{feet + Vec3{0, 1.15f, 0}, Quat{}})) return false;
    // And no wall between the two
    physics::QueryFilter walls;
    walls.kinematics = walls.dynamics = false, walls.layers = ~m_engine->unseenLayers;
    static constexpr f32 kHeights[] = {0.6f, 1.3f};
    for (const f32 high : kHeights) {
        const Vec3 start = from + Vec3{0, high, 0}, way = feet + Vec3{0, high, 0} - start;
        const f32 far = length(way);
        if (far > 0.01f && bodies.raycast(start, way * (1.0f / far), far, hit, walls)) return false;
    }
    at = feet;
    return true;
}

void Fray::makeWay(Vec3 middle, Vec2 half) {
    for (UniquePtr<FrayMember>& one : m_members) {
        FrayMember& who = *one;
        if (!who.fighter || who.fighter->person.sits() || abs(who.feet().y - middle.y) > 1.5f) continue;
        const Vec3 from = who.feet();
        const auto inside = [&](Vec3 at, f32 room) { return abs(at.x - middle.x) < half.x + room && abs(at.z - middle.z) < half.y + room; };
        if (!inside(from, who.radius())) continue;
        f32 nearest = 1e9f;
        Vec3 to = from;
        for (u32 i = 0; i < 80; ++i) {
            const f32 far = 1.0f + 0.6f * static_cast<f32>(i / 16);
            Vec3 place = from + Quat::fromAxisAngle({0, 1, 0}, static_cast<f32>(i % 16) * kPi / 8.0f).rotate({0, 0, far});
            if (far >= nearest || inside(place, who.radius() + 0.1f) || !roomAt(who, place, 0.0f)) continue;
            nearest = far, to = place;
        }
        if (nearest < 1e8f) who.fighter->person.teleport(to + Vec3{0, 0.03f, 0}, who.fighter->person.yaw);
    }
}

bool Fray::roomNear(const FrayMember& near, u32 index, Vec3 eye, Vec3 ahead, FunctionRef<bool(Vec3)> allowed, Vec3& at, bool& unseen) const {
    ahead = unit(flat(ahead), near.facing());
    const Vec3 right{-ahead.z, 0, ahead.x}, from = near.feet();
    const f32 back = max(dot(from - eye, ahead), 0.0f); // how far the eye is behind them
    const f32 side = index % 2 ? 1.0f : -1.0f, row = static_cast<f32>(index / 2);
    // Behind the eye, where nobody sees them come
    for (u32 i = 0; i < 6; ++i) {
        const f32 further = static_cast<f32>(i / 2);
        Vec3 place = from - ahead * (back + 1.2f + 0.9f * (row + further)) + right * (side * (i % 2 ? -1.0f : 1.0f) * (0.7f + 0.5f * further));
        if (allowed(place) && roomAt(near, place)) return at = place, unseen = true, true;
    }
    // Around them: from behind to the sides, and at last in front
    for (u32 i = 0; i < 16; ++i) {
        const f32 angle = kPi + side * (i % 2 ? -1.0f : 1.0f) * 0.4f * static_cast<f32>((i + 1) / 2), far = 1.7f + 0.5f * row + 0.35f * static_cast<f32>(i % 3);
        Vec3 place = from + Quat::fromAxisAngle({0, 1, 0}, angle).rotate(ahead) * far;
        if (allowed(place) && roomAt(near, place)) return at = place, unseen = false, true;
    }
    return false;
}

u32 Fray::attackersOf(const FrayMember& target, const FrayMember& but) const {
    u32 count = 0;
    for (const UniquePtr<FrayMember>& member : m_members) {
        if (member->down || member.get() == &but || member->target != target.id || member->led) continue;
        const bool busy = member->fighter ? member->fighter->act() == Fighter::Act::Attack : member->creature->untilStrike() < 5.0f;
        count += busy;
    }
    return count;
}

// --- Blows --------------------------------------------------------------------------------------------------------------------------

void Fray::meets(void* user, const BladeHit& hit, BladePasses& passes) {
    FrayMember& by = *static_cast<FrayMember*>(user);
    Fray& fray = *by.fray;
    const Entity entity = fray.m_engine->entityOf(hit.body);
    FrayMember* const to = fray.memberOf(entity);
    if (!to) {
        return SmashingBlade::meets(&by.smash, hit, passes);
    }
    if (to->down || !fray.hostile(by.side, to->side)) return;
    if (to->fighter && to->fighter->dodges()) return;
    if (to->fighter && to->fighter->stopsFrom(by.feet())) passes = BladePasses::Stops;
    if (to->creature && to->radius() > 0.7f) passes = BladePasses::Stops;
    // Once for each blow, whether the blade or `helps` has found them
    if (by.swing != by.fighter->attacks()) by.swing = by.fighter->attacks(), by.helped = false, by.struck.clear();
    for (const u32 id : by.struck) {
        if (id == to->id) return;
    }
    by.struck.push(to->id);
    Strike strike;
    strike.by = by.id, strike.to = to->id, strike.at = hit.at;
    strike.push = unit(unit(flat(hit.velocity)) + unit(flat(to->feet() - by.feet())) * 1.2f);
    strike.heavy = by.fighter->attack() == Attack::Overhead;
    if (hit.shaft) strike.shaft = true, strike.worth = 0.5f;
    fray.m_strikes.push(strike);
}

void Fray::helps(FrayMember& who) {
    Fighter& me = *who.fighter;
    if (forgives < 0.0f || !me.halfway()) return;
    if (who.swing != me.attacks()) who.swing = me.attacks(), who.helped = false, who.struck.clear();
    if (who.helped || !who.struck.empty() || me.landed) return;
    who.helped = true;
    const Arms& arms = me.arms();
    const f32 size = me.person.size(), far = (0.5f + arms.from + arms.reach) * size + forgives;
    const f32 narrow = me.attack() == Attack::Slash || me.attack() == Attack::Backhand ? 0.55f : 0.65f; // a slash goes from side to side
    const Vec3 feet = who.feet(), ahead = me.facing(), eyes = feet + Vec3{0, 0.8f * who.tall(), 0};
    FrayMember* best = nullptr;
    f32 most = 0.0f;
    for (UniquePtr<FrayMember>& other : m_members) {
        if (other->down || !hostile(who.side, other->side) || (other->fighter && other->fighter->dodges())) continue;
        const Vec3 to = flat(other->feet() - feet);
        const f32 off = length(to), gap = max(off - other->radius(), 0.0f), up = other->feet().y - feet.y;
        if (gap > far || up > who.tall() + 0.3f || up + other->tall() < -0.6f) continue;
        // Whom they mean is hit a little farther to the side as well
        const f32 straight = off > 0.05f ? dot(to, ahead) / off : 1.0f, wide = 0.35f * other->radius() / max(off, 0.4f) + (who.target == other->id ? 0.15f : 0.0f);
        if (straight < narrow - wide || !m_rules->sees(eyes, other->middle())) continue;
        const f32 score = straight - 0.5f * gap / far + (who.target == other->id ? 0.4f : 0.0f);
        if (!best || score > most) most = score, best = other.get();
    }
    if (!best) return;
    who.struck.push(best->id);
    Strike strike;
    strike.by = who.id, strike.to = best->id;
    const Vec3 way = unit(flat(best->feet() - feet));
    strike.at = best->middle() - way * (0.8f * best->radius()), strike.push = way;
    strike.heavy = me.attack() == Attack::Overhead;
    if (length(flat(best->feet() - feet)) - best->radius() < (0.2f + arms.point) * size && arms.point > 0.0f) strike.shaft = true, strike.worth = 0.5f;
    m_strikes.push(strike);
}

void Fray::strike(const Strike& how) {
    FrayMember* const to = find(how.to);
    FrayMember* const by = find(how.by);
    if (!to || to->down) return;
    Strike strike = how;
    const Vec3 from = by ? by->feet() : how.at - how.push;
    strike.behind = dot(unit(flat(from - to->feet())), to->facing()) < -0.35f;
    if (Fighter* const f = to->fighter; f && by && strike.spell < 0 && f->stopsFrom(from)) {
        const bool parried = f->parries();
        f->defends(strike.heavy ? 24.0f : 13.0f, parried);
        if (by->fighter) by->fighter->blocked(parried);
        // Steel on wood: both hold for a moment, longer when the blade is thrown aside
        f->stop(parried ? 0.1f : 0.04f);
        if (by->fighter) by->fighter->stop(parried ? 0.1f : 0.04f);
        else if (parried) by->creature->hurt(-strike.push * 2.0f, true);
        m_rules->stopped(strike, parried);
        if (f->act() != Fighter::Act::Stagger) return;
        strike.worth *= 0.5f; // the guard is broken
    }
    if (to->fighter && to->fighter->act() == Fighter::Act::Stagger) strike.worth *= 1.5f;
    const f32 worth = m_rules->worth(strike);
    if (worth < 0.0f) return;
    to->health = max(to->health - worth, 0.0f);
    m_landed.push(strike);
    // A blade that bites holds for a moment, and so does whoever it bites
    if (strike.spell < 0 && by && by->fighter) {
        const f32 held = strike.heavy ? 0.11f : 0.065f;
        by->fighter->stop(held);
        if (to->fighter) to->fighter->stop(held);
    }
    if (!to->awake) to->awake = true, m_rules->wakes(*to);
    if (by && !to->led && hostile(by->side, to->side)) {
        if (chance() < 0.5f || !to->target) to->target = by->id;
    }
    const Vec3 push = strike.push * (strike.heavy ? 3.2f : 1.7f);
    if (to->health <= 0.0f) {
        to->down = true;
        if (to->mount && to->mount->rider()) to->mount->getOff(), to->mount = nullptr;
        if (to->fighter) to->fighter->fall(strike.push);
        else to->creature->die();
        m_rules->falls(*to, strike);
        return;
    }
    if (to->fighter) {
        const f32 up = strike.at.y - to->feet().y, tall = to->tall();
        const BodyPart part = up > 0.86f * tall ? BodyPart::Head : up > 0.6f * tall ? BodyPart::Chest : up > 0.45f * tall ? BodyPart::Belly : BodyPart::ThighL;
        // Who is hit lightly goes on with what they do
        if (worth > 0.05f || strike.heavy || to->fighter->act() == Fighter::Act::Ready) to->fighter->hurt(part, 0.0f, strike.at, push);
        else to->fighter->push(push * 0.5f);
        to->fighter->health = 100.0f * to->health;
    } else {
        const bool large = to->radius() > 0.6f;
        to->creature->hurt(push * (large ? 0.25f : 1.0f), !large && (strike.heavy || worth > 0.12f || chance() < 0.45f));
    }
}

void Fray::blast(u32 by, Vec3 at, f32 radius, i32 spell) {
    const FrayMember* const from = find(by);
    for (UniquePtr<FrayMember>& other : m_members) {
        if (other->down || (from && !hostile(from->side, other->side))) continue;
        const Vec3 to = other->middle() - at;
        const f32 off = max(length(to) - other->radius(), 0.0f);
        if (off > radius || !m_rules->sees(at + Vec3{0, 0.25f, 0}, other->middle())) continue;
        Strike hit;
        hit.by = by, hit.to = other->id, hit.at = other->middle(), hit.push = unit(flat(to)), hit.heavy = true, hit.spell = spell, hit.worth = 1.0f - 0.5f * off / radius;
        m_strikes.push(hit);
    }
    Smashing& smashing = m_engine->smashing();
    m_engine->world().each<const Smashable, const LocalTransform>([&](Entity entity, const Smashable& thing, const LocalTransform&) {
        if (thing.ruined) return;
        const Vec3 near = smashing.nearestOn(entity, at);
        if (distance(near, at) < radius * 0.8f) m_broken.push({entity, near});
    });
    for (const Broken& b : m_broken) smashing.strike(b.entity, {.at = b.at, .way = unit(b.at - at, {0, 1, 0}), .weight = 3});
    m_broken.clear();
}

void Fray::heal(u32 id, f32 health) {
    FrayMember* const who = find(id);
    if (!who) return;
    who->health = saturate(health);
    if (who->fighter) who->fighter->health = 100.0f * who->health;
    if (health <= 0.0f || !who->down) return;
    who->down = false;
    if (who->fighter) who->fighter->rise(100.0f * who->health);
}

void Fray::wound(u32 id, f32 health, Vec3 push) {
    FrayMember* const who = find(id);
    if (!who || who->down) return;
    who->health = saturate(health);
    if (who->fighter) who->fighter->health = 100.0f * who->health;
    if (who->health > 0.0f) return;
    who->down = true;
    if (who->mount && who->mount->rider()) who->mount->getOff(), who->mount = nullptr;
    if (who->fighter) who->fighter->fall(push);
    else who->creature->die();
    Strike strike;
    strike.to = id, strike.push = push;
    m_rules->falls(*who, strike);
}

// Who bites hits what is in front of it
void Fray::bites(FrayMember& who) {
    Creature& creature = *who.creature;
    const Creature::Act act = creature.doing();
    if (act == Creature::Act::Breath || act == Creature::Act::Cast) {
        m_rules->shoots(who, find(who.target));
        return;
    }
    const f32 reach = creature.reach() * (act == Creature::Act::Slam ? 1.05f : 1.0f) + 0.35f, wide = act == Creature::Act::Slam || act == Creature::Act::Claw ? 0.35f : 0.62f;
    const Vec3 feet = creature.feet(), ahead = creature.facing();
    u32 most = act == Creature::Act::Slam || act == Creature::Act::Claw || creature.size() > 1.7f ? 4 : 1;
    for (UniquePtr<FrayMember>& other : m_members) {
        if (other->down || !hostile(who.side, other->side) || most == 0) continue;
        const Vec3 to = flat(other->feet() - feet);
        if (length(to) > reach + other->radius() || dot(unit(to, ahead), ahead) < wide || abs(other->feet().y - feet.y) > creature.height() + 0.5f) continue;
        if (other->fighter && other->fighter->dodges()) continue;
        Strike hit;
        hit.by = who.id, hit.to = other->id, hit.at = other->middle() - unit(to, ahead) * other->radius(), hit.push = unit(to, ahead), hit.heavy = act == Creature::Act::Slam || act == Creature::Act::Charge;
        m_strikes.push(hit);
        --most;
    }
    // Large ones do not care what stands around
    if (creature.size() > 1.3f) {
        const Entity thing = m_engine->smashing().find(feet, ahead, reach, 3.0f);
        if (!thing.isNull()) m_engine->smashing().strike(thing, {.at = m_engine->smashing().nearestOn(thing, creature.middle()), .way = ahead, .weight = 2});
    }
}

// --- Arrows and spells --------------------------------------------------------------------------------------------------------------

void Fray::endShot(Shot& shot, Vec3 at, bool wall) {
    ecs::World& world = m_engine->world();
    m_rules->ends(shot, at);
    if (shot.blast > 0.0f) blast(shot.by, at, shot.blast, shot.spell);
    if (shot.trail != render::kInvalidEffect && !m_engine->headless()) m_engine->effects().stop(shot.trail);
    if (world.alive(shot.shown)) {
        if (wall && shot.sticks) m_stuck.push(Stuck{shot.shown, 9.0f});
        else world.destroyRecursive(shot.shown);
    }
    shot.life = -1.0f;
}

void Fray::moveShots(f32 dt) {
    ecs::World& world = m_engine->world();
    for (u32 i = 0; i < m_shots.size(); ++i) {
        Shot& shot = m_shots[i];
        shot.life -= dt;
        FrayMember* const by = find(shot.by);
        if (FrayMember* const to = shot.seeks ? find(shot.seeks) : nullptr; to && !to->down) {
            const f32 speed = length(shot.velocity);
            shot.velocity = unit(unit(shot.velocity) + unit(to->middle() - shot.at) * (4.0f * dt)) * speed;
        }
        shot.velocity.y -= shot.gravity * dt;
        const Vec3 step = shot.velocity * dt;
        const f32 far = length(step);
        // Those who are in the way, a little wider than they are
        const u32 side = by ? by->side : 31;
        FrayMember* met = nullptr;
        f32 first = 1.0f;
        for (UniquePtr<FrayMember>& other : m_members) {
            if (other->down || other.get() == by || !hostile(side, other->side)) continue;
            const Vec3 low = other->feet() + Vec3{0, min(other->radius(), other->tall() * 0.5f), 0}, high = other->feet() + Vec3{0, max(other->tall() - other->radius() * 0.6f, other->tall() * 0.5f), 0};
            f32 s, t;
            Vec3 p, q;
            closestPoints(Segment{shot.at, shot.at + step}, Segment{low, high}, s, t, p, q);
            if (length(p - q) < other->radius() + shot.radius + 0.05f && s < first) first = s, met = other.get();
        }
        physics::QueryFilter filter;
        filter.kinematics = false, filter.layers = ~m_engine->unseenLayers;
        physics::RayHit hit;
        const bool wall = far > 1e-5f && m_engine->physics().raycast(shot.at, step * (1.0f / far), far * first + shot.radius, hit, filter);
        const Vec3 way = unit(shot.velocity);
        if (wall) {
            if (const Entity thing = m_engine->entityOf(hit.body); !thing.isNull() && world.has<Smashable>(thing)) {
                m_engine->smashing().strike(thing, {.at = hit.position, .way = way, .weight = shot.spell >= 0 ? 2u : 1u});
            }
            shot.at = hit.position - way * 0.05f;
            if (world.alive(shot.shown)) world.getMut<LocalTransform>(shot.shown)->value.translation = shot.at;
            endShot(shot, shot.at, true);
        } else if (met && !(met->fighter && met->fighter->dodges())) {
            const Vec3 at = shot.at + step * first;
            Strike strike;
            strike.by = shot.by, strike.to = met->id, strike.at = at, strike.push = unit(flat(way)), strike.spell = shot.spell;
            if (shot.stopped && met->fighter && met->fighter->stopsFrom(shot.at - way * 2.0f)) {
                met->fighter->defends(8.0f, met->fighter->parries());
                m_rules->stopped(strike, met->fighter->parries());
            } else if (shot.blast <= 0.0f) m_strikes.push(strike);
            endShot(shot, at, false);
        } else {
            shot.at += step;
            if (world.alive(shot.shown)) {
                Transform& shown = world.getMut<LocalTransform>(shot.shown)->value;
                shown.translation = shot.at, shown.rotation = Quat::lookRotation(way, abs(way.y) > 0.98f ? Vec3{1, 0, 0} : Vec3{0, 1, 0});
            }
            if (shot.trail != render::kInvalidEffect && !m_engine->headless()) m_engine->effects().move(shot.trail, Mat4::translation(shot.at));
            if (shot.life <= 0.0f) endShot(shot, shot.at, false);
        }
    }
    for (u32 i = m_shots.size(); i-- > 0;) {
        if (m_shots[i].life <= 0.0f) m_shots[i] = m_shots.back(), m_shots.pop();
    }
    for (u32 i = m_stuck.size(); i-- > 0;) {
        if ((m_stuck[i].left -= dt) > 0.0f) continue;
        if (world.alive(m_stuck[i].shown)) world.destroyRecursive(m_stuck[i].shown);
        m_stuck[i] = m_stuck.back(), m_stuck.pop();
    }
}

// --- Minds --------------------------------------------------------------------------------------------------------------------------

// Walks there, around what is in the way and past the others.
void Fray::go(FrayMember& who, Vec3 to, f32 near, bool runs, f32 dt) {
    const Vec3 feet = who.feet();
    who.walks = false;
    if (distance(flat(to), flat(feet)) <= near && abs(to.y - feet.y) < 1.5f) return void(who.stuck = 0.0f); // (not on another floor)
    who.next = m_rules->way(who, feet, to);
    if (lengthSquared(who.next - feet) < 1e-6f) return void(who.stuck = 0.0f); // no way, or none further
    Vec3 way = unit(flat(who.next - feet), who.facing());
    for (const UniquePtr<FrayMember>& other : m_members) {
        if (other->down || other.get() == &who) continue;
        const Vec3 off = flat(feet - other->feet());
        const f32 room = length(off) - who.radius() - other->radius();
        if (room > 0.7f || abs(other->feet().y - feet.y) > 2.0f) continue;
        way += unit(off, {1, 0, 0}) * (saturate((0.7f - room) / 0.7f) * (hostile(who.side, other->side) ? 0.4f : 0.9f));
        // Past them on one side, when they are straight ahead
        if (const Vec3 ahead = unit(flat(who.next - feet)); dot(ahead, unit(off)) < -0.7f && other->id != who.target) way += Vec3{-ahead.z, 0, ahead.x} * (who.circle * 0.7f);
    }
    who.goal = unit(way, who.facing());
    who.walks = true, who.runs = runs;
    // Stands in front of something: over it, or somewhere else
    who.stuck = distance(flat(feet), flat(who.was)) < 0.35f * dt && who.swift > 0.5f ? who.stuck + dt : max(who.stuck - dt, 0.0f); // (or something holds it: that is no reason to jump)
    if (who.stuck > 0.7f) {
        who.stuck = 0.2f, who.circle = -who.circle;
        if (who.fighter) who.command.jump = true;
        else if (!who.creature->kit().rig.hover) who.creature->jump(3.6f);
    }
}

void Fray::think(FrayMember& who, f32 dt) {
    who.command = {};
    who.rest -= dt, who.choose -= dt, who.circles -= dt, who.guard -= dt, who.react -= dt, who.roam -= dt;
    who.walks = false;
    const Vec3 feet = who.feet(), eyes = feet + Vec3{0, 0.85f * who.tall(), 0};
    FrayMember* const leader = who.leader ? find(who.leader) : nullptr;

    // Whom to fight
    FrayMember* target = who.target ? find(who.target) : nullptr;
    const auto leaves = [&](const FrayMember& other) { return who.holds > 0.0f && distance(flat(other.feet()), flat(who.post)) > who.holds; }; // the post, for them
    if (target && leaves(*target)) target = nullptr, who.target = 0;
    if (target && (target->down || !hostile(who.side, target->side) || (!who.hunts && distance(target->feet(), feet) > who.sight * 2.2f))) target = nullptr, who.target = 0;
    if (who.choose <= 0.0f) {
        who.choose = 0.35f + 0.4f * chance();
        FrayMember* best = nullptr;
        f32 least = 1e9f;
        bool found = !who.hunts; // seen, or near enough: a hunter goes for those whom it has yet to see, too
        for (UniquePtr<FrayMember>& other : m_members) {
            if (other->down || !hostile(who.side, other->side)) continue;
            if (who.hunts) {
                const f32 off = distance(other->feet(), feet);
                const bool seen = off < who.sight * 1.6f && m_rules->sees(eyes, other->middle());
                const f32 cost = off + 1.6f * static_cast<f32>(attackersOf(*other, who)) - (other.get() == target ? 3.0f : 0.0f) + (seen ? 0.0f : 8.0f);
                if (cost < least) least = cost, best = other.get(), found = seen;
                continue;
            }
            // Companions of a player do not wake what sleeps
            if ((leader && !other->awake) || leaves(*other)) continue;
            const Vec3 to = other->feet() - feet;
            const f32 off = length(to);
            f32 sight = who.awake || leader ? who.sight * 1.4f : who.sight;
            if (!who.awake && !leader) {
                if (dot(unit(flat(to)), who.facing()) < 0.1f) sight *= 0.45f; // from behind they are heard only
                if (other->fighter && other->fighter->person.crouches()) sight *= 0.5f;
            }
            if (off > sight || (who.peaceful && !who.awake)) continue;
            const f32 cost = off + 1.6f * static_cast<f32>(attackersOf(*other, who)) - (other.get() == target ? 2.0f : 0.0f) - (1.0f - other->health) * 1.5f;
            if (cost >= least || !m_rules->sees(eyes, other->middle())) continue;
            least = cost, best = other.get();
        }
        if (best) {
            target = best, who.target = best->id;
            // Those it came for are far away again: nobody is in a fight for that, but it goes on after them
            if (who.hunts && who.awake && !found && distance(best->feet(), feet) > who.sight * 2.2f) who.awake = false;
            if (!who.awake && found) {
                who.awake = true, who.react = 0.25f + 0.5f * chance();
                m_rules->wakes(who);
                for (UniquePtr<FrayMember>& other : m_members) { // and tells the others
                    if (other->awake || other->down || other->led || other->leader || other->peaceful || other->side != who.side || distance(other->feet(), feet) > 9.0f) continue;
                    other->awake = true, other->target = best->id, other->react = 0.4f + 0.6f * chance();
                    m_rules->wakes(*other);
                }
            }
        }
    }
    // Does not leave the leader for long
    if (leader && target && distance(leader->feet(), feet) > 13.0f) target = nullptr, who.target = 0;

    // Sent somewhere, and there is no way to those whom it sees: it goes there first
    const bool sent = target && who.goes && !leader && (!who.awake || (distance(flat(target->feet()), flat(feet)) > who.radius() + target->radius() + 1.2f && lengthSquared(m_rules->way(who, feet, target->feet()) - feet) < 1e-6f));
    if (sent && !who.hunts) target = nullptr;
    if (target && who.hunts && !who.awake) {
        // On the way to them, as a loose band: whoever is far ahead waits for the others by walking
        const f32 far = distance(target->feet(), feet);
        bool ahead = false;
        for (const UniquePtr<FrayMember>& other : m_members) ahead |= other.get() != &who && !other->down && other->hunts && other->side == who.side && distance(other->feet(), feet) < 30.0f && distance(other->feet(), target->feet()) > far + 6.0f;
        go(who, target->feet(), 0.6f, !ahead, dt);
    } else if (target && who.awake | (leader != nullptr)) {
        const f32 far = max(distance(flat(target->feet()), flat(feet)) - target->radius() - who.radius(), 0.0f);
        const bool sees = m_rules->sees(eyes, target->middle());
        if (who.fighter) thinkFighter(who, target, far, sees, dt);
        else thinkCreature(who, target, far, sees, dt);
    } else if (leader) {
        // At the leader's shoulders, and wider behind: a camera at their back sees past everybody
        const f32 row = static_cast<f32>(who.place / 2), side = who.place % 2 ? 1.0f : -1.0f;
        const Vec3 ahead = leader->facing(), right{-ahead.z, 0, ahead.x};
        const Vec3 at = leader->feet() - ahead * (0.35f + 1.2f * row) + right * (side * (1.15f + 0.55f * row));
        const f32 off = distance(flat(leader->feet()), flat(feet));
        if (who.beside && off < 9.0f) {
            // Abreast, and as fast as the leader goes. Where there is a wall on that side, on the other one, or behind
            const Vec3 speed = flat(leader->fighter ? leader->fighter->person.velocity() : Vec3{});
            const f32 fast = length(speed);
            const auto abreast = [&](f32 s) { return leader->feet() + ahead * 0.5f + right * (s * (1.75f + 0.6f * row)) + speed * 0.35f; };
            Vec3 to = abreast(side);
            if (!m_rules->sees(leader->middle(), to + Vec3{0, 0.8f, 0})) to = abreast(-side);
            if (!m_rules->sees(leader->middle(), to + Vec3{0, 0.8f, 0})) to = at;
            const f32 behind = distance(flat(to), flat(feet));
            if (behind > (fast > 0.5f ? 0.3f : 1.5f)) go(who, to, 0.3f, fast > 2.9f || behind > 2.2f, dt);
            who.command.sprint = who.walks && who.runs && behind > 2.6f;
        } else if (off > 2.6f || distance(flat(at), flat(feet)) > 1.2f || length(leader->fighter ? leader->fighter->person.velocity() : Vec3{}) > 0.5f) go(who, m_rules->sees(leader->middle(), at + Vec3{0, 0.8f, 0}) ? at : leader->feet(), 0.45f, off > 4.2f, dt);
        if (!who.beside) who.command.sprint = off > 7.5f;
        who.command.crouch = leader->fighter && leader->fighter->person.crouches() && off < 6.0f;
    } else if (who.awake && !who.goes) {
        // Lost them: back to the post after a while
        if (distance(feet, who.post) > 1.5f) go(who, who.post, 1.0f, false, dt);
        else who.awake = false;
    } else if (who.goes) {
        // To its post, or as near as there is room when others stand there
        const f32 off = distance(flat(who.post), flat(feet));
        go(who, who.post, 0.35f, false, dt);
        if (!who.walks || (off < 1.6f && who.stuck > 0.4f)) who.goes = false, who.walks = false, who.command = {}, who.roam = 0.4f;
    } else if (!who.work.clip.empty() && who.fighter) {
        // Pushed away: back to it. Else another round of it after a rest
        if (distance(flat(who.post), flat(feet)) > 1.8f) who.goes = true;
        else if (who.fighter->works()) who.roam = who.work.rest * (0.5f + chance());
        else if (who.roam <= 0.0f && who.fighter->act() == Fighter::Act::Ready) {
            const Vec3 to = flat(who.work.at - feet);
            who.fighter->work(who.work.clip.view(), length(to) > 0.3f ? yawOf(to) : who.fighter->person.yaw, who.work.times * (0.7f + 0.6f * chance()), who.work.speed, who.work.grip);
            who.roam = who.work.rest; // also when they could not: not in each frame
        }
    } else if (who.roams > 0.0f) {
        if (who.roam <= 0.0f) {
            who.roam = 3.0f + 5.0f * chance();
            const f32 a = kTwoPi * chance(), r = who.roams * sqrt(chance());
            const Vec3 to = who.post + Vec3{sin(a) * r, 0, cos(a) * r};
            who.goal = m_rules->sees(who.post + Vec3{0, 0.6f, 0}, to + Vec3{0, 0.6f, 0}) ? to : who.post;
            who.fear = 1.0f; // on the way
        }
        if (who.fear > 0.0f) {
            const Vec3 to = who.goal;
            go(who, to, 0.4f, false, dt);
            if (!who.walks || who.stuck > 0.5f) who.fear = 0.0f;
            else {
                const Vec3 way = who.goal;
                who.goal = to; // keeps where it goes
                who.command.move = way * 0.6f;
                if (who.creature) who.next = feet + way;
                who.walks = false;
            }
        }
    }
    if (who.walks) who.command.move = who.goal * (who.runs || (who.creature && !who.hunts && !who.goes) ? 1.0f : who.creature ? 0.6f : 0.95f), who.command.run = who.runs;
    who.was = feet;
}

void Fray::thinkFighter(FrayMember& who, FrayMember* target, f32 far, bool sees, f32 dt) {
    Fighter& me = *who.fighter;
    Command& command = who.command;
    const Vec3 feet = who.feet(), to = unit(flat(target->feet() - feet), me.facing()), side{-to.z, 0, to.x};
    command.face = to;
    if (who.react > 0.0f) return;
    const f32 reach = 0.42f * me.person.size() + me.arms().reach * me.person.size() + 0.42f;
    who.watched = target->fighter && target->fighter->blocks() ? who.watched + dt : 0.0f;
    // Only made as if to strike: the arm comes back behind the guard, and the real blow follows when they have fallen for it
    if (who.feints > 0.0f && (who.feints -= dt) <= 0.0f) who.guard = 0.2f, who.rest = 0.15f + 0.35f * chance();

    // What comes at me: is it seen in time?
    const bool comes = target->fighter ? target->fighter->act() == Fighter::Act::Attack && target->fighter->untilStrike() > -0.05f : target->creature->untilStrike() < 1.0f;
    const u32 count = target->fighter ? target->fighter->attacks() : static_cast<u32>(target->creature->untilStrike() < 5.0f);
    if (comes && far < 2.6f && who.noticed != count) {
        who.noticed = count;
        const f32 luck = chance();
        if (luck < 0.25f + 0.55f * who.skill) {
            if (me.stamina > 40.0f && chance() < 0.22f + (target->creature && target->creature->size() > 1.5f ? 0.4f : 0.0f)) {
                command.dodge = true, command.move = chance() < 0.5f ? side * who.circle : -to;
                return;
            }
            who.guard = 0.55f + 0.3f * chance();
        }
    }
    if (!comes) who.noticed = target->fighter ? who.noticed : 0;

    if (who.keeps > 0.0f) { // bows and spells
        if (!sees || far > who.keeps * 1.5f) go(who, target->feet(), who.keeps * 0.8f, far > who.keeps * 1.8f, dt);
        else if (far < who.keeps * 0.45f && chance() < 0.9f) {
            const Vec3 back = feet - to * 2.5f + side * (who.circle * 1.2f);
            if (m_rules->sees(feet + Vec3{0, 0.7f, 0}, back + Vec3{0, 0.7f, 0})) go(who, back, 0.3f, false, dt);
            else if (who.circles <= 0.0f) who.circle = -who.circle, who.circles = 1.0f;
        } else if (who.circles > 0.0f) command.move = side * (who.circle * 0.4f);
        if (who.circles < -2.0f) who.circles = 1.2f * chance(), who.circle = -who.circle;
        if (sees && who.rest <= 0.0f && far < who.keeps * 1.8f && me.act() == Fighter::Act::Ready) {
            who.shooting = me.cast();
            who.rest = (2.6f - 1.3f * who.skill) * (0.75f + 0.5f * chance()) / who.pace;
        }
        return;
    }
    // Out of reach again after their blows, and in from another side
    if (who.backs > 0.0f && me.act() == Fighter::Act::Ready && sees) {
        who.backs -= dt;
        command.move = to * (far < reach + 0.7f ? -0.8f : 0.0f) + side * (who.circle * 0.5f);
        command.block = who.guard > 0.0f && far < 2.2f;
        return;
    }
    if (far > reach || !sees) {
        // Three around somebody are enough; the others wait for their turn
        u32 near = 0;
        for (const UniquePtr<FrayMember>& other : m_members) near += !other->down && other.get() != &who && other->side == who.side && other->target == target->id && !other->led && distance(other->feet(), target->feet()) < distance(feet, target->feet());
        if (near >= 3 && far < 3.4f && sees) {
            if (who.circles <= 0.0f) who.circles = 1.0f + 1.5f * chance(), who.circle = -who.circle;
            command.move = side * (who.circle * 0.5f) + to * (far > 2.6f ? 0.4f : -0.2f);
        } else {
            // Each from its own side
            const f32 aside = near ? (near % 2 ? 1.0f : -1.0f) * (0.7f + 0.3f * static_cast<f32>(near)) : 0.0f;
            const Vec3 at = target->feet() - to * (target->radius() + who.radius()) + side * aside * saturate((far - 1.0f) * 0.5f);
            go(who, sees ? at : target->feet(), 0.1f, far > 3.0f, dt);
        }
        command.block = who.guard > 0.0f && far < 2.2f;
        return;
    }
    // Within reach
    if (who.guard > 0.0f) {
        command.block = true, command.move = side * (who.circle * 0.35f);
        if (target->fighter && target->fighter->open()) who.guard = 0.0f, who.rest = 0.0f;
        return;
    }
    const bool open = target->fighter && target->fighter->open();
    // Blows at the same one come one after the other, not all at once. Whoever is in the middle of their own goes on
    const bool turn = attackersOf(*target, who) < turns && (target->beset > between || me.act() != Fighter::Act::Ready);
    if ((who.rest <= 0.0f && turn) || open) {
        if (me.act() == Fighter::Act::Ready || me.act() == Fighter::Act::Rebound || me.act() == Fighter::Act::Attack) {
            const f32 luck = chance();
            // A guard that stays up is beaten down
            const bool guarded = who.watched > 0.8f;
            command.heavy = luck < (guarded ? 0.6f : 0.16f) || (open && luck < 0.6f), command.thrust = !command.heavy && luck < 0.36f, command.attack = !command.heavy && !command.thrust;
            command.aim = target->tall() < 1.1f ? -0.9f : 0.5f * chance() - 0.1f;
            target->beset = 0.0f;
            if (!open && !guarded && me.act() == Fighter::Act::Ready && target->fighter && chance() < 0.07f + 0.15f * who.skill) {
                who.feints = 0.11f + 0.05f * chance(), who.rest = 1.0f; // made as if
                return;
            }
            // One, two or three in a row
            if (chance() < 0.3f + 0.35f * who.skill && me.stamina > 35.0f) who.rest = 0.28f;
            else {
                who.rest = (1.7f - 1.0f * who.skill) * (0.6f + 0.8f * chance()) / who.pace;
                if (chance() < 0.42f) who.backs = 0.5f + 0.7f * chance(), who.circle = chance() < 0.5f ? -1.0f : 1.0f;
            }
        }
    } else {
        if (who.circles <= 0.0f) who.circles = 0.8f + 1.4f * chance(), who.circle = chance() < 0.5f ? -1.0f : 1.0f;
        command.move = side * (who.circle * 0.45f) + to * (far < 0.45f ? -0.5f : 0.0f);
    }
}

void Fray::thinkCreature(FrayMember& who, FrayMember* target, f32 far, bool sees, f32 dt) {
    Creature& me = *who.creature;
    const Vec3 feet = who.feet(), to = unit(flat(target->feet() - feet), me.facing()), side{-to.z, 0, to.x};
    me.lookAt(target->middle());
    who.next = target->feet();
    if (who.react > 0.0f || me.busy()) return;
    const f32 reach = max(me.reach() - me.radius(), 0.1f) + 0.2f, ahead = dot(me.facing(), to);
    if (who.keeps > 0.0f && sees && who.rest <= 0.0f && far < who.keeps * 1.8f && (far > reach + 0.6f || chance() < 0.3f) && ahead > 0.9f) {
        if (me.act(me.kit().rig.necks.empty() ? Creature::Act::Cast : Creature::Act::Breath, who.pace)) who.rest = (4.6f - 1.6f * who.skill) * (0.8f + 0.5f * chance());
        return;
    }
    if (far > reach || !sees) {
        u32 near = 0;
        for (const UniquePtr<FrayMember>& other : m_members) near += !other->down && other.get() != &who && other->side == who.side && other->target == target->id && distance(other->feet(), target->feet()) < distance(feet, target->feet());
        if (near >= 3 && far < 3.0f && sees) {
            if (who.circles <= 0.0f) who.circles = 1.0f + 1.5f * chance(), who.circle = -who.circle;
            who.command.move = side * (who.circle * 0.45f);
            return;
        }
        const f32 aside = near ? (near % 2 ? 1.0f : -1.0f) * (0.8f + 0.35f * static_cast<f32>(near)) : 0.0f;
        go(who, sees ? target->feet() + side * aside * saturate((far - 0.8f) * 0.5f) : target->feet(), 0.1f, true, dt);
        return;
    }
    if (who.rest <= 0.0f && ahead > 0.8f && attackersOf(*target, who) < turns + (me.size() > 1.5f ? 2u : 0u) && (target->beset > between * 0.75f || me.size() > 1.5f)) {
        if (me.act(me.favorite(who.attacks++), who.pace)) who.rest = (1.9f - 0.9f * who.skill) * (0.6f + 0.8f * chance()) / who.pace, target->beset = 0.0f;
        return;
    }
    // In and out, as animals do
    if (who.circles <= 0.0f) who.circles = 0.7f + 1.2f * chance(), who.circle = chance() < 0.5f ? -1.0f : 1.0f;
    who.command.move = side * (who.circle * 0.4f) + to * (far < reach * 0.4f ? -0.45f : 0.0f);
}

// --- Each frame ---------------------------------------------------------------------------------------------------------------------

void Fray::update(f32 dt) {
    m_landed.clear();
    for (UniquePtr<FrayMember>& member : m_members) {
        FrayMember& who = *member;
        who.beset += dt;
        if (who.creature) {
            who.creature->update(dt);
            if (who.down) continue;
        } else if (who.down) continue;
        if (!who.led) {
            if (!frozen && !(who.mount && who.mount->rider())) think(who, dt);
            else who.command = {};
        }
        if (Fighter* const f = who.fighter) {
            FrayMember* const target = who.target ? find(who.target) : nullptr;
            const bool stands = target && !target->down && distance(target->feet(), f->person.feet()) < 9.0f;
            f->opponentRadius = stands ? target->radius() : Person::kRadius;
            f->update(dt, who.command, stands ? target->feet() : f->person.feet() + f->facing() * 3.0f, stands);
            if (who.led) helps(who);
            // Once only
            if (who.led) who.command.attack = who.command.heavy = who.command.thrust = who.command.dodge = who.command.jump = false;
            if (f->released()) m_rules->shoots(who, target);
            if (!who.led && who.shooting && f->act() == Fighter::Act::Ready) who.shooting = false;
        } else if (who.creature->strikes()) bites(who);
    }
    for (UniquePtr<FrayMember>& member : m_members) {
        if (member->fighter && !member->down) member->smash.land();
    }
    const Array<Strike> strikes = move(m_strikes);
    m_strikes.clear();
    for (const Strike& s : strikes) strike(s);
}

void Fray::step(f32 dt) {
    for (UniquePtr<FrayMember>& member : m_members) {
        FrayMember& who = *member;
        if (who.down) continue;
        if (who.fighter) {
            who.fighter->step(dt);
            continue;
        }
        const f32 toYaw = who.target && !who.creature->busy() && length(who.command.move) < 0.55f ? yawOf(unit(flat(who.next - who.feet()), who.facing())) : length(who.command.move) > 0.05f ? yawOf(who.command.move) : who.target ? yawOf(unit(flat(who.next - who.feet()), who.facing())) : who.creature->yaw;
        // It goes where its nose is
        const Vec3 move = who.command.move * (who.swift * (who.awake || who.hunts ? 1.0f : 0.55f));
        const f32 straight = saturate(0.35f + 0.65f * dot(unit(move, who.facing()), who.facing()));
        who.creature->walk(move * (length(who.command.move) > 0.55f ? straight : 1.0f), toYaw, dt);
    }
    moveShots(dt);
}

void Fray::late() {
    for (UniquePtr<FrayMember>& member : m_members) {
        if (member->fighter && !member->down) member->fighter->place(nullptr);
    }
}

} // namespace nt::characters
