#include "NavigationSync.h"

#include <Nothonics/Core/Profiler.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::runtime {

using ecs::QueryDesc;
using navigation::Agent;
using navigation::AgentId;
using navigation::AgentState;
using navigation::NavObstacle;

namespace {

u64 keyOf(AgentId id) { return static_cast<u64>(id.generation) << 32 | id.index; }
f32 yawOf(Quat q) {
    const Vec3 x = q.rotate({1, 0, 0});
    return atan2(-x.z, x.x);
}
bool near(Vec3 a, Vec3 b, f32 distance) { return lengthSquared(a - b) <= distance * distance; }

NavObstacle obstacleOf(const NavBlocker& b, const Transform& at) {
    const Vec3 center = at.transformPoint(b.center);
    const Vec3 scale{abs(at.scale.x), abs(at.scale.y), abs(at.scale.z)};
    NavObstacle result;
    if (b.radius > 0.0f) {
        const f32 half = b.halfExtents.y * scale.y;
        result = NavObstacle::makeCylinder(center - Vec3{0, half, 0}, b.radius * max(scale.x, scale.z), half * 2.0f);
    } else {
        // The upright box around one that is tilted, turned as that is.
        const f32 yaw = yawOf(at.rotation);
        const Quat tilt = Quat::fromAxisAngle({0, 1, 0}, -yaw) * at.rotation;
        const Vec3 x = tilt.rotate({b.halfExtents.x * scale.x, 0, 0}), y = tilt.rotate({0, b.halfExtents.y * scale.y, 0}), z = tilt.rotate({0, 0, b.halfExtents.z * scale.z});
        result = NavObstacle::makeBox(center, {abs(x.x) + abs(y.x) + abs(z.x), abs(x.y) + abs(y.y) + abs(z.y), abs(x.z) + abs(y.z) + abs(z.z)}, yaw);
    }
    result.area = b.area;
    return result;
}

} // namespace

NavigationSync::NavigationSync(ecs::World& world, navigation::NavWorld& ground, navigation::Crowd& crowd, const PhysicsSync& bodies)
    : m_world(world), m_ground(ground), m_crowd(crowd), m_bodies(bodies) {
    m_allSurfaces = world.query(QueryDesc().read<NavSurface>().read<LocalTransform>());
    m_allBlockers = world.query(QueryDesc().read<NavBlocker>().read<LocalTransform>());
    m_allConnectors = world.query(QueryDesc().read<NavConnector>().read<LocalTransform>());
    m_allAgents = world.query(QueryDesc().read<NavAgent>().read<LocalTransform>());
}

AgentId NavigationSync::agentOf(Entity entity) const {
    const AgentRecord* record = m_agents.find(entity);
    return record ? record->agent : AgentId{};
}
Handle NavigationSync::linkOf(Entity entity) const {
    const ConnectorRecord* record = m_connectors.find(entity);
    return record ? record->link : Handle{};
}
Entity NavigationSync::entityOf(AgentId agent) const {
    const Entity* found = m_entityOf.find(keyOf(agent));
    return found ? *found : Entity::null();
}

// --- The ground -------------------------------------------------------------------------------------------------------

void NavigationSync::syncGround() {
    m_allSurfaces.each<const NavSurface>([&](Entity entity, const NavSurface& surface) {
        SurfaceRecord& record = m_surfaces.at(entity);
        const u32 tick = m_world.changedTick(entity, ecs::componentId<NavSurface>());
        const Vec3 position = currentWorldTransform(m_world, entity).translation;
        if (record.tick == tick && record.position == position) return;
        if (record.mesh.valid()) m_ground.remove(record.mesh);
        record.mesh = surface.mesh ? m_ground.add(*surface.mesh, position) : Handle{};
        record.tick = tick;
        record.position = position;
    });
    m_surfaces.sweep<NavSurface, LocalTransform>(m_world, m_allSurfaces, [&](SurfaceRecord& record) {
        if (record.mesh.valid()) m_ground.remove(record.mesh);
    });
    m_allBlockers.each<const NavBlocker>([&](Entity entity, const NavBlocker& blocker) {
        BlockerRecord& record = m_blockers.at(entity);
        const u32 tick = m_world.changedTick(entity, ecs::componentId<NavBlocker>());
        const Transform at = currentWorldTransform(m_world, entity);
        // Bodies tremble, and cutting the ground costs time.
        const bool same = record.tick == tick && near(at.translation, record.at.translation, blocker.tolerance) && abs(dot(at.rotation, record.at.rotation)) > 0.9995f && at.scale == record.at.scale;
        if (same) return;
        record.tick = tick;
        record.at = at;
        if (!blocker.enabled) {
            if (record.obstacle.valid()) m_ground.removeObstacle(record.obstacle);
            record.obstacle = {};
        } else if (record.obstacle.valid()) {
            m_ground.setObstacle(record.obstacle, obstacleOf(blocker, at));
        } else {
            record.obstacle = m_ground.addObstacle(obstacleOf(blocker, at));
        }
    });
    m_blockers.sweep<NavBlocker, LocalTransform>(m_world, m_allBlockers, [&](BlockerRecord& record) {
        if (record.obstacle.valid()) m_ground.removeObstacle(record.obstacle);
    });
    m_allConnectors.each<const NavConnector>([&](Entity entity, const NavConnector& connector) {
        ConnectorRecord& record = m_connectors.at(entity);
        const u32 tick = m_world.changedTick(entity, ecs::componentId<NavConnector>());
        const Transform at = currentWorldTransform(m_world, entity);
        const Vec3 from = at.translation;
        const Vec3 to = connector.target.isNull() || !m_world.alive(connector.target) ? at.transformPoint(connector.to) : currentWorldTransform(m_world, connector.target).transformPoint(connector.to);
        // Opening a door is no change of the ground.
        const navigation::NavLink* before = m_ground.link(record.link);
        const bool same = before && near(from, record.from, 0.05f) && near(to, record.to, 0.05f) &&
                          (record.tick == tick || (before->radius == connector.radius && before->area == connector.area && before->twoWay == connector.twoWay));
        if (!same) {
            if (before) m_ground.removeLink(record.link);
            navigation::NavLink link;
            link.from = from;
            link.to = to;
            link.radius = connector.radius;
            link.area = connector.area;
            link.twoWay = connector.twoWay;
            record.link = m_ground.addLink(link);
            record.from = from;
            record.to = to;
            record.enabled = true;
        }
        record.tick = tick;
        if (record.enabled != connector.enabled) m_ground.setLinkEnabled(record.link, connector.enabled);
        record.enabled = connector.enabled;
    });
    m_connectors.sweep<NavConnector, LocalTransform>(m_world, m_allConnectors, [&](ConnectorRecord& record) { m_ground.removeLink(record.link); });
}

// --- Agents -----------------------------------------------------------------------------------------------------------

f32 NavigationSync::liftOf(const AgentRecord& record, const NavAgent& component) const {
    const Character* character = m_world.get<Character>(record.entity);
    return character ? character->desc.halfHeight + character->desc.radius + component.lift : component.lift;
}

void NavigationSync::setLocal(Entity entity, const Transform& world) {
    const Entity parent = ecs::parentOf(m_world, entity);
    const Transform local = parent.isNull() ? world : inverse(currentWorldTransform(m_world, parent)) * world;
    Transform& value = m_world.getMut<LocalTransform>(entity)->value;
    value.translation = local.translation;
    value.rotation = local.rotation;
}

void NavigationSync::syncAgents() {
    m_allAgents.each<const NavAgent>([&](Entity entity, const NavAgent& component) {
        AgentRecord& record = m_agents.at(entity);
        record.own = !m_world.has<Character>(entity) && !m_bodies.bodyOf(entity).valid() && !m_world.has<RigidBody>(entity);
        if (record.agent.valid()) {
            navigation::AgentDesc* desc = m_crowd.desc(record.agent);
            *desc = component.agent;
            return;
        }
        const Transform at = currentWorldTransform(m_world, entity);
        navigation::AgentDesc desc = component.agent;
        desc.position = at.translation - Vec3{0, liftOf(record, component), 0};
        record.agent = m_crowd.add(desc);
        record.previous = record.current = at;
        record.written = m_world.get<LocalTransform>(entity)->value.translation;
        m_entityOf.set(keyOf(record.agent), entity);
    });
    m_agents.sweep<NavAgent, LocalTransform>(m_world, m_allAgents, [&](AgentRecord& record) {
        m_entityOf.remove(keyOf(record.agent));
        m_crowd.remove(record.agent);
    });
}

// What the component wants, to the crowd.
void NavigationSync::lead(AgentRecord& record, NavAgent& component) {
    const Agent& agent = *m_crowd.agent(record.agent);
    const f32 lift = liftOf(record, component);
    const LocalTransform& local = *m_world.get<LocalTransform>(record.entity);
    const bool moved = !(local.value.translation == record.written);
    if (agent.state != AgentState::OnLink || moved) {
        const Vec3 feet = currentWorldTransform(m_world, record.entity).translation - Vec3{0, lift, 0};
        if (!record.own) {
            // Bodies are where physics has them.
            if (near(feet, agent.position, 2.0f)) m_crowd.setPosition(record.agent, feet);
            else m_crowd.teleport(record.agent, feet);
        } else if (moved) {
            m_crowd.teleport(record.agent, feet);
            record.previous = record.current = currentWorldTransform(m_world, record.entity);
        }
    }

    Optional<Vec3> goal = component.goal;
    f32 enough = 0.01f; // the goal has not moved
    if (!component.follow.isNull()) {
        if (m_world.alive(component.follow)) {
            goal = currentWorldTransform(m_world, component.follow).translation;
            // It is on its way: a rough direction is enough while that is far away.
            enough = clamp(length(*goal - agent.position) * 0.1f, 0.2f, 5.0f);
        } else {
            goal.reset();
        }
    }
    if (!goal) {
        if (record.goal) m_crowd.stop(record.agent);
        record.goal.reset();
        record.waits = false;
        return;
    }
    if (component.stopDistance > 0.0f) {
        const Vec3 way = *goal - agent.position;
        const f32 distance = length(Vec3{way.x, 0, way.z});
        const f32 stop = component.stopDistance * (record.waits ? 1.2f : 1.0f); // not back and forth at the edge
        const bool there = distance <= stop && abs(way.y) < component.agent.height * 1.5f && agent.state != AgentState::OnLink;
        if (there && !record.waits) m_crowd.stop(record.agent);
        if (!there && record.waits) record.goal.reset();
        record.waits = there;
        if (there) {
            record.goal = move(goal);
            return;
        }
    }
    if (record.goal && near(*record.goal, *goal, enough)) return;
    m_crowd.setGoal(record.agent, *goal);
    record.goal = move(goal);
}

// Where the crowd has it, to the entity.
void NavigationSync::follow(AgentRecord& record, NavAgent& component, f32 dt) {
    const Agent& agent = *m_crowd.agent(record.agent);
    const f32 lift = liftOf(record, component);
    AgentState state = record.waits && agent.state == AgentState::Idle ? AgentState::Arrived : agent.state;
    component.velocity = agent.velocity;
    component.state = state;
    if (state != record.state) {
        record.state = state;
        if (state == AgentState::Arrived || state == AgentState::Unreachable || state == AgentState::OnLink) m_world.send(NavEvent{record.entity, state});
    }

    Transform at = currentWorldTransform(m_world, record.entity);
    const Transform before = at;
    const Vec3 ahead{agent.velocity.x, 0, agent.velocity.z};
    if (component.turnSpeed > 0.0f && length(ahead) > component.agent.speed * 0.05f) {
        const f32 wanted = atan2(-ahead.x, -ahead.z), now = yawOf(at.rotation);
        f32 turn = wanted - now;
        turn -= floor(turn / kTwoPi + 0.5f) * kTwoPi;
        turn = clamp(turn, -component.turnSpeed * dt, component.turnSpeed * dt);
        at.rotation = Quat::fromAxisAngle({0, 1, 0}, now + turn);
    }
    Character* character = m_world.getMut<Character>(record.entity);
    const bool onLink = agent.state == AgentState::OnLink;
    if (character) character->velocity = onLink ? Vec3{} : ahead;
    if (!character || onLink) at.translation = agent.position + Vec3{0, lift, 0};
    if (record.own) {
        record.previous = record.current;
        record.current = at;
    }
    if (!(at.translation == before.translation && at.rotation == before.rotation)) setLocal(record.entity, at);
    record.written = m_world.get<LocalTransform>(record.entity)->value.translation;
}

void NavigationSync::step(f32 dt) {
    if (m_allAgents.count() + m_allSurfaces.count() + m_allBlockers.count() + m_allConnectors.count() + m_agents.records().size() + m_surfaces.records().size() + m_blockers.records().size() +
            m_connectors.records().size() + m_crowd.size() + m_ground.tileCount() == 0) return;
    NT_PROFILE_FUNCTION();
    syncGround();
    m_ground.update();
    syncAgents();
    for (AgentRecord& record : m_agents.records()) lead(record, *m_world.getMut<NavAgent>(record.entity));
    m_crowd.update(dt);
    for (AgentRecord& record : m_agents.records()) follow(record, *m_world.getMut<NavAgent>(record.entity), dt);
}

void NavigationSync::showInterpolated(f32 alpha) {
    for (AgentRecord& record : m_agents.records()) {
        record.shown = false;
        const LocalTransform* local = m_world.get<LocalTransform>(record.entity);
        if (!record.own || !local || !(local->value.translation == record.written)) continue; // moved by the game: there at once
        if (record.previous.translation == record.current.translation && record.previous.rotation == record.current.rotation) continue;
        Transform world = record.current;
        world.translation = lerp(record.previous.translation, record.current.translation, alpha);
        world.rotation = slerp(record.previous.rotation, record.current.rotation, alpha);
        record.saved = local->value;
        record.shown = true;
        setLocal(record.entity, world);
    }
}

void NavigationSync::restore() {
    for (AgentRecord& record : m_agents.records()) {
        if (!record.shown) continue;
        record.shown = false;
        if (LocalTransform* local = m_world.getMut<LocalTransform>(record.entity)) local->value = record.saved;
    }
}

void NavigationSync::shiftOrigin(Vec3 offset) {
    m_ground.shift(-offset);
    m_crowd.shift(-offset);
    for (SurfaceRecord& record : m_surfaces.records()) record.position -= offset;
    for (BlockerRecord& record : m_blockers.records()) record.at.translation -= offset;
    for (ConnectorRecord& record : m_connectors.records()) record.from -= offset, record.to -= offset;
    for (AgentRecord& record : m_agents.records()) {
        record.previous.translation -= offset;
        record.current.translation -= offset;
        if (record.goal) *record.goal -= offset;
        if (NavAgent* agent = m_world.getMut<NavAgent>(record.entity); agent && agent->goal) *agent->goal -= offset;
        if (ecs::parentOf(m_world, record.entity).isNull()) record.written -= offset;
    }
}

} // namespace nt::runtime
