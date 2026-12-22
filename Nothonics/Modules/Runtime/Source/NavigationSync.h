#pragma once

#include "EntityTable.h"
#include "PhysicsSync.h"

#include <Nothonics/Runtime/Components.h>

namespace nt::runtime {

// Keeps the navigation world and its crowd in step with NavSurfaces, NavBlockers, NavConnectors and NavAgents.
class NavigationSync {
public:
    NavigationSync(ecs::World& world, navigation::NavWorld& ground, navigation::Crowd& crowd, const PhysicsSync& bodies);

    // Before the bodies move: agents with a Character only say where they want to go.
    void step(f32 dt);
    // As in PhysicsSync, for agents that are no bodies.
    void showInterpolated(f32 alpha);
    void restore();
    void shiftOrigin(Vec3 offset);

    navigation::AgentId agentOf(Entity entity) const;
    Handle linkOf(Entity entity) const;
    Entity entityOf(navigation::AgentId agent) const;

private:
    struct SurfaceRecord {
        Entity entity;
        Handle mesh;
        Vec3 position{};
        u32 tick = 0;
    };
    struct BlockerRecord {
        Entity entity;
        Handle obstacle;
        Transform at;
        u32 tick = 0;
    };
    struct ConnectorRecord {
        Entity entity;
        Handle link;
        Vec3 from{}, to{};
        u32 tick = 0;
        bool enabled = true;
    };
    struct AgentRecord {
        Entity entity;
        navigation::AgentId agent;
        Optional<Vec3> goal; // that the crowd has
        bool waits = false;  // near enough
        navigation::AgentState state = navigation::AgentState::Idle;
        Transform previous, current, saved; // world space; saved: the LocalTransform while others are shown
        Vec3 written{};                     // the LocalTransform's place after the last step
        bool own = false;                   // it is no body: this moves and interpolates it
        bool shown = false;
    };
    void syncGround();
    void syncAgents();
    void lead(AgentRecord& record, NavAgent& component);
    void follow(AgentRecord& record, NavAgent& component, f32 dt);
    f32 liftOf(const AgentRecord& record, const NavAgent& component) const;
    void setLocal(Entity entity, const Transform& world);

    ecs::World& m_world;
    navigation::NavWorld& m_ground;
    navigation::Crowd& m_crowd;
    const PhysicsSync& m_bodies;
    EntityTable<SurfaceRecord> m_surfaces;
    EntityTable<BlockerRecord> m_blockers;
    EntityTable<ConnectorRecord> m_connectors;
    EntityTable<AgentRecord> m_agents;
    HashMap<u64, Entity> m_entityOf;
    ecs::Query m_allSurfaces, m_allBlockers, m_allConnectors, m_allAgents;
};

} // namespace nt::runtime
