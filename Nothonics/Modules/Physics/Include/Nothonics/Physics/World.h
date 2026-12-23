#pragma once

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Physics/Body.h>
#include <Nothonics/Physics/DynamicTree.h>
#include <Nothonics/Physics/Joint.h>

namespace nt::physics {

class DebugDrawer;
struct DebugDrawOptions;
struct Manifold;
struct SolverBody;

struct WorldDesc {
    Vec3 gravity{0.0f, -9.80665f, 0.0f}; // m/s^2
    u32 velocityIterations = 8;
    u32 positionIterations = 4;
    // Divides every step into this many smaller ones: far stiffer chains, stacks and heavy loads on
    // light bodies than more iterations would give for the same cost.
    u32 substeps = 1;
    bool allowSleeping = true;
    // Uses the job system when it is running and there is enough work. The result does not depend on it.
    bool multithreaded = true;
};

// A contact found during the last step, before it was resolved. Pairs that touch in several
// directions (a ball in a corner of a mesh) have one contact per direction.
struct Contact {
    BodyId a;
    BodyId b;
    Vec3 normal;         // unit vector from a toward b
    f32 depth;           // penetration depth, m
    f32 approachSpeed;   // closing speed along the normal, m/s (0 when separating)
    Vec3 points[4];
    u32 pointCount;
    f32 impulse;         // applied along the normal during the step, N s
};

struct ContactEvent {
    enum class Type : u8 { Begin, End };
    Type type;
    bool trigger; // one of the bodies is a trigger
    BodyId a;
    BodyId b; // may have been destroyed by the time of an End event
};

struct QueryFilter {
    u32 layers = 0xFFFFFFFFu; // bodies on any of these layers
    bool statics = true;
    bool kinematics = true;
    bool dynamics = true;
    bool triggers = false;
    BodyId ignore = {};
    u32 ignoreGroup = 0; // a CollisionFilter::group
    Span<const BodyId> ignoreAlso = {};
};
struct RayHit {
    BodyId body;
    f32 distance = 0.0f;
    Vec3 position{};
    Vec3 normal{};
    u32 child = 0; // compound child or mesh triangle
};
struct ShapeHit {
    BodyId body;
    f32 fraction = 0.0f; // of the displacement
    Vec3 position{};
    Vec3 normal{}; // of the hit body's surface, toward the moving shape
};
struct OverlapHit {
    BodyId body;
    Vec3 normal{}; // from the body toward the query shape: moving it by normal * depth separates them
    f32 depth = 0.0f;
    Vec3 position{};
};

// A self-contained rigid-body simulation.
//
// Each step moves the bodies (exactly for constant acceleration: free fall matches the analytic
// solution at any time step), finds the contacts, and solves contacts and joints with sequential
// impulses, warm-started from the last step; a separate pass then removes the remaining position
// errors without adding energy. Bodies that touch or are joined form islands, which are solved
// independently (in parallel) and fall asleep when they come to rest.
//
// The simulation is deterministic: the same calls give bit-identical results on every platform, with
// any number of threads. stateHash() checks that, and saveState() / restoreState() rewind (rollback).
class World {
public:
    explicit World(const WorldDesc& desc = {}, Allocator& allocator = heapAllocator());
    ~World();
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    // --- Bodies ---
    BodyId createBody(const BodyDesc& desc);
    void destroyBody(BodyId id); // and its joints
    void clear();
    bool alive(BodyId id) const { return id.index < m_bodies.size() && m_bodies[id.index].alive && m_bodies[id.index].generation == id.generation; }
    u32 bodyCount() const { return m_bodyCount; }
    void forEachBody(FunctionRef<void(BodyId, const Body&)> visit) const;

    const Body& body(BodyId id) const { return m_bodies[id.index]; }
    // To change a body's pose, shape or type use the functions below: they keep the broadphase current.
    Body& body(BodyId id) { return m_bodies[id.index]; }
    Vec3 position(BodyId id) const { return m_bodies[id.index].position; }
    Quat rotation(BodyId id) const { return m_bodies[id.index].rotation; }
    Pose pose(BodyId id) const { return m_bodies[id.index].pose(); }
    Vec3 velocity(BodyId id) const { return m_bodies[id.index].velocity; }
    Vec3 angularVelocity(BodyId id) const { return m_bodies[id.index].angularVelocity; }
    void setPosition(BodyId id, Vec3 position) { setPose(id, Pose{position, m_bodies[id.index].rotation}); }
    void setPose(BodyId id, const Pose& pose); // teleports
    // Shifts and turns a body (about its center of mass) by a small amount, keeping its contacts.
    void nudge(BodyId id, Vec3 offset, Vec3 turn);
    void setVelocity(BodyId id, Vec3 velocity);
    void setAngularVelocity(BodyId id, Vec3 velocity);
    // Sets a kinematic body's velocities so that it arrives at `target` after a step of dt.
    void moveKinematic(BodyId id, const Pose& target, f32 dt);
    void setShape(BodyId id, const Shape& shape);
    void setFilter(BodyId id, const CollisionFilter& filter);
    // Keeps joints. The mass is for dynamic bodies; the velocity becomes 0 unless the body stays or becomes dynamic.
    void setType(BodyId id, BodyType type, f32 mass);

    // Forces act during the next step; impulses change the velocity at once. Both wake the body.
    void applyForce(BodyId id, Vec3 force);
    void applyForceAt(BodyId id, Vec3 force, Vec3 worldPoint);
    void applyTorque(BodyId id, Vec3 torque);
    void applyImpulse(BodyId id, Vec3 impulse);
    void applyImpulseAt(BodyId id, Vec3 impulse, Vec3 worldPoint);
    void applyAngularImpulse(BodyId id, Vec3 impulse);

    bool awake(BodyId id) const { return m_bodies[id.index].awake; }
    void wake(BodyId id);
    u32 awakeBodyCount() const;

    // --- Joints ---
    JointId createJoint(const JointDesc& desc);
    void destroyJoint(JointId id);
    bool alive(JointId id) const { return id.index < m_joints.size() && m_joints[id.index].alive && m_joints[id.index].generation == id.generation; }
    // Its desc's axes (limits, motors) may be changed; wake a sleeping body afterwards.
    Joint& joint(JointId id) { return m_joints[id.index]; }
    const Joint& joint(JointId id) const { return m_joints[id.index]; }
    u32 jointCount() const { return m_jointCount; }
    // The current position of frame B along (linear) and rotation about (angular) frame A's axes; the
    // angular values are measured like JointDesc::angular.
    void jointPosition(JointId id, Vec3& linear, Vec3& angular) const;
    f32 hingeAngle(JointId id) const;
    f32 sliderPosition(JointId id) const;
    // What the joint held during the last step, in newtons and newton meters.
    void jointLoad(JointId id, f32& force, f32& torque) const;
    // Those that broke during the most recent step.
    Span<const JointBreak> brokenJoints() const { return m_brokenJoints; }

    // --- Simulation ---
    Vec3 gravity() const { return m_desc.gravity; }
    void setGravity(Vec3 gravity); // wakes everything
    const WorldDesc& desc() const { return m_desc; }

    // Advances the simulation by dt seconds. Use a fixed dt for reproducible results.
    void step(f32 dt);

    // Contacts of awake bodies from the most recent step (not those of triggers).
    Span<const Contact> contacts() const { return m_contacts; }
    // Pairs that started or stopped touching during the most recent step.
    Span<const ContactEvent> events() const { return m_events; }
    // Whether two bodies touched (or a trigger overlapped) in the last step.
    bool touching(BodyId a, BodyId b) const;

    // Moves the origin of the coordinates to `offset`: everything is at its place minus offset afterwards. Far
    // from the origin positions become coarse (1 mm at 10 km); shifting by whole meters keeps them exact.
    void shiftOrigin(Vec3 offset);

    // --- Queries ---
    // The closest hit. `direction` is a unit vector.
    bool raycast(Vec3 origin, Vec3 direction, f32 maxDistance, RayHit& hit, const QueryFilter& filter = {}) const;
    // Every body along the ray, in no particular order.
    void raycastAll(Vec3 origin, Vec3 direction, f32 maxDistance, FunctionRef<void(const RayHit&)> visit, const QueryFilter& filter = {}) const;
    // Moves a convex shape along `displacement`; the first body it touches.
    bool shapeCast(const Shape& shape, const Pose& start, Vec3 displacement, ShapeHit& hit, const QueryFilter& filter = {}) const;
    // Every body that overlaps the shape. Bodies up to `margin` away count, with negative depth.
    void overlap(const Shape& shape, const Pose& pose, FunctionRef<void(const OverlapHit&)> visit, const QueryFilter& filter = {}, f32 margin = 0.0f) const;
    bool overlaps(const Shape& shape, const Pose& pose, const QueryFilter& filter = {}) const;
    // Every body whose bounds overlap the box.
    void overlapBounds(const Aabb& box, FunctionRef<void(BodyId)> visit, const QueryFilter& filter = {}) const;

    // --- Determinism ---
    u64 stateHash() const;
    // The complete state of the simulation. Shape data is referred to, not copied.
    void saveState(Array<u8>& out) const;
    // False if the data is not from saveState() of a world in this process.
    bool restoreState(Span<const u8> data);

    // Shapes, joints, contacts and more as lines (see DebugDraw.h).
    void debugDraw(DebugDrawer& drawer, const DebugDrawOptions& options) const;

    struct Statistics {
        u32 pairs = 0;       // pairs of bodies whose bounds overlap
        u32 manifolds = 0;
        u32 islands = 0;     // awake
        u32 largestIsland = 0; // constraints
        u32 treeHeight = 0;
    };
    const Statistics& statistics() const { return m_statistics; }

private:
    struct Pair {
        u32 a, b;       // a < b
        u32 first = 0;  // manifolds
        u32 count = 0;
        bool touching = false;
        bool carried = false; // both bodies at rest: kept from the last step
        bool trigger = false;
        u64 key() const { return (static_cast<u64>(a) << 32) | b; }
    };

    BodyId idOf(u32 index) const { return BodyId{index, m_bodies[index].generation}; }
    bool moving(const Body& body) const; // awake and not static
    bool shouldCollide(u32 a, u32 b) const;
    bool accepts(const QueryFilter& filter, u32 index) const;
    void updateMass(Body& body, f32 mass);
    void updateProxy(u32 index, f32 dt);
    void wakeTouching(u32 index);
    void wakeIndex(u32 index);
    void removePairsOf(u32 index);
    const Pair* findPair(u32 a, u32 b) const;

    void substep(f32 dt);
    // The stages of substep(), in order.
    void integrate(f32 dt);
    void sweepContinuous(f32 dt);
    void findPairs();
    void findContacts(f32 dt);
    void updateEvents();
    void breakJoints();
    void solve(f32 dt);
    void updateSleeping(f32 dt);

    void parallelFor(u32 count, u32 batch, u32 minimum, FunctionRef<void(u32 begin, u32 end)> body) const;

    WorldDesc m_desc;
    Array<Body> m_bodies;
    Array<u32> m_freeBodies;
    u32 m_bodyCount = 0;
    Array<Joint> m_joints;
    Array<u32> m_freeJoints;
    u32 m_jointCount = 0;
    HashMap<u64, u32> m_jointedPairs; // body pairs that do not collide -> number of joints
    DynamicTree m_staticTree{0.0f};
    DynamicTree m_movingTree{0.05f};
    Array<Pair> m_pairs, m_previousPairs;
    Array<Manifold> m_manifolds, m_previousManifolds;
    Array<Contact> m_contacts;
    Array<ContactEvent> m_events, m_pendingEvents;
    Array<JointBreak> m_brokenJoints;
    Statistics m_statistics;
    f32 m_lastDt = 0.0f;
    // Scratch, kept to avoid allocations
    Array<Array<Pair>> m_pairBatches;
    Array<Array<Manifold>> m_manifoldBatches;
    Array<SolverBody> m_solverBodies;
    Array<u32> m_island;
};

} // namespace nt::physics
