#pragma once

// Characters that walk to their goals and out of each other's way (ORCA, van den Berg et al.: everyone does half of what is
// needed so that nobody meets within the next moments).
//
//   Crowd crowd(world);
//   AgentId guard = crowd.add({.position = post});
//   crowd.setGoal(guard, gate);
//   crowd.update(dt);                        // once per frame, after world.update()
//   crowd.agent(guard)->position ...         // where to show it; or drive a character controller with ->velocity

#include <Nothonics/Core/Function.h>
#include <Nothonics/Navigation/PathFinder.h>

namespace nt::navigation {

using AgentId = Handle;

struct AgentDesc {
    Vec3 position{};
    f32 radius = 0.4f, height = 1.8f;
    f32 speed = 3.5f;         // meters per second, at most
    f32 acceleration = 12.0f;
    f32 jumpSpeed = 4.0f;     // along links
    f32 priority = 0.5f;      // 0 to 1: who has more goes straight on, and the others make way
    u32 groups = 1;           // bits
    u32 avoids = ~0u;         // agents of these groups
    bool takesLinks = true;   // walks along links by itself; otherwise it waits there until the game calls finishLink()
    NavFilter filter{};
};

enum class AgentState : u8 {
    Idle,        // has no goal
    Waiting,     // for its path
    Walking,
    OnLink,      // jumps, climbs, opens a door
    Arrived,
    Unreachable, // it went as near as it could
};

struct Agent {
    AgentDesc desc;
    AgentState state = AgentState::Idle;
    Vec3 position{};
    Vec3 velocity{};
    Vec3 wanted{};   // the velocity it would have without the others
    Vec3 goal{};
    u32 polygon = NavMesh::kNone; // it stands on; kNone: it is not on the ground
    NavPath path;
    u32 corner = 0;   // of the path, that it walks to
    // While OnLink:
    Handle link;
    Vec3 linkFrom{}, linkTo{};
    f32 linkProgress = 0.0f; // 0 to 1
};

struct CrowdDesc {
    f32 foresight = 1.5f;       // seconds: how early agents make way
    f32 sight = 8.0f;           // meters: who is farther away does not matter
    u32 maxNeighbors = 12;      // the nearest ones count
    u32 searchPerUpdate = 4096; // polygons that searches for paths look at
    bool multithreaded = true;  // for many agents, if the Jobs module runs
};

class Crowd {
public:
    explicit Crowd(const NavWorld& world, const CrowdDesc& desc = {});

    AgentId add(const AgentDesc& desc);
    void remove(AgentId agent);
    u32 size() const { return m_order.size(); }
    const Agent* agent(AgentId id) const {
        const Body* body = m_agents.get(id);
        return body ? &body->agent : nullptr;
    }
    AgentDesc* desc(AgentId id); // to change speed, filter and the like at any time

    void setGoal(AgentId id, Vec3 goal);
    void stop(AgentId id);
    void teleport(AgentId id, Vec3 position);
    // For characters that something else moves, such as physics: where it is now. The path stays.
    void setPosition(AgentId id, Vec3 position);
    // Walks at this velocity in place of to a goal: the player, or an agent that flees. Others make way as for everyone.
    void setVelocity(AgentId id, Vec3 velocity);
    void finishLink(AgentId id);

    // Agents whose way has changed look for a new one.
    void update(f32 dt);
    void shift(Vec3 offset); // with the world

    template <typename Visit>
    void forEach(Visit&& visit) const { // visit(AgentId, const Agent&), in the order in which they came
        for (const AgentId id : m_order) visit(id, m_agents.get(id)->agent);
    }
    // Of agents within a radius, seen from above. In the order in which they came.
    void near(Vec3 position, f32 radius, Array<AgentId>& out) const;

private:
    struct Body {
        Agent agent;
        bool directed = false;       // by setVelocity()
        bool queued = false;         // for a path
        bool wantsPath = false;
        f32 stuck = 0.0f;            // seconds
        f32 sinceSearch = 1e9f;
        Vec3 next{};                 // velocity
    };
    void request(AgentId id, Body& body);
    void searchPaths();
    void place(Body& body);
    void steer(u32 index, f32 dt);
    void avoid(u32 index, f32 dt);
    void advance(Body& body, f32 dt);
    void settle(u32 index, f32 dt);
    void fillGrid();
    template <typename Visit>
    void forNear(Vec3 position, f32 radius, Visit&& visit) const; // visit(index)
    void parallelFor(u32 count, FunctionRef<void(u32 begin, u32 end)> body) const;

    const NavWorld& m_world;
    CrowdDesc m_desc;
    SlotMap<Body> m_agents;
    Array<AgentId> m_order;
    Array<Body*> m_bodies; // in this order, during an update
    Array<AgentId> m_queue; // for paths
    PathFinder m_finder;
    AgentId m_searching;
    u32 m_revision = 0; // of the world, at the last update
    // Cells of a grid that repeats, with the agents in them.
    Array<u32> m_cellFirst, m_cellAgents;
    f32 m_cellSize = 4.0f;
};

} // namespace nt::navigation
