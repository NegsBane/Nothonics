#include <Nothonics/Core/Profiler.h>

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Runtime/Engine.h>

namespace nt::runtime {

namespace {
constexpr f32 kGravity = 9.80665f;
constexpr f32 kOwnerSeconds = 0.12f;
} // namespace

u32 Shots::fire(const ShotDesc& desc) {
    Flying shot;
    shot.desc = desc;
    shot.at = shot.before = desc.from;
    shot.velocity = desc.velocity;
    shot.number = m_next++;
    f32 surface;
    shot.wet = m_engine.forceFields().fluidAt(desc.from, surface) && desc.from.y < surface && !m_engine.forceFields().dryAt(desc.from);
    if (desc.mesh != render::kInvalidMesh) {
        shot.shown = m_engine.world().create(LocalTransform{Transform{desc.from, {}, Vec3{desc.shown}}}, MeshRenderer{desc.mesh, desc.material});
    }
    m_shots.push(shot);
    return shot.number;
}

void Shots::clear() {
    for (const Flying& shot : m_shots) {
        if (!shot.shown.isNull() && m_engine.world().alive(shot.shown)) m_engine.world().destroy(shot.shown);
    }
    m_shots.clear();
}

void Shots::shiftOrigin(Vec3 offset) {
    for (Flying& shot : m_shots) shot.at -= offset, shot.before -= offset;
}

void Shots::show(f32 alpha) {
    for (const Flying& shot : m_shots) {
        if (shot.shown.isNull() || !m_engine.world().alive(shot.shown)) continue;
        m_engine.world().getMut<LocalTransform>(shot.shown)->value.translation = lerp(shot.before, shot.at, alpha);
    }
}

void Shots::step(f32 dt) {
    NT_PROFILE_ZONE("shots");
    ecs::World& world = m_engine.world();
    for (u32 i = 0; i < m_shots.size(); ++i) {
        // (What it hits may fire another one.)
        Flying shot = m_shots[i];
        shot.before = shot.at;
        shot.over = !advance(shot, dt);
        if (shot.over && !shot.shown.isNull() && world.alive(shot.shown)) world.destroy(shot.shown);
        m_shots[i] = shot;
        if (shot.over) world.send(ShotEvent{.kind = ShotEvent::Kind::Over, .owner = shot.desc.owner, .at = shot.at, .way = shot.velocity, .shot = shot.number, .type = shot.desc.kind});
    }
    for (u32 i = m_shots.size(); i-- > 0;) {
        if (m_shots[i].over) m_shots.removeAt(i);
    }
}

bool Shots::advance(Flying& shot, f32 dt) {
    ecs::World& world = m_engine.world();
    physics::World& physics = m_engine.physics();
    physics::ForceFields& fields = m_engine.forceFields();
    const auto tell = [&](ShotEvent::Kind kind, Entity entity, Vec3 at, Vec3 normal, u32 parts) {
        world.send(ShotEvent{.kind = kind, .entity = entity, .owner = shot.desc.owner, .at = at, .way = shot.velocity, .normal = normal, .parts = parts, .shot = shot.number, .type = shot.desc.kind});
    };
    shot.age += dt;
    if (shot.age > shot.desc.seconds) return false;
    shot.velocity += physics.gravity() * dt;
    const f32 slower = shot.wet ? 0.35f : shot.desc.drag; // per meter
    shot.velocity *= 1.0f / (1.0f + slower * length(shot.velocity) * dt);
    if (shot.wet && length(shot.velocity) < 3.0f && shot.age > 1.0f) return false; // it goes down unseen

    f32 left = dt;
    for (u32 turn = 0; turn < 6 && left > 1e-5f; ++turn) {
        const Vec3 way = shot.velocity * left;
        const f32 far = length(way);
        if (far < 1e-5f) return true;
        const Vec3 direction = way / far;
        const Vec3 to = shot.at + way;

        // The first body
        physics::QueryFilter filter;
        if (shot.age < kOwnerSeconds && !shot.desc.owner.isNull()) filter.ignore = m_engine.bodyOf(shot.desc.owner);
        if (const physics::Destructible* own = shot.age < kOwnerSeconds && world.alive(shot.desc.owner) ? m_engine.destructibleOf(shot.desc.owner) : nullptr; own && own->groupCount() > 0) filter.ignore = own->group(0).body;
        const f32 skipped = min(shot.inside, far);
        physics::RayHit hit;
        const bool strikes = far > skipped && physics.raycast(shot.at + direction * skipped, direction, far - skipped, hit, filter);
        f32 first = strikes ? (skipped + hit.distance) / far : 2.0f;

        // Cloth on the way there
        Entity cloth;
        ecs::Query soft = world.query(ecs::QueryDesc().read<SoftBody>());
        soft.each<const SoftBody>([&](Entity entity, const SoftBody& body) {
            if (!body.tears || !body.body || !body.visible) return;
            const f32 part = body.body->crossing(shot.at, to);
            if (part <= 1.0f && part < first) first = part, cloth = entity;
        });
        // The water
        f32 surfaceNow, surfaceThen;
        bool splashes = false;
        if (!shot.wet && shot.velocity.y < 0.0f && fields.fluidAt(shot.at, surfaceNow) && fields.fluidAt(to, surfaceThen) && !fields.dryAt(to)) {
            const f32 above = shot.at.y - surfaceNow, below = surfaceThen - to.y;
            if (below > 0.0f) {
                const f32 part = above <= 0.0f ? 0.0f : above / (above + below);
                if (part < first) first = part, splashes = true;
            }
        }
        if (first > 1.0f) {
            shot.at = to;
            shot.inside = max(shot.inside - far, 0.0f);
            return true;
        }
        const Vec3 at = shot.at + way * first;
        left *= 1.0f - first;
        shot.inside = max(shot.inside - far * first, 0.0f);
        if (splashes) {
            shot.at = at + Vec3{0, 0.01f, 0};
            const f32 speed = length(shot.velocity);
            if (-shot.velocity.y < 0.12f * speed && speed > 25.0f) {
                tell(ShotEvent::Kind::Skipped, {}, at, {0, 1, 0}, 0);
                shot.velocity = Vec3{shot.velocity.x * 0.72f, -shot.velocity.y * 0.55f + 0.6f, shot.velocity.z * 0.72f};
                continue;
            }
            tell(ShotEvent::Kind::Splash, {}, at, {0, 1, 0}, 0);
            shot.wet = true;
            shot.at = at - Vec3{0, 0.01f, 0};
            shot.velocity *= 0.6f;
            continue;
        }
        if (!cloth.isNull()) {
            const u32 torn = world.get<SoftBody>(cloth)->body->tear(at, shot.desc.tears);
            tell(ShotEvent::Kind::Tore, cloth, at, -direction, torn);
            shot.velocity *= 0.97f;
            shot.at = at + direction * 0.02f;
            continue;
        }
        const Entity struck = m_engine.entityOf(hit.body);
        const Vec3 impulse = shot.desc.impulse > 0.0f ? direction * shot.desc.impulse : shot.velocity * shot.desc.mass;
        physics::Destructible* const parts = struck.isNull() ? nullptr : m_engine.destructibleOf(struck);
        shot.at = at;
        if (!parts) {
            if (physics.body(hit.body).type == physics::BodyType::Dynamic) physics.applyImpulseAt(hit.body, impulse, at);
            tell(ShotEvent::Kind::Struck, struck, at, hit.normal, 0);
            return false;
        }
        // A push on what stays; what is hit bursts out of the hole
        const u32 before = parts->groupCount();
        physics.applyImpulseAt(hit.body, impulse, at);
        const bool debris = parts->groupCount() > 0 && !(hit.body == parts->group(0).body);
        parts->strike({.point = at + direction * 0.1f, .impulse = impulse, .radius = shot.desc.reach, .pieces = debris ? 0u : shot.desc.pieces, .scatter = 0.6f, .maxSpeed = 2.0f});
        for (u32 g = before; g < parts->groupCount(); ++g) {
            const physics::BodyId id = parts->group(g).body;
            const physics::Body& loose = physics.body(id);
            if (loose.mass() > 600.0f || distance(loose.centerOfMass(), at) > 4.0f) continue; // a mast that comes down by itself
            // Out of the gap that it sat in, so that its neighbors do not hold it
            const physics::DestructibleData::Piece& piece = parts->data().pieces()[parts->group(g).pieces[0]];
            const Vec3 size = piece.bounds.max - piece.bounds.min;
            const Vec3 aside{m_random.nextFloat() - 0.5f, m_random.nextFloat() * 0.8f, m_random.nextFloat() - 0.5f};
            physics.setPosition(id, loose.position + hit.normal * (1.1f * min(size.x, min(size.y, size.z))));
            physics.setVelocity(id, loose.velocity + (hit.normal + aside) * (shot.desc.bursts * (0.5f + 0.5f * m_random.nextFloat())));
            physics.setAngularVelocity(id, loose.angularVelocity + (aside - Vec3{0, 0.4f, 0}) * 6.0f);
        }
        tell(ShotEvent::Kind::Struck, struck, at, hit.normal, parts->groupCount() - before);
        shot.velocity *= debris ? 0.8f : shot.desc.passes;
        if (length(shot.velocity) < shot.desc.leastSpeed) return false;
        shot.inside = 0.8f;
    }
    return true;
}

bool Shots::landsAt(Vec3 from, Vec3 velocity, f32 drag, f32 height, Vec3& at, f32& seconds) {
    constexpr f32 kStep = 1.0f / 60.0f;
    at = from;
    for (seconds = 0.0f; seconds < 20.0f; seconds += kStep) {
        velocity.y -= kGravity * kStep;
        velocity *= 1.0f / (1.0f + drag * length(velocity) * kStep);
        const Vec3 next = at + velocity * kStep;
        if (next.y < height && velocity.y < 0.0f) {
            const f32 part = at.y > height ? (at.y - height) / max(at.y - next.y, 1e-6f) : 0.0f;
            at = lerp(at, next, part);
            seconds += part * kStep;
            return true;
        }
        at = next;
    }
    return false;
}

bool Shots::aimAt(Vec3 from, Vec3 to, f32 speed, Vec3& direction) {
    const Vec3 way = to - from;
    const f32 across = length(Vec2{way.x, way.z}), s2 = speed * speed;
    if (across < 1e-3f) return false;
    const f32 root = s2 * s2 - kGravity * (kGravity * across * across + 2.0f * way.y * s2);
    if (root < 0.0f) return false;
    const f32 slope = (s2 - sqrt(root)) / (kGravity * across);
    direction = normalize(Vec3{way.x / across, slope, way.z / across});
    return true;
}

} // namespace nt::runtime
