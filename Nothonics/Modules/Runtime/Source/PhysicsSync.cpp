#include "PhysicsSync.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::runtime {

using namespace physics;
using ecs::QueryDesc;

namespace {

u64 keyOf(BodyId id) { return (static_cast<u64>(id.generation) << 32) | id.index; }
Pose poseOf(const Transform& t) { return {t.translation, t.rotation}; }
bool samePlace(const Transform& a, const Transform& b) { return a.translation == b.translation && a.rotation == b.rotation; }
f32 angleOf(Quat q) { return 2.0f * atan2(q.z, q.w); } // about z
Quat turned(f32 angle) { return Quat::fromAxisAngle({0, 0, 1}, angle); }

} // namespace

PhysicsSync::PhysicsSync(ecs::World& world, World& physics, World2D& physics2D) : m_world(world), m_physics(physics), m_physics2D(physics2D) {
    m_allBodies = world.query(QueryDesc().read<Collider>().read<LocalTransform>());
    m_changedColliders = world.query(QueryDesc().changed<Collider>().read<LocalTransform>());
    m_placedColliders = world.query(QueryDesc().added<LocalTransform>().read<Collider>());
    m_changedRigid = world.query(QueryDesc().changed<RigidBody>().read<Collider>().read<LocalTransform>());
    m_allRigid = world.query(QueryDesc().read<RigidBody>().read<Collider>().read<LocalTransform>());
    m_movedStatics = world.query(QueryDesc().changed<LocalTransform>().read<Collider>().without<RigidBody>());
    m_allBodies2D = world.query(QueryDesc().read<Collider2D>().read<LocalTransform>());
    m_changedColliders2D = world.query(QueryDesc().changed<Collider2D>().read<LocalTransform>());
    m_placedColliders2D = world.query(QueryDesc().added<LocalTransform>().read<Collider2D>());
    m_changedRigid2D = world.query(QueryDesc().changed<RigidBody2D>().read<Collider2D>().read<LocalTransform>());
    m_allRigid2D = world.query(QueryDesc().read<RigidBody2D>().read<Collider2D>().read<LocalTransform>());
    m_movedStatics2D = world.query(QueryDesc().changed<LocalTransform>().read<Collider2D>().without<RigidBody2D>());
    m_allJoints = world.query(QueryDesc().read<BodyJoint>());
    m_addedJoints = world.query(QueryDesc().added<BodyJoint>());
    m_allCharacters = world.query(QueryDesc().read<Character>().read<LocalTransform>());
    m_addedCharacters = world.query(QueryDesc().added<Character>().read<LocalTransform>());
    m_allZones = world.query(QueryDesc().read<ForceZone>().read<LocalTransform>());
    m_allLadders = world.query(QueryDesc().read<Ladder>().read<LocalTransform>());
}

PhysicsSync::~PhysicsSync() {
    for (CharacterRecord& record : m_characters.records()) deleteObject(heapAllocator(), record.controller);
}

BodyId PhysicsSync::bodyOf(Entity entity) const {
    if (const BodyRecord* record = m_bodies.find(entity)) return record->body;
    if (const CharacterRecord* record = m_characters.find(entity)) return record->controller->body();
    return {};
}
BodyId PhysicsSync::body2DOf(Entity entity) const {
    const Body2DRecord* record = m_bodies2D.find(entity);
    return record ? record->body : BodyId{};
}
JointId PhysicsSync::jointOf(Entity entity) const {
    const JointRecord* record = m_joints.find(entity);
    return record ? record->joint : JointId{};
}
CharacterController* PhysicsSync::characterOf(Entity entity) const {
    const CharacterRecord* record = m_characters.find(entity);
    return record ? record->controller : nullptr;
}
Entity PhysicsSync::entityOf(BodyId body) const {
    const Entity* found = m_entityOfBody.find(keyOf(body));
    return found ? *found : Entity::null();
}
Entity PhysicsSync::entityOf2D(BodyId body) const {
    const Entity* found = m_entityOfBody2D.find(keyOf(body));
    return found ? *found : Entity::null();
}

// --- Transforms -----------------------------------------------------------------------------------------------

// Starts anew at a place, without a path from the last one.
void PhysicsSync::place(Moving& record, Entity entity, const Transform& world) {
    record.previous = record.current = world;
    record.written = m_world.get<LocalTransform>(entity)->value;
}

// The result of a step.
void PhysicsSync::write(Moving& record, Entity entity, const Transform& world) {
    record.previous = record.current;
    record.current = world;
    if (samePlace(record.previous, world)) return;
    const Entity parent = ecs::parentOf(m_world, entity);
    const Transform local = parent.isNull() ? world : inverse(currentWorldTransform(m_world, parent)) * world;
    Transform& value = m_world.getMut<LocalTransform>(entity)->value;
    value.translation = local.translation;
    value.rotation = local.rotation;
    record.written = value;
}

void PhysicsSync::show(Moving& record, Entity entity, f32 alpha, bool driven) {
    record.shown = false;
    const LocalTransform* transform = m_world.get<LocalTransform>(entity);
    if (!transform) return;
    // Teleported since the last step: at its new place at once. Kinematic bodies are on their way there.
    if (!driven && !(transform->value.translation == record.written.translation)) return;
    Transform world;
    world.translation = lerp(record.previous.translation, record.current.translation, alpha);
    world.rotation = slerp(record.previous.rotation, record.current.rotation, alpha);
    if (samePlace(record.previous, record.current)) world = record.current;
    const Entity parent = ecs::parentOf(m_world, entity);
    const Transform local = parent.isNull() ? world : inverse(currentWorldTransform(m_world, parent)) * world;
    if (samePlace(local, transform->value)) return;
    Transform& value = m_world.getMut<LocalTransform>(entity)->value;
    record.saved = value;
    record.shown = true;
    value.translation = local.translation;
    value.rotation = local.rotation;
}

void PhysicsSync::restore(Moving& record, Entity entity) {
    if (!record.shown) return;
    record.shown = false;
    if (LocalTransform* transform = m_world.getMut<LocalTransform>(entity)) transform->value = record.saved;
}

bool PhysicsSync::shownAt(Entity entity, f32 alpha, Transform& out) {
    Moving* record = m_characters.find(entity);
    const bool character = record != nullptr;
    if (!record) record = m_bodies.find(entity);
    if (!record) record = m_bodies2D.find(entity);
    if (!record || !(out.translation == record->written.translation)) return false;
    out.translation = lerp(record->previous.translation, record->current.translation, alpha);
    if (!character || out.rotation == record->written.rotation) out.rotation = slerp(record->previous.rotation, record->current.rotation, alpha);
    return true;
}

void PhysicsSync::showInterpolated(f32 alpha) {
    for (BodyRecord& record : m_bodies.records()) {
        if (record.type != BodyType::Static) show(record, record.entity, alpha, record.type == BodyType::Kinematic);
    }
    for (Body2DRecord& record : m_bodies2D.records()) {
        if (record.type != BodyType::Static) show(record, record.entity, alpha, record.type == BodyType::Kinematic);
    }
    for (CharacterRecord& record : m_characters.records()) {
        // The game turns characters. When it has done so since the last step, that is seen at once.
        const LocalTransform* transform = m_world.get<LocalTransform>(record.entity);
        if (transform && !(transform->value.rotation == record.written.rotation)) {
            const Quat rotation = ecs::parentOf(m_world, record.entity).isNull() ? transform->value.rotation : currentWorldTransform(m_world, record.entity).rotation;
            record.previous.rotation = record.current.rotation = rotation;
        }
        show(record, record.entity, alpha, false);
    }
}

void PhysicsSync::restore() {
    for (BodyRecord& record : m_bodies.records()) restore(record, record.entity);
    for (Body2DRecord& record : m_bodies2D.records()) restore(record, record.entity);
    for (CharacterRecord& record : m_characters.records()) restore(record, record.entity);
}

void PhysicsSync::teleport(Entity entity) {
    const Transform at = currentWorldTransform(m_world, entity);
    if (BodyRecord* record = m_bodies.find(entity); record && m_physics.alive(record->body) && m_world.has<LocalTransform>(entity)) {
        m_physics.setPose(record->body, poseOf(at));
        m_physics.wake(record->body);
        place(*record, entity, at);
        record->driven = false;
    }
    if (Body2DRecord* record = m_bodies2D.find(entity); record && m_physics2D.alive(record->body) && m_world.has<LocalTransform>(entity)) {
        m_physics2D.setPose(record->body, at.translation.xy(), angleOf(at.rotation));
        m_physics2D.wake(record->body);
        place(*record, entity, at);
        record->driven = false;
    }
}

void PhysicsSync::shiftOrigin(Vec3 offset) {
    const auto shift = [&](Moving& record, Entity entity) {
        record.previous.translation -= offset;
        record.current.translation -= offset;
        if (ecs::parentOf(m_world, entity).isNull()) record.written.translation -= offset;
    };
    for (BodyRecord& record : m_bodies.records()) shift(record, record.entity);
    for (Body2DRecord& record : m_bodies2D.records()) shift(record, record.entity);
    for (CharacterRecord& record : m_characters.records()) {
        shift(record, record.entity);
        record.controller->shiftOrigin(offset);
    }
    m_fields.shiftOrigin(offset);
}

// --- Bodies -----------------------------------------------------------------------------------------------------

void PhysicsSync::createBody(BodyRecord& record, const Collider& collider, const RigidBody* rigid) {
    const Transform at = currentWorldTransform(m_world, record.entity);
    BodyDesc desc;
    desc.type = rigid ? rigid->type : BodyType::Static;
    desc.shape = collider.shape;
    desc.position = at.translation;
    desc.rotation = at.rotation;
    desc.material = collider.material;
    desc.filter = collider.filter;
    desc.trigger = collider.trigger;
    desc.userData = record.entity.bits();
    if (rigid) {
        desc.velocity = rigid->velocity;
        desc.angularVelocity = rigid->angularVelocity;
        desc.mass = rigid->mass;
        desc.fixedRotation = rigid->fixedRotation;
    }
    record.body = m_physics.createBody(desc);
    record.type = desc.type;
    record.mass = desc.mass;
    record.rigid = rigid != nullptr;
    m_entityOfBody.set(keyOf(record.body), record.entity);
    place(record, record.entity, at);
    if (rigid) applyRigidBody(record, *rigid);
}

void PhysicsSync::applyRigidBody(BodyRecord& record, const RigidBody& rigid) {
    Body& body = m_physics.body(record.body);
    body.gravityScale = rigid.gravityScale;
    body.linearDamping = rigid.linearDamping;
    body.angularDamping = rigid.angularDamping;
    body.continuous = rigid.continuous;
    body.allowSleeping = rigid.allowSleeping;
    const bool turning = body.fixedRotation != rigid.fixedRotation;
    body.fixedRotation = rigid.fixedRotation;
    if (record.type != rigid.type || record.mass != rigid.mass || turning) {
        m_physics.setType(record.body, rigid.type, rigid.mass);
        record.type = rigid.type;
        record.mass = rigid.mass;
        record.driven = false;
    }
    record.rigid = true;
    m_physics.wake(record.body);
}

void PhysicsSync::syncBodies() {
    const auto create = [&](Entity entity, const Collider& collider) {
        BodyRecord& record = m_bodies.at(entity);
        if (!m_physics.alive(record.body)) createBody(record, collider, m_world.get<RigidBody>(entity));
    };
    m_placedColliders.each<const Collider>(create);
    m_changedColliders.each<const Collider>([&](Entity entity, const Collider& collider) {
        create(entity, collider);
        const BodyRecord& record = *m_bodies.find(entity);
        Body& body = m_physics.body(record.body);
        body.material = collider.material;
        body.trigger = collider.trigger;
        m_physics.setShape(record.body, collider.shape);
        m_physics.setFilter(record.body, collider.filter);
    });
    m_changedRigid.each<const RigidBody>([&](Entity entity, const RigidBody& rigid) { applyRigidBody(*m_bodies.find(entity), rigid); });
    m_bodies.sweep<Collider, LocalTransform>(m_world, m_allBodies, [&](BodyRecord& record) {
        if (!m_physics.alive(record.body)) return;
        m_deadBodies.push(keyOf(record.body));
        m_physics.destroyBody(record.body);
    });
    // Bodies that lost their RigidBody stand still from now on.
    u32 rigid = 0;
    for (const BodyRecord& record : m_bodies.records()) rigid += record.rigid ? 1 : 0;
    if (rigid == m_allRigid.count()) return;
    for (BodyRecord& record : m_bodies.records()) {
        if (!record.rigid || m_world.has<RigidBody>(record.entity)) continue;
        record.rigid = false;
        record.type = BodyType::Static;
        m_physics.setType(record.body, BodyType::Static, record.mass);
    }
}

void PhysicsSync::syncBodies2D() {
    const auto create = [&](Entity entity) {
        Body2DRecord& record = m_bodies2D.at(entity);
        if (m_physics2D.alive(record.body)) return;
        const Transform at = currentWorldTransform(m_world, entity);
        const RigidBody2D* rigid = m_world.get<RigidBody2D>(entity);
        Body2DDesc desc;
        if (rigid) desc = rigid->desc;
        else desc.type = BodyType::Static;
        desc.position = at.translation.xy();
        desc.angle = angleOf(at.rotation);
        desc.userData = entity.bits();
        record.body = m_physics2D.createBody(desc);
        record.type = desc.type;
        record.rigid = rigid != nullptr;
        m_entityOfBody2D.set(keyOf(record.body), entity);
        place(record, entity, at);
    };
    const auto setShape = [&](Entity entity, const Collider2D& collider) {
        create(entity);
        const BodyId id = m_bodies2D.find(entity)->body;
        while (!m_physics2D.body(id).shapes.empty()) m_physics2D.removeShape(m_physics2D.body(id).shapes.back());
        m_physics2D.addShape(id, collider.shape, collider.desc);
    };
    m_changedColliders2D.each<const Collider2D>(setShape);
    m_placedColliders2D.each<const Collider2D>([&](Entity entity, const Collider2D& collider) {
        const Body2DRecord* record = m_bodies2D.find(entity);
        if (!record || !m_physics2D.alive(record->body)) setShape(entity, collider);
    });
    m_changedRigid2D.each<const RigidBody2D>([&](Entity entity, const RigidBody2D& rigid) {
        Body2DRecord& record = *m_bodies2D.find(entity);
        Body2D& body = m_physics2D.body(record.body);
        const Body2DDesc& desc = rigid.desc;
        body.gravityScale = desc.gravityScale;
        body.linearDamping = desc.linearDamping;
        body.angularDamping = desc.angularDamping;
        body.continuous = desc.continuous;
        body.bullet = desc.bullet;
        body.allowSleeping = desc.allowSleeping;
        const bool turning = body.fixedRotation != desc.fixedRotation;
        body.fixedRotation = desc.fixedRotation;
        if (record.type != desc.type || turning) {
            m_physics2D.setType(record.body, desc.type);
            record.type = desc.type;
            record.driven = false;
        }
        record.rigid = true;
        m_physics2D.wake(record.body);
    });
    m_bodies2D.sweep<Collider2D, LocalTransform>(m_world, m_allBodies2D, [&](Body2DRecord& record) {
        if (!m_physics2D.alive(record.body)) return;
        m_deadBodies2D.push(keyOf(record.body));
        m_physics2D.destroyBody(record.body);
    });
    u32 rigid = 0;
    for (const Body2DRecord& record : m_bodies2D.records()) rigid += record.rigid ? 1 : 0;
    if (rigid == m_allRigid2D.count()) return;
    for (Body2DRecord& record : m_bodies2D.records()) {
        if (!record.rigid || m_world.has<RigidBody2D>(record.entity)) continue;
        record.rigid = false;
        record.type = BodyType::Static;
        m_physics2D.setType(record.body, BodyType::Static);
    }
}

// --- Joints and characters ----------------------------------------------------------------------------------------

bool PhysicsSync::createJoint(JointRecord& record, const BodyJoint& joint) {
    JointDesc desc = joint.desc;
    desc.a = joint.a.isNull() ? BodyId{} : bodyOf(joint.a);
    desc.b = bodyOf(joint.b);
    if (!desc.b.valid() || (!joint.a.isNull() && !desc.a.valid())) return false; // not there yet
    if (joint.here) {
        const Transform at = currentWorldTransform(m_world, record.entity);
        desc.frameA = desc.frameB = {at.translation, normalize(at.rotation)};
        if (desc.type == physics::JointType::Distance) {
            if (desc.a.valid()) desc.frameA = m_physics.pose(desc.a);
            desc.frameB = m_physics.pose(desc.b);
        }
    }
    record.joint = m_physics.createJoint(desc);
    return true;
}

void PhysicsSync::syncJoints() {
    m_addedJoints.each<>([&](Entity entity) { m_joints.at(entity); });
    m_joints.sweep<BodyJoint>(m_world, m_allJoints, [&](JointRecord& record) {
        if (m_physics.alive(record.joint)) m_physics.destroyJoint(record.joint);
    });
    for (JointRecord& record : m_joints.records()) {
        if (!record.joint.valid()) createJoint(record, *m_world.get<BodyJoint>(record.entity));
    }
}

void PhysicsSync::syncCharacters() {
    m_addedCharacters.each<const Character>([&](Entity entity, const Character& character) {
        CharacterRecord& record = m_characters.at(entity);
        if (record.controller) deleteObject(heapAllocator(), record.controller);
        const Transform at = currentWorldTransform(m_world, entity);
        CharacterDesc desc = character.desc;
        desc.position = at.translation;
        record.controller = newObject<CharacterController>(heapAllocator(), m_physics, desc);
        m_physics.body(record.controller->body()).userData = entity.bits();
        m_entityOfBody.set(keyOf(record.controller->body()), entity);
        place(record, entity, at);
    });
    m_characters.sweep<Character, LocalTransform>(m_world, m_allCharacters, [&](CharacterRecord& record) {
        m_deadBodies.push(keyOf(record.controller->body()));
        deleteObject(heapAllocator(), record.controller);
    });
}

void PhysicsSync::syncZones() {
    m_allZones.each<const ForceZone>([&](Entity entity, const ForceZone& zone) {
        ZoneRecord& record = m_zones.at(entity);
        physics::ForceField field = zone.field;
        field.pose = poseOf(currentWorldTransform(m_world, entity));
        if (record.field == ~0u) record.field = m_fields.add(field);
        else m_fields.at(record.field) = field;
    });
    m_zones.sweep<ForceZone, LocalTransform>(m_world, m_allZones, [&](ZoneRecord& record) { m_fields.remove(record.field); });
}

// --- The step -------------------------------------------------------------------------------------------------------

void PhysicsSync::beforeStep(f32 dt) {
    m_movedStatics.each<>([&](Entity entity) {
        BodyRecord& record = m_bodies.at(entity);
        const Transform at = currentWorldTransform(m_world, entity);
        if (!samePlace(at, record.current)) m_physics.setPose(record.body, poseOf(at));
        place(record, entity, at);
    });
    m_movedStatics2D.each<>([&](Entity entity) {
        Body2DRecord& record = m_bodies2D.at(entity);
        const Transform at = currentWorldTransform(m_world, entity);
        if (!samePlace(at, record.current)) m_physics2D.setPose(record.body, at.translation.xy(), angleOf(at.rotation));
        place(record, entity, at);
    });
    for (BodyRecord& record : m_bodies.records()) {
        const bool attached = !ecs::parentOf(m_world, record.entity).isNull(); // may be moved by its parent
        if (record.type == BodyType::Static && !attached) continue;
        const bool moved = !samePlace(m_world.get<LocalTransform>(record.entity)->value, record.written);
        if (record.type == BodyType::Dynamic) {
            if (!moved) continue;
            const Transform at = currentWorldTransform(m_world, record.entity);
            m_physics.setPose(record.body, poseOf(at));
            m_physics.wake(record.body);
            place(record, record.entity, at);
            continue;
        }
        const Transform at = moved || attached ? currentWorldTransform(m_world, record.entity) : record.current;
        if (record.type == BodyType::Static) {
            if (samePlace(at, record.current)) continue;
            m_physics.setPose(record.body, poseOf(at));
            place(record, record.entity, at);
        } else if (!samePlace(at, record.current)) {
            m_physics.moveKinematic(record.body, poseOf(at), dt);
            record.driven = true;
        } else if (record.driven) {
            m_physics.setVelocity(record.body, {});
            m_physics.setAngularVelocity(record.body, {});
            record.driven = false;
        }
    }
    for (Body2DRecord& record : m_bodies2D.records()) {
        if (record.type == BodyType::Static) continue;
        const bool moved = !samePlace(m_world.get<LocalTransform>(record.entity)->value, record.written);
        const Transform at = moved ? currentWorldTransform(m_world, record.entity) : record.current;
        if (record.type == BodyType::Dynamic) {
            if (!moved) continue;
            m_physics2D.setPose(record.body, at.translation.xy(), angleOf(at.rotation));
            m_physics2D.wake(record.body);
            place(record, record.entity, at);
        } else if (moved) {
            const f32 turn = angleOf(at.rotation * conjugate(record.current.rotation));
            m_physics2D.setVelocity(record.body, (at.translation - record.current.translation).xy() / dt, turn / dt);
            record.driven = true;
        } else if (record.driven) {
            m_physics2D.setVelocity(record.body, {}, 0.0f);
            record.driven = false;
        }
    }
    findLadders();
    for (CharacterRecord& record : m_characters.records()) {
        const Transform& local = m_world.get<LocalTransform>(record.entity)->value;
        if (!(local.translation == record.written.translation)) {
            const Transform at = currentWorldTransform(m_world, record.entity);
            record.controller->teleport(at.translation);
            place(record, record.entity, at);
        }
        Character& character = *m_world.getMut<Character>(record.entity);
        character.climbing = climb(record, character, dt);
        if (!character.climbing) character.on = {}, character.stepsOver = false;
        if (character.jumpSpeed > 0.0f) record.controller->jump(character.jumpSpeed);
        character.jumpSpeed = 0.0f;
        f32 surface;
        Vec3 flow{};
        const Vec3 middle = record.controller->position();
        // Out of the water again only when the ground is high enough to stand on
        const f32 deep = character.swimsAt > 0.0f && m_fields.fluidAt(middle, surface, &flow) && !m_fields.dryAt(middle) && !character.climbing ? surface - middle.y : -1e9f;
        character.swimming = deep > character.swimsAt + (character.swimming ? -0.3f : 0.1f) && !(character.swimming && record.controller->grounded() && deep < character.swimsAt);
        if (character.climbing) {} // has moved
        else if (character.swimming) record.controller->swim(Vec3{character.velocity.x, clamp((deep - character.swimsAt) * 3.0f, -1.5f, 2.2f), character.velocity.z} + flow, dt);
        else record.controller->moveWithGravity(character.velocity, dt);
        character.grounded = record.controller->grounded();
        character.achieved = record.controller->velocity();
        record.turn = character.turned = character.turnsWithGround ? record.controller->groundTurn() : 0.0f;
    }
}

void PhysicsSync::findLadders() {
    m_ladders.clear();
    m_allLadders.each<const Ladder>([&](Entity entity, const Ladder& ladder) {
        if (!ladder.enabled) return;
        const Transform at = currentWorldTransform(m_world, entity);
        const Vec3 foot = at.transformPoint(ladder.foot), top = at.transformPoint(ladder.top);
        Vec3 ahead{top.x - foot.x, 0, top.z - foot.z};
        if (lengthSquared(ahead) < 1e-4f) ahead = at.rotation.rotate({0, 0, -1}), ahead.y = 0.0f;
        m_ladders.push({entity, foot, top, normalize(ahead), ladder.reach, ladder.leans});
    });
}

bool PhysicsSync::climb(CharacterRecord& record, Character& character, f32 dt) {
    record.letsGo = max(record.letsGo - dt, 0.0f);
    character.stepsOver = false;
    physics::CharacterController& walker = *record.controller;
    const Vec3 feet = walker.position() - Vec3{0, character.desc.halfHeight + character.desc.radius, 0};
    const Vec3 wish{character.velocity.x, 0, character.velocity.z};
    const f32 wanted = length(wish);
    if (character.climbSpeed <= 0.0f || (character.jumpSpeed > 0.0f && !record.ladder.isNull())) {
        if (!record.ladder.isNull()) record.letsGo = 0.6f;
        record.ladder = {};
        return false;
    }
    const Climb* on = nullptr;
    for (const Climb& ladder : m_ladders) {
        if (ladder.entity == record.ladder) on = &ladder;
    }
    if (!on) {
        record.ladder = {};
        if (wanted < 0.1f || record.letsGo > 0.0f) return false;
        for (const Climb& ladder : m_ladders) {
            const Vec3 off = feet - ladder.foot;
            const f32 along = dot(off, ladder.ahead), aside = abs(off.x * ladder.ahead.z - off.z * ladder.ahead.x), way = dot(wish, ladder.ahead) / wanted;
            if (aside > ladder.reach || off.y < -0.4f || feet.y > ladder.top.y + 0.3f) continue;
            const bool above = feet.y > ladder.top.y - 0.4f;
            // From above they come backwards, from the edge on
            if (above ? way < -0.5f && along > -ladder.reach && along < max(ladder.reach, dot(ladder.top - ladder.foot, ladder.ahead) - 0.1f) : way > 0.5f && abs(along) < ladder.reach) {
                on = &ladder;
                record.ladder = ladder.entity, record.rung = ladder.foot;
                break;
            }
        }
        if (!on) return false;
    }
    const Vec3 moves = dt > 0.0f ? (on->foot - record.rung) / dt : Vec3{};
    record.rung = on->foot;
    character.ladder = on->ahead, character.on = on->entity;
    const f32 push = wanted > 0.1f ? dot(wish, on->ahead) / wanted : 0.0f;
    const f32 up = abs(push) > 0.3f ? (push > 0.0f ? 1.0f : -1.0f) * min(wanted / 1.5f, 1.0f) * character.climbSpeed : 0.0f;
    const Vec3 line = on->foot + on->ahead * (on->leans * saturate((feet.y - on->foot.y) / max(on->top.y - on->foot.y, 0.01f)));
    const Vec3 toLine{line.x - feet.x, 0, line.z - feet.z}, toTop{on->top.x - feet.x, 0, on->top.z - feet.z};
    Vec3 velocity{};
    if (feet.y > on->top.y - 0.05f && push > -0.3f && dot(toTop, on->ahead) < 0.2f) { // stands above, and may go anywhere
        record.ladder = {};
        return false;
    }
    if (feet.y > on->top.y - 0.05f && up > 0.0f) { // over the edge
        if (length(toTop) < 0.12f || dot(toTop, on->ahead) < 0.05f) {
            record.ladder = {};
            return false;
        }
        velocity = normalize(toTop) * 1.6f;
        velocity.y = (on->top.y + 0.04f - feet.y) * 8.0f;
        character.stepsOver = true;
    } else if (feet.y < on->foot.y + 0.1f && up <= 0.0f && wanted > 0.1f) { // down, or away from it to one side
        record.ladder = {};
        return false;
    } else {
        const f32 off = length(toLine);
        velocity = off > 1e-3f ? toLine * (min(off * 10.0f, 1.6f) / off) : Vec3{};
        // First all the way back from the edge, then down
        if (up <= 0.0f && off > 0.1f && feet.y > on->top.y - 0.2f) velocity.y = (on->top.y + 0.04f - feet.y) * 8.0f, character.stepsOver = true;
        else velocity.y = up;
    }
    walker.swim(velocity + moves, dt, 16.0f);
    // Something is in the way, and they have been pulled far off it
    if (length(toLine) > length(on->top - on->foot) + 1.0f) record.ladder = {};
    return true;
}

void PhysicsSync::afterStep() {
    for (BodyRecord& record : m_bodies.records()) {
        if (record.type == BodyType::Static) continue;
        const Pose pose = m_physics.pose(record.body);
        Transform at = record.current;
        at.translation = pose.position;
        at.rotation = pose.rotation;
        write(record, record.entity, at);
    }
    for (Body2DRecord& record : m_bodies2D.records()) {
        if (record.type == BodyType::Static) continue;
        const Vec2 position = m_physics2D.position(record.body);
        Transform at = record.current;
        at.translation = Vec3{position.x, position.y, at.translation.z};
        at.rotation = turned(m_physics2D.angle(record.body));
        write(record, record.entity, at);
    }
    for (CharacterRecord& record : m_characters.records()) {
        Transform at = currentWorldTransform(m_world, record.entity);
        if (record.turn != 0.0f) at.rotation = normalize(Quat::fromAxisAngle({0, 1, 0}, record.turn) * at.rotation);
        at.translation = record.controller->position();
        write(record, record.entity, at);
        record.written.rotation = m_world.get<LocalTransform>(record.entity)->value.rotation;
    }
}

void PhysicsSync::sendEvents() {
    // Contacts by pair, to look up those that began.
    const auto pairOf = [](BodyId a, BodyId b) { return static_cast<u64>(min(a.index, b.index)) << 32 | max(a.index, b.index); };
    m_strongest.clear();
    bool any = false;
    for (const ContactEvent& event : m_physics.events()) any |= event.type == ContactEvent::Type::Begin && !event.trigger;
    const Span<const Contact> contacts = m_physics.contacts();
    for (u32 i = 0; any && i < contacts.size(); ++i) {
        const u64 pair = pairOf(contacts[i].a, contacts[i].b);
        const u32* best = m_strongest.find(pair);
        if (!best || contacts[i].impulse > contacts[*best].impulse) m_strongest.set(pair, i);
    }
    for (const ContactEvent& event : m_physics.events()) {
        CollisionEvent out;
        out.a = entityOf(event.a);
        out.b = entityOf(event.b);
        out.begin = event.type == ContactEvent::Type::Begin;
        out.trigger = event.trigger;
        const u32* strongest = out.begin && !out.trigger ? m_strongest.find(pairOf(event.a, event.b)) : nullptr;
        if (strongest) {
            const Contact& contact = contacts[*strongest];
            out.position = contact.pointCount > 0 ? contact.points[0] : m_physics.position(event.a);
            out.normal = contact.a == event.a ? contact.normal : -contact.normal;
            out.impulse = contact.impulse;
        }
        m_world.send(out);
    }
    for (const JointBreak& broken : m_physics.brokenJoints()) {
        for (JointRecord& record : m_joints.records()) {
            if (!(record.joint == broken.joint)) continue;
            JointBreakEvent out;
            out.joint = record.entity;
            out.a = entityOf(broken.a);
            out.b = entityOf(broken.b);
            out.force = broken.force;
            out.torque = broken.torque;
            m_world.send(out);
            m_world.remove<BodyJoint>(record.entity); // the record goes with the next step
            break;
        }
    }
    for (const ContactEvent2D& event : m_physics2D.events()) {
        m_world.send(CollisionEvent2D{entityOf2D(event.a), entityOf2D(event.b), event.type == ContactEvent2D::Type::Begin, event.trigger});
    }
    for (u64 key : m_deadBodies) m_entityOfBody.remove(key);
    for (u64 key : m_deadBodies2D) m_entityOfBody2D.remove(key);
    m_deadBodies.clear();
    m_deadBodies2D.clear();
}

void PhysicsSync::step(f32 dt) {
    syncBodies();
    syncBodies2D();
    syncCharacters();
    syncJoints();
    syncZones();
    beforeStep(dt);
    m_fields.apply(m_physics, dt);
    if (m_physics.bodyCount() > 0) m_physics.step(dt);
    if (m_physics2D.bodyCount() > 0) m_physics2D.step(dt);
    afterStep();
    sendEvents();
}

} // namespace nt::runtime
