#pragma once

#include "EntityTable.h"

#include <Nothonics/Runtime/Components.h>

namespace nt::runtime {

// Keeps the physics worlds and the entities' transforms in step.
class PhysicsSync {
public:
    PhysicsSync(ecs::World& world, physics::World& physics, physics::World2D& physics2D);
    ~PhysicsSync();

    // Applies changes of the components, moves everything by one fixed step and writes the results to the
    // LocalTransforms.
    void step(f32 dt);
    // Puts bodies between their last two steps, for the transforms to be drawn...
    void showInterpolated(f32 alpha);
    // The same for one body or character that has no parent, at any time. False: it is none.
    bool shownAt(Entity entity, f32 alpha, Transform& out);
    // ...and back.
    void restore();
    // To where its transform is now, at once: kinematic bodies would travel there.
    void teleport(Entity entity);
    void shiftOrigin(Vec3 offset); // of the transforms that it remembers, the fields and characters
    physics::ForceFields& fields() { return m_fields; }

    physics::BodyId bodyOf(Entity entity) const;
    physics::BodyId body2DOf(Entity entity) const;
    physics::JointId jointOf(Entity entity) const;
    physics::CharacterController* characterOf(Entity entity) const;
    Entity entityOf(physics::BodyId body) const;
    Entity entityOf2D(physics::BodyId body) const;

private:
    struct Moving {
        Transform previous, current; // of the last two steps, world space
        Transform written;           // the LocalTransform after the last step: another value means somebody moved it
        Transform saved;             // while showing interpolated transforms
        bool shown = false;
    };
    struct BodyRecord : Moving {
        Entity entity;
        physics::BodyId body;
        physics::BodyType type = physics::BodyType::Static;
        f32 mass = 0.0f;
        bool rigid = false;  // has a RigidBody
        bool driven = false; // a kinematic body on its way to where its transform was set
    };
    struct Body2DRecord : Moving {
        Entity entity;
        physics::BodyId body;
        physics::BodyType type = physics::BodyType::Static;
        bool rigid = false;
        bool driven = false;
    };
    struct JointRecord {
        Entity entity;
        physics::JointId joint;
    };
    struct ZoneRecord {
        Entity entity;
        u32 field = ~0u;
    };
    struct CharacterRecord : Moving {
        Entity entity;
        physics::CharacterController* controller = nullptr;
        f32 turn = 0.0f; // with the ground in the last step
        Entity ladder;   // that it is on
        Vec3 rung{};     // the foot of that in the last step
        f32 letsGo = 0.0f; // seconds until it may take one again
    };
    struct Climb { // a Ladder as it stands in the world
        Entity entity;
        Vec3 foot, top, ahead;
        f32 reach, leans;
    };

    void syncBodies();
    void createBody(BodyRecord& record, const Collider& collider, const RigidBody* rigid);
    void applyRigidBody(BodyRecord& record, const RigidBody& rigid);
    void syncBodies2D();
    void syncJoints();
    void syncCharacters();
    void syncZones();
    bool createJoint(JointRecord& record, const BodyJoint& joint);
    void beforeStep(f32 dt);
    void findLadders();
    // Whether it is on a ladder in this step, and moves it then.
    bool climb(CharacterRecord& record, Character& character, f32 dt);
    void afterStep();
    void sendEvents();

    void place(Moving& record, Entity entity, const Transform& world);
    void write(Moving& record, Entity entity, const Transform& world);
    void show(Moving& record, Entity entity, f32 alpha, bool driven);
    void restore(Moving& record, Entity entity);

    ecs::World& m_world;
    physics::World& m_physics;
    physics::World2D& m_physics2D;
    EntityTable<BodyRecord> m_bodies;
    EntityTable<Body2DRecord> m_bodies2D;
    EntityTable<JointRecord> m_joints;
    EntityTable<CharacterRecord> m_characters;
    EntityTable<ZoneRecord> m_zones;
    physics::ForceFields m_fields;
    // Bodies to entities, also for bodies destroyed since the last step (their contacts end in the next one).
    HashMap<u64, Entity> m_entityOfBody, m_entityOfBody2D;
    Array<u64> m_deadBodies, m_deadBodies2D;
    HashMap<u64, u32> m_strongest; // pair of bodies to its contact with the largest impulse

    ecs::Query m_allBodies, m_changedColliders, m_placedColliders, m_changedRigid, m_allRigid;
    ecs::Query m_allBodies2D, m_changedColliders2D, m_placedColliders2D, m_changedRigid2D, m_allRigid2D;
    ecs::Query m_movedStatics, m_movedStatics2D;
    ecs::Query m_allJoints, m_addedJoints;
    ecs::Query m_allCharacters, m_addedCharacters;
    ecs::Query m_allZones, m_allLadders;
    Array<Climb> m_ladders;
};

} // namespace nt::runtime
