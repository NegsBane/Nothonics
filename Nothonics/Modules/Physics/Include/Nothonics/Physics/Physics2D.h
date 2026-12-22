#pragma once

#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Physics/Body.h>
#include <Nothonics/Physics/DebugDraw.h>
#include <Nothonics/Physics/DynamicTree.h>
#include <Nothonics/Physics/World.h>

// Rigid bodies in the plane, for 2D games. Independent of the 3D World, but with the same conventions:
// meters, seconds, kilograms, +y up, angles counterclockwise.
//
//   World2D world;
//   const BodyId ground = world.createBody({.type = BodyType::Static});
//   world.addChain(ground, terrainPoints);
//   const BodyId crate = world.createBody({.position = {0, 5}}, Shape2D::makeBox({0.5f, 0.5f}));
//   world.step(1.0f / 60.0f);
namespace nt::physics {

struct Pose2D {
    Vec2 position{};
    Vec2 rotation{1, 0}; // cosine and sine of the angle

    static Pose2D fromAngle(Vec2 position, f32 angle);
    Vec2 rotate(Vec2 v) const { return {rotation.x * v.x - rotation.y * v.y, rotation.y * v.x + rotation.x * v.y}; }
    Vec2 unrotate(Vec2 v) const { return {rotation.x * v.x + rotation.y * v.y, rotation.x * v.y - rotation.y * v.x}; }
    Vec2 toWorld(Vec2 p) const { return position + rotate(p); }
    Vec2 toLocal(Vec2 p) const { return unrotate(p - position); }
};

// The hull of up to 8 points, rounded by a radius: circles have 1 point, capsules and segments 2.
struct Shape2D {
    static constexpr u32 kMaxPoints = 8;
    enum class Type : u8 { Circle, Capsule, Polygon, Segment };

    Type type = Type::Circle;
    bool oneSided = false;              // chain segments collide on their left side only
    bool hasPrevious = false, hasNext = false;
    u32 count = 1;
    f32 radius = 0.0f;
    Vec2 points[kMaxPoints];            // counterclockwise
    Vec2 normals[kMaxPoints];           // of the edge from point i to the next
    Vec2 previous{}, next{};            // the chain's neighboring points, so that corners do not catch

    static Shape2D makeCircle(f32 radius, Vec2 center = {});
    static Shape2D makeCapsule(Vec2 a, Vec2 b, f32 radius);
    static Shape2D makeBox(Vec2 halfExtents, Vec2 center = {}, f32 angle = 0.0f, f32 radius = 0.0f);
    // The convex hull of the points. At most 8 corners are kept.
    static Shape2D makePolygon(Span<const Vec2> points, f32 radius = 0.0f);
    static Shape2D makeSegment(Vec2 a, Vec2 b);

    Aabb bounds(const Pose2D& pose) const; // z = 0
    bool contains(Vec2 localPoint) const;
};

struct MassProperties2D {
    f32 mass = 0.0f;
    Vec2 center{};
    f32 inertia = 0.0f; // about the center
};
MassProperties2D computeMassProperties(const Shape2D& shape, f32 density);

struct Manifold2D {
    struct Point {
        Vec2 position; // halfway between the surfaces
        f32 separation;
        u32 id;        // which features touch: the same from step to step
    };
    Vec2 normal; // from a toward b
    Point points[2];
    u32 count = 0;
};
// Contact points closer than `margin`.
Manifold2D collide(const Shape2D& a, const Pose2D& poseA, const Shape2D& b, const Pose2D& poseB, f32 margin = 0.0f);
// Distance between the surfaces (0 when they overlap) and the closest points of the unrounded shapes.
f32 distance(const Shape2D& a, const Pose2D& poseA, const Shape2D& b, const Pose2D& poseB, Vec2* onA = nullptr, Vec2* onB = nullptr);

struct Body2DDesc {
    BodyType type = BodyType::Dynamic;
    Vec2 position{};
    f32 angle = 0.0f;
    Vec2 velocity{};
    f32 angularVelocity = 0.0f;
    f32 gravityScale = 1.0f;
    f32 linearDamping = 0.0f;
    f32 angularDamping = 0.05f;
    bool fixedRotation = false;
    bool continuous = true;  // cannot pass through static and kinematic bodies, however fast
    bool bullet = false;     // nor through dynamic ones
    bool allowSleeping = true;
    u64 userData = 0;
};

struct Shape2DDesc {
    f32 density = 1.0f; // kg per square meter
    Material material;
    CollisionFilter filter;
    bool trigger = false; // detects overlaps but does not collide
    bool oneWay = false;  // a platform: only stops what comes from its body's +y side
    u64 userData = 0;
};

struct Body2D {
    BodyType type = BodyType::Dynamic;
    bool alive = false, awake = true, fixedRotation = false, continuous = true, bullet = false, allowSleeping = true;
    u32 generation = 0;
    Pose2D pose;          // of the body's origin
    f32 angle = 0.0f;     // not wrapped
    Vec2 velocity{};      // of the center of mass
    f32 angularVelocity = 0.0f;
    Vec2 force{};         // accumulated for the next step
    f32 torque = 0.0f;
    f32 mass = 0.0f, inverseMass = 0.0f;
    f32 inertia = 0.0f, inverseInertia = 0.0f;
    Vec2 localCenter{};
    f32 gravityScale = 1.0f, linearDamping = 0.0f, angularDamping = 0.0f;
    u64 userData = 0;
    Array<u32> shapes;
    // Internal
    Vec2 center{};        // of mass, world space
    Vec2 moved{};         // during the step
    Vec2 turned{1, 0};
    f32 turnedAngle = 0.0f;
    f32 stillTime = 0.0f;
    f32 extent = 0.0f;      // farthest point from the center
    f32 innerRadius = 0.0f; // nothing passes unnoticed below this distance per step
    bool placed = true;     // by hand since the last step

    Vec2 velocityAt(Vec2 p) const {
        const Vec2 r = p - center;
        return {velocity.x - angularVelocity * r.y, velocity.y + angularVelocity * r.x};
    }
};

enum class Joint2DType : u8 {
    Revolute,  // turns about a point: hinges, wheels without suspension, ragdolls
    Prismatic, // slides along an axis
    Distance,  // rods, ropes and springs between two points
    Weld,      // glued, or springy
    Wheel,     // slides along an axis on a spring and turns freely: suspension
    Target,    // pulls a point of the body to a moving target: dragging with the mouse
};

struct Joint2DDesc {
    Joint2DType type = Joint2DType::Revolute;
    BodyId a; // invalid: the world
    BodyId b;
    Vec2 anchorA{}, anchorB{}; // world space, at creation
    Vec2 axis{1, 0};           // world space, turns with a
    bool collide = false;      // between the two bodies

    // Revolute: angle of b relative to its starting angle; Prismatic and Wheel: position along the axis;
    // Distance: length.
    bool limited = false;
    f32 lower = 0.0f, upper = 0.0f;
    // Revolute and Wheel: angular speed and torque; Prismatic: speed and force.
    bool motor = false;
    f32 motorSpeed = 0.0f, maxMotor = 0.0f;
    // Spring towards `rest` (Revolute, Prismatic, Wheel, Distance), or how soft the joint is (Weld, Target).
    f32 frequency = 0.0f, dampingRatio = 0.7f;
    f32 rest = 0.0f;
    f32 maxForce = kMaxF32; // Target
    // The joint breaks when it has to hold more: newtons and newton meters.
    f32 breakForce = kMaxF32, breakTorque = kMaxF32;

    static Joint2DDesc revolute(BodyId a, BodyId b, Vec2 point);
    static Joint2DDesc prismatic(BodyId a, BodyId b, Vec2 point, Vec2 axis);
    static Joint2DDesc distance(BodyId a, BodyId b, Vec2 pointA, Vec2 pointB);                    // a rod
    static Joint2DDesc rope(BodyId a, BodyId b, Vec2 pointA, Vec2 pointB, f32 maxLength);
    static Joint2DDesc spring(BodyId a, BodyId b, Vec2 pointA, Vec2 pointB, f32 frequency, f32 dampingRatio);
    static Joint2DDesc weld(BodyId a, BodyId b, Vec2 point, f32 frequency = 0.0f, f32 dampingRatio = 1.0f);
    static Joint2DDesc wheel(BodyId a, BodyId b, Vec2 point, Vec2 axis, f32 frequency = 2.0f, f32 dampingRatio = 0.7f);
    static Joint2DDesc target(BodyId b, Vec2 point, f32 maxForce, f32 frequency = 5.0f, f32 dampingRatio = 1.0f);
};

struct Joint2D {
    Joint2DDesc desc; // limits, motor, spring and rest may be changed at any time (wake the bodies)
    Vec2 localA{}, localB{}, localAxis{1, 0};
    f32 referenceAngle = 0.0f;
    f32 impulses[8] = {};
    u32 generation = 0;
    bool alive = false;
};

struct Contact2D {
    BodyId a, b;
    u32 shapeA = 0, shapeB = 0;
    Manifold2D manifold;
    f32 impulses[2] = {}; // along the normal, during the last step (N s)
};

struct ContactEvent2D {
    enum class Type : u8 { Begin, End };
    Type type;
    bool trigger;
    BodyId a, b;
    u32 shapeA, shapeB;
};

struct RayHit2D {
    BodyId body;
    u32 shape = 0;
    f32 distance = 0.0f;
    Vec2 position{}, normal{};
};

struct World2DDesc {
    Vec2 gravity{0.0f, -9.80665f};
    u32 substeps = 4;       // more: stiffer stacks and joints
    f32 maxPushSpeed = 3.0f; // m/s, at which overlapping bodies are pushed apart
    bool allowSleeping = true;
};

// The solver takes several small steps and treats contacts and joints as very stiff, damped springs
// ("soft steps"): tall stacks and long chains stay together. Deterministic: the same calls give the
// same bits on every platform.
class World2D {
public:
    explicit World2D(const World2DDesc& desc = {});

    // --- Bodies and shapes ---
    BodyId createBody(const Body2DDesc& desc);
    BodyId createBody(const Body2DDesc& desc, const Shape2D& shape, const Shape2DDesc& shapeDesc = {});
    void destroyBody(BodyId id); // with its shapes and joints
    // Shapes make up the body's mass. Returns the shape's id.
    u32 addShape(BodyId body, const Shape2D& shape, const Shape2DDesc& desc = {});
    void removeShape(u32 shape);
    // Ground from connected segments, solid on the right side: list the points from left to right for a
    // floor, clockwise around an island. Things slide over the corners without catching.
    void addChain(BodyId body, Span<const Vec2> points, bool loop = false, const Shape2DDesc& desc = {});

    bool alive(BodyId id) const { return id.index < m_bodies.size() && m_bodies[id.index].alive && m_bodies[id.index].generation == id.generation; }
    const Body2D& body(BodyId id) const { return m_bodies[id.index]; }
    Body2D& body(BodyId id) { return m_bodies[id.index]; }
    u32 bodyCount() const { return m_bodyCount; }
    Vec2 position(BodyId id) const { return m_bodies[id.index].pose.position; }
    f32 angle(BodyId id) const { return m_bodies[id.index].angle; }
    Vec2 velocity(BodyId id) const { return m_bodies[id.index].velocity; }
    f32 angularVelocity(BodyId id) const { return m_bodies[id.index].angularVelocity; }
    void setPose(BodyId id, Vec2 position, f32 angle); // teleports
    void setType(BodyId id, BodyType type); // keeps joints; stops the body unless it becomes dynamic
    void setVelocity(BodyId id, Vec2 velocity, f32 angularVelocity);
    void applyForce(BodyId id, Vec2 force) { wake(id), m_bodies[id.index].force += force; }
    void applyTorque(BodyId id, f32 torque) { wake(id), m_bodies[id.index].torque += torque; }
    void applyImpulse(BodyId id, Vec2 impulse);
    void applyImpulseAt(BodyId id, Vec2 impulse, Vec2 worldPoint);
    void wake(BodyId id);

    // --- Joints ---
    JointId createJoint(const Joint2DDesc& desc);
    void destroyJoint(JointId id);
    bool alive(JointId id) const { return id.index < m_joints.size() && m_joints[id.index].alive && m_joints[id.index].generation == id.generation; }
    Joint2D& joint(JointId id) { return m_joints[id.index]; }
    f32 jointPosition(JointId id) const; // angle, position along the axis, or length
    void setTarget(JointId id, Vec2 target) { m_joints[id.index].localA = target, wake(m_joints[id.index].desc.b); }

    void jointLoad(JointId id, f32& force, f32& torque) const; // held at the end of the last step
    Span<const JointBreak> brokenJoints() const { return m_brokenJoints.span(); } // of the last step

    // --- Simulation ---
    void step(f32 dt);
    void shiftOrigin(Vec2 offset); // see World::shiftOrigin
    Span<const Contact2D> contacts() const { return m_touching.span(); } // of awake bodies
    Span<const ContactEvent2D> events() const { return m_events.span(); } // of the last step
    Vec2 gravity() const { return m_desc.gravity; }
    void setGravity(Vec2 gravity);
    u64 stateHash() const;

    // --- Queries --- (QueryFilter::ignore is a body of this world)
    bool raycast(Vec2 origin, Vec2 direction, f32 maxDistance, RayHit2D& hit, const QueryFilter& filter = {}) const;
    // Moves a shape along `displacement`: the fraction until it touches something, in hit.distance.
    bool shapeCast(const Shape2D& shape, const Pose2D& pose, Vec2 displacement, RayHit2D& hit, const QueryFilter& filter = {}) const;
    void overlap(const Shape2D& shape, const Pose2D& pose, FunctionRef<bool(BodyId, u32 shape)> visit, const QueryFilter& filter = {}) const;
    BodyId bodyAt(Vec2 point, const QueryFilter& filter = {}) const;

    void debugDraw(DebugDrawer& drawer, const DebugDrawOptions& options = {}) const;

private:
    struct ShapeSlot {
        Shape2D shape;
        Shape2DDesc desc;
        u32 body = 0;
        u32 proxy = DynamicTree::kNull;
        bool alive = false;
    };
    struct ContactSlot {
        u64 key = 0; // the shapes, smaller index first
        BodyId a, b;
        Manifold2D manifold;
        f32 normalImpulse[2] = {}, tangentImpulse[2] = {};
        f32 rollingImpulse = 0.0f;
        f32 friction = 0.0f, restitution = 0.0f, rolling = 0.0f;
        bool touching = false, trigger = false;
        bool passing = false; // through a one-way platform
        u32 shapeA() const { return static_cast<u32>(key >> 32); }
        u32 shapeB() const { return static_cast<u32>(key); }
    };

    void updateMass(u32 body);
    void updateProxies(u32 body, f32 dt);
    void wakeIndex(u32 body);
    void wakeTouching(u32 body);
    void dropContacts(u32 shape);
    void findPairs();
    void collidePairs(f32 dt);
    void wakeAndGroup();
    void solve(f32 dt);
    void solveJoint(Joint2D& joint, f32 h, bool useBias);
    void warmStartJoint(Joint2D& joint);
    void sweep(u32 body);
    bool accepts(const ShapeSlot& slot, const QueryFilter& filter) const;
    u32 root(u32 body);
    bool moving(const Body2D& b) const { return b.alive && b.awake && b.type != BodyType::Static; }

    World2DDesc m_desc;
    Array<Body2D> m_bodies; // 0: the world itself
    Array<u32> m_freeBodies;
    Array<ShapeSlot> m_shapes;
    Array<u32> m_freeShapes;
    Array<Joint2D> m_joints;
    Array<u32> m_freeJoints;
    DynamicTree m_tree{0.05f};
    Array<ContactSlot> m_contacts, m_nextContacts; // sorted by key
    Array<u64> m_pairs;
    Array<u32> m_parent; // union-find
    Array<Contact2D> m_touching;
    Array<ContactEvent2D> m_events, m_pendingEnds;
    Array<JointBreak> m_brokenJoints;
    HashSet<u64> m_unjoined; // pairs of bodies whose joints keep them from colliding
    u32 m_bodyCount = 0;
    f32 m_lastSubstep = 0.0f;
};

} // namespace nt::physics
