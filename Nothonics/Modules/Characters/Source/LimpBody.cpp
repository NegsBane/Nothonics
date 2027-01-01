#include <Nothonics/Characters/LimpBody.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

using namespace runtime;
using physics::Shape;

namespace {
u32 gGroup = 1000; // the bones of one body do not collide with each other
}

void LimpBody::create(Engine& engine, const PersonKit& kit, Vec3 feet, Quat turned, Vec3 velocity) {
    Array<physics::Pose> poses;
    const f32 size = kit.size > 0.0f ? kit.size : 1.0f;
    for (const physics::Pose& rest : kit.restBones) poses.push({feet + turned.rotate(rest.position * size), turned * rest.rotation});
    create(engine, kit, poses.span());
    for (u32 i = 0; i < m_ragdoll->boneCount(); ++i) engine.physics().setVelocity(m_ragdoll->body(i), velocity);
}

void LimpBody::create(Engine& engine, const PersonKit& kit, Span<const physics::Pose> bones, f32 size) {
    destroy();
    m_size = size > 0.0f ? size : kit.size > 0.0f ? kit.size : 1.0f;
    m_engine = &engine;
    m_kit = &kit;
    m_ragdoll = makeUnique<physics::Ragdoll>(engine.physics());
    physics::CollisionFilter filter;
    filter.group = ++gGroup;
    Array<physics::RagdollBone> parts;
    m_rest = kit.restBones;
    if (Array<u32> joints; abs(m_size - 1.0f) > 1e-3f) makeHumanBones(kit.skeleton, parts, m_rest, joints, kit.built, m_size); // joints have no scale: smaller bones instead
    m_ragdoll->create(parts.empty() ? kit.bones.span() : parts.span(), m_rest.span(), {}, filter);
    m_ragdoll->setPoses(bones);
    m_before.clear();
    for (const physics::Pose& bone : bones) m_before.push(bone);

    SkinnedMeshRenderer renderer;
    renderer.mesh = kit.figure ? kit.figure : &kit.mesh;
    renderer.materials = kit.materials;
    renderer.clear = kit.clear, renderer.spirit = kit.spirit;
    AnimationPlayer player;
    player.skeleton = &kit.skeleton;
    entity = engine.world().create(LocalTransform{}, move(renderer), move(player), PoseModifier{&LimpBody::posed, this});
    kit.dress(engine.world(), entity);
    m_sway.setup(kit.skeleton, kit.chains.span());
}

void LimpBody::destroy() {
    if (!m_ragdoll) return;
    if (m_engine->world().alive(entity)) m_engine->world().destroyRecursive(entity);
    m_ragdoll.reset();
    entity = {};
}

void LimpBody::step(f32 strength) {
    if (!m_ragdoll) return;
    m_ragdoll->bonePoses(m_before.span());
    if (strength > 0.01f) m_ragdoll->drive(m_rest.span(), 4.0f, 1.0f, 260.0f * strength);
    else m_ragdoll->goLimp();
}

void LimpBody::posed(ecs::World& world, ecs::Entity entity, const animation::Skeleton& skeleton, Span<Transform> local, void* user) {
    LimpBody& body = *static_cast<LimpBody*>(user);
    const f32 part = body.m_engine->stepFraction();
    Array<physics::Pose> bones;
    bones.resize(body.m_ragdoll->boneCount());
    body.m_ragdoll->bonePoses(bones.span());
    for (u32 i = 0; i < bones.size(); ++i) bones[i] = {lerp(body.m_before[i].position, bones[i].position, part), slerp(body.m_before[i].rotation, bones[i].rotation, part)};
    // Where the hips are, so that the renderer knows where to look for it
    Transform at = Transform::fromTranslation(bones[0].position - Vec3{0, skeleton.rest[kHips].translation.y * body.m_size, 0});
    at.scale = Vec3{body.m_size};
    world.getMut<LocalTransform>(entity)->value = at;
    animation::Pose pose = skeleton.restPose();
    pose.joints[kNeck].rotation = {};
    Array<Transform> model;
    model.resize(skeleton.jointCount());
    body.m_kit->binding.toPose(skeleton, bones.span(), at, pose, model.span());
    body.m_sway.update(static_cast<f32>(body.m_engine->time().delta), skeleton, {at, {}, {}, false}, pose.joints.span(), model.span());
    for (u32 i = 0; i < local.size(); ++i) local[i] = pose.joints[i];
}

void FallenFighter::fall(Engine& engine, Fighter& fighter, const PersonKit& kit, Vec3 push) {
    clear();
    m_engine = &engine;
    ecs::World& world = engine.world();
    Array<physics::Pose> poses;
    poses.resize(kit.bones.size());
    fighter.bonePoses(kit.binding, poses.span());
    body.create(engine, kit, poses.span(), fighter.person.size());
    for (u32 i = 0; i < poses.size(); ++i) {
        const f32 high = clamp((poses[i].position.y - fighter.person.feet().y - 0.6f) * 1.4f, 0.2f, 1.2f);
        engine.physics().setVelocity(body.ragdoll().body(i), fighter.person.velocity() * 0.6f + push * high);
    }
    const auto drop = [&](ecs::Entity held, Shape shape, f32 mass, Vec3 velocity) {
        MeshRenderer look = *world.get<MeshRenderer>(held);
        const ecs::Entity e = world.create(*world.get<LocalTransform>(held), move(look));
        world.add(e, Collider{move(shape), {}, {}, false});
        RigidBody rigid;
        rigid.mass = mass;
        rigid.velocity = velocity;
        world.add(e, move(rigid));
        return e;
    };
    static const physics::CompoundData blade = [] {
        physics::CompoundData data;
        data.add(Shape::makeBox({0.012f, 0.022f, 0.4f}), physics::Pose{{0, 0, -0.5f}, {}});
        data.add(Shape::makeBox({0.014f, 0.1f, 0.014f}), physics::Pose{{0, 0, -0.092f}, {}});
        data.add(Shape::makeBox({0.018f, 0.018f, 0.1f}), physics::Pose{{0, 0, 0.02f}, {}});
        data.finish();
        return data;
    }();
    sword = drop(fighter.sword, Shape::makeCompound(blade), 1.4f, push * 0.8f + Vec3{0, 1.0f, 0});
    shield = drop(fighter.shield, Shape::makeBox({0.22f, 0.22f, 0.035f}), 4.0f, push * 0.5f);
    fighter.fallDown();
}

void FallenFighter::clear() {
    body.destroy();
    const ecs::Entity things[] = {sword, shield};
    for (const ecs::Entity e : things) {
        if (m_engine && !e.isNull() && m_engine->world().alive(e)) m_engine->world().destroyRecursive(e);
    }
    sword = shield = {};
}

} // namespace nt::characters
