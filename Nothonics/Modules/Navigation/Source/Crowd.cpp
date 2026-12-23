#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Navigation/Crowd.h>

#ifdef NT_NAVIGATION_JOBS
#include <Nothonics/Jobs/Jobs.h>
#endif

#include "Plane.h"

namespace nt::navigation {
namespace {

constexpr u32 kMostNeighbors = 32;
constexpr f32 kReached = 0.05f; // meters

Vec2 flatten(Vec3 v) { return {v.x, v.z}; }
f32 det(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }

// How lines of allowed velocities are made and solved is after the RVO2 Library, copyright 2008 University of North Carolina
// at Chapel Hill, Apache License 2.0: see THIRD_PARTY_NOTICES.txt. Written anew, with priorities and groups.

// Velocities on the left of a line are allowed.
struct Line {
    Vec2 point, direction;
};

// The allowed velocity on line `at` that is best, within a circle around 0. False if the lines before leave none.
bool solveLine(const Line* lines, u32 at, f32 speed, Vec2 wanted, bool farthest, Vec2& result) {
    const Line& line = lines[at];
    const f32 along = dot(line.point, line.direction);
    const f32 discriminant = along * along + speed * speed - lengthSquared(line.point);
    if (discriminant < 0.0f) return false;
    const f32 root = sqrt(discriminant);
    f32 left = -along - root, right = -along + root;
    for (u32 i = 0; i < at; ++i) {
        const f32 denominator = det(line.direction, lines[i].direction), numerator = det(lines[i].direction, line.point - lines[i].point);
        if (abs(denominator) < 1e-5f) { // parallel
            if (numerator < 0.0f) return false;
            continue;
        }
        const f32 t = numerator / denominator;
        if (denominator >= 0.0f) right = min(right, t);
        else left = max(left, t);
        if (left > right) return false;
    }
    const f32 t = farthest ? (dot(wanted, line.direction) > 0.0f ? right : left) : clamp(dot(line.direction, wanted - line.point), left, right);
    result = line.point + line.direction * t;
    return true;
}

// The allowed velocity nearest to the wanted one; with `farthest`, the one farthest in this direction. Returns the line that
// could not be kept, or their number.
u32 solvePlane(const Line* lines, u32 count, f32 speed, Vec2 wanted, bool farthest, Vec2& result) {
    if (farthest) result = wanted * speed;
    else result = lengthSquared(wanted) > speed * speed ? normalize(wanted) * speed : wanted;
    for (u32 i = 0; i < count; ++i) {
        if (det(lines[i].direction, lines[i].point - result) <= 0.0f) continue;
        const Vec2 before = result;
        if (!solveLine(lines, i, speed, wanted, farthest, result)) {
            result = before;
            return i;
        }
    }
    return count;
}

// It is too crowded to keep all lines: the velocity that breaks them the least.
void solveCrowded(const Line* lines, u32 count, u32 begin, f32 speed, Vec2& result) {
    f32 distance = 0.0f;
    for (u32 i = begin; i < count; ++i) {
        if (det(lines[i].direction, lines[i].point - result) <= distance) continue;
        Line between[kMostNeighbors];
        u32 betweenCount = 0;
        for (u32 j = 0; j < i; ++j) {
            Line line;
            const f32 determinant = det(lines[i].direction, lines[j].direction);
            if (abs(determinant) <= 1e-5f) {
                if (dot(lines[i].direction, lines[j].direction) > 0.0f) continue; // same direction
                line.point = (lines[i].point + lines[j].point) * 0.5f;
            } else {
                line.point = lines[i].point + lines[i].direction * (det(lines[j].direction, lines[i].point - lines[j].point) / determinant);
            }
            const Vec2 direction = lines[j].direction - lines[i].direction;
            line.direction = direction / max(length(direction), 1e-9f);
            between[betweenCount++] = line;
        }
        const Vec2 before = result;
        if (solvePlane(between, betweenCount, speed, {-lines[i].direction.y, lines[i].direction.x}, true, result) < betweenCount) result = before; // only by rounding
        distance = det(lines[i].direction, lines[i].point - result);
    }
}

} // namespace

Crowd::Crowd(const NavWorld& world, const CrowdDesc& desc) : m_world(world), m_desc(desc) { m_desc.maxNeighbors = min(m_desc.maxNeighbors, kMostNeighbors); }

// --- Agents -------------------------------------------------------------------------------------------------

AgentId Crowd::add(const AgentDesc& desc) {
    const AgentId id = m_agents.emplace();
    Body& body = *m_agents.get(id);
    body.agent.desc = desc;
    body.agent.position = body.agent.goal = desc.position;
    place(body);
    m_order.push(id);
    return id;
}

void Crowd::remove(AgentId id) {
    if (!m_agents.remove(id)) return;
    for (u32 i = 0; i < m_order.size(); ++i) {
        if (m_order[i] == id) {
            m_order.removeAt(i);
            break;
        }
    }
}

AgentDesc* Crowd::desc(AgentId id) {
    Body* body = m_agents.get(id);
    return body ? &body->agent.desc : nullptr;
}

void Crowd::place(Body& body) {
    const NavPoint ground = m_world.nearest(body.agent.position);
    body.agent.polygon = ground.polygon;
    if (ground.valid()) body.agent.position = ground.position;
}

void Crowd::request(AgentId id, Body& body) {
    body.wantsPath = false;
    body.sinceSearch = 0.0f;
    if (m_searching == id) m_searching = {}; // it begins again
    if (!body.queued) m_queue.push(id);
    body.queued = true;
}

void Crowd::setGoal(AgentId id, Vec3 goal) {
    Body* body = m_agents.get(id);
    if (!body) return;
    Agent& agent = body->agent;
    body->directed = false;
    body->stuck = 0.0f;
    agent.goal = goal;
    if (agent.state != AgentState::OnLink) agent.state = AgentState::Waiting; // one that jumps finishes that first
    agent.path.clear();
    request(id, *body);
}

void Crowd::stop(AgentId id) {
    Body* body = m_agents.get(id);
    if (!body) return;
    body->directed = body->wantsPath = false;
    body->agent.path.clear();
    if (body->agent.state != AgentState::OnLink) body->agent.state = AgentState::Idle;
    body->agent.goal = body->agent.position;
}

void Crowd::teleport(AgentId id, Vec3 position) {
    Body* body = m_agents.get(id);
    if (!body) return;
    const bool goes = body->agent.state != AgentState::Idle && body->agent.state != AgentState::Arrived;
    const Vec3 goal = body->agent.goal;
    body->agent.state = AgentState::Idle;
    body->agent.position = position;
    body->agent.velocity = {};
    place(*body);
    if (goes && !body->directed) setGoal(id, goal);
}

void Crowd::setPosition(AgentId id, Vec3 position) {
    Body* body = m_agents.get(id);
    if (!body) return;
    Agent& agent = body->agent;
    if (agent.polygon != NavMesh::kNone) {
        const NavHit hit = m_world.raycast({agent.polygon, agent.position}, position, agent.desc.filter);
        if (!hit.blocked && abs(hit.end.position.y - position.y) < agent.desc.height) {
            agent.polygon = hit.end.polygon;
            agent.position = hit.end.position;
            return;
        }
    }
    agent.position = position;
    place(*body);
}

void Crowd::setVelocity(AgentId id, Vec3 velocity) {
    Body* body = m_agents.get(id);
    if (!body) return;
    if (!body->directed) stop(id);
    body->directed = true;
    body->agent.wanted = flat(velocity);
}

void Crowd::finishLink(AgentId id) {
    Body* body = m_agents.get(id);
    if (!body || body->agent.state != AgentState::OnLink) return;
    Agent& agent = body->agent;
    agent.position = agent.linkTo;
    agent.link = {};
    agent.velocity = {};
    place(*body);
    if (body->queued || agent.path.empty()) { // another goal came in the meantime, or none
        agent.state = body->queued ? AgentState::Waiting : AgentState::Idle;
        return;
    }
    agent.state = AgentState::Walking;
    agent.corner = min(agent.corner + 2, agent.path.points.size() - 1); // behind the other end of the link
}

void Crowd::shift(Vec3 offset) {
    for (const AgentId id : m_order) {
        Agent& agent = m_agents.get(id)->agent;
        agent.position += offset;
        agent.goal += offset;
        agent.linkFrom += offset;
        agent.linkTo += offset;
        agent.path.shift(offset);
        if (id == m_searching) request(id, *m_agents.get(id));
    }
}

// --- Paths --------------------------------------------------------------------------------------------------

void Crowd::searchPaths() {
    u32 budget = m_desc.searchPerUpdate, done = 0;
    while (done < m_queue.size() && budget > 0) {
        const AgentId id = m_queue[done];
        Body* body = m_agents.get(id);
        if (!body || !body->queued) {
            ++done;
            continue;
        }
        Agent& agent = body->agent;
        if (agent.state == AgentState::OnLink || agent.state == AgentState::Idle || body->directed) {
            if (agent.state != AgentState::OnLink) body->queued = false, ++done;
            else break; // it asks from where it lands; the others wait for a moment
            continue;
        }
        if (m_searching != id) {
            NavPoint goal = m_world.nearest(agent.goal, 2.0f, agent.desc.filter);
            if (!goal.valid()) goal = m_world.nearest(agent.goal, 50.0f, agent.desc.filter);
            if (!goal.valid() || agent.polygon == NavMesh::kNone) {
                body->queued = false;
                agent.state = AgentState::Unreachable;
                ++done;
                continue;
            }
            m_finder.begin({agent.polygon, agent.position}, goal, agent.desc.filter);
            m_searching = id;
        }
        u32 used = 0;
        const bool finished = m_finder.step(m_world, budget, agent.path, &used);
        budget -= min(budget, max(used, 1u));
        if (!finished) break;
        m_searching = {};
        body->queued = false;
        ++done;
        agent.corner = min(1u, agent.path.points.size());
        agent.state = agent.path.empty() ? AgentState::Unreachable : AgentState::Walking;
    }
    if (done == 0) return;
    for (u32 i = done; i < m_queue.size(); ++i) m_queue[i - done] = m_queue[i];
    m_queue.resize(m_queue.size() - done);
}

// --- Neighbors ----------------------------------------------------------------------------------------------

void Crowd::fillGrid() {
    const u32 count = m_bodies.size();
    u32 cells = 64;
    while (cells < count * 2) cells *= 2;
    m_cellFirst.clear();
    m_cellFirst.resize(cells + 1);
    m_cellAgents.resize(count);
    const auto cellOf = [&](const Vec3& p) {
        const i32 x = static_cast<i32>(floor(p.x / m_cellSize)), z = static_cast<i32>(floor(p.z / m_cellSize));
        return (static_cast<u32>(x) * 73856093u ^ static_cast<u32>(z) * 19349663u) & (cells - 1);
    };
    for (const Body* body : m_bodies) ++m_cellFirst[cellOf(body->agent.position) + 1];
    for (u32 i = 0; i < cells; ++i) m_cellFirst[i + 1] += m_cellFirst[i];
    Array<u32> next;
    for (u32 i = 0; i < cells; ++i) next.push(m_cellFirst[i]);
    for (u32 i = 0; i < count; ++i) m_cellAgents[next[cellOf(m_bodies[i]->agent.position)]++] = i;
}

template <typename Visit>
void Crowd::forNear(Vec3 position, f32 radius, Visit&& visit) const {
    if (m_cellFirst.empty()) return;
    const u32 cells = m_cellFirst.size() - 1;
    const auto cell = [&](f32 v) { return static_cast<i32>(floor(v / m_cellSize)); };
    for (i32 z = cell(position.z - radius); z <= cell(position.z + radius); ++z) {
        for (i32 x = cell(position.x - radius); x <= cell(position.x + radius); ++x) {
            const u32 slot = (static_cast<u32>(x) * 73856093u ^ static_cast<u32>(z) * 19349663u) & (cells - 1);
            for (u32 i = m_cellFirst[slot]; i < m_cellFirst[slot + 1]; ++i) {
                const Vec3& p = m_bodies[m_cellAgents[i]]->agent.position;
                if (cell(p.x) == x && cell(p.z) == z) visit(m_cellAgents[i]); // others are in this slot by chance
            }
        }
    }
}

void Crowd::near(Vec3 position, f32 radius, Array<AgentId>& out) const {
    out.clear();
    forEach([&](AgentId id, const Agent& agent) {
        if (lengthFlat(agent.position - position) <= radius) out.push(id);
    });
}

// --- Movement -----------------------------------------------------------------------------------------------

// Where it would go without the others.
void Crowd::steer(u32 index, f32 dt) {
    Body& body = *m_bodies[index];
    Agent& agent = body.agent;
    if (body.directed) return;
    agent.wanted = {};
    if (agent.state != AgentState::Walking) return;
    const NavPoint here{agent.polygon, agent.position};
    const Array<NavPathPoint>& points = agent.path.points;
    const u32 last = points.size() - 1;
    // As soon as the next corner can be seen, it goes there.
    while (agent.corner < last && !points[agent.corner].link.valid()) {
        const Vec3 next = points[agent.corner + 1].position;
        const NavHit hit = m_world.raycast(here, next, agent.desc.filter);
        const bool free = !hit.blocked && abs(hit.end.position.y - next.y) < agent.desc.height && hit.cost <= lengthFlat(next - agent.position) * 1.01f + 0.01f;
        if (!free && lengthFlat(points[agent.corner].position - agent.position) > kReached + agent.desc.speed * dt * 0.5f) break;
        ++agent.corner;
    }
    const Vec3 way = flat(points[agent.corner].position - agent.position);
    const f32 left = length(way);
    if (points[agent.corner].link.valid() && agent.corner < last && left < max(agent.desc.radius * 0.5f, kReached)) {
        if (!m_world.linkEnabled(points[agent.corner].link)) {
            body.wantsPath = true;
            return;
        }
        agent.state = AgentState::OnLink;
        agent.link = points[agent.corner].link;
        agent.linkFrom = agent.position;
        agent.linkTo = points[agent.corner + 1].position;
        agent.linkProgress = 0.0f;
        return;
    }
    // Pushed around a corner, it must look for a way again.
    if (body.sinceSearch > 0.5f && left > kReached * 2.0f) {
        const NavHit hit = m_world.raycast(here, points[agent.corner].position, agent.desc.filter);
        if (hit.blocked && lengthFlat(hit.end.position - points[agent.corner].position) > kReached) body.wantsPath = true;
    }
    if (left < 1e-4f) return;
    f32 speed = agent.desc.speed;
    if (agent.corner == last) speed = min(speed, sqrt(2.0f * agent.desc.acceleration * 0.5f * left)); // it brakes
    speed = min(speed, left / dt);
    agent.wanted = way * (speed / left);
}

// The velocity nearest to the wanted one with which it meets nobody.
void Crowd::avoid(u32 index, f32 dt) {
    Body& body = *m_bodies[index];
    const Agent& agent = body.agent;
    if (agent.state == AgentState::OnLink || agent.polygon == NavMesh::kNone) return;
    if (body.directed) {
        body.next = agent.wanted;
        return;
    }
    // Speeds change slowly.
    const Vec2 velocity = flatten(agent.velocity);
    Vec2 wanted = flatten(agent.wanted);
    const Vec2 change = wanted - velocity;
    const f32 most = agent.desc.acceleration * dt, size = length(change);
    if (size > most) wanted = velocity + change * (most / size);

    struct Neighbor {
        f32 distance;
        u32 index;
    };
    Neighbor neighbors[kMostNeighbors];
    u32 count = 0;
    const f32 reach = min(m_desc.sight, agent.desc.speed * m_desc.foresight * 2.0f + agent.desc.radius * 3.0f);
    forNear(agent.position, reach, [&](u32 other) {
        if (other == index) return;
        const Agent& o = m_bodies[other]->agent;
        if ((agent.desc.avoids & o.desc.groups) == 0 || o.state == AgentState::OnLink || o.polygon == NavMesh::kNone) return;
        if (abs(o.position.y - agent.position.y) > max(o.desc.height, agent.desc.height)) return;
        const f32 distance = lengthFlat(o.position - agent.position) - o.desc.radius;
        if (distance > reach || (count == m_desc.maxNeighbors && (count == 0 || distance >= neighbors[count - 1].distance))) return;
        u32 at = count < m_desc.maxNeighbors ? count++ : count - 1;
        for (; at > 0 && (neighbors[at - 1].distance > distance || (neighbors[at - 1].distance == distance && neighbors[at - 1].index > other)); --at) neighbors[at] = neighbors[at - 1];
        neighbors[at] = {distance, other};
    });
    if (count == 0) {
        body.next = {wanted.x, 0.0f, wanted.y};
        return;
    }
    if (agent.state == AgentState::Walking) { // two that meet head-on must not stop in front of each other
        const f32 angle = static_cast<f32>(index % 64) * 2.399963f;
        wanted += Vec2{cos(angle), sin(angle)} * (agent.desc.speed * 0.01f);
    }

    Line lines[kMostNeighbors];
    u32 lineCount = 0;
    for (u32 i = 0; i < count; ++i) {
        const Body& otherBody = *m_bodies[neighbors[i].index];
        const Agent& other = otherBody.agent;
        const Vec2 between = flatten(other.position - agent.position), relative = velocity - flatten(other.velocity);
        const f32 distanceSquared = lengthSquared(between), radius = agent.desc.radius + other.desc.radius, radiusSquared = radius * radius;
        Line line;
        Vec2 u;
        if (distanceSquared > radiusSquared) {
            // Velocities that lead to a meeting are a cone, cut off by a circle at the end of the foresight.
            const f32 inverse = 1.0f / m_desc.foresight;
            const Vec2 w = relative - between * inverse;
            const f32 wSquared = lengthSquared(w), along = dot(w, between);
            if (along < 0.0f && along * along > radiusSquared * wSquared) {
                const f32 wLength = sqrt(wSquared);
                const Vec2 unit = w / wLength;
                line.direction = {unit.y, -unit.x};
                u = unit * (radius * inverse - wLength);
            } else {
                const f32 leg = sqrt(distanceSquared - radiusSquared);
                if (det(between, w) > 0.0f) line.direction = Vec2{between.x * leg - between.y * radius, between.x * radius + between.y * leg} / distanceSquared;
                else line.direction = -Vec2{between.x * leg + between.y * radius, -between.x * radius + between.y * leg} / distanceSquared;
                u = line.direction * dot(relative, line.direction) - relative;
            }
        } else {
            // They overlap: apart, but not in one step.
            const f32 inverse = 1.0f / max(dt, 0.1f);
            const Vec2 w = relative - between * inverse;
            const f32 wLength = length(w);
            const f32 angle = static_cast<f32>(index) * 2.399963f;
            const Vec2 unit = wLength > 1e-5f ? w / wLength : Vec2{cos(angle), sin(angle)};
            line.direction = {unit.y, -unit.x};
            u = unit * (radius * inverse - wLength);
        }
        // Who does not make way leaves all of it to the others.
        const bool gives = !otherBody.directed && (agent.desc.groups & other.desc.avoids) != 0;
        const f32 sum = agent.desc.priority + other.desc.priority;
        const f32 share = !gives ? 1.0f : sum > 0.0f ? clamp(other.desc.priority / sum, 0.05f, 0.95f) : 0.5f;
        line.point = velocity + u * share;
        lines[lineCount++] = line;
    }
    Vec2 result;
    const u32 failed = solvePlane(lines, lineCount, agent.desc.speed, wanted, false, result);
    if (failed < lineCount) solveCrowded(lines, lineCount, failed, agent.desc.speed, result);
    body.next = {result.x, 0.0f, result.y};
}

void Crowd::advance(Body& body, f32 dt) {
    Agent& agent = body.agent;
    body.sinceSearch += dt;
    if (agent.state == AgentState::OnLink) {
        if (!agent.desc.takesLinks) return;
        const Vec3 before = agent.position;
        const f32 size = distance(agent.linkFrom, agent.linkTo);
        agent.linkProgress = min(agent.linkProgress + dt * agent.desc.jumpSpeed / max(size, 0.01f), 1.0f);
        const f32 t = agent.linkProgress;
        agent.position = lerp(agent.linkFrom, agent.linkTo, t);
        agent.position.y += 4.0f * t * (1.0f - t) * min(size * 0.25f, 1.0f); // as a jump
        agent.velocity = (agent.position - before) / dt;
        return;
    }
    if (agent.polygon == NavMesh::kNone) return;
    const NavPoint moved = m_world.walk({agent.polygon, agent.position}, agent.position + body.next * dt, agent.desc.filter);
    agent.velocity = flat(moved.position - agent.position) / dt;
    agent.position = moved.position;
    agent.polygon = moved.polygon;
}

void Crowd::settle(u32 index, f32 dt) {
    Body& body = *m_bodies[index];
    Agent& agent = body.agent;
    const AgentId id = m_order[index];
    if (agent.state == AgentState::OnLink) {
        if (agent.desc.takesLinks && agent.linkProgress >= 1.0f) finishLink(id);
        return;
    }
    if (agent.polygon == NavMesh::kNone) place(body);
    if (agent.state == AgentState::Walking) {
        const bool last = agent.corner + 1 == agent.path.points.size();
        const f32 left = lengthFlat(agent.path.points.back().position - agent.position), speed = length(agent.velocity);
        const bool slow = speed < agent.desc.speed * 0.2f;
        body.stuck = slow ? body.stuck + dt : 0.0f;
        bool there = last && left < max(kReached, agent.desc.radius * 0.25f);
        if (!there && last && body.stuck > 0.4f && left < 10.0f) {
            // Others stand on the goal already: next to them is good enough.
            forNear(agent.position, agent.desc.radius * 4.0f, [&](u32 other) {
                const Agent& o = m_bodies[other]->agent;
                there |= other != index && (o.state == AgentState::Arrived || o.state == AgentState::Unreachable) && lengthFlat(o.goal - agent.goal) < agent.desc.radius * 2.0f &&
                         lengthFlat(o.position - agent.position) < (o.desc.radius + agent.desc.radius) * 1.5f;
            });
        }
        if (there) {
            agent.state = agent.path.complete ? AgentState::Arrived : AgentState::Unreachable;
            body.stuck = 0.0f;
        } else if (body.stuck > 2.0f) {
            body.wantsPath = true;
            body.stuck = 0.0f;
        }
    }
    if (body.wantsPath) request(id, body);
}

void Crowd::parallelFor(u32 count, FunctionRef<void(u32 begin, u32 end)> body) const {
    if (count == 0) return;
#ifdef NT_NAVIGATION_JOBS
    if (m_desc.multithreaded && count >= 64 && jobs::isInitialized() && !jobs::isSingleThreaded()) {
        jobs::parallelFor(count, 16, body, jobs::Priority::High, "crowd");
        return;
    }
#endif
    body(0, count);
}

void Crowd::update(f32 dt) {
    if (dt <= 0.0f) return;
    m_bodies.clear();
    for (const AgentId id : m_order) m_bodies.push(m_agents.get(id));
    if (m_revision != m_world.revision()) {
        m_revision = m_world.revision();
        for (u32 i = 0; i < m_bodies.size(); ++i) {
            Body& body = *m_bodies[i];
            if (body.agent.state != AgentState::OnLink) place(body); // polygons may have other numbers
            const bool goes = body.agent.state == AgentState::Walking || body.agent.state == AgentState::Unreachable;
            if (goes && !isCurrent(m_world, body.agent.path)) request(m_order[i], body);
            else if (body.agent.state == AgentState::Unreachable) request(m_order[i], body); // perhaps there is a way now
        }
    }
    searchPaths();
    const u32 count = m_bodies.size();
    f32 largest = 0.5f;
    for (const Body* body : m_bodies) largest = max(largest, body->agent.desc.radius);
    m_cellSize = max(2.0f, largest * 4.0f);
    fillGrid();
    parallelFor(count, [&](u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) steer(i, dt);
    });
    parallelFor(count, [&](u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) avoid(i, dt);
    });
    parallelFor(count, [&](u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) advance(*m_bodies[i], dt);
    });
    for (u32 i = 0; i < count; ++i) settle(i, dt);
}

} // namespace nt::navigation
