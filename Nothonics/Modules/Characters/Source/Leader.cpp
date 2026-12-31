#include <Nothonics/Characters/Leader.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

namespace {
void show(ecs::World& world, ecs::Entity entity, bool shown) {
    if (entity.isNull() || !world.alive(entity)) return;
    if (runtime::MeshRenderer* const mesh = world.getMut<runtime::MeshRenderer>(entity)) mesh->visible = shown;
    if (runtime::SkinnedMeshRenderer* const mesh = world.getMut<runtime::SkinnedMeshRenderer>(entity)) mesh->visible = shown;
    if (const ecs::Children* const children = world.get<ecs::Children>(entity)) {
        for (const ecs::Entity& child : children->entities) show(world, child, shown);
    }
}
void show(ecs::World& world, const FrayMember& who, bool shown) {
    show(world, who.entity(), shown);
    if (who.fighter) show(world, who.fighter->sword, shown), show(world, who.fighter->shield, shown);
}
} // namespace

void Leader::create(runtime::Engine& engine, Fray& fray) {
    m_engine = &engine, m_fray = &fray;
    m_mount = nullptr, m_led = m_meant = 0, m_glide = m_fight = 0.0f;
    m_kick = m_kickSpeed = {};
    mounts.clear();
    camera.distance = room, camera.pivot = {0, 1.5f, 0}, camera.shoulder = {0.5f, 0.15f, 0}, camera.lag = 0.08f;
    camera.angles.pitch = -0.2f;
    camera.holdTime = 0.5f, camera.returnTime = 1.3f;
}

// Only what does not walk comes between the camera and them: it would jump forward each time a companion passed behind
Array<ecs::Entity> Leader::passing() const {
    Array<ecs::Entity> others;
    for (const auto& one : m_fray->members()) {
        if (one->id != m_led) others.push(one->entity());
    }
    for (const Mount* const mount : mounts) {
        if (mount != m_mount) others.push(mount->animal()->entity);
    }
    return others;
}

void Leader::stand(f32 soft) {
    const FrayMember& who = *member();
    const f32 size = who.fighter ? who.fighter->person.size() : 1.0f, low = who.fighter && who.fighter->person.crouches() ? 0.62f : 1.0f;
    camera.distance += ((m_mount ? room + 1.9f : room * nt::lerp(0.8f, 1.0f, saturate(size))) - camera.distance) * soft;
    camera.pivot.y += ((m_mount ? 1.7f : 1.5f * size * low) + lift - camera.pivot.y) * soft;
    camera.shoulder.x += ((m_mount ? 0.0f : 0.5f) - camera.shoulder.x) * soft;
}

void Leader::look(f32 yaw) {
    const FrayMember* const who = member();
    if (!who) return;
    m_engine->seeThrough(who->feet() + Vec3{0, 0.6f * who->tall(), 0}, seesThrough);
    m_glide = 0.0f;
    stand(1.0f);
    const Array<ecs::Entity> others = passing();
    const ecs::Entity ignore = m_mount ? m_mount->animal()->entity : who->entity();
    camera.angles.yaw = camera.clearYaw(who->feet(), yaw, [&](Vec3 from, Vec3 to, f32 radius) { return m_engine->cameraBlocked(from, to, radius, ignore, others.span()); });
    camera.jump(who->feet());
}

void Leader::lead(u32 id) {
    FrayMember* const next = m_fray->find(id);
    if (!next || next->down || id == m_led) return;
    if (FrayMember* const last = member()) {
        last->led = false, last->command = {};
        m_from = last->feet(), m_glide = 1.0f;
        if (m_mount) getOff();
        // The others follow the new one
        for (const UniquePtr<FrayMember>& other : m_fray->members()) {
            if (other->leader == m_led) other->leader = id;
        }
        last->leader = id, last->place = next->place;
    } else {
        // The one before is gone, made anew in other clothes perhaps: the view stays as the player has turned it
        if (!m_led) camera.angles.yaw = next->fighter ? next->fighter->person.yaw : 0.0f;
        camera.jump(next->feet());
    }
    for (u32 i = m_unseen.size(); i-- > 0;) {
        if (m_unseen[i] == id) m_unseen[i] = m_unseen.back(), m_unseen.pop(), show(m_engine->world(), *next, true);
    }
    next->led = true, next->leader = 0, next->target = 0, next->command = {};
    m_led = id;
}

void Leader::leadNext(Span<const u32> party, i32 step) {
    const i32 count = static_cast<i32>(party.size());
    i32 at = 0;
    for (i32 i = 0; i < count; ++i) at = party[static_cast<u32>(i)] == m_led ? i : at;
    for (i32 i = 1; i <= count; ++i) {
        const u32 id = party[static_cast<u32>(((at + step * i) % count + count) % count)];
        const FrayMember* const other = m_fray->find(id);
        if (!other || other->down) continue;
        return lead(id);
    }
}

Mount* Leader::mountNear() const {
    const FrayMember* const who = member();
    if (!who || !who->fighter || m_mount) return nullptr;
    for (Mount* const mount : mounts) {
        if (mount->reachable(who->fighter->person)) return mount;
    }
    return nullptr;
}

void Leader::leave() {
    getOff();
    mounts.clear();
    m_led = m_meant = 0, m_glide = 0.0f;
    m_unseen.clear();
}

void Leader::getOff() {
    if (!m_mount) return;
    m_mount->getOff();
    if (FrayMember* const who = member()) who->mount = nullptr;
    m_mount = nullptr;
}

FrayMember* Leader::sought(f32 far) const {
    if (FrayMember* const to = meant()) return to;
    const FrayMember* const who = member();
    if (!who) return nullptr;
    // As the eye sees it, which is above them and behind: from their own head a foe on the floor ahead lies elsewhere
    const Vec3 at = camera.pose().transform().translation, way = camera.pose().transform().rotation.rotate({0, 0, -1});
    FrayMember* const to = m_fray->aimed(*who, at + way * camera.distance, way, far, 0.94f);
    return to ? to : m_fray->aimed(*who, who->feet() + Vec3{0, 0.8f * who->tall(), 0}, camera.ahead(), far, 0.9f);
}

Vec3 Leader::aim() const {
    const gameplay::CameraPose at = camera.pose();
    const Vec3 way = at.transform().rotation.rotate({0, 0, -1});
    physics::QueryFilter filter;
    filter.kinematics = false, filter.layers = ~m_engine->unseenLayers;
    physics::RayHit hit;
    if (const FrayMember* const to = meant()) return to->middle();
    const Vec3 from = at.transform().translation + way * camera.distance;
    return m_engine->physics().raycast(from, way, 40.0f, hit, filter) ? hit.position : from + way * 40.0f;
}

bool Leader::pushes(u32 layers, f32 dt, Vec3& beyond) {
    const FrayMember* const who = member();
    const f32 much = length(m_goes);
    bool meets = false, against = false;
    if (who && !who->down && much > 0.3f) {
        const Vec3 way = m_goes * (1.0f / much), from = (m_mount ? m_mount->animal()->feet() : who->feet()) + Vec3{0, 0.9f, 0};
        physics::QueryFilter filter;
        filter.dynamics = filter.kinematics = false, filter.layers = layers;
        physics::RayHit hit;
        if (m_engine->physics().raycast(from, way, (m_mount ? m_mount->animal()->radius() + 0.9f : who->radius()) + 0.4f, hit, filter)) {
            meets = true, against = -dot(way, hit.normal) > 0.8f; // else they slide along it
            beyond = hit.position + way * 1.5f;
        }
    }
    m_free = meets ? 0.0f : m_free + dt;
    if (m_free > 0.6f) m_told = false; // they have let go of it, or are elsewhere
    m_pushed = against ? m_pushed + dt : 0.0f;
    if (m_told || m_pushed < 0.3f) return false;
    return m_told = true;
}

void Leader::update(f32 dt) {
    FrayMember* const who = member();
    const f32 turn = length(wish.look);
    camera.rotate(turn > mostTurn ? wish.look * (mostTurn / turn) : wish.look);
    if (!who || !who->fighter) return;
    Fighter& fighter = *who->fighter;
    const f32 much = min(length(wish.move), 1.0f);
    const Vec3 wanted = camera.ahead() * wish.move.y + camera.right() * wish.move.x;
    m_goes = wanted;

    if (m_mount && !m_mount->rider()) m_mount = nullptr; // it threw them off
    if (wish.mount) {
        if (m_mount) getOff();
        else if (Mount* const near = mountNear()) near->getOn(fighter.person), m_mount = near, who->mount = near;
    }
    if (m_mount) {
        m_wanted = wanted, m_gallops = wish.sprint, m_jumps |= wish.jump;
        who->command = {};
        wish.attack = wish.heavy = wish.thrust = wish.cast = wish.dodge = wish.jump = wish.mount = false;
        return;
    }

    // Whom a blow would be meant for: near, and where they look or go
    const Vec3 ahead = camera.ahead(), eyes = who->feet() + Vec3{0, 0.8f * who->tall(), 0};
    const bool far = fighter.arms().bow || who->keeps > 0.0f;
    FrayMember* target = nullptr;
    if (much > 0.3f && !far) target = m_fray->aimed(*who, eyes, wanted * (1.0f / max(length(wanted), 0.01f)), 3.2f, 0.75f);
    if (!target) target = m_fray->aimed(*who, eyes, ahead, far ? 22.0f : 4.2f, far ? 0.93f : 0.55f);
    if (!target) target = m_fray->nearest(*who, 1.4f, true);
    m_meant = target ? target->id : 0;
    m_fight = wish.attack || wish.heavy || wish.thrust || wish.block || wish.cast ? 1.6f : max(m_fight - dt, 0.0f);
    // Faces it only in a fight; otherwise the way they go
    who->target = target && (m_fight > 0.0f || target->awake) && distance(target->feet(), who->feet()) < (wish.cast || far ? 24.0f : 5.0f) ? target->id : 0;

    Command& c = who->command;
    c.move = wanted * (1.0f / max(1.0f, length(wanted)));
    c.run = much > 0.75f && !wish.walk, c.sprint = wish.sprint && much > 0.3f, c.crouch = wish.crouch, c.block = wish.block;
    c.attack |= wish.attack, c.heavy |= wish.heavy, c.thrust |= wish.thrust, c.dodge |= wish.dodge, c.jump |= wish.jump;
    const Vec3 to = target ? target->feet() - who->feet() : ahead;
    c.face = to, c.aim = target ? clamp((target->middle().y - eyes.y + 0.35f) * 1.4f, -1.2f, 1.0f) : clamp((camera.angles.pitch + 0.2f) * 2.4f, -1.0f, 1.0f);
    bool shoots = false;
    if (wish.attack || wish.heavy || wish.thrust) {
        if (!target) who->smash.aim(c, ahead);
        if (fighter.arms().bow) c.attack = c.heavy = c.thrust = false, shoots = !wish.cast;
    }
    // An arrow and a spell have the same gesture. Which of them it is has to be told: a spell that was ready flew at each shot of the bow
    if (wish.cast || shoots) {
        fighter.person.turn(camera.angles.yaw, 40.0f, dt);
        fighter.cast(shoots);
    }
    wish.attack = wish.heavy = wish.thrust = wish.cast = wish.dodge = wish.jump = wish.mount = false;
}

void Leader::step(f32 dt) {
    if (m_mount) m_mount->ride(m_wanted, m_gallops, m_jumps, dt), m_jumps = false;
    for (Mount* const mount : mounts) {
        if (!mount->rider()) mount->stand(dt);
    }
}

// Companions may pass between the camera and whoever is led: not seen while they fill the picture
void Leader::clearView(Vec3 eye) {
    ecs::World& world = m_engine->world();
    for (const auto& one : m_fray->members()) {
        if (one->id == m_led) continue;
        const Vec3 off = eye - one->feet();
        const f32 wide = one->fighter ? 0.9f * one->fighter->person.size() : one->creature->radius() + 0.35f;
        const bool hides = length(Vec3{off.x, 0, off.z}) < wide && off.y > -0.4f && off.y < one->tall() + 0.5f;
        bool hidden = false;
        for (u32 i = m_unseen.size(); i-- > 0;) {
            if (m_unseen[i] != one->id) continue;
            hidden = true;
            if (!hides) m_unseen[i] = m_unseen.back(), m_unseen.pop();
        }
        if (hides == hidden) continue;
        if (hides) m_unseen.push(one->id);
        show(world, *one, !hides);
    }
}

Transform Leader::follow(f32 dt) {
    FrayMember* const who = member();
    if (!who) return camera.pose().transform();
    m_glide = max(m_glide - dt * 2.2f, 0.0f);
    Vec3 feet = who->fighter ? who->fighter->person.shownFeet() : who->creature->shownFeet();
    if (m_glide > 0.0f) feet = nt::lerp(feet, m_from, smoothstep(0.0f, 1.0f, m_glide));
    stand(1.0f - exp(-5.0f * dt));
    const ecs::Entity ignore = m_mount ? m_mount->animal()->entity : who->entity();
    const Array<ecs::Entity> others = passing();
    m_engine->seeThrough(feet + Vec3{0, 0.6f * who->tall() + (m_mount ? 0.4f : 0.0f), 0}, seesThrough);
    camera.update(dt, feet, [&](Vec3 from, Vec3 to, f32 radius) { return m_engine->cameraBlocked(from, to, radius, ignore, others.span()); });
    shake.update(dt);
    // A blow that the one who is led lands or takes is felt: the camera goes along with it and comes back
    for (const Strike& strike : m_fray->landed()) {
        if (strike.by == m_led && strike.spell < 0) shake.add(strike.heavy ? 0.3f : 0.18f), m_kickSpeed += strike.push * (strike.heavy ? 4.5f : 2.6f);
        else if (strike.to == m_led) m_kickSpeed += strike.push * (strike.heavy ? 5.5f : 3.0f);
    }
    m_kickSpeed += (m_kick * -170.0f - m_kickSpeed * 20.0f) * dt;
    m_kick += m_kickSpeed * dt;
    Transform seen = shake.apply(camera.pose()).transform();
    seen.translation += m_kick * (kick * shake.scale);
    // Shaken or pushed by a blow, it still stays out of the wall or the ceiling that it stands at: nobody looks through them
    if (const Vec3 still = camera.pose().position; lengthSquared(seen.translation - still) > 1e-8f) seen.translation = nt::lerp(still, seen.translation, saturate(m_engine->cameraBlocked(still, seen.translation, 0.9f * camera.radius, ignore, others.span())));
    clearView(seen.translation);
    return seen;
}

} // namespace nt::characters
