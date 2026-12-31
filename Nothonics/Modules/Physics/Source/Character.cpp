#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Physics/Character.h>

#include "Solver.h"

namespace nt::physics {

namespace {
bool isIn(const Array<BodyId>& list, BodyId id) {
    for (const BodyId other : list) {
        if (other == id) return true;
    }
    return false;
}
} // namespace

CharacterController::CharacterController(World& world, const CharacterDesc& desc)
    : m_world(world), m_desc(desc), m_position(desc.position), m_walkableY(cos(desc.maxSlope)) {
    BodyDesc body;
    body.type = BodyType::Kinematic;
    body.shape = capsule();
    body.position = desc.position;
    body.filter = desc.filter;
    body.filter.mask &= ~desc.kickLayers;
    m_body = world.createBody(body);
    m_filter.layers = body.filter.mask;
    m_filter.ignore = m_body;
    m_filter.ignoreGroup = desc.filter.group;
    findGround(2.0f * desc.skin);
}

CharacterController::~CharacterController() {
    if (m_world.alive(m_body)) m_world.destroyBody(m_body);
}

bool CharacterController::cast(Vec3 from, Vec3 displacement, ShapeHit& hit) const {
    return lengthSquared(displacement) > 0.0f && m_world.shapeCast(capsule(), Pose{from, {}}, displacement, hit, m_filter);
}

void CharacterController::push(const ShapeHit& hit, Vec3 displacement, f32 dt) {
    const Body& body = m_world.body(hit.body);
    if (body.type != BodyType::Dynamic || dt <= 0.0f || hit.normal.y > 0.7f) return; // not what it stands on
    // Bring the body up to the character's speed, as far as its strength allows.
    const f32 wanted = -dot(displacement, hit.normal) / dt, current = -dot(body.velocityAt(hit.position), hit.normal);
    if (wanted <= current) return;
    const f32 impulse = min((wanted - current) * body.mass(), m_desc.pushForce * dt);
    m_world.applyImpulseAt(hit.body, hit.normal * -impulse, hit.position);
}

void CharacterController::kick(Vec3 displacement, f32 dt) {
    const Vec3 way{displacement.x, 0, displacement.z};
    const f32 speed = length(way) / dt;
    if (m_desc.kickLayers == 0 || speed < 0.05f) return;
    QueryFilter filter;
    filter.layers = m_desc.kickLayers;
    filter.statics = filter.kinematics = false;
    filter.ignore = m_body;
    m_world.overlap(capsule(), Pose{m_position, {}}, [&](const OverlapHit& hit) {
        const Body& body = m_world.body(hit.body);
        // To the side that it is on, and ahead: nothing is kicked by who walks away from it.
        Vec3 away = body.centerOfMass() - m_position;
        away.y = 0.0f;
        const f32 far = length(away);
        const Vec3 ahead = way / (speed * dt);
        if (dot(away, ahead) < -0.1f * far) return;
        away = far > 1e-3f ? normalize(away / far + ahead) : ahead;
        const f32 missing = 1.1f * speed - dot(body.velocity, away);
        if (missing <= 0.0f) return;
        const Vec3 impulse = (away + Vec3{0, 0.25f, 0}) * min(missing * body.mass(), m_desc.pushForce * dt);
        m_world.applyImpulse(hit.body, impulse);
        m_world.applyAngularImpulse(hit.body, cross(Vec3{0, 0.05f, 0}, impulse)); // it rolls over
    }, filter);
}

Vec3 CharacterController::slide(Vec3 from, Vec3 displacement, f32 dt, bool pushing, bool& blockedBySteep) {
    Vec3 position = from, rest = displacement;
    Vec3 planes[4];
    u32 planeCount = 0;
    blockedBySteep = false;
    for (u32 iteration = 0; iteration < 5; ++iteration) {
        const f32 distance = length(rest);
        if (distance < 1e-5f) break;
        ShapeHit hit;
        // Look a little farther, to keep the skin distance from what is just ahead.
        const Vec3 direction = rest / distance;
        const Vec3 reach = direction * (distance + 2.0f * m_desc.skin);
        if (!cast(position, reach, hit)) {
            position += rest;
            break;
        }
        const f32 closing = max(-dot(direction, hit.normal), 0.05f);
        const f32 travel = clamp(hit.fraction * (distance + 2.0f * m_desc.skin) - m_desc.skin / closing, 0.0f, distance);
        position += direction * travel;
        if (travel >= distance) break;
        rest = direction * (distance - travel);
        if (pushing) push(hit, displacement, dt);
        Vec3 normal = hit.normal;
        if (!walkable(normal)) {
            blockedBySteep = true;
            // Too steep to climb: a wall, unless falling along it.
            if (normal.y > 0.0f && displacement.y >= 0.0f && m_grounded) normal = normalize(Vec3{normal.x, 0, normal.z});
        }
        if (planeCount < 4) planes[planeCount++] = normal;
        // Remove the part of the movement into any of the planes met so far.
        for (u32 i = 0; i < planeCount; ++i) {
            const f32 into = dot(rest, planes[i]);
            if (into >= 0.0f) continue;
            rest -= planes[i] * into;
            for (u32 j = 0; j < planeCount; ++j) {
                if (j == i || dot(rest, planes[j]) >= -1e-6f) continue;
                // In a corner: only along the crease of both planes.
                const Vec3 crease = normalize(cross(planes[i], planes[j]));
                rest = crease * dot(rest, crease);
                for (u32 k = 0; k < planeCount; ++k) {
                    if (k != i && k != j && dot(rest, planes[k]) < -1e-6f) return position;
                }
            }
        }
        if (dot(rest, displacement) <= 0.0f) break; // never turn back
    }
    return position;
}

// Forgets what it is no longer inside of, and gets out of it to the side where there is room.
void CharacterController::leaveThrough(f32 dt) {
    if (m_through.empty()) return;
    Array<BodyId> still;
    QueryFilter filter = m_filter;
    filter.ignoreAlso = {};
    m_world.overlap(capsule(), Pose{m_position, {}}, [&](const OverlapHit& hit) {
        if (hit.depth > 0.0f && isIn(m_through, hit.body) && !isIn(still, hit.body)) still.push(hit.body);
    }, filter);
    m_through = nt::move(still);
    m_filter.ignoreAlso = m_through.span();
    Vec3 out = m_position;
    for (u32 iteration = 0; !m_through.empty() && iteration < 8; ++iteration) {
        Vec3 correction{};
        f32 deepest = 1e-4f;
        m_world.overlap(capsule(), Pose{out, {}}, [&](const OverlapHit& hit) {
            if (hit.depth <= deepest) return;
            deepest = hit.depth;
            correction = hit.normal * (deepest + 0.25f * m_desc.skin);
        }, filter);
        if (correction == Vec3{}) {
            const Vec3 way = out - m_position;
            const f32 far = length(way), most = 3.0f * dt;
            bool unused;
            if (abs(way.y) < 0.1f && far > 0.0f) m_position = slide(m_position, far > most ? way * (most / far) : way, dt, false, unused);
            return;
        }
        out += correction;
    }
}

void CharacterController::resolveOverlaps(f32 dt) {
    leaveThrough(dt);
    m_crushed = !m_through.empty();
    constexpr f32 kReach = 0.25f; // moving things this near may arrive during the step
    const f32 least = 0.25f * m_desc.skin; // what touches it exactly would stop every movement, along it too
    const Vec3 start = m_position;
    for (u32 attempt = 0; attempt < 4; ++attempt) {
        m_position = start;
        Array<BodyId> movers;
        for (u32 iteration = 0;; ++iteration) {
            Vec3 correction{};
            f32 deepest = 1e-4f;
            m_world.overlap(capsule(), Pose{m_position, {}}, [&](const OverlapHit& hit) {
                f32 depth = hit.depth;
                // Where platforms will be after the step.
                const Body& body = m_world.body(hit.body);
                if (body.type == BodyType::Kinematic) {
                    if (!(m_grounded && hit.body == m_groundBody)) depth += dot(body.velocityAt(hit.position) - m_groundVelocity, hit.normal) * dt; // compared with the ground: a ship and what stands on it
                    if (depth > 1e-4f && !isIn(movers, hit.body)) movers.push(hit.body);
                }
                depth += least;
                if (depth <= deepest) return;
                deepest = depth;
                correction = hit.normal * depth;
            }, m_filter, kReach);
            if (correction == Vec3{}) return;
            if (iteration == 8) {
                if (movers.empty() || deepest - least <= 0.1f * m_desc.radius) return;
                break;
            }
            m_position += correction;
        }
        // Between something that moves and something that does not give way.
        m_crushed = true;
        for (const BodyId id : movers) m_through.push(id);
        m_filter.ignoreAlso = m_through.span();
    }
}

bool CharacterController::feelGround(f32 dt) {
    m_groundTurn = 0.0f;
    const f32 lastSpeed = m_groundVelocity.y;
    m_groundVelocity = {};
    if (!m_grounded || dt <= 0.0f || !m_world.alive(m_groundBody)) return true;
    const Body& ground = m_world.body(m_groundBody);
    if (ground.type == BodyType::Static) return true;
    // With the ground to where the step will take it.
    const Vec3 feet = m_position - Vec3{0, m_desc.halfHeight + m_desc.radius, 0}, center = ground.centerOfMass();
    const Pose before{center, ground.rotation}, after{center + ground.velocity * dt, rotated(ground.rotation, ground.angularVelocity * dt)};
    m_groundVelocity = (after.toWorld(before.toLocal(feet)) - feet) / dt;
    m_groundTurn = ground.angularVelocity.y * dt;
    if (ground.type == BodyType::Dynamic && m_desc.mass > 0.0f) {
        // A small thing underfoot tips over and slips away, but neither carries nor throws somebody who is much heavier:
        // what counts is its mass as it is felt at the feet.
        const Vec3 arm = feet - center, lever = conjugate(ground.rotation).rotate(cross(arm, Vec3{0, 1, 0}));
        const f32 felt = 1.0f / (ground.inverseMass + dot(lever, ground.inverseInertia * lever));
        const f32 carried = min(ground.mass() / m_desc.mass, 1.0f), thrown = min(felt / m_desc.mass, 1.0f);
        m_groundVelocity.x *= carried, m_groundVelocity.z *= carried;
        if (m_groundVelocity.y > 0.0f) m_groundVelocity.y *= thrown;
        m_groundTurn *= carried;
        // Nor does it get all the weight at once, which would hurl it away
        m_world.applyForceAt(m_groundBody, m_world.gravity() * min(m_desc.mass, 4.0f * felt), feet);
    }
    // Nothing pulls it down faster than gravity.
    const f32 falling = min(lastSpeed, 0.0f) + m_world.gravity().y * dt;
    if (ground.type != BodyType::Kinematic || m_groundVelocity.y >= falling - 0.5f) return true;
    m_groundVelocity.y = m_verticalSpeed = falling;
    return false;
}

// The world has yet to make its step: only when everything else is done, go where the ground will be by then.
void CharacterController::ride(f32 dt) {
    if (m_groundVelocity == Vec3{}) return;
    const QueryFilter filter = m_filter;
    // What moves along with the platform is not in the way.
    m_filter.kinematics = false;
    if (m_groundBody.valid()) m_filter.ignore = m_groundBody;
    bool unused;
    m_position = slide(m_position, m_groundVelocity * dt, dt, false, unused);
    m_filter = filter;
}

void CharacterController::findGround(f32 distance) {
    m_grounded = false;
    m_groundBody = BodyId{};
    m_groundNormal = Vec3{0, 1, 0};
    ShapeHit hit;
    const f32 reach = distance + m_desc.skin;
    if (!cast(m_position, Vec3{0, -reach, 0}, hit)) return;
    Vec3 normal = hit.normal;
    if (!walkable(normal)) {
        // On an edge the capsule's normal tilts although the surface is level: ask the surface itself.
        RayHit below;
        const Vec3 start = hit.position + Vec3{0, 0.05f, 0} - Vec3{normal.x, 0, normal.z} * 0.02f;
        if (!m_world.raycast(start, Vec3{0, -1, 0}, 0.2f, below, m_filter) || below.distance < 1e-4f || !walkable(below.normal)) return; // (0: it begins inside of a wall that leans)
        normal = below.normal;
    }
    m_grounded = true;
    m_groundNormal = normal;
    m_groundBody = hit.body;
    m_position.y -= max(hit.fraction * reach - m_desc.skin / max(hit.normal.y, 0.3f), 0.0f);
}

void CharacterController::move(Vec3 displacement, f32 dt) {
    const Vec3 start = m_position;
    const bool wasGrounded = m_grounded;
    const bool rising = displacement.y > 1e-5f;
    const bool falls = !feelGround(dt);
    const BodyId carrier = m_groundBody;
    resolveOverlaps(dt);
    const Vec3 vertical{0, displacement.y, 0};
    Vec3 horizontal = displacement - vertical;
    if (wasGrounded && !rising && !falls) {
        // Along the slope, at the full horizontal speed.
        const f32 rise = -dot(horizontal, m_groundNormal) / m_groundNormal.y;
        const Vec3 along = horizontal + Vec3{0, rise, 0};
        bool steep;
        const Vec3 direct = slide(m_position, along, dt, false, steep);
        if (steep && m_desc.stepHeight > 0.0f) {
            // Something is in the way: try over it, by moving up, ahead and down again.
            ShapeHit hit;
            f32 up = m_desc.stepHeight;
            if (cast(m_position, Vec3{0, up + m_desc.skin, 0}, hit)) up = max(hit.fraction * (up + m_desc.skin) - m_desc.skin, 0.0f);
            bool unused;
            const Vec3 raised = m_position + Vec3{0, up, 0};
            // Far enough to stand on the step at least with the bottom of the capsule.
            const f32 length2 = length(horizontal);
            const Vec3 ahead = length2 > 0.0f ? horizontal * (max(length2, 0.0f) / length2) : Vec3{};
            const Vec3 over = slide(raised, ahead, dt, false, unused);
            const f32 down = up + m_desc.skin;
            const f32 progressOver = dot(over - m_position, horizontal), progressDirect = dot(direct - m_position, horizontal);
            if (progressOver > progressDirect + 1e-6f && cast(over, Vec3{0, -down, 0}, hit)) {
                RayHit surface;
                const Vec3 above = hit.position + Vec3{0, 0.05f, 0} - Vec3{hit.normal.x, 0, hit.normal.z} * 0.02f;
                const bool level = walkable(hit.normal) || (m_world.raycast(above, Vec3{0, -1, 0}, 0.2f, surface, m_filter) && surface.distance > 1e-4f && walkable(surface.normal)); // not inside of a wall that leans, as a rail does when the ship rolls: that is no step
                if (level) {
                    m_position = over - Vec3{0, max(hit.fraction * down - m_desc.skin, 0.0f), 0};
                    horizontal = Vec3{};
                }
            }
        }
        if (horizontal != Vec3{} || !steep) m_position = slide(m_position, along, dt, true, steep);
        findGround(m_desc.stepHeight); // follow the ground down
        if (!m_grounded) {
            bool unused;
            m_position = slide(m_position, vertical, dt, false, unused);
            findGround(m_desc.skin);
        }
    } else {
        bool steep;
        if (rising || falls) m_grounded = false;
        m_position = slide(m_position, falls ? displacement + Vec3{0, m_verticalSpeed * dt, 0} : displacement, dt, true, steep);
        if (rising) {
            m_grounded = false;
            m_groundBody = BodyId{};
        } else {
            findGround(m_desc.skin);
        }
    }
    if (wasGrounded && !falls && dt > 0.0f && m_world.alive(carrier)) {
        const BodyId ground = m_groundBody;
        m_groundBody = carrier;
        // Loose ground is followed up and down as it goes.
        const f32 climb = m_groundVelocity.y;
        if (m_world.body(carrier).type == BodyType::Dynamic) m_groundVelocity.y = 0.0f;
        ride(dt);
        m_groundVelocity.y = climb;
        m_groundBody = ground;
    }
    if (dt > 0.0f) {
        kick(displacement, dt);
        m_velocity = (m_position - start) / dt;
        m_world.setPosition(m_body, start);
        m_world.moveKinematic(m_body, Pose{m_position, {}}, dt);
    }
}

void CharacterController::moveWithGravity(Vec3 horizontalVelocity, f32 dt) {
    const f32 gravity = m_world.gravity().y;
    if (m_grounded && m_verticalSpeed <= 0.0f) m_verticalSpeed = 0.0f;
    const f32 fall = m_verticalSpeed * dt + 0.5f * gravity * dt * dt;
    m_verticalSpeed += gravity * dt;
    const Vec3 before = m_position;
    const bool wasGrounded = m_grounded;
    if (wasGrounded) m_inherited = {};
    move((Vec3{horizontalVelocity.x, 0, horizontalVelocity.z} + m_inherited) * dt + Vec3{0, fall, 0}, dt);
    if (m_grounded) {
        m_verticalSpeed = max(m_verticalSpeed, 0.0f);
        m_inherited = {};
    } else if (wasGrounded && m_desc.keepsMomentum) {
        m_inherited = Vec3{m_groundVelocity.x, 0, m_groundVelocity.z};
        m_verticalSpeed += max(m_groundVelocity.y, 0.0f);
    } else if (m_inherited != Vec3{} && dot(m_position - before, m_inherited) < 0.3f * lengthSquared(m_inherited) * dt) {
        m_inherited = {}; // a wall
    }
    const f32 climbed = m_position.y - before.y - (wasGrounded ? m_groundVelocity.y * dt : 0.0f);
    // Hit the ceiling.
    if (fall > 0.0f && climbed < 0.5f * fall) m_verticalSpeed = min(m_verticalSpeed, 0.0f);
}

void CharacterController::swim(Vec3 velocity, f32 dt, f32 response) {
    m_verticalSpeed += (velocity.y - m_verticalSpeed) * (1.0f - exp(-response * dt)); // who falls in goes under first
    m_inherited = {};
    m_grounded = false;
    move(Vec3{velocity.x, m_verticalSpeed, velocity.z} * dt, dt);
}

void CharacterController::jump(f32 speed) {
    if (!m_grounded) return;
    m_verticalSpeed = speed;
}

void CharacterController::teleport(Vec3 position) {
    m_position = position;
    m_velocity = {};
    m_verticalSpeed = 0.0f;
    m_inherited = m_groundVelocity = {};
    m_world.setPosition(m_body, position);
    m_world.setVelocity(m_body, {});
    findGround(2.0f * m_desc.skin);
}

bool CharacterController::setHalfHeight(f32 halfHeight) {
    const f32 change = halfHeight - m_desc.halfHeight;
    if (change > 0.0f) {
        ShapeHit hit;
        if (cast(m_position, Vec3{0, 2.0f * change + m_desc.skin, 0}, hit)) return false;
    }
    m_desc.halfHeight = halfHeight;
    m_position.y += change;
    m_world.setShape(m_body, capsule());
    m_world.setPosition(m_body, m_position);
    return true;
}

} // namespace nt::physics
