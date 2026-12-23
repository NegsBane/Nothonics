#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/Profiler.h>
#include <Nothonics/Physics/World.h>
#ifdef NT_PHYSICS_JOBS
#include <Nothonics/Jobs/Jobs.h>
#endif

#include "Collision.h"
#include "Solver.h"

namespace nt::physics {

namespace {

constexpr f32 kSleepSpeed = 0.05f;        // m/s and rad/s
constexpr f32 kSleepTime = 0.5f;          // seconds of rest before sleeping
// What trembles without getting anywhere rests too: thin things that lie across others, wedged heaps.
constexpr f32 kStayDistance = 0.003f, kStayAngle = 0.015f; // m, radians
constexpr f32 kStayTime = 1.0f;           // seconds until that counts as rest
constexpr f32 kMatchDistance = 0.03f;     // contact points this close to an old one take over its impulses
constexpr u32 kColoredIslandSize = 512;   // islands with more constraints are solved color by color
constexpr u32 kColors = 64;

u64 pairKey(u32 a, u32 b) { return a < b ? (static_cast<u64>(a) << 32) | b : (static_cast<u64>(b) << 32) | a; }

f32 combine(f32 a, f32 b, CombineMode modeA, CombineMode modeB) {
    switch (modeA > modeB ? modeA : modeB) {
    case CombineMode::GeometricMean: return sqrt(a * b);
    case CombineMode::Average: return 0.5f * (a + b);
    case CombineMode::Minimum: return min(a, b);
    case CombineMode::Multiply: return a * b;
    case CombineMode::Maximum: return max(a, b);
    }
    return 0.0f;
}

// The radius of a ball around the center of mass that is inside the shape.
f32 innerRadius(const Shape& shape, Vec3 center) {
    switch (shape.type) {
    case Shape::Type::Sphere: return shape.sphere.radius;
    case Shape::Type::Capsule: return shape.capsule.radius;
    case Shape::Type::Box: return minComponent(shape.box.halfExtents);
    case Shape::Type::ConvexHull: {
        f32 r = kMaxF32;
        for (const HullFace& face : shape.hull->faces()) r = min(r, face.offset - dot(face.normal, center));
        return max(r, 0.0f);
    }
    case Shape::Type::Compound: {
        f32 r = kMaxF32;
        for (const CompoundData::Child& child : shape.compound->children()) r = min(r, innerRadius(child.shape, computeMassProperties(child.shape).center));
        return r;
    }
    default: return 0.0f;
    }
}

Mat3 worldInverseInertia(const Body& body) {
    const Mat3 r = body.rotation.toMat3();
    return r * body.inverseInertia * transpose(r);
}

u32 findRoot(Array<u32>& parent, u32 i) {
    while (parent[i] != i) {
        parent[i] = parent[parent[i]];
        i = parent[i];
    }
    return i;
}

} // namespace

World::World(const WorldDesc& desc, Allocator& allocator)
    : m_desc(desc), m_bodies(allocator), m_freeBodies(allocator), m_joints(allocator), m_freeJoints(allocator), m_jointedPairs(allocator),
      m_pairs(allocator), m_previousPairs(allocator), m_manifolds(allocator), m_previousManifolds(allocator), m_contacts(allocator), m_events(allocator),
      m_pendingEvents(allocator), m_pairBatches(allocator), m_manifoldBatches(allocator), m_solverBodies(allocator), m_island(allocator) {}

World::~World() = default;

void World::parallelFor(u32 count, u32 batch, u32 minimum, FunctionRef<void(u32 begin, u32 end)> body) const {
    if (count == 0) return;
#ifdef NT_PHYSICS_JOBS
    if (m_desc.multithreaded && count >= minimum && jobs::isInitialized() && !jobs::isSingleThreaded()) {
        jobs::parallelFor(count, batch, body, jobs::Priority::High, "physics");
        return;
    }
#else
    (void)minimum;
#endif
    // The same batches as in parallel: results are gathered per batch.
    for (u32 begin = 0; begin < count; begin += batch) body(begin, min(begin + batch, count));
}

// --- Bodies -----------------------------------------------------------------------------------------------

bool World::moving(const Body& body) const {
    if (!body.alive) return false;
    if (body.teleported) return true;
    if (body.type == BodyType::Dynamic) return body.awake;
    return body.type == BodyType::Kinematic && (body.velocity != Vec3{} || body.angularVelocity != Vec3{});
}

void World::updateMass(Body& body, f32 mass) {
    body.localCenter = {};
    body.inverseMass = 0.0f;
    body.inertia = body.inverseInertia = Mat3::scale(Vec3{});
    body.innerRadius = 0.0f;
    const MassProperties unit = computeMassProperties(body.shape, 1.0f);
    if (unit.mass > 0.0f) {
        body.localCenter = unit.center;
        body.innerRadius = innerRadius(body.shape, unit.center);
    }
    if (body.type != BodyType::Dynamic || mass <= 0.0f) return;
    NT_ASSERT(unit.mass > 0.0f, "Dynamic bodies need a solid shape (no triangle mesh or heightfield)");
    body.inverseMass = 1.0f / mass;
    if (unit.mass > 0.0f) {
        body.inertia = unit.inertia * (mass / unit.mass);
        if (!body.fixedRotation) body.inverseInertia = inverse(body.inertia);
    }
}

void World::updateProxy(u32 index, f32 dt) {
    Body& body = m_bodies[index];
    body.bounds = body.shape.bounds(body.pose());
    if (body.type == BodyType::Static) m_staticTree.move(body.proxy, body.bounds);
    else m_movingTree.move(body.proxy, body.bounds, body.velocity * dt);
}

BodyId World::createBody(const BodyDesc& desc) {
    u32 index;
    if (m_freeBodies.empty()) {
        index = m_bodies.size();
        m_bodies.push(Body{});
    } else {
        index = m_freeBodies.back();
        m_freeBodies.pop();
        const u32 generation = m_bodies[index].generation;
        m_bodies[index] = Body{};
        m_bodies[index].generation = generation;
    }
    Body& body = m_bodies[index];
    body.type = desc.type;
    body.trigger = desc.trigger;
    body.continuous = desc.continuous;
    body.allowSleeping = desc.allowSleeping;
    body.fixedRotation = desc.fixedRotation;
    body.alive = true;
    body.teleported = true;
    body.shape = desc.shape;
    body.position = body.previousPosition = desc.position;
    body.rotation = body.previousRotation = desc.rotation;
    body.velocity = desc.type == BodyType::Static ? Vec3{} : desc.velocity;
    body.angularVelocity = desc.type == BodyType::Static ? Vec3{} : desc.angularVelocity;
    body.gravityScale = desc.gravityScale;
    body.linearDamping = desc.linearDamping;
    body.angularDamping = desc.angularDamping;
    body.material = desc.material;
    body.material.restitution = clamp(desc.material.restitution, 0.0f, 1.0f);
    body.filter = desc.filter;
    body.userData = desc.userData;
    updateMass(body, desc.mass);
    body.bounds = body.shape.bounds(body.pose());
    body.proxy = (body.type == BodyType::Static ? m_staticTree : m_movingTree).insert(body.bounds, index);
    ++m_bodyCount;
    if (body.type != BodyType::Dynamic) wakeTouching(index);
    return idOf(index);
}

void World::destroyBody(BodyId id) {
    if (!alive(id)) return;
    const u32 index = id.index;
    wakeIndex(index);
    wakeTouching(index);
    for (u32 i = 0; i < m_joints.size(); ++i) {
        const Joint& j = m_joints[i];
        if (j.alive && (j.desc.a == id || j.desc.b == id)) destroyJoint(JointId{i, j.generation});
    }
    removePairsOf(index);
    Body& body = m_bodies[index];
    (body.type == BodyType::Static ? m_staticTree : m_movingTree).remove(body.proxy);
    body.alive = false;
    ++body.generation;
    m_freeBodies.push(index);
    --m_bodyCount;
}

void World::clear() {
    m_bodies.clear();
    m_freeBodies.clear();
    m_bodyCount = 0;
    m_joints.clear();
    m_freeJoints.clear();
    m_jointCount = 0;
    m_jointedPairs.clear();
    m_staticTree.clear();
    m_movingTree.clear();
    m_pairs.clear();
    m_previousPairs.clear();
    m_manifolds.clear();
    m_previousManifolds.clear();
    m_contacts.clear();
    m_events.clear();
    m_pendingEvents.clear();
    m_brokenJoints.clear();
    m_statistics = {};
}

void World::forEachBody(FunctionRef<void(BodyId, const Body&)> visit) const {
    for (u32 i = 0; i < m_bodies.size(); ++i) {
        if (m_bodies[i].alive) visit(idOf(i), m_bodies[i]);
    }
}

u32 World::awakeBodyCount() const {
    u32 count = 0;
    for (const Body& body : m_bodies) count += body.alive && body.type == BodyType::Dynamic && body.awake ? 1u : 0u;
    return count;
}

void World::setPose(BodyId id, const Pose& pose) {
    Body& body = m_bodies[id.index];
    wakeTouching(id.index);
    body.position = body.previousPosition = pose.position;
    body.rotation = body.previousRotation = pose.rotation;
    body.teleported = true;
    updateProxy(id.index, 0.0f);
    wakeIndex(id.index);
    wakeTouching(id.index);
}

void World::nudge(BodyId id, Vec3 offset, Vec3 turn) {
    Body& body = m_bodies[id.index];
    const Vec3 center = body.centerOfMass() + offset;
    body.rotation = rotated(body.rotation, turn);
    body.position = center - body.rotation.rotate(body.localCenter);
    updateProxy(id.index, 0.0f);
}

void World::setVelocity(BodyId id, Vec3 velocity) {
    Body& body = m_bodies[id.index];
    if (body.type == BodyType::Static) return;
    if (velocity != body.velocity) wakeIndex(id.index);
    body.velocity = velocity;
}

void World::setAngularVelocity(BodyId id, Vec3 velocity) {
    Body& body = m_bodies[id.index];
    if (body.type == BodyType::Static) return;
    if (velocity != body.angularVelocity) wakeIndex(id.index);
    body.angularVelocity = velocity;
}

void World::moveKinematic(BodyId id, const Pose& target, f32 dt) {
    Body& body = m_bodies[id.index];
    NT_ASSERT(body.type == BodyType::Kinematic, "moveKinematic() is for kinematic bodies");
    if (dt <= 0.0f) return;
    Quat delta = target.rotation * conjugate(body.rotation);
    if (delta.w < 0.0f) delta = -delta;
    Vec3 axis;
    f32 angle;
    delta.toAxisAngle(axis, angle);
    body.angularVelocity = angle > 1e-6f ? axis * (angle / dt) : Vec3{};
    body.velocity = (target.toWorld(body.localCenter) - body.centerOfMass()) / dt;
}

void World::setShape(BodyId id, const Shape& shape) {
    Body& body = m_bodies[id.index];
    const f32 mass = body.mass();
    wakeTouching(id.index);
    body.shape = shape;
    updateMass(body, mass);
    body.teleported = true;
    updateProxy(id.index, 0.0f);
    wakeIndex(id.index);
    wakeTouching(id.index);
}

void World::setFilter(BodyId id, const CollisionFilter& filter) {
    m_bodies[id.index].filter = filter;
    m_bodies[id.index].teleported = true;
    wakeIndex(id.index);
    wakeTouching(id.index);
}

void World::setType(BodyId id, BodyType type, f32 mass) {
    const u32 index = id.index;
    Body& body = m_bodies[index];
    wakeIndex(index);
    wakeTouching(index);
    if ((body.type == BodyType::Static) != (type == BodyType::Static)) {
        (body.type == BodyType::Static ? m_staticTree : m_movingTree).remove(body.proxy);
        body.proxy = (type == BodyType::Static ? m_staticTree : m_movingTree).insert(body.bounds, index);
    }
    body.type = type;
    if (type != BodyType::Dynamic) body.velocity = body.angularVelocity = {};
    body.force = body.torque = {};
    updateMass(body, mass);
    body.awake = true;
    body.stillTime = 0.0f;
    body.teleported = true;
}

void World::applyForce(BodyId id, Vec3 force) {
    wakeIndex(id.index);
    m_bodies[id.index].force += force;
}
void World::applyForceAt(BodyId id, Vec3 force, Vec3 worldPoint) {
    wakeIndex(id.index);
    Body& body = m_bodies[id.index];
    body.force += force;
    body.torque += cross(worldPoint - body.centerOfMass(), force);
}
void World::applyTorque(BodyId id, Vec3 torque) {
    wakeIndex(id.index);
    m_bodies[id.index].torque += torque;
}
void World::applyImpulse(BodyId id, Vec3 impulse) {
    wakeIndex(id.index);
    Body& body = m_bodies[id.index];
    body.velocity += impulse * body.inverseMass;
}
void World::applyImpulseAt(BodyId id, Vec3 impulse, Vec3 worldPoint) {
    applyImpulse(id, impulse);
    applyAngularImpulse(id, cross(worldPoint - m_bodies[id.index].centerOfMass(), impulse));
}
void World::applyAngularImpulse(BodyId id, Vec3 impulse) {
    wakeIndex(id.index);
    Body& body = m_bodies[id.index];
    if (body.inverseMass > 0.0f) body.angularVelocity += worldInverseInertia(body) * impulse;
}

void World::wake(BodyId id) { wakeIndex(id.index); }

void World::wakeIndex(u32 index) {
    m_bodies[index].stillTime = 0.0f;
    if (m_bodies[index].awake) return;
    // Everything that fell asleep with it.
    u32 i = index;
    do {
        Body& body = m_bodies[i];
        const u32 next = body.sleepNext;
        body.awake = true;
        body.stillTime = 0.0f;
        body.sleepNext = BodyId::kInvalid;
        i = next;
    } while (i != BodyId::kInvalid && i != index);
}

void World::wakeTouching(u32 index) {
    m_movingTree.query(m_bodies[index].bounds.inflated(2.0f * kContactMargin), [&](u32 other) {
        if (other != index && !m_bodies[other].awake) wakeIndex(other);
        return true;
    });
}

void World::setGravity(Vec3 gravity) {
    if (gravity == m_desc.gravity) return;
    m_desc.gravity = gravity;
    for (u32 i = 0; i < m_bodies.size(); ++i) {
        if (m_bodies[i].alive) wakeIndex(i);
    }
}

// --- Joints -----------------------------------------------------------------------------------------------

JointId World::createJoint(const JointDesc& desc) {
    NT_ASSERT(alive(desc.b) && (!desc.a.valid() || alive(desc.a)), "The joint's bodies do not exist");
    u32 index;
    if (m_freeJoints.empty()) {
        index = m_joints.size();
        m_joints.push(Joint{});
    } else {
        index = m_freeJoints.back();
        m_freeJoints.pop();
        const u32 generation = m_joints[index].generation;
        m_joints[index] = Joint{};
        m_joints[index].generation = generation;
    }
    Joint& joint = m_joints[index];
    joint.desc = desc;
    joint.alive = true;
    auto toLocal = [&](BodyId id, const Pose& world) {
        if (!id.valid()) return world;
        const Body& body = m_bodies[id.index];
        return inverse(Pose{body.centerOfMass(), body.rotation}) * world;
    };
    joint.localFrameA = toLocal(desc.a, desc.frameA);
    joint.localFrameB = toLocal(desc.b, desc.frameB);
    if (desc.a.valid()) {
        wakeIndex(desc.a.index);
        if (!desc.collideConnected) ++m_jointedPairs[pairKey(desc.a.index, desc.b.index)];
    }
    wakeIndex(desc.b.index);
    ++m_jointCount;
    return JointId{index, joint.generation};
}

void World::destroyJoint(JointId id) {
    if (!alive(id)) return;
    Joint& joint = m_joints[id.index];
    if (joint.desc.a.valid()) {
        wakeIndex(joint.desc.a.index);
        if (!joint.desc.collideConnected) {
            const u64 key = pairKey(joint.desc.a.index, joint.desc.b.index);
            if (u32* count = m_jointedPairs.find(key); count && --*count == 0) m_jointedPairs.remove(key);
        }
    }
    wakeIndex(joint.desc.b.index);
    joint.alive = false;
    ++joint.generation;
    m_freeJoints.push(id.index);
    --m_jointCount;
}

void World::jointPosition(JointId id, Vec3& linear, Vec3& angular) const {
    const Joint& joint = m_joints[id.index];
    auto toWorld = [&](BodyId body, const Pose& local) {
        if (!body.valid()) return local;
        const Body& b = m_bodies[body.index];
        return Pose{b.centerOfMass(), b.rotation} * local;
    };
    jointCoordinates(toWorld(joint.desc.a, joint.localFrameA), toWorld(joint.desc.b, joint.localFrameB), linear, angular);
}
f32 World::hingeAngle(JointId id) const {
    Vec3 linear, angular;
    jointPosition(id, linear, angular);
    return angular.x;
}
void World::jointLoad(JointId id, f32& force, f32& torque) const {
    const Joint& joint = m_joints[id.index];
    const f32* i = joint.impulses; // limits and locks, then motors
    const f32 rate = m_lastDt > 0.0f ? 1.0f / m_lastDt : 0.0f;
    force = length(Vec3{i[0] + i[6], i[1] + i[7], i[2] + i[8]}) * rate;
    torque = length(Vec3{i[3] + i[9], i[4] + i[10], i[5] + i[11]}) * rate;
}

void World::breakJoints() {
    for (u32 i = 0; i < m_joints.size(); ++i) {
        const Joint& joint = m_joints[i];
        if (!joint.alive || (joint.desc.breakForce == kMaxF32 && joint.desc.breakTorque == kMaxF32)) continue;
        JointBreak broken{JointId{i, joint.generation}, joint.desc.a, joint.desc.b};
        jointLoad(broken.joint, broken.force, broken.torque);
        if (broken.force <= joint.desc.breakForce && broken.torque <= joint.desc.breakTorque) continue;
        m_brokenJoints.push(broken);
        destroyJoint(broken.joint);
    }
}

void World::shiftOrigin(Vec3 offset) {
    for (Body& body : m_bodies) {
        if (!body.alive) continue;
        body.position -= offset;
        body.previousPosition -= offset;
        body.stayPosition -= offset;
        body.bounds = body.shape.bounds(body.pose());
    }
    m_staticTree.translate(-offset);
    m_movingTree.translate(-offset);
    for (Joint& joint : m_joints) {
        if (joint.alive && !joint.desc.a.valid()) joint.localFrameA.position -= offset;
    }
    for (Contact& contact : m_contacts) {
        for (Vec3& point : contact.points) point -= offset;
    }
}

f32 World::sliderPosition(JointId id) const {
    Vec3 linear, angular;
    jointPosition(id, linear, angular);
    return linear.x;
}

// --- Step -------------------------------------------------------------------------------------------------

void World::step(f32 dt) {
    if (dt <= 0.0f) return;
    NT_PROFILE_ZONE("physics::World::step");
    m_events.clear();
    for (const ContactEvent& event : m_pendingEvents) m_events.push(event);
    m_pendingEvents.clear();
    m_brokenJoints.clear();
    const u32 substeps = max(m_desc.substeps, 1u);
    for (u32 i = 0; i < substeps; ++i) substep(dt / static_cast<f32>(substeps));
    for (Body& body : m_bodies) body.force = body.torque = Vec3{};
}

void World::substep(f32 dt) {
    integrate(dt);
    sweepContinuous(dt);
    for (u32 i = 0; i < m_bodies.size(); ++i) {
        if (moving(m_bodies[i])) updateProxy(i, dt);
    }
    findPairs();
    findContacts(dt);
    updateEvents();
    solve(dt);
    updateSleeping(dt);
    m_statistics.pairs = m_pairs.size();
    m_statistics.manifolds = m_manifolds.size();
    m_statistics.treeHeight = m_movingTree.height();
    for (Body& body : m_bodies) body.teleported = false;
    m_lastDt = dt;
    breakJoints();
}

void World::integrate(f32 dt) {
    const f32 halfDtSquared = 0.5f * dt * dt;
    parallelFor(m_bodies.size(), 128, 512, [&](u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) {
            Body& body = m_bodies[i];
            if (!body.alive || body.type == BodyType::Static) continue;
            body.previousPosition = body.position;
            body.previousRotation = body.rotation;
            const bool centered = body.localCenter == Vec3{};
            Vec3 center = centered ? body.position : body.centerOfMass();
            if (body.type == BodyType::Kinematic) {
                center += body.velocity * dt;
                if (body.angularVelocity != Vec3{}) body.rotation = rotated(body.rotation, body.angularVelocity * dt);
            } else {
                if (!body.awake) continue;
                const Vec3 acceleration = m_desc.gravity * body.gravityScale + body.force * body.inverseMass;
                // Falling freely, the exact solution for constant acceleration. Something that holds the
                // body has already been taken into account in its velocity.
                center += body.supported ? body.velocity * dt : body.velocity * dt + acceleration * halfDtSquared;
                body.velocity += acceleration * dt;
                if (body.linearDamping > 0.0f) body.velocity *= 1.0f / (1.0f + dt * body.linearDamping);
                if (body.fixedRotation) {
                    body.angularVelocity = {};
                } else {
                    if (body.angularVelocity != Vec3{}) body.rotation = rotated(body.rotation, body.angularVelocity * dt);
                    // Gyroscopic torque, implicitly (one Newton step in the body's axes): stable for any spin.
                    const Mat3& inertia = body.inertia;
                    if (inertia(0, 0) != inertia(1, 1) || inertia(1, 1) != inertia(2, 2)) {
                        const Vec3 w = conjugate(body.rotation).rotate(body.angularVelocity);
                        const Vec3 momentum = inertia * w;
                        const Vec3 f = cross(w, momentum) * dt;
                        Mat3 jacobian;
                        for (u32 k = 0; k < 3; ++k) {
                            Vec3 e{};
                            e[k] = 1.0f;
                            jacobian.columns[k] = inertia.columns[k] + (cross(w, inertia.columns[k]) - cross(momentum, e)) * dt;
                        }
                        body.angularVelocity = body.rotation.rotate(w - inverse(jacobian) * f);
                    }
                    if (body.torque != Vec3{}) body.angularVelocity += worldInverseInertia(body) * body.torque * dt;
                    if (body.angularDamping > 0.0f) body.angularVelocity *= 1.0f / (1.0f + dt * body.angularDamping);
                }
                body.supported = false;
            }
            body.position = centered ? center : center - body.rotation.rotate(body.localCenter);
        }
    });
}

// Bodies marked continuous that moved far: a small ball inside each is swept along its path; where it
// hits, the body is set back to where its surface touches.
void World::sweepContinuous(f32) {
    for (u32 i = 0; i < m_bodies.size(); ++i) {
        Body& body = m_bodies[i];
        if (!body.continuous || body.trigger || body.innerRadius <= 0.0f || body.type != BodyType::Dynamic || !moving(body)) continue;
        const Vec3 start = Pose{body.previousPosition, body.previousRotation}.toWorld(body.localCenter);
        const Vec3 travel = body.centerOfMass() - start;
        if (length(travel) < 0.5f * body.innerRadius) continue;
        const f32 coreRadius = 0.4f * body.innerRadius;
        const Shape core = Shape::makeSphere(coreRadius);
        Aabb swept = Aabb::fromCenterExtents(start, Vec3{coreRadius});
        swept.expand(Aabb::fromCenterExtents(start + travel, Vec3{coreRadius}));
        f32 best = 1.0f;
        u32 hit = BodyId::kInvalid;
        auto test = [&](u32 j) {
            if (j == i || !shouldCollide(i, j) || m_bodies[j].trigger) return true;
            const Body& other = m_bodies[j];
            const Vec3 relative = travel - (other.position - other.previousPosition);
            collision::CastResult r;
            const Pose otherPose{other.type == BodyType::Static ? other.position : other.previousPosition, other.rotation};
            if (!collision::castShape(core, Pose{start, {}}, relative, other.shape, otherPose, r)) return true;
            const f32 closing = -dot(r.normal, relative);
            const f32 back = closing > 0.0f ? (0.98f * body.innerRadius - coreRadius) / closing : 0.0f;
            const f32 t = max(r.t - back, 0.0f);
            if (t < best) {
                best = t;
                hit = j;
            }
            return true;
        };
        m_staticTree.query(swept, test);
        m_movingTree.query(swept, test);
        if (hit == BodyId::kInvalid) continue;
        body.position = lerp(body.previousPosition, body.position, best);
        Body& other = m_bodies[hit];
        if (other.type == BodyType::Dynamic && other.awake) other.position = lerp(other.previousPosition, other.position, best);
    }
}

bool World::shouldCollide(u32 a, u32 b) const {
    const Body& ba = m_bodies[a];
    const Body& bb = m_bodies[b];
    const bool dynamic = ba.type == BodyType::Dynamic || bb.type == BodyType::Dynamic;
    if (ba.trigger || bb.trigger) {
        if (ba.type == BodyType::Static && bb.type == BodyType::Static) return false;
    } else if (!dynamic) {
        return false;
    }
    if (!ba.filter.accepts(bb.filter)) return false;
    return m_jointedPairs.empty() || !m_jointedPairs.contains(pairKey(a, b));
}

void World::findPairs() {
    NT_PROFILE_ZONE("physics broadphase");
    Array<Pair> pairs = static_cast<Array<Pair>&&>(m_previousPairs);
    m_previousPairs = static_cast<Array<Pair>&&>(m_pairs);
    pairs.clear();
    constexpr u32 kBatch = 64;
    const u32 count = m_bodies.size();
    const u32 batches = (count + kBatch - 1) / kBatch;
    if (m_pairBatches.size() < batches) m_pairBatches.resize(batches);
    parallelFor(count, kBatch, 256, [&](u32 begin, u32 end) {
        Array<Pair>& found = m_pairBatches[begin / kBatch];
        found.clear();
        for (u32 i = begin; i < end; ++i) {
            const Body& body = m_bodies[i];
            if (!moving(body)) continue;
            const Aabb box = body.bounds.inflated(kContactMargin);
            auto visit = [&](u32 j) {
                if (j == i) return true;
                const Body& other = m_bodies[j];
                if (j < i && moving(other)) return true; // found from the other side
                if (!nt::overlaps(box, other.bounds) || !shouldCollide(i, j)) return true;
                Pair pair{min(i, j), max(i, j)};
                pair.trigger = body.trigger || other.trigger;
                found.push(pair);
                return true;
            };
            m_staticTree.query(box, visit);
            m_movingTree.query(box, visit);
        }
    });
    for (u32 i = 0; i < batches; ++i) {
        for (const Pair& pair : m_pairBatches[i]) pairs.push(pair);
    }
    // Pairs at rest stay as they are.
    for (const Pair& pair : m_previousPairs) {
        if (moving(m_bodies[pair.a]) || moving(m_bodies[pair.b])) continue;
        Pair carried = pair;
        carried.carried = true;
        pairs.push(carried);
    }
    sort(pairs.span(), [](const Pair& x, const Pair& y) { return x.key() < y.key(); });
    m_pairs = static_cast<Array<Pair>&&>(pairs);
}

namespace {

template <typename Pair>
const Pair* binarySearch(const Array<Pair>& pairs, u64 key) {
    u32 low = 0, high = pairs.size();
    while (low < high) {
        const u32 middle = (low + high) / 2;
        if (pairs[middle].key() < key) low = middle + 1;
        else high = middle;
    }
    return low < pairs.size() && pairs[low].key() == key ? &pairs[low] : nullptr;
}

} // namespace

const World::Pair* World::findPair(u32 a, u32 b) const { return binarySearch(m_pairs, pairKey(a, b)); }

bool World::touching(BodyId a, BodyId b) const {
    if (!alive(a) || !alive(b)) return false;
    const Pair* pair = findPair(a.index, b.index);
    return pair && pair->touching;
}

void World::findContacts(f32 dt) {
    NT_PROFILE_ZONE("physics narrowphase");
    Array<Manifold> manifolds = static_cast<Array<Manifold>&&>(m_previousManifolds);
    m_previousManifolds = static_cast<Array<Manifold>&&>(m_manifolds);
    manifolds.clear();
    constexpr u32 kBatch = 32;
    const u32 batches = (m_pairs.size() + kBatch - 1) / kBatch;
    if (m_manifoldBatches.size() < batches) m_manifoldBatches.resize(batches);
    const f32 warmScale = m_lastDt > 0.0f ? dt / m_lastDt : 0.0f;
    parallelFor(m_pairs.size(), kBatch, 64, [&](u32 begin, u32 end) {
        Array<Manifold>& found = m_manifoldBatches[begin / kBatch];
        found.clear();
        for (u32 i = begin; i < end; ++i) {
            Pair& pair = m_pairs[i];
            if (pair.carried) {
                const u32 first = pair.first;
                pair.first = found.size();
                for (u32 k = 0; k < pair.count; ++k) found.push(m_previousManifolds[first + k]);
                continue;
            }
            const Body& a = m_bodies[pair.a];
            const Body& b = m_bodies[pair.b];
            const Pair* old = binarySearch(m_previousPairs, pair.key());
            collision::ManifoldSet set;
            collision::collide(a.shape, a.pose(), b.shape, b.pose(), pair.trigger ? 0.0f : kContactMargin, set);
            pair.first = found.size();
            pair.count = 0;
            // A pair that touches stays touching until it is clearly apart, so that events do not flicker.
            const f32 apart = old && old->touching && !pair.trigger ? kContactMargin : 0.0f;
            for (u32 m = 0; m < set.count; ++m) {
                const collision::Manifold& source = set.items[m];
                pair.touching |= source.depth() >= -apart;
                if (pair.trigger) continue;
                Manifold& manifold = found.push(Manifold{});
                ++pair.count;
                manifold.a = pair.a;
                manifold.b = pair.b;
                manifold.normal = source.normal;
                manifold.friction = combine(a.material.friction, b.material.friction, a.material.frictionCombine, b.material.frictionCombine);
                manifold.restitution = combine(a.material.restitution, b.material.restitution, a.material.restitutionCombine, b.material.restitutionCombine);
                manifold.rollingFriction = max(a.material.rollingFriction, b.material.rollingFriction);
                manifold.count = source.count;
                const Vec3 centerA = a.centerOfMass(), centerB = b.centerOfMass();
                const Quat toA = conjugate(a.rotation), toB = conjugate(b.rotation);
                for (u32 k = 0; k < source.count; ++k) {
                    const collision::ManifoldPoint& p = source.points[k];
                    ManifoldPointState& q = manifold.points[k];
                    const Vec3 half = source.normal * (0.5f * p.separation);
                    q.localA = toA.rotate(p.position - half - centerA);
                    q.localB = toB.rotate(p.position + half - centerB);
                    q.separation = p.separation;
                }
                if (!old) continue;
                // Take over the impulses of last step's points near these (each used once).
                u32 used[collision::kMaxManifolds] = {};
                for (u32 k = 0; k < manifold.count; ++k) {
                    ManifoldPointState& q = manifold.points[k];
                    f32 nearest = kMatchDistance * kMatchDistance;
                    const ManifoldPointState* match = nullptr;
                    u32 matchManifold = 0, matchPoint = 0;
                    for (u32 om = 0; om < old->count; ++om) {
                        const Manifold& previous = m_previousManifolds[old->first + om];
                        if (dot(previous.normal, manifold.normal) < 0.9f) continue;
                        for (u32 op = 0; op < previous.count; ++op) {
                            if (used[om] & (1u << op)) continue;
                            const f32 d = min(distanceSquared(previous.points[op].localA, q.localA), distanceSquared(previous.points[op].localB, q.localB));
                            if (d < nearest) {
                                nearest = d;
                                match = &previous.points[op];
                                matchManifold = om;
                                matchPoint = op;
                            }
                        }
                    }
                    if (!match) continue;
                    used[matchManifold] |= 1u << matchPoint;
                    q.normalImpulse = match->normalImpulse * warmScale;
                    q.frictionImpulse = match->frictionImpulse * warmScale;
                    if (k == 0) manifold.rollingImpulse = m_previousManifolds[old->first + matchManifold].rollingImpulse * warmScale;
                }
            }
        }
    });
    for (u32 i = 0; i < batches; ++i) {
        const u32 base = manifolds.size();
        for (const Manifold& manifold : m_manifoldBatches[i]) manifolds.push(manifold);
        for (u32 k = i * kBatch; k < min((i + 1) * kBatch, m_pairs.size()); ++k) m_pairs[k].first += base;
    }
    m_manifolds = static_cast<Array<Manifold>&&>(manifolds);
}

void World::updateEvents() {
    // Both lists are sorted by key.
    u32 p = 0;
    for (const Pair& pair : m_pairs) {
        for (; p < m_previousPairs.size() && m_previousPairs[p].key() < pair.key(); ++p) {
            const Pair& gone = m_previousPairs[p];
            if (gone.touching) m_events.push(ContactEvent{ContactEvent::Type::End, gone.trigger, idOf(gone.a), idOf(gone.b)});
        }
        const bool before = p < m_previousPairs.size() && m_previousPairs[p].key() == pair.key() && m_previousPairs[p].touching;
        if (p < m_previousPairs.size() && m_previousPairs[p].key() == pair.key()) ++p;
        if (pair.touching != before) {
            m_events.push(ContactEvent{pair.touching ? ContactEvent::Type::Begin : ContactEvent::Type::End, pair.trigger, idOf(pair.a), idOf(pair.b)});
        }
        // Touching a moving body wakes a sleeping one.
        if (pair.touching && !pair.trigger && !pair.carried) {
            if (!m_bodies[pair.a].awake) wakeIndex(pair.a);
            if (!m_bodies[pair.b].awake) wakeIndex(pair.b);
        }
    }
    for (; p < m_previousPairs.size(); ++p) {
        const Pair& gone = m_previousPairs[p];
        if (gone.touching) m_events.push(ContactEvent{ContactEvent::Type::End, gone.trigger, idOf(gone.a), idOf(gone.b)});
    }
}

void World::removePairsOf(u32 index) {
    for (u32 i = 0; i < m_pairs.size();) {
        const Pair& pair = m_pairs[i];
        if (pair.a != index && pair.b != index) {
            ++i;
            continue;
        }
        if (pair.touching) m_pendingEvents.push(ContactEvent{ContactEvent::Type::End, pair.trigger, idOf(pair.a), idOf(pair.b)});
        m_pairs.removeAt(i); // its manifolds stay, unused, until the next step
    }
    for (u32 i = 0; i < m_contacts.size();) {
        if (m_contacts[i].a.index == index || m_contacts[i].b.index == index) m_contacts.removeAt(i);
        else ++i;
    }
}

void World::solve(f32 dt) {
    NT_PROFILE_ZONE("physics solver");
    // Below this closing speed a contact is resting (no bounce). It must exceed the speed gravity adds
    // in one step, or a resting body would bounce on every step.
    const f32 restingSpeed = 2.0f * length(m_desc.gravity) * dt + 0.01f;
    const u32 bodyCount = m_bodies.size();
    m_solverBodies.resize(bodyCount + 1); // the last one stands for the world (joints to nothing)
    m_solverBodies[bodyCount] = SolverBody{};
    m_solverBodies[bodyCount].inverseInertia = Mat3::scale(Vec3{});
    m_island.resize(bodyCount);
    parallelFor(bodyCount, 128, 512, [&](u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) {
            const Body& body = m_bodies[i];
            m_island[i] = i;
            if (!body.alive) continue;
            SolverBody& s = m_solverBodies[i];
            s.velocity = body.velocity;
            s.angularVelocity = body.angularVelocity;
            s.center = body.centerOfMass();
            s.rotation = body.rotation;
            s.dynamic = body.type == BodyType::Dynamic && body.awake && body.inverseMass > 0.0f;
            s.inverseMass = s.dynamic ? body.inverseMass : 0.0f;
            s.inverseInertia = s.dynamic ? worldInverseInertia(body) : Mat3::scale(Vec3{});
        }
    });
    SolverBody* bodies = m_solverBodies.data();

    // Islands: dynamic bodies connected by contacts and joints.
    struct Constraint {
        u32 a, b;
        u32 index; // manifold, or joint rows
        bool joint;
    };
    Array<Constraint> constraints;
    Array<u32> jointIndices;
    auto connect = [&](u32 a, u32 b, u32 index, bool joint) {
        if (!bodies[a].dynamic && !bodies[b].dynamic) return false;
        constraints.push(Constraint{a, b, index, joint});
        if (bodies[a].dynamic && bodies[b].dynamic) {
            const u32 ra = findRoot(m_island, a), rb = findRoot(m_island, b);
            if (ra != rb) m_island[max(ra, rb)] = min(ra, rb);
        }
        return true;
    };
    for (u32 i = 0; i < m_joints.size(); ++i) {
        const Joint& joint = m_joints[i];
        if (!joint.alive) continue;
        const u32 a = joint.desc.a.valid() ? joint.desc.a.index : bodyCount;
        // A joint to a moving body keeps the other one awake.
        for (u32 side = 0; side < 2; ++side) {
            const u32 self = side == 0 ? a : joint.desc.b.index, other = side == 0 ? joint.desc.b.index : a;
            if (self == bodyCount || other == bodyCount || !moving(m_bodies[other]) || m_bodies[self].awake) continue;
            wakeIndex(self); // it joins in from the next step on
        }
        if (connect(a, joint.desc.b.index, jointIndices.size(), true)) jointIndices.push(i);
    }
    for (u32 i = 0; i < m_pairs.size(); ++i) {
        for (u32 k = 0; k < m_pairs[i].count; ++k) connect(m_pairs[i].a, m_pairs[i].b, m_pairs[i].first + k, false);
    }
    // Sort the constraints by island (counting sort, keeping their order within each).
    Array<u32> islandOf, islandStart;
    islandOf.resize(constraints.size());
    Array<u32> islandIndex;
    islandIndex.resize(bodyCount);
    for (u32& i : islandIndex) i = kMaxU32;
    u32 islandCount = 0;
    for (u32 i = 0; i < constraints.size(); ++i) {
        const Constraint& c = constraints[i];
        const u32 root = findRoot(m_island, bodies[c.a].dynamic ? c.a : c.b);
        if (islandIndex[root] == kMaxU32) islandIndex[root] = islandCount++;
        islandOf[i] = islandIndex[root];
    }
    islandStart.resize(islandCount + 1);
    for (u32 i : islandOf) ++islandStart[i + 1];
    m_statistics.islands = islandCount;
    m_statistics.largestIsland = 0;
    for (u32 i = 0; i < islandCount; ++i) {
        m_statistics.largestIsland = max(m_statistics.largestIsland, islandStart[i + 1]);
        islandStart[i + 1] += islandStart[i];
    }
    Array<Constraint> sorted;
    sorted.resize(constraints.size());
    {
        Array<u32> cursor = islandStart;
        for (u32 i = 0; i < constraints.size(); ++i) sorted[cursor[islandOf[i]]++] = constraints[i];
    }

    Array<JointRows> rows;
    rows.resize(jointIndices.size());
    const f32 warmScale = m_lastDt > 0.0f ? dt / m_lastDt : 0.0f;
    parallelFor(sorted.size(), 64, 256, [&](u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) {
            const Constraint& c = sorted[i];
            if (!c.joint) {
                prepareContact(m_manifolds[c.index], bodies, dt, restingSpeed);
                continue;
            }
            Joint& joint = m_joints[jointIndices[c.index]];
            for (f32& impulse : joint.impulses) impulse *= warmScale;
            prepareJoint(joint, c.a, c.b, bodies, dt, rows[c.index]);
        }
    });

    enum class Stage : u8 { WarmStart, Velocity, Position };
    auto run = [&](const Constraint& c, Stage stage) {
        if (c.joint) {
            JointRows& r = rows[c.index];
            if (stage == Stage::WarmStart) warmStartJoint(r, bodies[c.a], bodies[c.b]);
            else if (stage == Stage::Velocity) solveJointVelocity(r, bodies[c.a], bodies[c.b]);
            else solveJointPosition(m_joints[jointIndices[c.index]], bodies[c.a], bodies[c.b]);
        } else {
            Manifold& m = m_manifolds[c.index];
            if (stage == Stage::WarmStart) warmStartContact(m, bodies);
            else if (stage == Stage::Velocity) solveContactVelocity(m, bodies);
            else solveContactPosition(m, bodies);
        }
    };
    auto iterate = [&](auto&& sweep) {
        // Alternating the order carries corrections through stacks and chains in both directions.
        sweep(Stage::WarmStart, false);
        for (u32 i = 0; i < m_desc.velocityIterations; ++i) sweep(Stage::Velocity, (i & 1) != 0);
        for (u32 i = 0; i < m_desc.positionIterations; ++i) sweep(Stage::Position, (i & 1) != 0);
    };
    // Small islands in parallel with each other.
    parallelFor(islandCount, 8, 16, [&](u32 begin, u32 end) {
        for (u32 island = begin; island < end; ++island) {
            const u32 first = islandStart[island], last = islandStart[island + 1];
            if (last - first > kColoredIslandSize) continue;
            iterate([&](Stage stage, bool reverse) {
                for (u32 i = first; i < last; ++i) run(sorted[reverse ? last - 1 - (i - first) : i], stage);
            });
        }
    });
    // Large ones by color: constraints of one color share no body, so they can be solved in any order.
    for (u32 island = 0; island < islandCount; ++island) {
        const u32 first = islandStart[island], count = islandStart[island + 1] - first;
        if (count <= kColoredIslandSize) continue;
        Array<u64> usedColors;
        usedColors.resize(bodyCount + 1);
        Array<u8> color;
        color.resize(count);
        u32 colorStart[kColors + 1] = {};
        for (u32 i = 0; i < count; ++i) {
            const Constraint& c = sorted[first + i];
            const u64 used = (bodies[c.a].dynamic ? usedColors[c.a] : 0) | (bodies[c.b].dynamic ? usedColors[c.b] : 0);
            const u32 free = ~used == 0 ? kColors - 1 : min(static_cast<u32>(__builtin_ctzll(~used)), kColors - 1);
            const u64 bit = 1ull << free;
            usedColors[c.a] |= bit;
            usedColors[c.b] |= bit;
            color[i] = static_cast<u8>(free);
            ++colorStart[free + 1];
        }
        for (u32 c = 0; c < kColors; ++c) colorStart[c + 1] += colorStart[c];
        Array<Constraint> byColor;
        byColor.resize(count);
        u32 cursor[kColors];
        for (u32 c = 0; c < kColors; ++c) cursor[c] = colorStart[c];
        for (u32 i = 0; i < count; ++i) byColor[cursor[color[i]]++] = sorted[first + i];
        iterate([&](Stage stage, bool reverse) {
            for (u32 k = 0; k < kColors; ++k) {
                const u32 c = reverse ? kColors - 1 - k : k;
                const u32 start = colorStart[c], size = colorStart[c + 1] - start;
                if (size == 0) continue;
                // The last color holds what did not fit: one after the other.
                parallelFor(size, 32, c == kColors - 1 ? kMaxU32 : 128, [&](u32 begin, u32 end) {
                    for (u32 i = begin; i < end; ++i) run(byColor[start + i], stage);
                });
            }
        });
    }

    // Write back.
    parallelFor(bodyCount, 128, 512, [&](u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) {
            const SolverBody& s = bodies[i];
            Body& body = m_bodies[i];
            if (!body.alive || !s.dynamic) continue;
            body.velocity = s.velocity;
            body.angularVelocity = s.angularVelocity;
            body.rotation = s.rotation;
            body.position = body.localCenter == Vec3{} ? s.center : s.center - s.rotation.rotate(body.localCenter);
        }
    });
    for (const Constraint& c : constraints) {
        bool holds = c.joint;
        if (c.joint) {
            Joint& joint = m_joints[jointIndices[c.index]];
            for (f32& impulse : joint.impulses) impulse = 0.0f;
            for (u32 i = 0; i < rows[c.index].count; ++i) joint.impulses[rows[c.index].rows[i].slot] = rows[c.index].rows[i].impulse;
        } else {
            Manifold& m = m_manifolds[c.index];
            finishContact(m);
            for (u32 i = 0; i < m.count; ++i) holds |= m.points[i].normalImpulse > 0.0f;
        }
        if (!holds) continue;
        if (c.a < bodyCount) m_bodies[c.a].supported = true;
        m_bodies[c.b].supported = true;
    }

    m_contacts.clear();
    for (const Pair& pair : m_pairs) {
        if (pair.carried) continue;
        for (u32 k = 0; k < pair.count; ++k) {
            const Manifold& m = m_manifolds[pair.first + k];
            Contact contact{idOf(pair.a), idOf(pair.b), m.normal, 0.0f, m.approachSpeed, {}, 0, 0.0f};
            bool touches = false;
            const Body& a = m_bodies[pair.a];
            for (u32 i = 0; i < m.count; ++i) {
                contact.impulse += m.points[i].normalImpulse;
                if (m.points[i].separation > 0.0f) continue;
                touches = true;
                contact.depth = max(contact.depth, -m.points[i].separation);
                contact.points[contact.pointCount++] = a.centerOfMass() + a.rotation.rotate(m.points[i].localA);
            }
            if (touches) m_contacts.push(contact);
        }
    }
}

void World::updateSleeping(f32 dt) {
    const u32 count = m_bodies.size();
    for (u32 i = 0; i < count; ++i) {
        Body& body = m_bodies[i];
        if (!body.alive || !moving(body)) continue;
        updateProxy(i, 0.0f); // the solver moved it a little
        if (body.type != BodyType::Dynamic) continue;
        if (body.supported && distanceSquared(body.position, body.stayPosition) < kStayDistance * kStayDistance &&
            1.0f - abs(dot(body.rotation, body.stayRotation)) < kStayAngle * kStayAngle / 8.0f) {
            body.stayTime += dt;
        } else {
            body.stayPosition = body.position;
            body.stayRotation = body.rotation;
            body.stayTime = 0.0f;
        }
        const bool still = body.stayTime >= kStayTime || (lengthSquared(body.velocity) < kSleepSpeed * kSleepSpeed && lengthSquared(body.angularVelocity) < kSleepSpeed * kSleepSpeed);
        body.stillTime = still && body.allowSleeping && !body.teleported ? body.stillTime + dt : 0.0f;
    }
    if (!m_desc.allowSleeping) return;
    // Nothing sleeps on a moving platform.
    for (const Pair& pair : m_pairs) {
        if (!pair.touching || pair.trigger || pair.carried) continue;
        const Body &a = m_bodies[pair.a], &b = m_bodies[pair.b];
        if (a.type == BodyType::Kinematic && moving(a)) m_bodies[pair.b].stillTime = 0.0f;
        if (b.type == BodyType::Kinematic && moving(b)) m_bodies[pair.a].stillTime = 0.0f;
    }
    // An island sleeps when all of it has been still for long enough.
    Array<f32> rest;
    rest.resize(count);
    for (f32& r : rest) r = kMaxF32;
    auto active = [&](u32 i) { return m_bodies[i].alive && m_bodies[i].type == BodyType::Dynamic && m_bodies[i].awake; };
    for (u32 i = 0; i < count; ++i) {
        if (!active(i)) continue;
        const u32 root = findRoot(m_island, i);
        rest[root] = min(rest[root], m_bodies[i].stillTime);
    }
    Array<u32> last, first; // of each island's ring
    last.resize(count);
    first.resize(count);
    for (u32& l : last) l = BodyId::kInvalid;
    for (u32 i = 0; i < count; ++i) {
        if (!active(i)) continue;
        const u32 root = findRoot(m_island, i);
        if (rest[root] < kSleepTime) continue;
        Body& body = m_bodies[i];
        body.awake = false;
        body.velocity = body.angularVelocity = Vec3{};
        if (last[root] == BodyId::kInvalid) first[root] = i;
        else m_bodies[last[root]].sleepNext = i;
        last[root] = i;
        body.sleepNext = first[root];
    }
}

// --- Determinism ------------------------------------------------------------------------------------------

u64 World::stateHash() const {
    u64 hash = 0x6E6F74686F6E6963ull;
    auto add = [&](const auto& value) { hash = hash64(&value, sizeof(value), hash); };
    for (u32 i = 0; i < m_bodies.size(); ++i) {
        const Body& body = m_bodies[i];
        if (!body.alive) continue;
        add(i);
        add(body.position);
        add(body.rotation);
        add(body.velocity);
        add(body.angularVelocity);
        add(body.stillTime);
        const u32 awake = body.awake ? 1u : 0u;
        add(awake);
    }
    for (const Pair& pair : m_pairs) {
        for (u32 k = 0; k < pair.count; ++k) {
            const Manifold& m = m_manifolds[pair.first + k];
            for (u32 i = 0; i < m.count; ++i) add(m.points[i].normalImpulse);
        }
    }
    return hash;
}

namespace {

constexpr u32 kStateMagic = 0x3253504Eu; // "NPS2"

template <typename T>
void writeRaw(Array<u8>& out, const T* items, u32 count) {
    const u8* bytes = reinterpret_cast<const u8*>(items);
    const u32 start = out.size(), size = static_cast<u32>(sizeof(T)) * count;
    out.resize(start + size);
    if (size > 0) copyMemory(out.data() + start, bytes, size);
}
template <typename T>
void writeArray(Array<u8>& out, const Array<T>& items) {
    static_assert(kIsTriviallyCopyable<T>);
    const u32 count = items.size();
    writeRaw(out, &count, 1);
    writeRaw(out, items.data(), count);
}

struct StateReader {
    Span<const u8> data;
    usize offset = 0;
    bool ok = true;

    template <typename T>
    void raw(T* items, u32 count) {
        const usize size = sizeof(T) * static_cast<usize>(count);
        if (!ok || data.size() - offset < size) {
            ok = false;
            return;
        }
        if (size > 0) copyMemory(items, data.data() + offset, size);
        offset += size;
    }
    template <typename T>
    void array(Array<T>& items) {
        u32 count = 0;
        raw(&count, 1);
        if (!ok || (data.size() - offset) / sizeof(T) < count) {
            ok = false;
            return;
        }
        items.clear();
        items.resize(count);
        raw(items.data(), count);
    }
};

} // namespace

void World::saveState(Array<u8>& out) const {
    out.clear();
    const u32 header[2] = {kStateMagic, static_cast<u32>(sizeof(Body))};
    writeRaw(out, header, 2);
    writeRaw(out, &m_desc, 1);
    writeRaw(out, &m_lastDt, 1);
    writeArray(out, m_bodies);
    writeArray(out, m_freeBodies);
    writeArray(out, m_joints);
    writeArray(out, m_freeJoints);
    writeArray(out, m_pairs);
    writeArray(out, m_manifolds);
    writeArray(out, m_pendingEvents);
}

bool World::restoreState(Span<const u8> data) {
    StateReader reader{data};
    u32 header[2] = {};
    reader.raw(header, 2);
    if (!reader.ok || header[0] != kStateMagic || header[1] != sizeof(Body)) return false;
    clear();
    reader.raw(&m_desc, 1);
    reader.raw(&m_lastDt, 1);
    reader.array(m_bodies);
    reader.array(m_freeBodies);
    reader.array(m_joints);
    reader.array(m_freeJoints);
    reader.array(m_pairs);
    reader.array(m_manifolds);
    reader.array(m_pendingEvents);
    if (!reader.ok) {
        clear();
        return false;
    }
    for (u32 i = 0; i < m_bodies.size(); ++i) {
        Body& body = m_bodies[i];
        if (!body.alive) continue;
        ++m_bodyCount;
        body.proxy = (body.type == BodyType::Static ? m_staticTree : m_movingTree).insert(body.bounds, i);
    }
    for (const Joint& joint : m_joints) {
        if (!joint.alive) continue;
        ++m_jointCount;
        if (joint.desc.a.valid() && !joint.desc.collideConnected) ++m_jointedPairs[pairKey(joint.desc.a.index, joint.desc.b.index)];
    }
    return true;
}

} // namespace nt::physics
