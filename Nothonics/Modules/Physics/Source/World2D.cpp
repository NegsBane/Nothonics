#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Hash.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Physics/Physics2D.h>

namespace nt::physics {

namespace {

constexpr f32 kSlop = 0.005f;
constexpr f32 kMargin = 4.0f * kSlop;       // contacts are found this early
constexpr f32 kRestitutionSpeed = 1.0f;     // slower impacts do not bounce
constexpr f32 kSleepSpeed = 0.05f, kSleepTime = 0.5f;

f32 cross2(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }
Vec2 cross2(f32 w, Vec2 v) { return {-w * v.y, w * v.x}; }
Vec2 turn(Vec2 q, Vec2 v) { return {q.x * v.x - q.y * v.y, q.y * v.x + q.x * v.y}; }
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

// A constraint as an implicitly integrated spring and damper: stable at any stiffness.
struct Softness {
    f32 biasRate = 0.0f, massScale = 1.0f, impulseScale = 0.0f;

    static Softness make(f32 frequency, f32 dampingRatio, f32 h) {
        if (frequency <= 0.0f) return {};
        const f32 omega = kTwoPi * frequency;
        const f32 a1 = 2.0f * dampingRatio + h * omega, a2 = h * omega * a1, a3 = 1.0f / (1.0f + a2);
        return {omega / a1, a2 * a3, a3};
    }
};

struct ContactRow {
    Vec2 rA, rB;
    f32 separation; // without the arms
    f32 normalMass, tangentMass;
    f32 normalImpulse, tangentImpulse;
    f32 approach; // relative velocity at the start
    f32 largest = 0.0f, total = 0.0f;
};
struct ContactRows {
    u32 contact;
    Body2D *a, *b;
    Vec2 n;
    ContactRow points[2];
    u32 count;
    Softness soft;
    f32 rollingMass;
};

void applyImpulseTo(Body2D& a, Body2D& b, Vec2 p, Vec2 rA, Vec2 rB) {
    a.velocity -= p * a.inverseMass;
    a.angularVelocity -= a.inverseInertia * cross2(rA, p);
    b.velocity += p * b.inverseMass;
    b.angularVelocity += b.inverseInertia * cross2(rB, p);
}

void solveContact(ContactRows& c, const f32 friction, const f32 rolling, f32& rollingImpulse, f32 h, f32 maxPush, bool useBias) {
    Body2D &a = *c.a, &b = *c.b;
    const Vec2 moved = b.moved - a.moved;
    f32 load = 0.0f;
    for (u32 i = 0; i < c.count; ++i) {
        ContactRow& p = c.points[i];
        const f32 s = dot(moved + turn(b.turned, p.rB) - turn(a.turned, p.rA), c.n) + p.separation;
        f32 bias = 0.0f, massScale = 1.0f, impulseScale = 0.0f;
        if (s > 0.0f) {
            bias = s / h; // may close the gap
        } else if (useBias) {
            bias = max(c.soft.biasRate * s, -maxPush);
            massScale = c.soft.massScale;
            impulseScale = c.soft.impulseScale;
        }
        const Vec2 dv = b.velocity + cross2(b.angularVelocity, p.rB) - a.velocity - cross2(a.angularVelocity, p.rA);
        const f32 impulse = -p.normalMass * massScale * (dot(dv, c.n) + bias) - impulseScale * p.normalImpulse;
        const f32 next = max(p.normalImpulse + impulse, 0.0f);
        applyImpulseTo(a, b, c.n * (next - p.normalImpulse), p.rA, p.rB);
        p.normalImpulse = next;
        p.largest = max(p.largest, next);
        load += next;
    }
    const Vec2 t{c.n.y, -c.n.x};
    for (u32 i = 0; i < c.count; ++i) {
        ContactRow& p = c.points[i];
        const Vec2 dv = b.velocity + cross2(b.angularVelocity, p.rB) - a.velocity - cross2(a.angularVelocity, p.rA);
        const f32 limit = friction * p.normalImpulse;
        const f32 next = clamp(p.tangentImpulse - p.tangentMass * dot(dv, t), -limit, limit);
        applyImpulseTo(a, b, t * (next - p.tangentImpulse), p.rA, p.rB);
        p.tangentImpulse = next;
    }
    if (rolling > 0.0f) {
        const f32 limit = rolling * load;
        const f32 next = clamp(rollingImpulse - c.rollingMass * (b.angularVelocity - a.angularVelocity), -limit, limit);
        a.angularVelocity -= a.inverseInertia * (next - rollingImpulse);
        b.angularVelocity += b.inverseInertia * (next - rollingImpulse);
        rollingImpulse = next;
    }
}

// How far a shape can move before it touches another: 1 if it does not.
f32 castShapes(const Shape2D& moving, Pose2D pose, Vec2 displacement, const Shape2D& other, const Pose2D& otherPose, Vec2& point, Vec2& normal) {
    constexpr f32 kTarget = 0.1f * kSlop;
    const Vec2 start = pose.position;
    f32 t = 0.0f;
    for (u32 i = 0; i < 48; ++i) {
        pose.position = start + displacement * t;
        Vec2 p, q;
        const f32 d = distance(moving, pose, other, otherPose, &p, &q);
        const f32 cores = length(p - q);
        if (d <= 0.0f && (t == 0.0f || cores <= 0.0f)) {
            if (t > 0.0f) return t; // stepped onto the core of a sharp shape
            const Manifold2D m = collide(other, otherPose, moving, pose, kSlop);
            normal = m.count > 0 ? m.normal : normalize(-displacement);
            point = m.count > 0 ? m.points[0].position : start;
            return 0.0f;
        }
        const Vec2 n = cores > 0.0f ? (p - q) / cores : normal;
        normal = n;
        point = q + n * other.radius;
        if (d <= 1.5f * kTarget) return t;
        const f32 closing = -dot(displacement, n);
        if (closing <= 0.0f) return 1.0f;
        t += (d - kTarget) / closing;
        if (t >= 1.0f) return 1.0f;
    }
    return t;
}

} // namespace

// --- Bodies -----------------------------------------------------------------------------------------------

World2D::World2D(const World2DDesc& desc) : m_desc(desc) {
    m_bodies.push(Body2D{});
    m_bodies[0].type = BodyType::Static;
}

BodyId World2D::createBody(const Body2DDesc& desc) {
    u32 index;
    if (!m_freeBodies.empty()) {
        index = m_freeBodies.back();
        m_freeBodies.pop();
    } else {
        index = m_bodies.size();
        m_bodies.push(Body2D{});
    }
    const u32 generation = m_bodies[index].generation + 1;
    Body2D b;
    b.type = desc.type;
    b.alive = true;
    b.fixedRotation = desc.fixedRotation;
    b.continuous = desc.continuous;
    b.bullet = desc.bullet;
    b.allowSleeping = desc.allowSleeping;
    b.generation = generation;
    b.pose = Pose2D::fromAngle(desc.position, desc.angle);
    b.angle = desc.angle;
    b.velocity = desc.type == BodyType::Static ? Vec2{} : desc.velocity;
    b.angularVelocity = desc.type == BodyType::Static ? 0.0f : desc.angularVelocity;
    b.gravityScale = desc.gravityScale;
    b.linearDamping = desc.linearDamping;
    b.angularDamping = desc.angularDamping;
    b.userData = desc.userData;
    b.center = desc.position;
    m_bodies[index] = move(b);
    updateMass(index);
    ++m_bodyCount;
    return BodyId{index, generation};
}

BodyId World2D::createBody(const Body2DDesc& desc, const Shape2D& shape, const Shape2DDesc& shapeDesc) {
    const BodyId id = createBody(desc);
    addShape(id, shape, shapeDesc);
    return id;
}

void World2D::destroyBody(BodyId id) {
    if (!alive(id)) return;
    for (u32 j = 0; j < m_joints.size(); ++j) {
        if (m_joints[j].alive && (m_joints[j].desc.a == id || m_joints[j].desc.b == id)) destroyJoint(JointId{j, m_joints[j].generation});
    }
    wakeTouching(id.index);
    while (!m_bodies[id.index].shapes.empty()) removeShape(m_bodies[id.index].shapes.back());
    m_bodies[id.index].alive = false;
    m_freeBodies.push(id.index);
    --m_bodyCount;
}

u32 World2D::addShape(BodyId body, const Shape2D& shape, const Shape2DDesc& desc) {
    u32 index;
    if (!m_freeShapes.empty()) {
        index = m_freeShapes.back();
        m_freeShapes.pop();
    } else {
        index = m_shapes.size();
        m_shapes.push(ShapeSlot{});
    }
    ShapeSlot& slot = m_shapes[index];
    slot = ShapeSlot{shape, desc, body.index, DynamicTree::kNull, true};
    slot.proxy = m_tree.insert(shape.bounds(m_bodies[body.index].pose), index);
    m_bodies[body.index].shapes.push(index);
    m_bodies[body.index].placed = true;
    updateMass(body.index);
    wakeIndex(body.index);
    return index;
}

void World2D::removeShape(u32 shape) {
    ShapeSlot& slot = m_shapes[shape];
    if (!slot.alive) return;
    wakeTouching(slot.body);
    dropContacts(shape);
    m_tree.remove(slot.proxy);
    slot.alive = false;
    Array<u32>& shapes = m_bodies[slot.body].shapes;
    for (u32 i = 0; i < shapes.size(); ++i) {
        if (shapes[i] != shape) continue;
        shapes.removeAt(i);
        break;
    }
    m_freeShapes.push(shape);
    updateMass(slot.body);
    wakeIndex(slot.body);
}

void World2D::addChain(BodyId body, Span<const Vec2> points, bool loop, const Shape2DDesc& desc) {
    const u32 count = static_cast<u32>(points.size());
    if (count < 2) return;
    const u32 segments = loop ? count : count - 1;
    for (u32 i = 0; i < segments; ++i) {
        Shape2D s = Shape2D::makeSegment(points[i], points[(i + 1) % count]);
        s.oneSided = true;
        s.hasPrevious = loop || i > 0;
        s.hasNext = loop || i + 2 < count;
        if (s.hasPrevious) s.previous = points[(i + count - 1) % count];
        if (s.hasNext) s.next = points[(i + 2) % count];
        addShape(body, s, desc);
    }
}

void World2D::dropContacts(u32 shape) {
    u32 kept = 0;
    for (u32 i = 0; i < m_contacts.size(); ++i) {
        ContactSlot& c = m_contacts[i];
        if (c.shapeA() == shape || c.shapeB() == shape) {
            if (c.touching) m_pendingEnds.push(ContactEvent2D{ContactEvent2D::Type::End, c.trigger, c.a, c.b, c.shapeA(), c.shapeB()});
            continue;
        }
        if (kept != i) m_contacts[kept] = c;
        ++kept;
    }
    m_contacts.resize(kept);
}

void World2D::updateMass(u32 index) {
    Body2D& b = m_bodies[index];
    const Vec2 before = b.center;
    b.mass = b.inverseMass = b.inertia = b.inverseInertia = 0.0f;
    b.localCenter = {};
    b.extent = 0.0f;
    b.innerRadius = kMaxF32;
    Array<MassProperties2D> parts;
    for (const u32 s : b.shapes) {
        const MassProperties2D m = computeMassProperties(m_shapes[s].shape, m_shapes[s].desc.density);
        parts.push(m);
        b.mass += m.mass;
        b.localCenter += m.center * m.mass;
        const Shape2D& shape = m_shapes[s].shape;
        f32 inner = shape.radius;
        if (shape.count > 2) {
            f32 nearest = kMaxF32;
            for (u32 i = 0; i < shape.count; ++i) nearest = min(nearest, dot(shape.normals[i], shape.points[i] - m.center));
            inner += nearest;
        }
        b.innerRadius = min(b.innerRadius, inner);
    }
    if (b.mass > 0.0f) b.localCenter = b.localCenter / b.mass;
    for (const MassProperties2D& m : parts) b.inertia += m.inertia + m.mass * distanceSquared(m.center, b.localCenter);
    for (const u32 s : b.shapes) {
        const Shape2D& shape = m_shapes[s].shape;
        for (u32 i = 0; i < shape.count; ++i) b.extent = max(b.extent, length(shape.points[i] - b.localCenter) + shape.radius);
    }
    if (b.type == BodyType::Dynamic) {
        if (b.mass <= 0.0f) b.mass = 1.0f;
        b.inverseMass = 1.0f / b.mass;
        if (!b.fixedRotation && b.inertia > 0.0f) b.inverseInertia = 1.0f / b.inertia;
    }
    b.center = b.pose.toWorld(b.localCenter);
    b.velocity += cross2(b.angularVelocity, b.center - before); // the same motion, seen from the new center
}

void World2D::updateProxies(u32 index, f32 dt) {
    const Body2D& b = m_bodies[index];
    const Vec3 ahead{b.velocity * dt, 0.0f};
    for (const u32 s : b.shapes) m_tree.move(m_shapes[s].proxy, m_shapes[s].shape.bounds(b.pose), ahead);
}

void World2D::setPose(BodyId id, Vec2 position, f32 angle) {
    Body2D& b = m_bodies[id.index];
    wakeTouching(id.index);
    b.pose = Pose2D::fromAngle(position, angle);
    b.angle = angle;
    b.center = b.pose.toWorld(b.localCenter);
    b.placed = true;
    updateProxies(id.index, 0.0f);
    wakeIndex(id.index);
}
void World2D::setType(BodyId id, BodyType type) {
    Body2D& b = m_bodies[id.index];
    wakeTouching(id.index);
    b.type = type;
    if (type != BodyType::Dynamic) b.velocity = {}, b.angularVelocity = 0.0f;
    b.force = {}, b.torque = 0.0f;
    updateMass(id.index);
    b.placed = true;
    b.awake = true;
    b.stillTime = 0.0f;
}
void World2D::setVelocity(BodyId id, Vec2 velocity, f32 angularVelocity) {
    Body2D& b = m_bodies[id.index];
    if (b.type == BodyType::Static) return;
    if (velocity != b.velocity || angularVelocity != b.angularVelocity) wakeIndex(id.index);
    b.velocity = velocity;
    b.angularVelocity = b.fixedRotation ? 0.0f : angularVelocity;
}
void World2D::applyImpulse(BodyId id, Vec2 impulse) {
    wakeIndex(id.index);
    m_bodies[id.index].velocity += impulse * m_bodies[id.index].inverseMass;
}
void World2D::applyImpulseAt(BodyId id, Vec2 impulse, Vec2 p) {
    applyImpulse(id, impulse);
    Body2D& b = m_bodies[id.index];
    b.angularVelocity += b.inverseInertia * cross2(p - b.center, impulse);
}
void World2D::wake(BodyId id) { wakeIndex(id.index); }
void World2D::wakeIndex(u32 index) {
    m_bodies[index].awake = true;
    m_bodies[index].stillTime = 0.0f;
}
void World2D::wakeTouching(u32 index) {
    for (const ContactSlot& c : m_contacts) {
        if (!c.touching) continue;
        if (c.a.index == index) wakeIndex(c.b.index);
        if (c.b.index == index) wakeIndex(c.a.index);
    }
}
void World2D::setGravity(Vec2 gravity) {
    if (gravity == m_desc.gravity) return;
    m_desc.gravity = gravity;
    for (u32 i = 1; i < m_bodies.size(); ++i) wakeIndex(i);
}

// --- Joints -----------------------------------------------------------------------------------------------

namespace {
Joint2DDesc makeJoint(Joint2DType type, BodyId a, BodyId b, Vec2 pointA, Vec2 pointB) {
    Joint2DDesc d;
    d.type = type;
    d.a = a;
    d.b = b;
    d.anchorA = pointA;
    d.anchorB = pointB;
    return d;
}
} // namespace

Joint2DDesc Joint2DDesc::revolute(BodyId a, BodyId b, Vec2 point) { return makeJoint(Joint2DType::Revolute, a, b, point, point); }
Joint2DDesc Joint2DDesc::prismatic(BodyId a, BodyId b, Vec2 point, Vec2 axis) {
    Joint2DDesc d = makeJoint(Joint2DType::Prismatic, a, b, point, point);
    d.axis = axis;
    return d;
}
Joint2DDesc Joint2DDesc::distance(BodyId a, BodyId b, Vec2 pointA, Vec2 pointB) {
    Joint2DDesc d = makeJoint(Joint2DType::Distance, a, b, pointA, pointB);
    d.rest = length(pointB - pointA);
    d.collide = true;
    return d;
}
Joint2DDesc Joint2DDesc::rope(BodyId a, BodyId b, Vec2 pointA, Vec2 pointB, f32 maxLength) {
    Joint2DDesc d = distance(a, b, pointA, pointB);
    d.limited = true;
    d.upper = maxLength;
    return d;
}
Joint2DDesc Joint2DDesc::spring(BodyId a, BodyId b, Vec2 pointA, Vec2 pointB, f32 frequency, f32 dampingRatio) {
    Joint2DDesc d = distance(a, b, pointA, pointB);
    d.frequency = frequency;
    d.dampingRatio = dampingRatio;
    return d;
}
Joint2DDesc Joint2DDesc::weld(BodyId a, BodyId b, Vec2 point, f32 frequency, f32 dampingRatio) {
    Joint2DDesc d = makeJoint(Joint2DType::Weld, a, b, point, point);
    d.frequency = frequency;
    d.dampingRatio = dampingRatio;
    return d;
}
Joint2DDesc Joint2DDesc::wheel(BodyId a, BodyId b, Vec2 point, Vec2 axis, f32 frequency, f32 dampingRatio) {
    Joint2DDesc d = makeJoint(Joint2DType::Wheel, a, b, point, point);
    d.axis = axis;
    d.frequency = frequency;
    d.dampingRatio = dampingRatio;
    return d;
}
Joint2DDesc Joint2DDesc::target(BodyId b, Vec2 point, f32 maxForce, f32 frequency, f32 dampingRatio) {
    Joint2DDesc d = makeJoint(Joint2DType::Target, {}, b, point, point);
    d.maxForce = maxForce;
    d.frequency = frequency;
    d.dampingRatio = dampingRatio;
    d.collide = true;
    return d;
}

namespace {

// Of Joint2D::impulses.
enum Slot : u32 { kLock0, kLock1, kLockAngle, kSpring, kMotor, kLower, kUpper };

} // namespace

JointId World2D::createJoint(const Joint2DDesc& desc) {
    NT_ASSERT(alive(desc.b), "Body b of a joint must exist");
    u32 index;
    if (!m_freeJoints.empty()) {
        index = m_freeJoints.back();
        m_freeJoints.pop();
    } else {
        index = m_joints.size();
        m_joints.push(Joint2D{});
    }
    Joint2D j;
    j.generation = m_joints[index].generation + 1;
    j.alive = true;
    j.desc = desc;
    j.desc.axis = normalize(desc.axis);
    if (!desc.a.valid()) j.desc.a = BodyId{0, 0};
    const Body2D &a = m_bodies[j.desc.a.index], &b = m_bodies[desc.b.index];
    j.localA = a.pose.toLocal(desc.anchorA);
    j.localB = b.pose.toLocal(desc.anchorB);
    j.localAxis = a.pose.unrotate(j.desc.axis);
    j.referenceAngle = b.angle - a.angle;
    m_joints[index] = j;
    if (!desc.collide && j.desc.a.index != 0) m_unjoined.insert(pairKey(j.desc.a.index, desc.b.index));
    wakeIndex(j.desc.a.index);
    wakeIndex(desc.b.index);
    m_bodies[desc.b.index].placed = true; // look at its pairs again
    return JointId{index, j.generation};
}

void World2D::destroyJoint(JointId id) {
    if (!alive(id)) return;
    Joint2D& joint = m_joints[id.index];
    joint.alive = false;
    m_freeJoints.push(id.index);
    wakeIndex(joint.desc.a.index);
    wakeIndex(joint.desc.b.index);
    if (joint.desc.collide || joint.desc.a.index == 0) return;
    // Another joint may still connect them.
    const u64 key = pairKey(joint.desc.a.index, joint.desc.b.index);
    for (const Joint2D& j : m_joints) {
        if (j.alive && !j.desc.collide && pairKey(j.desc.a.index, j.desc.b.index) == key) return;
    }
    m_unjoined.remove(key);
}

void World2D::jointLoad(JointId id, f32& force, f32& torque) const {
    const Joint2D& j = m_joints[id.index];
    const f32* i = j.impulses;
    const f32 rate = m_lastSubstep > 0.0f ? 1.0f / m_lastSubstep : 0.0f;
    const f32 free = i[kSpring] + i[kLower] - i[kUpper];
    switch (j.desc.type) {
    case Joint2DType::Distance: force = abs(i[kLock0] + free), torque = 0.0f; break;
    case Joint2DType::Prismatic: force = length(Vec2{i[kLock0], free + i[kMotor]}), torque = abs(i[kLockAngle]); break;
    case Joint2DType::Wheel: force = length(Vec2{i[kLock0], free}), torque = abs(i[kMotor]); break;
    default: force = length(Vec2{i[kLock0], i[kLock1]}), torque = abs(free + i[kMotor] + i[kLockAngle]); break;
    }
    force *= rate;
    torque *= rate;
}

void World2D::shiftOrigin(Vec2 offset) {
    for (u32 i = 1; i < m_bodies.size(); ++i) {
        m_bodies[i].pose.position -= offset;
        m_bodies[i].center -= offset;
    }
    m_tree.translate(Vec3{-offset, 0.0f});
    // Joints to the world itself, which stays at the origin.
    for (Joint2D& j : m_joints) {
        if (j.alive && j.desc.a.index == 0) j.localA -= offset;
    }
    auto shift = [&](Manifold2D& m) {
        for (Manifold2D::Point& point : m.points) point.position -= offset;
    };
    for (ContactSlot& c : m_contacts) shift(c.manifold);
    for (Contact2D& c : m_touching) shift(c.manifold);
}

f32 World2D::jointPosition(JointId id) const {
    const Joint2D& j = m_joints[id.index];
    const Body2D &a = m_bodies[j.desc.a.index], &b = m_bodies[j.desc.b.index];
    const Vec2 d = b.pose.toWorld(j.localB) - a.pose.toWorld(j.localA);
    switch (j.desc.type) {
    case Joint2DType::Prismatic:
    case Joint2DType::Wheel: return dot(d, a.pose.rotate(j.localAxis));
    case Joint2DType::Distance:
    case Joint2DType::Target: return length(d);
    default: return b.angle - a.angle - j.referenceAngle;
    }
}

namespace {

// One degree of freedom between two bodies.
struct Row {
    Vec2 axis{};
    f32 armA = 1.0f, armB = 1.0f; // lever arms: 1 for angles
    f32 mass = 0.0f;

    static Row make(const Body2D& a, const Body2D& b, Vec2 axis, f32 armA, f32 armB) {
        Row r{axis, armA, armB, 0.0f};
        const f32 k = (a.inverseMass + b.inverseMass) * lengthSquared(axis) + a.inverseInertia * armA * armA + b.inverseInertia * armB * armB;
        r.mass = k > 0.0f ? 1.0f / k : 0.0f;
        return r;
    }
    void apply(Body2D& a, Body2D& b, f32 impulse) const {
        a.velocity -= axis * (impulse * a.inverseMass);
        a.angularVelocity -= a.inverseInertia * armA * impulse;
        b.velocity += axis * (impulse * b.inverseMass);
        b.angularVelocity += b.inverseInertia * armB * impulse;
    }
    void solve(Body2D& a, Body2D& b, f32& total, f32 bias, const Softness& soft, f32 lower, f32 upper) const {
        const f32 speed = dot(axis, b.velocity - a.velocity) + armB * b.angularVelocity - armA * a.angularVelocity;
        const f32 impulse = -mass * soft.massScale * (speed + bias) - soft.impulseScale * total;
        const f32 next = clamp(total + impulse, lower, upper);
        apply(a, b, next - total);
        total = next;
    }
};

struct JointGeometry {
    Vec2 rA, rB, offset; // offset: from the anchor on a to the one on b
    f32 angle;
    Row axial, side, angular;
    f32 position;
};

JointGeometry geometryOf(const Joint2D& j, const Body2D& a, const Body2D& b) {
    JointGeometry g;
    g.rA = turn(a.turned, a.pose.rotate(j.localA - a.localCenter));
    g.rB = turn(b.turned, b.pose.rotate(j.localB - b.localCenter));
    g.offset = (b.center - a.center) + (b.moved - a.moved) + g.rB - g.rA;
    g.angle = b.angle + b.turnedAngle - a.angle - a.turnedAngle - j.referenceAngle;
    g.angular = Row::make(a, b, {}, 1.0f, 1.0f);
    g.position = g.angle;
    if (j.desc.type == Joint2DType::Prismatic || j.desc.type == Joint2DType::Wheel) {
        const Vec2 axis = turn(a.turned, a.pose.rotate(j.localAxis)), side{-axis.y, axis.x};
        const Vec2 arm = g.rA + g.offset;
        g.axial = Row::make(a, b, axis, cross2(arm, axis), cross2(g.rB, axis));
        g.side = Row::make(a, b, side, cross2(arm, side), cross2(g.rB, side));
        g.position = dot(axis, g.offset);
    } else if (j.desc.type == Joint2DType::Distance) {
        const f32 l = length(g.offset);
        const Vec2 axis = l > 1e-6f ? g.offset / l : Vec2{0, 1};
        g.axial = Row::make(a, b, axis, cross2(g.rA, axis), cross2(g.rB, axis));
        g.position = l;
    }
    return g;
}

// joint.impulses

} // namespace

void World2D::warmStartJoint(Joint2D& j) {
    Body2D &a = m_bodies[j.desc.a.index], &b = m_bodies[j.desc.b.index];
    const JointGeometry g = geometryOf(j, a, b);
    const f32 free = j.impulses[kSpring] + j.impulses[kLower] - j.impulses[kUpper];
    switch (j.desc.type) {
    case Joint2DType::Revolute:
    case Joint2DType::Weld:
        applyImpulseTo(a, b, Vec2{j.impulses[kLock0], j.impulses[kLock1]}, g.rA, g.rB);
        g.angular.apply(a, b, free + j.impulses[kMotor] + j.impulses[kLockAngle]);
        break;
    case Joint2DType::Target: applyImpulseTo(a, b, Vec2{j.impulses[kLock0], j.impulses[kLock1]}, g.rA, g.rB); break;
    case Joint2DType::Prismatic:
        g.side.apply(a, b, j.impulses[kLock0]);
        g.axial.apply(a, b, free + j.impulses[kMotor]);
        g.angular.apply(a, b, j.impulses[kLockAngle]);
        break;
    case Joint2DType::Wheel:
        g.side.apply(a, b, j.impulses[kLock0]);
        g.axial.apply(a, b, free);
        g.angular.apply(a, b, j.impulses[kMotor]);
        break;
    case Joint2DType::Distance: g.axial.apply(a, b, free + j.impulses[kLock0]); break;
    }
}

void World2D::solveJoint(Joint2D& j, f32 h, bool useBias) {
    Body2D &a = m_bodies[j.desc.a.index], &b = m_bodies[j.desc.b.index];
    const JointGeometry g = geometryOf(j, a, b);
    const Joint2DDesc& d = j.desc;
    const Softness stiff = useBias ? Softness::make(min(60.0f, 0.5f / h), 2.0f, h) : Softness{};
    const bool slides = d.type == Joint2DType::Prismatic || d.type == Joint2DType::Wheel || d.type == Joint2DType::Distance;
    const Row& free = slides ? g.axial : g.angular;
    const bool canMove = d.type != Joint2DType::Weld && d.type != Joint2DType::Target;
    if (canMove && d.frequency > 0.0f) {
        const Softness soft = Softness::make(d.frequency, d.dampingRatio, h);
        free.solve(a, b, j.impulses[kSpring], soft.biasRate * (g.position - d.rest), soft, -kMaxF32, kMaxF32);
    } else {
        j.impulses[kSpring] = 0.0f;
    }
    if (canMove && d.motor && d.type != Joint2DType::Distance) {
        const Row& row = d.type == Joint2DType::Wheel ? g.angular : free;
        row.solve(a, b, j.impulses[kMotor], -d.motorSpeed, Softness{}, -d.maxMotor * h, d.maxMotor * h);
    } else {
        j.impulses[kMotor] = 0.0f;
    }
    if (canMove && d.limited) {
        const f32 above = g.position - d.lower, below = d.upper - g.position;
        // Inside the range the limit only slows what would leave it within the step.
        const Softness& lowSoft = above > 0.0f ? Softness{} : stiff;
        free.solve(a, b, j.impulses[kLower], above > 0.0f ? above / h : lowSoft.biasRate * above, lowSoft, 0.0f, kMaxF32);
        Row back = free;
        back.axis = -back.axis;
        back.armA = -back.armA;
        back.armB = -back.armB;
        const Softness& highSoft = below > 0.0f ? Softness{} : stiff;
        back.solve(a, b, j.impulses[kUpper], below > 0.0f ? below / h : highSoft.biasRate * below, highSoft, 0.0f, kMaxF32);
    } else {
        j.impulses[kLower] = j.impulses[kUpper] = 0.0f;
    }
    if (d.type == Joint2DType::Distance) {
        if (d.frequency <= 0.0f && !d.limited) g.axial.solve(a, b, j.impulses[kLock0], stiff.biasRate * (g.position - d.rest), stiff, -kMaxF32, kMaxF32);
        else j.impulses[kLock0] = 0.0f;
        return;
    }
    if (d.type == Joint2DType::Prismatic || d.type == Joint2DType::Weld) {
        const bool springy = d.type == Joint2DType::Weld && d.frequency > 0.0f;
        const Softness soft = springy ? Softness::make(d.frequency, d.dampingRatio, h) : stiff;
        g.angular.solve(a, b, j.impulses[kLockAngle], soft.biasRate * g.angle, soft, -kMaxF32, kMaxF32);
    }
    if (d.type == Joint2DType::Prismatic || d.type == Joint2DType::Wheel) {
        g.side.solve(a, b, j.impulses[kLock0], stiff.biasRate * dot(g.side.axis, g.offset), stiff, -kMaxF32, kMaxF32);
        return;
    }
    // The two anchors stay together.
    const Softness soft = d.type == Joint2DType::Target ? Softness::make(d.frequency, d.dampingRatio, h) : stiff;
    const f32 m = a.inverseMass + b.inverseMass;
    const f32 kxx = m + a.inverseInertia * g.rA.y * g.rA.y + b.inverseInertia * g.rB.y * g.rB.y;
    const f32 kxy = -a.inverseInertia * g.rA.x * g.rA.y - b.inverseInertia * g.rB.x * g.rB.y;
    const f32 kyy = m + a.inverseInertia * g.rA.x * g.rA.x + b.inverseInertia * g.rB.x * g.rB.x;
    const f32 determinant = kxx * kyy - kxy * kxy;
    if (determinant <= 0.0f) return;
    const Vec2 dv = b.velocity + cross2(b.angularVelocity, g.rB) - a.velocity - cross2(a.angularVelocity, g.rA) + g.offset * soft.biasRate;
    const Vec2 total{j.impulses[kLock0], j.impulses[kLock1]};
    Vec2 next = total - Vec2{kyy * dv.x - kxy * dv.y, kxx * dv.y - kxy * dv.x} * (soft.massScale / determinant) - total * soft.impulseScale;
    if (d.type == Joint2DType::Target && d.maxForce < kMaxF32) {
        const f32 size = length(next), limit = d.maxForce * h;
        if (size > limit) next *= limit / size;
    }
    applyImpulseTo(a, b, next - total, g.rA, g.rB);
    j.impulses[kLock0] = next.x;
    j.impulses[kLock1] = next.y;
}

// --- Step -------------------------------------------------------------------------------------------------

void World2D::findPairs() {
    m_pairs.clear();
    for (u32 i = 1; i < m_bodies.size(); ++i) {
        const Body2D& body = m_bodies[i];
        if (!body.alive || !(moving(body) || body.placed)) continue;
        for (const u32 s : body.shapes) {
            const ShapeSlot& slot = m_shapes[s];
            m_tree.query(m_tree.fatBounds(slot.proxy), [&](u32 other) {
                const ShapeSlot& o = m_shapes[other];
                if (o.body == i) return true;
                if (body.type != BodyType::Dynamic && m_bodies[o.body].type != BodyType::Dynamic && !slot.desc.trigger && !o.desc.trigger) return true;
                if (!slot.desc.filter.accepts(o.desc.filter)) return true;
                if (m_unjoined.contains(pairKey(i, o.body))) return true;
                m_pairs.push(pairKey(s, other));
                return true;
            });
        }
    }
    sort(m_pairs.span());
    // Merge with the contacts that exist: both lists are sorted.
    m_nextContacts.clear();
    u32 old = 0;
    auto passOld = [&](u64 before) {
        for (; old < m_contacts.size() && m_contacts[old].key < before; ++old) {
            const ContactSlot& c = m_contacts[old];
            const Body2D &a = m_bodies[c.a.index], &b = m_bodies[c.b.index];
            const bool active = moving(a) || moving(b) || a.placed || b.placed;
            if (!active) m_nextContacts.push(c);
            else if (c.touching) m_events.push(ContactEvent2D{ContactEvent2D::Type::End, c.trigger, c.a, c.b, c.shapeA(), c.shapeB()});
        }
    };
    for (u32 i = 0; i < m_pairs.size(); ++i) {
        const u64 key = m_pairs[i];
        if (i > 0 && m_pairs[i - 1] == key) continue;
        passOld(key);
        if (old < m_contacts.size() && m_contacts[old].key == key) {
            m_nextContacts.push(m_contacts[old++]);
            continue;
        }
        ContactSlot c;
        c.key = key;
        const ShapeSlot &a = m_shapes[c.shapeA()], &b = m_shapes[c.shapeB()];
        c.a = BodyId{a.body, m_bodies[a.body].generation};
        c.b = BodyId{b.body, m_bodies[b.body].generation};
        c.trigger = a.desc.trigger || b.desc.trigger;
        m_nextContacts.push(c);
    }
    passOld(~static_cast<u64>(0));
    swap(m_contacts, m_nextContacts);
}

void World2D::collidePairs(f32 dt) {
    for (ContactSlot& c : m_contacts) {
        const Body2D &a = m_bodies[c.a.index], &b = m_bodies[c.b.index];
        if (!moving(a) && !moving(b) && !a.placed && !b.placed) continue;
        const ShapeSlot &sa = m_shapes[c.shapeA()], &sb = m_shapes[c.shapeB()];
        const Manifold2D m = collide(sa.shape, a.pose, sb.shape, b.pose, c.trigger ? 0.0f : kMargin);
        f32 normal[2] = {}, tangent[2] = {};
        f32 nearest = kMaxF32;
        for (u32 i = 0; i < m.count; ++i) {
            nearest = min(nearest, m.points[i].separation);
            for (u32 k = 0; k < c.manifold.count; ++k) {
                if (c.manifold.points[k].id != m.points[i].id) continue;
                normal[i] = c.normalImpulse[k];
                tangent[i] = c.tangentImpulse[k];
            }
        }
        // One-way platforms let through what does not come from above, until it has left them.
        if (m.count == 0) {
            c.passing = false;
        } else if (!c.touching && !c.passing && (sa.desc.oneWay || sb.desc.oneWay)) {
            const Body2D& platform = sa.desc.oneWay ? a : b;
            const Vec2 up = platform.pose.rotate(Vec2{0, 1}), away = sa.desc.oneWay ? m.normal : -m.normal;
            const Vec2 p = m.points[0].position;
            const f32 rising = dot(sa.desc.oneWay ? b.velocityAt(p) - a.velocityAt(p) : a.velocityAt(p) - b.velocityAt(p), up);
            c.passing = dot(away, up) < 0.7f || rising > 0.1f || nearest < min(rising, 0.0f) * dt * 1.5f - 2.0f * kSlop;
        }
        c.manifold = m;
        const bool touching = !c.passing && m.count > 0 && (c.touching || nearest <= kSlop);
        for (u32 i = 0; i < 2; ++i) {
            c.normalImpulse[i] = normal[i];
            c.tangentImpulse[i] = tangent[i];
        }
        if (m.count == 0) c.rollingImpulse = 0.0f;
        if (touching != c.touching) {
            const ContactEvent2D::Type type = touching ? ContactEvent2D::Type::Begin : ContactEvent2D::Type::End;
            m_events.push(ContactEvent2D{type, c.trigger, c.a, c.b, c.shapeA(), c.shapeB()});
        }
        c.touching = touching;
        const Material &x = sa.desc.material, &y = sb.desc.material;
        c.friction = combine(x.friction, y.friction, x.frictionCombine, y.frictionCombine);
        c.restitution = combine(x.restitution, y.restitution, x.restitutionCombine, y.restitutionCombine);
        c.rolling = max(x.rollingFriction, y.rollingFriction);
    }
}

u32 World2D::root(u32 i) {
    while (m_parent[i] != i) i = m_parent[i] = m_parent[m_parent[i]];
    return i;
}

void World2D::wakeAndGroup() {
    m_parent.resize(m_bodies.size());
    for (u32 i = 0; i < m_parent.size(); ++i) m_parent[i] = i;
    Array<u8> awake;
    awake.resize(m_bodies.size());
    auto connect = [&](u32 a, u32 b) {
        const bool dynamicA = m_bodies[a].type == BodyType::Dynamic, dynamicB = m_bodies[b].type == BodyType::Dynamic;
        if (dynamicA && dynamicB) {
            const u32 ra = root(a), rb = root(b);
            if (ra != rb) m_parent[max(ra, rb)] = min(ra, rb);
            return;
        }
        // What stands on something that moves stays awake.
        auto disturbed = [](const Body2D& x) { return x.placed || (x.type == BodyType::Kinematic && (x.velocity != Vec2{} || x.angularVelocity != 0.0f)); };
        if (dynamicA && disturbed(m_bodies[b])) awake[a] = 1;
        if (dynamicB && disturbed(m_bodies[a])) awake[b] = 1;
    };
    for (const ContactSlot& c : m_contacts) {
        if (c.touching && !c.trigger) connect(c.a.index, c.b.index);
    }
    for (const Joint2D& j : m_joints) {
        if (j.alive) connect(j.desc.a.index, j.desc.b.index);
    }
    for (u32 i = 1; i < m_bodies.size(); ++i) {
        const Body2D& b = m_bodies[i];
        if (b.alive && b.type == BodyType::Dynamic && (b.awake || awake[i])) awake[root(i)] = 1;
    }
    for (u32 i = 1; i < m_bodies.size(); ++i) {
        const Body2D& b = m_bodies[i];
        if (b.alive && b.type == BodyType::Dynamic && !b.awake && awake[root(i)]) wakeIndex(i);
    }
}

void World2D::solve(f32 dt) {
    const u32 substeps = max(m_desc.substeps, 1u);
    const f32 h = dt / static_cast<f32>(substeps);
    const f32 frequency = min(30.0f, 0.25f / h);
    const Softness soft = Softness::make(frequency, 10.0f, h), staticSoft = Softness::make(2.0f * frequency, 10.0f, h);
    // Impulses are per substep: keep the forces when its length changes.
    const f32 scale = m_lastSubstep > 0.0f ? h / m_lastSubstep : 1.0f;
    m_lastSubstep = h;
    Array<u32> joints, bodies;
    for (u32 i = 1; i < m_bodies.size(); ++i) {
        Body2D& b = m_bodies[i];
        b.moved = {};
        b.turned = {1, 0};
        b.turnedAngle = 0.0f;
        if (moving(b)) bodies.push(i);
    }
    for (u32 i = 0; i < m_joints.size(); ++i) {
        Joint2D& j = m_joints[i];
        if (!j.alive || !(moving(m_bodies[j.desc.a.index]) || moving(m_bodies[j.desc.b.index]))) continue;
        for (f32& impulse : j.impulses) impulse *= scale;
        joints.push(i);
    }
    Array<ContactRows> rows;
    for (u32 i = 0; i < m_contacts.size(); ++i) {
        ContactSlot& c = m_contacts[i];
        if (c.trigger || c.passing || c.manifold.count == 0) continue;
        Body2D &a = m_bodies[c.a.index], &b = m_bodies[c.b.index];
        if ((!moving(a) && !moving(b)) || a.inverseMass + b.inverseMass == 0.0f) continue;
        ContactRows r;
        r.contact = i;
        r.a = &a;
        r.b = &b;
        r.n = c.manifold.normal;
        r.count = c.manifold.count;
        r.soft = a.inverseMass == 0.0f || b.inverseMass == 0.0f ? staticSoft : soft;
        const f32 k = a.inverseInertia + b.inverseInertia;
        r.rollingMass = k > 0.0f ? 1.0f / k : 0.0f;
        c.rollingImpulse = c.rolling > 0.0f ? c.rollingImpulse * scale : 0.0f;
        const Vec2 t{r.n.y, -r.n.x};
        for (u32 p = 0; p < r.count; ++p) {
            ContactRow row;
            row.rA = c.manifold.points[p].position - a.center;
            row.rB = c.manifold.points[p].position - b.center;
            row.separation = c.manifold.points[p].separation - dot(row.rB - row.rA, r.n);
            const f32 nA = cross2(row.rA, r.n), nB = cross2(row.rB, r.n), tA = cross2(row.rA, t), tB = cross2(row.rB, t);
            const f32 m = a.inverseMass + b.inverseMass;
            row.normalMass = 1.0f / (m + a.inverseInertia * nA * nA + b.inverseInertia * nB * nB);
            row.tangentMass = 1.0f / (m + a.inverseInertia * tA * tA + b.inverseInertia * tB * tB);
            row.normalImpulse = c.normalImpulse[p] * scale;
            row.tangentImpulse = c.tangentImpulse[p] * scale;
            row.approach = dot(b.velocity + cross2(b.angularVelocity, row.rB) - a.velocity - cross2(a.angularVelocity, row.rA), r.n);
            r.points[p] = row;
        }
        rows.push(r);
    }
    for (u32 s = 0; s < substeps; ++s) {
        for (const u32 i : bodies) {
            Body2D& b = m_bodies[i];
            if (b.type != BodyType::Dynamic) continue;
            b.velocity = (b.velocity + (m_desc.gravity * b.gravityScale + b.force * b.inverseMass) * h) * (1.0f / (1.0f + h * b.linearDamping));
            b.angularVelocity = (b.angularVelocity + b.torque * b.inverseInertia * h) * (1.0f / (1.0f + h * b.angularDamping));
        }
        for (const u32 j : joints) warmStartJoint(m_joints[j]);
        for (ContactRows& r : rows) {
            const Vec2 t{r.n.y, -r.n.x};
            for (u32 p = 0; p < r.count; ++p) applyImpulseTo(*r.a, *r.b, r.n * r.points[p].normalImpulse + t * r.points[p].tangentImpulse, r.points[p].rA, r.points[p].rB);
            const f32 rolling = m_contacts[r.contact].rollingImpulse;
            r.a->angularVelocity -= r.a->inverseInertia * rolling;
            r.b->angularVelocity += r.b->inverseInertia * rolling;
        }
        auto solveAll = [&](bool useBias) {
            for (const u32 j : joints) solveJoint(m_joints[j], h, useBias);
            for (ContactRows& r : rows) {
                ContactSlot& c = m_contacts[r.contact];
                solveContact(r, c.friction, c.rolling, c.rollingImpulse, h, m_desc.maxPushSpeed, useBias);
            }
        };
        solveAll(true);
        for (const u32 i : bodies) {
            Body2D& b = m_bodies[i];
            b.moved += b.velocity * h;
            b.turnedAngle += b.angularVelocity * h;
            const f32 w = b.angularVelocity * h;
            b.turned = normalize(Vec2{b.turned.x - w * b.turned.y, b.turned.y + w * b.turned.x});
        }
        solveAll(false); // takes back the speed that the bias added
        for (ContactRows& r : rows) {
            for (u32 p = 0; p < r.count; ++p) r.points[p].total += r.points[p].normalImpulse;
        }
    }
    for (ContactRows& r : rows) {
        const f32 e = m_contacts[r.contact].restitution;
        for (u32 p = 0; p < r.count && e > 0.0f; ++p) {
            ContactRow& row = r.points[p];
            if (row.approach > -kRestitutionSpeed || row.largest == 0.0f) continue;
            const Vec2 dv = r.b->velocity + cross2(r.b->angularVelocity, row.rB) - r.a->velocity - cross2(r.a->angularVelocity, row.rA);
            const f32 next = max(row.normalImpulse - row.normalMass * (dot(dv, r.n) + e * row.approach), 0.0f);
            applyImpulseTo(*r.a, *r.b, r.n * (next - row.normalImpulse), row.rA, row.rB);
            row.total += next - row.normalImpulse;
            row.normalImpulse = next;
        }
    }
    for (const ContactRows& r : rows) {
        ContactSlot& c = m_contacts[r.contact];
        Contact2D out;
        f32 sum = 0.0f;
        for (u32 p = 0; p < r.count; ++p) {
            c.normalImpulse[p] = r.points[p].normalImpulse;
            c.tangentImpulse[p] = r.points[p].tangentImpulse;
            out.impulses[p] = r.points[p].total;
            sum += out.impulses[p];
        }
        if (!c.touching && sum == 0.0f) continue;
        out.a = c.a;
        out.b = c.b;
        out.shapeA = c.shapeA();
        out.shapeB = c.shapeB();
        out.manifold = c.manifold;
        m_touching.push(out);
    }
    for (const u32 i : bodies) {
        Body2D& b = m_bodies[i];
        if (b.type == BodyType::Dynamic && (b.continuous || b.bullet) && lengthSquared(b.moved) > square(0.5f * b.innerRadius)) sweep(i);
        b.center += b.moved;
        b.angle += b.turnedAngle;
        sinCos(b.angle, b.pose.rotation.y, b.pose.rotation.x);
        b.pose.position = b.center - b.pose.rotate(b.localCenter);
        b.force = {};
        b.torque = 0.0f;
        updateProxies(i, dt);
    }
}

// Shortens a fast body's step so that it stops at the first thing in its way.
void World2D::sweep(u32 index) {
    Body2D& body = m_bodies[index];
    f32 first = 1.0f;
    for (const u32 s : body.shapes) {
        const ShapeSlot& slot = m_shapes[s];
        if (slot.desc.trigger) continue;
        const Aabb box = slot.shape.bounds(body.pose);
        Aabb swept = box;
        swept.expand(box.min + Vec3{body.moved, 0.0f});
        swept.expand(box.max + Vec3{body.moved, 0.0f});
        m_tree.query(swept, [&](u32 other) {
            const ShapeSlot& o = m_shapes[other];
            const Body2D& hit = m_bodies[o.body];
            if (o.body == index || o.desc.trigger || (hit.type == BodyType::Dynamic ? !body.bullet : !body.continuous)) return true;
            if (!slot.desc.filter.accepts(o.desc.filter) || m_unjoined.contains(pairKey(index, o.body))) return true;
            // What touches already is up to the solver.
            if (distance(slot.shape, body.pose, o.shape, hit.pose) < 0.5f * kSlop) return true;
            Vec2 point{}, normal{};
            const f32 t = castShapes(slot.shape, body.pose, body.moved, o.shape, hit.pose, point, normal);
            if (t >= first) return true;
            if (o.shape.oneSided && dot(hit.pose.rotate(o.shape.normals[1]), normal) < 0.0f) return true;
            if (o.desc.oneWay && dot(hit.pose.rotate(Vec2{0, 1}), normal) < 0.7f) return true;
            first = t;
            return true;
        });
    }
    if (first < 1.0f) {
        body.moved *= first;
        body.turnedAngle *= first;
    }
}

void World2D::step(f32 dt) {
    m_events.clear();
    m_touching.clear();
    swap(m_events, m_pendingEnds);
    if (dt <= 0.0f) return;
    findPairs();
    collidePairs(dt);
    wakeAndGroup();
    for (Body2D& b : m_bodies) b.placed = false;
    solve(dt);
    m_brokenJoints.clear();
    for (u32 i = 0; i < m_joints.size(); ++i) {
        const Joint2D& j = m_joints[i];
        if (!j.alive || (j.desc.breakForce == kMaxF32 && j.desc.breakTorque == kMaxF32)) continue;
        JointBreak broken{JointId{i, j.generation}, j.desc.a, j.desc.b};
        jointLoad(broken.joint, broken.force, broken.torque);
        if (broken.force <= j.desc.breakForce && broken.torque <= j.desc.breakTorque) continue;
        m_brokenJoints.push(broken);
        destroyJoint(broken.joint);
    }
    if (!m_desc.allowSleeping) return;
    // An island sleeps when all of it has been still for a while.
    Array<f32> still;
    still.resize(m_bodies.size());
    for (f32& s : still) s = kMaxF32;
    for (u32 i = 1; i < m_bodies.size(); ++i) {
        Body2D& b = m_bodies[i];
        if (!b.alive || b.type != BodyType::Dynamic || !b.awake) continue;
        const bool quiet = b.allowSleeping && lengthSquared(b.velocity) < square(kSleepSpeed) && abs(b.angularVelocity) * b.extent < kSleepSpeed;
        b.stillTime = quiet ? b.stillTime + dt : 0.0f;
        f32& island = still[root(i)];
        island = min(island, b.stillTime);
    }
    for (u32 i = 1; i < m_bodies.size(); ++i) {
        Body2D& b = m_bodies[i];
        if (!b.alive || b.type != BodyType::Dynamic || !b.awake || still[root(i)] < kSleepTime) continue;
        b.awake = false;
        b.velocity = {};
        b.angularVelocity = 0.0f;
    }
}

u64 World2D::stateHash() const {
    u64 hash = m_bodyCount;
    for (const Body2D& b : m_bodies) {
        if (!b.alive) continue;
        const f32 state[7] = {b.center.x, b.center.y, b.angle, b.velocity.x, b.velocity.y, b.angularVelocity, b.stillTime};
        hash = hash64(state, sizeof(state), hash);
    }
    return hash;
}

// --- Queries ----------------------------------------------------------------------------------------------

bool World2D::accepts(const ShapeSlot& slot, const QueryFilter& f) const {
    const Body2D& b = m_bodies[slot.body];
    if ((slot.desc.filter.layers & f.layers) == 0 || (slot.desc.trigger && !f.triggers)) return false;
    if (f.ignoreGroup != 0 && slot.desc.filter.group == f.ignoreGroup) return false;
    if (f.ignore.index == slot.body && f.ignore.generation == b.generation) return false;
    return b.type == BodyType::Static ? f.statics : b.type == BodyType::Kinematic ? f.kinematics : f.dynamics;
}

bool World2D::raycast(Vec2 origin, Vec2 direction, f32 maxDistance, RayHit2D& hit, const QueryFilter& filter) const {
    direction = normalize(direction);
    f32 best = maxDistance;
    bool found = false;
    m_tree.raycast(Vec3{origin, 0.0f}, Vec3{direction, 0.0f}, best, Vec3{}, [&](u32 index, f32) {
        const ShapeSlot& slot = m_shapes[index];
        if (!accepts(slot, filter)) return best;
        const Pose2D& pose = m_bodies[slot.body].pose;
        const Shape2D& s = slot.shape;
        const Vec2 o = pose.toLocal(origin), d = pose.unrotate(direction);
        f32 t = kMaxF32;
        Vec2 n{};
        auto circle = [&](Vec2 c) {
            const Vec2 m = o - c;
            const f32 b = dot(m, d), q = lengthSquared(m) - s.radius * s.radius;
            if (q > 0.0f && b > 0.0f) return;
            const Vec2 nearest = m - d * b; // from the center to the line: exact for far origins
            const f32 discriminant = s.radius * s.radius - lengthSquared(nearest);
            if (discriminant < 0.0f) return;
            const f32 at = max(-b - sqrt(discriminant), 0.0f);
            if (at < t) {
                t = at;
                n = q > 0.0f ? normalize(m + d * at) : -d;
            }
        };
        if (s.count > 2 && s.radius == 0.0f) {
            f32 enter = 0.0f, leave = kMaxF32;
            Vec2 face = -d;
            for (u32 i = 0; i < s.count; ++i) {
                const f32 gap = dot(s.normals[i], s.points[i] - o), speed = dot(s.normals[i], d);
                if (speed == 0.0f) {
                    if (gap < 0.0f) return best;
                } else if (speed < 0.0f) {
                    if (gap / speed > enter) {
                        enter = gap / speed;
                        face = s.normals[i];
                    }
                } else {
                    leave = min(leave, gap / speed);
                }
            }
            if (enter <= leave) {
                t = enter;
                n = face;
            }
        } else {
            // Its outline: edges moved out by the radius, and corners.
            if (s.contains(o) && s.count > 1 && s.type != Shape2D::Type::Segment) {
                t = 0.0f;
                n = -d;
            } else {
                for (u32 i = 0; i < s.count && s.count > 1; ++i) {
                    if (s.oneSided && i == 0) continue;
                    const f32 speed = dot(s.normals[i], d);
                    const Vec2 p = s.points[i] + s.normals[i] * s.radius, e = s.points[(i + 1) % s.count] - s.points[i];
                    if (speed >= 0.0f) continue;
                    const f32 at = dot(s.normals[i], p - o) / speed;
                    const f32 along = dot(o + d * at - p, e);
                    if (at < 0.0f || along < 0.0f || along > lengthSquared(e) || at >= t) continue;
                    t = at;
                    n = s.normals[i];
                }
                if (s.radius > 0.0f) {
                    for (u32 i = 0; i < s.count; ++i) circle(s.points[i]);
                }
            }
        }
        if (t > best || (found && t == best)) return best;
        found = true;
        best = t;
        hit = RayHit2D{BodyId{slot.body, m_bodies[slot.body].generation}, index, t, origin + direction * t, pose.rotate(n)};
        return best;
    });
    return found;
}

bool World2D::shapeCast(const Shape2D& shape, const Pose2D& pose, Vec2 displacement, RayHit2D& hit, const QueryFilter& filter) const {
    Aabb box = shape.bounds(pose);
    const Aabb start = box;
    box.expand(start.min + Vec3{displacement, 0.0f});
    box.expand(start.max + Vec3{displacement, 0.0f});
    f32 best = 1.0f;
    bool found = false;
    m_tree.query(box, [&](u32 index) {
        const ShapeSlot& slot = m_shapes[index];
        if (!accepts(slot, filter)) return true;
        const Body2D& body = m_bodies[slot.body];
        Vec2 point{}, normal{};
        const f32 t = castShapes(shape, pose, displacement, slot.shape, body.pose, point, normal);
        // Ties: the lower shape index, whatever the tree looks like.
        if (t >= 1.0f || t > best || (found && t == best && index > hit.shape)) return true;
        if (slot.shape.oneSided && dot(body.pose.rotate(slot.shape.normals[1]), normal) < 0.0f) return true;
        best = t;
        found = true;
        hit = RayHit2D{BodyId{slot.body, body.generation}, index, t, point, normal};
        return true;
    });
    return found;
}

void World2D::overlap(const Shape2D& shape, const Pose2D& pose, FunctionRef<bool(BodyId, u32)> visit, const QueryFilter& filter) const {
    m_tree.query(shape.bounds(pose), [&](u32 index) {
        const ShapeSlot& slot = m_shapes[index];
        if (!accepts(slot, filter) || distance(shape, pose, slot.shape, m_bodies[slot.body].pose) > 0.0f) return true;
        return visit(BodyId{slot.body, m_bodies[slot.body].generation}, index);
    });
}

BodyId World2D::bodyAt(Vec2 point, const QueryFilter& filter) const {
    BodyId found;
    overlap(Shape2D::makeCircle(0.0f), Pose2D{point, {1, 0}}, [&](BodyId id, u32) {
        found = id;
        return false;
    }, filter);
    return found;
}

// --- Debug drawing ----------------------------------------------------------------------------------------

void World2D::debugDraw(DebugDrawer& drawer, const DebugDrawOptions& options) const {
    auto line = [&](Vec2 a, Vec2 b, Vec4 color) { drawer.line(Vec3{a, 0.0f}, Vec3{b, 0.0f}, color); };
    for (const ShapeSlot& slot : m_shapes) {
        if (!slot.alive) continue;
        const Body2D& b = m_bodies[slot.body];
        const Shape2D& s = slot.shape;
        if (options.shapes) {
            const Vec4 color = slot.desc.trigger                 ? Vec4{0.9f, 0.8f, 0.1f, 1}
                               : b.type == BodyType::Static      ? Vec4{0.5f, 0.5f, 0.5f, 1}
                               : b.type == BodyType::Kinematic   ? Vec4{0.2f, 0.4f, 1.0f, 1}
                               : b.awake                         ? Vec4{0.2f, 0.9f, 0.3f, 1}
                                                                 : Vec4{0.1f, 0.35f, 0.15f, 1};
            const u32 edges = s.type == Shape2D::Type::Segment ? 1u : s.count > 1 ? s.count : 0u;
            for (u32 i = 0; i < edges; ++i) {
                const Vec2 out = s.normals[i] * s.radius;
                line(b.pose.toWorld(s.points[i] + out), b.pose.toWorld(s.points[(i + 1) % s.count] + out), color);
            }
            if (s.radius > 0.0f) {
                for (u32 i = 0; i < s.count; ++i) {
                    // The arc between the neighboring edges.
                    const Vec2 first = s.count > 1 ? s.normals[(i + s.count - 1) % s.count] : Vec2{1, 0};
                    const f32 sweepAngle = s.count > 1 ? acos(clamp(dot(first, s.normals[i]), -1.0f, 1.0f)) : kTwoPi;
                    const u32 steps = max(static_cast<u32>(sweepAngle * 4.0f), 1u);
                    Vec2 last = first;
                    for (u32 k = 1; k <= steps; ++k) {
                        const Vec2 next = Pose2D::fromAngle({}, sweepAngle * static_cast<f32>(k) / static_cast<f32>(steps)).rotate(first);
                        line(b.pose.toWorld(s.points[i] + last * s.radius), b.pose.toWorld(s.points[i] + next * s.radius), color);
                        last = next;
                    }
                }
                if (s.count == 1) line(b.pose.toWorld(s.points[0]), b.pose.toWorld(s.points[0] + Vec2{s.radius, 0}), color);
            }
        }
        if (options.bounds) {
            const Aabb& box = m_tree.fatBounds(slot.proxy);
            const Vec4 color{0.6f, 0.2f, 0.6f, 1};
            const Vec2 low = box.min.xy(), high = box.max.xy();
            line(low, Vec2{high.x, low.y}, color);
            line(Vec2{high.x, low.y}, high, color);
            line(high, Vec2{low.x, high.y}, color);
            line(Vec2{low.x, high.y}, low, color);
        }
    }
    if (options.contacts) {
        for (const Contact2D& c : m_touching) {
            for (u32 i = 0; i < c.manifold.count; ++i) {
                const Vec2 p = c.manifold.points[i].position;
                line(p, p + c.manifold.normal * max(c.impulses[i] * options.impulseScale, 0.02f), Vec4{1, 0.1f, 0.1f, 1});
            }
        }
    }
    for (const Joint2D& j : m_joints) {
        if (!j.alive || !options.joints) continue;
        const Body2D &a = m_bodies[j.desc.a.index], &b = m_bodies[j.desc.b.index];
        const Vec2 p = a.pose.toWorld(j.localA), q = b.pose.toWorld(j.localB);
        const Vec4 color{0.3f, 0.8f, 0.9f, 1};
        if (j.desc.a.index != 0) line(a.center, p, color);
        line(p, q, color);
        line(q, b.center, color);
    }
    for (const Body2D& b : m_bodies) {
        if (!b.alive) continue;
        if (options.centers) {
            line(b.center, b.center + b.pose.rotate(Vec2{0.2f, 0}), Vec4{1, 0.1f, 0.1f, 1});
            line(b.center, b.center + b.pose.rotate(Vec2{0, 0.2f}), Vec4{0.1f, 1, 0.1f, 1});
        }
        if (options.velocities && b.type != BodyType::Static) line(b.center, b.center + b.velocity, Vec4{1, 1, 1, 1});
    }
}

} // namespace nt::physics
