#include <Nothonics/Characters/Person.h>

#include <Nothonics/Animation/IK.h>
#include <Nothonics/Characters/Cape.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

using namespace runtime;

namespace {
constexpr f32 kCrouched = 0.56f; // of the height, when they crouch
}

void PersonKit::make(Engine& engine, const HumanoidLook& how, Span<const u32> colors) {
    static constexpr struct {
        u32 color;
        f32 roughness, metallic;
    } kUsual[static_cast<u32>(Part::Count)] = {{0xC98F6B, 0.5f, 0}, {0x3A2618, 0.7f, 0}, {0x20242A, 0.15f, 0}, {0x4F6D8F, 0.85f, 0}, {0x3C3F46, 0.9f, 0}, {0x4A2F1D, 0.6f, 0}, {0xB9BEC6, 0.32f, 1}, {0x8C2F2B, 0.9f, 0}, {0xC9A145, 0.35f, 1}, {0x9A2A24, 0.85f, 0}};
    look = how;
    skeleton = makeHumanSkeleton();
    makeHumanMesh(skeleton, look, mesh);
    Array<u32> joints;
    makeHumanBones(skeleton, bones, restBones, joints);
    binding.setup(skeleton, joints.span(), restBones.span());
    materials.clear();
    if (engine.headless()) return;
    for (u32 i = 0; i < static_cast<u32>(Part::Count); ++i) {
        render::MaterialDesc desc;
        desc.baseColor = colorFromHex(i < colors.size() && colors[i] ? colors[i] : kUsual[i].color);
        desc.roughness = kUsual[i].roughness;
        desc.metallic = kUsual[i].metallic;
        materials.push(engine.scene().addMaterial(desc));
    }
}

bool PersonKit::wear(const Model& model, FunctionRef<render::MaterialId(StringView part, render::MaterialId own)> finish) {
    if (model.skinCount() == 0 || model.skeleton(0).jointCount() != kJointCount) return false;
    if (skeleton.jointCount() == 0) skeleton = makeHumanSkeleton();
    for (u32 i = 0; i < kJointCount; ++i) {
        if (model.skeleton(0).names[i] != skeleton.names[i]) return false;
    }
    figure = nullptr;
    model.forEachSkinnedPart([&](StringView, u32 skin, const geometry::Mesh& shape, Span<const render::MaterialId> own) {
        if (skin != 0 || figure) return;
        figure = &shape;
        materials.clear();
        for (u32 i = 0; i < own.size(); ++i) materials.push(finish(model.materialName(i), own[i]));
    });
    if (!figure) return false;
    if (bones.empty()) {
        Array<u32> joints;
        makeHumanBones(skeleton, bones, restBones, joints);
        binding.setup(skeleton, joints.span(), restBones.span());
    }
    return true;
}

void PersonKit::dress(ecs::World& world, ecs::Entity wearer, Array<ecs::Entity>* made) const {
    for (const Extra& extra : extras) {
        MeshRenderer shown;
        shown.clear = clear, shown.spirit = spirit;
        shown.mesh = extra.mesh;
        shown.materials = extra.materials;
        shown.figure = true;
        const ecs::Entity entity = world.create(LocalTransform{extra.offset}, JointAttachment{extra.joint, extra.offset}, move(shown));
        ecs::setParent(world, entity, wearer);
        if (made) made->push(entity);
    }
}

f32 Person::standing() const { return kHumanHeight * 0.5f * m_size - m_radius; }

void Person::create(Engine& engine, const PersonKit& kit, Vec3 feet, f32 facingYaw, f32 size) {
    m_engine = &engine;
    m_kit = &kit;
    m_size = size;
    m_radius = kRadius * (size < 1.0f ? sqrt(size) : size);
    m_halfHeight = standing();
    m_crouches = m_sits = m_bench = m_lies = false;
    m_lying = m_lieSpeed = 0.0f;
    m_crouch = m_swims = m_stroke = m_ahead = m_climbs = m_rung = 0.0f;
    climber.reset(), m_ladder = {};
    m_velocity = {};
    yaw = facingYaw;
    Character character;
    character.desc.radius = m_radius;
    character.desc.halfHeight = m_halfHeight;
    character.swimsAt = 0.6f * min(m_size, 1.0f);
    ecs::World& world = engine.world();
    entity = world.create(LocalTransform{Transform{feet + Vec3{0, height(), 0}, Quat::fromAxisAngle({0, 1, 0}, yaw), Vec3{1.0f}}}, move(character));
    SkinnedMeshRenderer renderer;
    renderer.mesh = kit.figure ? kit.figure : &kit.mesh;
    renderer.materials = kit.materials;
    renderer.clear = kit.clear, renderer.spirit = kit.spirit;
    AnimationPlayer player;
    player.skeleton = &kit.skeleton;
    body = world.create(LocalTransform{Transform{{0, -height(), 0}, {}, Vec3{size}}}, move(renderer), move(player), PoseModifier{&Person::posed, this});
    ecs::setParent(world, body, entity);
    m_extras.clear(), m_revision = kit.revision, m_ownSize = kit.size > 0.0f && size == kit.size;
    kit.dress(world, body, &m_extras);
    m_ease = 0.0f;
    refit();
    m_pose = kit.skeleton.restPose();
    animation::localToModel(kit.skeleton, m_pose.joints.span(), m_model.span());
    gait.reset(feet / m_size, yaw), motion.reset(feet / m_size, yaw);
}

// What lies before the chest: armor and coats are not as thick everywhere as the limbs say
void frontOf(const PersonKit& kit, Span<const Transform> joints, Array<physics::RoundedCone>& limbs) {
    if (kit.front[0] == Vec3{}) return;
    constexpr f32 kRound = 0.1f;
    // (Lying across, so that nothing slides off to the side)
    for (const Vec3& front : kit.front) limbs.push(physics::RoundedCone{joints[kChest].transformPoint(front + Vec3{-0.07f, 0, kRound}), joints[kChest].transformPoint(front + Vec3{0.07f, 0, kRound}), kRound, kRound});
}

void Person::refit() {
    m_lengths = lengthsOf(m_kit->skeleton, m_kit->built);
    climber.built = rower.built = m_lengths;
    // Short legs step more quickly, so that the small ones walk where the tall ones do
    const f32 quick = m_lengths.usual ? 1.0f : clamp(sqrt(m_lengths.legs() * m_size), 0.6f, 1.1f);
    gait.use(m_lengths), motion.use(m_lengths, quick);
    m_model.resize(m_kit->skeleton.jointCount());
    if (m_kit->chains.empty()) return m_sway.setup(m_kit->skeleton, {});
    Array<Transform> still;
    still.resize(m_kit->skeleton.jointCount());
    animation::localToModel(m_kit->skeleton, m_kit->skeleton.rest.span(), still.span());
    limbsOf(m_kit->look, m_kit->built, still.span(), m_limbs), frontOf(*m_kit, still.span(), m_limbs);
    m_sway.setup(m_kit->skeleton, m_kit->chains.span(), m_limbs.span(), legsAmong(m_kit->look));
}

// Somebody is dressed anew while they stand there, as when a slider is dragged: they go on with what they do in the new body
void Person::redress() {
    m_revision = m_kit->revision;
    ecs::World& world = m_engine->world();
    const f32 before = m_size;
    if (m_kit->size > 0.0f && (m_ownSize || m_revision == 1)) m_size = m_kit->size, m_ownSize = true;
    if (abs(m_size - before) > 1e-4f) {
        const Vec3 at = m_sits ? Vec3{} : feet();
        const f32 radius = kRadius * (m_size < 1.0f ? sqrt(m_size) : m_size);
        // A little taller is only a change of height; whoever becomes another person needs another capsule
        physics::CharacterController* const walker = controller();
        const bool other = walker && abs(radius - m_radius) > 0.012f;
        if (other || !walker) m_radius = radius;
        const f32 half = m_crouches ? max(kHumanHeight * 0.5f * m_size * kCrouched - m_radius, 0.02f) : standing();
        if (walker && !other && !walker->setHalfHeight(half)) m_size = before; // no room to grow
        else {
            m_halfHeight = half;
            if (!m_sits) world.getMut<LocalTransform>(entity)->value.translation = at + Vec3{0, height(), 0};
            if (other) {
                Character character = *world.get<Character>(entity);
                character.desc.radius = m_radius, character.desc.halfHeight = m_halfHeight, character.swimsAt = 0.6f * min(m_size, 1.0f);
                world.remove<Character>(entity);
                world.add(entity, move(character));
            }
        }
        m_ground = {}; // its place was measured with the size before
        const f32 change = before / m_size;
        gait.scale(change), motion.scale(change);
        Transform& shown = world.getMut<LocalTransform>(body)->value;
        shown.translation.y = -height(), shown.scale = Vec3{m_size};
    }
    refit();
    if (m_sits) { // the hips stay on the seat, however long the legs are now
        const f32 lift = height() - m_kit->skeleton.rest[kHips].translation.y * m_size, higher = lift - m_lift;
        Transform& sits = world.getMut<LocalTransform>(entity)->value;
        sits.translation.y += higher * sits.scale.x, m_lift = lift;
        if (JointAttachment* const on = world.getMut<JointAttachment>(entity)) on->offset.translation.y += higher * sits.scale.x;
    }
    for (const ecs::Entity extra : m_extras) {
        if (world.alive(extra)) world.destroyRecursive(extra);
    }
    m_extras.clear();
    m_kit->dress(world, body, &m_extras);
    SkinnedMeshRenderer& renderer = *world.getMut<SkinnedMeshRenderer>(body);
    renderer.materials = m_kit->materials;
}

// Hair, tails and wings, after everything else. Whoever is far away does without
void Person::sway(f32 dt, const animation::Skeleton& skeleton, Span<Transform> local) {
    if (m_sway.empty()) return;
    const Transform place = shownPlace();
    m_seen -= dt;
    if (m_seen <= 0.0f) {
        m_seen = 0.4f;
        f32 nearest = 1e6f;
        bool any = false;
        m_engine->world().query(ecs::QueryDesc().read<CameraView>().read<WorldTransform>()).each<const CameraView, const WorldTransform>([&](ecs::Entity, const CameraView& view, const WorldTransform& at) {
            if (view.active) nearest = min(nearest, length(at.matrix.translation() - place.translation) * (view.lens.projection == render::Projection::Perspective ? view.lens.fovY : 0.0f)), any = true;
        });
        const f32 far = 26.0f * max(m_size, 0.8f); // meters at an angle of one radian
        m_near = !any || nearest < (m_near ? far * 1.15f : far);
    }
    if (!m_near) return m_sway.rest();
    animation::localToModel(skeleton, m_pose.joints.span(), m_model.span()); // of whoever has changed the pose last
    bool touches = false;
    for (const SwayChain& chain : m_kit->chains) touches |= chain.radius > 0.0f;
    if (touches) limbsOf(m_kit->look, m_kit->built, m_model.span(), m_limbs), frontOf(*m_kit, m_model.span(), m_limbs);
    else m_limbs.clear();
    if (m_sits && touches) { // what they sit on is part of what cloth lies on
        const Vec3 hips = m_model[kHips].translation;
        const f32 broad = m_bench ? 0.14f : saddle / m_size;
        const Vec3 along = m_bench ? Vec3{0.45f, 0, 0} : Vec3{0, 0, 0.9f};
        m_limbs.push(physics::RoundedCone{hips - Vec3{0, broad + 0.09f, 0} - along, hips - Vec3{0, broad + 0.09f, 0} + along, broad, broad});
    }
    m_sway.update(dt, skeleton, {place, wind, m_limbs.span(), !m_sits && m_swims < 0.1f}, m_pose.joints.span(), m_model.span());
    for (u32 i = kJointCount; i < local.size(); ++i) local[i] = m_pose.joints[i];
}

void Person::destroy() {
    if (m_engine) m_auras.stop(*m_engine);
    if (m_engine && m_engine->world().alive(entity)) m_engine->world().destroyRecursive(entity);
    m_engine = nullptr;
}

void Person::walk(Vec3 wanted, f32 dt) {
    if (m_sits || m_lies) return;
    Character& character = *m_engine->world().getMut<Character>(entity);
    wanted.y = 0.0f;
    yaw = wrapAngle(yaw + character.turned);
    if (character.swimming) wanted = wanted * swimShare; // nobody swims as fast as they run
    const f32 change = agility * (character.grounded || character.climbing ? 1.0f : 0.3f) * dt; // whoever lets go of the way stops on a ladder at once
    const Vec3 difference = wanted - m_velocity;
    const f32 size = length(difference);
    m_velocity = size <= change ? wanted : m_velocity + difference * (change / size);
    character.velocity = m_velocity;
    m_engine->world().getMut<LocalTransform>(entity)->value.rotation = Quat::fromAxisAngle({0, 1, 0}, yaw);
}

void Person::turn(f32 toYaw, f32 radiansPerSecond, f32 dt) {
    // On a ladder they look at it, wherever they want to go.
    if (const Character* const on = m_engine->world().get<Character>(entity); on && on->climbing) toYaw = atan2(-on->ladder.x, -on->ladder.z), radiansPerSecond = 10.0f;
    const f32 off = wrapAngle(toYaw - yaw);
    yaw = wrapAngle(yaw + clamp(off * min(1.0f, dt * 14.0f), -radiansPerSecond * dt, radiansPerSecond * dt));
}

void Person::jump(f32 speed) {
    if (!m_sits && !m_lies && grounded()) m_engine->world().getMut<Character>(entity)->jumpSpeed = speed;
}

bool Person::crouch(bool down) {
    if (down == m_crouches) return true;
    physics::CharacterController* const walker = controller();
    if (!walker || !walker->setHalfHeight(down ? max(kHumanHeight * 0.5f * m_size * kCrouched - m_radius, 0.02f) : standing())) return false;
    m_crouches = down;
    m_halfHeight = down ? max(kHumanHeight * 0.5f * m_size * kCrouched - m_radius, 0.02f) : standing();
    ecs::World& world = m_engine->world();
    world.getMut<LocalTransform>(entity)->value.translation = walker->position();
    world.getMut<LocalTransform>(body)->value.translation.y = -height();
    return true;
}

void Person::teleport(Vec3 feet, f32 facingYaw) {
    yaw = facingYaw;
    m_velocity = {};
    m_engine->world().getMut<LocalTransform>(entity)->value = Transform{feet + Vec3{0, height(), 0}, Quat::fromAxisAngle({0, 1, 0}, yaw), Vec3{1.0f}};
    gait.reset(feet / m_size, yaw), motion.reset(feet / m_size, yaw);
}

void Person::sitOn(ecs::Entity animated, u32 joint, Vec3 seat, f32 theirSize) {
    ecs::World& world = m_engine->world();
    if (m_sits) return;
    crouch(false);
    m_sits = true;
    m_velocity = {};
    world.remove<Character>(entity);
    // The hips are at the seat
    const f32 part = 1.0f / theirSize;
    m_lift = height() - m_kit->skeleton.rest[kHips].translation.y * m_size;
    const Transform offset{seat + Vec3{0, m_lift * part, 0}, {}, Vec3{part}};
    world.getMut<LocalTransform>(entity)->value = offset;
    world.add(entity, JointAttachment{joint, offset});
    ecs::setParent(world, entity, animated);
}

void Person::sitIn(ecs::Entity boat, Vec3 seat, f32 turned) {
    if (m_sits) return;
    sitOn(boat, 0, seat);
    m_bench = true, rower.reset();
    ecs::World& world = m_engine->world();
    world.remove<JointAttachment>(entity); // it stays where it is put
    world.getMut<LocalTransform>(entity)->value.rotation = Quat::fromAxisAngle({0, 1, 0}, turned);
}

void Person::standUp(Vec3 at, f32 facingYaw) {
    if (!m_sits) return;
    ecs::World& world = m_engine->world();
    ecs::setParent(world, entity, {});
    world.remove<JointAttachment>(entity);
    m_sits = m_bench = false;
    teleport(at, facingYaw);
    Character character;
    character.desc.radius = m_radius, character.desc.halfHeight = m_halfHeight, character.swimsAt = 0.6f * min(m_size, 1.0f);
    world.add(entity, move(character));
}

void Person::lie(bool down, bool forward) {
    if (down == m_lies || m_sits) return;
    ecs::World& world = m_engine->world();
    if (down) {
        crouch(false);
        const Vec3 at = feet();
        m_lies = true, m_forward = forward, m_lieSpeed = 0.6f, m_velocity = {};
        physics::RayHit hit; // whoever falls in the air lands: on the ground, and not on the body that they still have in this moment
        physics::QueryFilter filter;
        filter.dynamics = false, filter.ignore = m_engine->bodyOf(entity), filter.layers = ~m_engine->unseenLayers;
        world.remove<Character>(entity);
        if (m_engine->physics().raycast(at + Vec3{0, 0.5f, 0}, {0, -1, 0}, 30.0f, hit, filter)) world.getMut<LocalTransform>(entity)->value.translation = hit.position + Vec3{0, height(), 0};
        return;
    }
    m_lies = false;
    Character character;
    character.desc.radius = m_radius, character.desc.halfHeight = m_halfHeight, character.swimsAt = 0.6f * min(m_size, 1.0f);
    world.add(entity, move(character));
    gait.reset(feet() / m_size, yaw), motion.reset(feet() / m_size, yaw);
}

// Over like a tree, with a small bounce, and up again
void Person::lying(f32 dt, const animation::Skeleton& skeleton) {
    if (m_lies) {
        m_lieSpeed += 5.5f * dt, m_lying += m_lieSpeed * dt;
        if (m_lying > 1.0f) m_lying = 1.0f, m_lieSpeed *= m_lieSpeed > 0.8f ? -0.16f : 0.0f;
    } else m_lying = max(m_lying - 1.4f * dt, 0.0f);
    if (m_lying <= 0.0f) return;
    const f32 t = m_lying, way = m_forward ? -1.0f : 1.0f, soft = smoothstep(0.0f, 0.8f, t);
    const auto turned = [](f32 x, f32 z = 0.0f) { return Quat::fromAxisAngle({0, 0, 1}, z) * Quat::fromAxisAngle({1, 0, 0}, x); };
    Array<Transform>& joint = m_pose.joints;
    const auto put = [&](u32 which, Quat to) { joint[which].rotation = slerp(joint[which].rotation, to, soft); };
    joint[kHips].rotation = slerp(joint[kHips].rotation, turned(way * 1.5f), t);
    joint[kHips].translation = lerp(joint[kHips].translation, Vec3{0, 0.14f * clamp(m_kit->built.waist, 1.0f, 2.0f), way * 0.42f}, t) + Vec3{0, 0.12f * sin(kPi * t), 0};
    put(kSpine, turned(-0.05f)), put(kChest, turned(-0.06f, 0.05f)), put(kHead, turned(0.0f, 0.35f));
    for (u32 side = 0; side < 2; ++side) {
        const f32 out = side ? 1.0f : -1.0f;
        put(side ? kShoulderR : kShoulderL, turned(m_forward ? 0.35f : -0.12f, out * (side ? 0.95f : 0.6f))), put(side ? kElbowR : kElbowL, turned(m_forward ? 0.2f : 0.35f, out * (side ? 0.7f : 0.2f)));
        put(side ? kThighR : kThighL, turned(side ? 0.06f : 0.3f, out * 0.16f)), put(side ? kKneeR : kKneeL, turned(side ? -0.08f : -0.55f)), put(side ? kAnkleR : kAnkleL, turned(-0.5f));
    }
    animation::localToModel(skeleton, joint.span(), m_model.span());
}

void Person::poseLegs(const animation::Skeleton& skeleton, animation::Pose& pose, Span<Transform> model) const {
    if (motion.ready()) motion.poseLegs(skeleton, pose, model);
    else gait.poseLegs(skeleton, pose, model);
    if (m_ease > 0.0f) easeLegs(skeleton, pose, model);
}

// The way they carry themselves, over what they do. legs: 1 when they stand on them, and the hips can lean
void Person::carried(const animation::Skeleton& skeleton, f32 legs) {
    const Carriage& c = m_kit->carriage;
    if (!c.any()) return;
    const auto turned = [](f32 x, f32 z = 0.0f) { return Quat::fromAxisAngle({0, 0, 1}, z) * Quat::fromAxisAngle({1, 0, 0}, x); };
    Array<Transform>& joint = m_pose.joints;
    if (legs > 0.0f) joint[kHips].rotation = joint[kHips].rotation * turned(-c.hips * legs), joint[kHips].translation.y -= c.knees * legs;
    joint[kSpine].rotation = turned(-c.spine) * joint[kSpine].rotation, joint[kChest].rotation = turned(-c.chest) * joint[kChest].rotation;
    joint[kNeck].rotation = turned(-c.neck) * joint[kNeck].rotation, joint[kHead].rotation = turned(-c.head) * joint[kHead].rotation;
    // The arms hang down from wherever the shoulders are, beside a body that may be broad
    const f32 leans = c.hips * legs + c.spine + c.chest;
    for (u32 side = 0; side < 2; ++side) {
        const f32 out = side ? 1.0f : -1.0f;
        Quat &shoulder = joint[side ? kShoulderR : kShoulderL].rotation, &elbow = joint[side ? kElbowR : kElbowL].rotation;
        shoulder = turned(0.85f * leans + c.shoulders, out * c.armsOut) * shoulder;
        elbow = turned(0.0f, -out * 0.45f * c.armsOut) * elbow;
    }
    animation::localToModel(skeleton, joint.span(), m_model.span());
    if (legs > 0.0f) poseLegs(skeleton, m_pose, m_model.span());
}

// Somebody who only stands there: upright, the weight a little on one leg and then on the other, breathing
void Person::easing(f32 dt, const animation::Skeleton& skeleton) {
    const bool calm = atEase && !m_crouches && m_swims < 0.01f && m_climbs < 0.01f && !climber.climbs() && length(m_velocity) < 0.15f && grounded();
    m_ease = clamp(m_ease + (calm ? dt : -dt) / 0.3f, 0.0f, 1.0f);
    if (m_ease <= 0.0f) return;
    m_calm = modulo(m_calm + dt, 600.0f);
    const f32 weight = smoothstep(0.0f, 1.0f, m_ease), breath = sin(m_calm * 1.6f), leans = sin(m_calm * 0.31f) * 0.6f + sin(m_calm * 0.13f + 1.0f) * 0.4f;
    const auto turned = [](f32 x, f32 z = 0.0f) { return Quat::fromAxisAngle({0, 0, 1}, z) * Quat::fromAxisAngle({1, 0, 0}, x); };
    Array<Transform>& joint = m_pose.joints;
    const auto put = [&](u32 which, Quat to) { joint[which].rotation = slerp(joint[which].rotation, to, weight); };
    for (u32 side = 0; side < 2; ++side) {
        const u32 ankle = side ? kAnkleR : kAnkleL;
        const f32 out = side ? 1.0f : -1.0f;
        const Quat facing = Quat::fromAxisAngle({0, 1, 0}, -0.14f * out);
        const Vec3 rest = skeleton.rest[kHips].translation + skeleton.rest[ankle - 2].translation + skeleton.rest[ankle - 1].translation + skeleton.rest[ankle].translation;
        m_ankles[side] = lerp(m_model[ankle].translation, Vec3{rest.x + out * 0.012f, rest.y, rest.z}, weight), m_soles[side] = slerp(m_model[ankle].rotation, facing, weight);
    }
    joint[kHips].translation = lerp(joint[kHips].translation, skeleton.rest[kHips].translation + Vec3{0.010f * leans, -0.007f - 0.002f * abs(leans), 0.0f}, weight);
    put(kHips, turned(0.0f, 0.014f * leans)), put(kSpine, turned(0.004f * breath, -0.016f * leans)), put(kChest, turned(0.012f * breath, -0.006f * leans)), put(kNeck, turned(-0.01f)), put(kHead, turned(0.012f - 0.008f * breath, 0.006f * leans));
    for (u32 side = 0; side < 2; ++side) {
        const f32 out = side ? 1.0f : -1.0f;
        put(side ? kShoulderR : kShoulderL, turned(0.02f - 0.008f * breath, out * (0.13f + 0.004f * breath)) * Quat::fromAxisAngle({0, 1, 0}, out * 0.22f));
        put(side ? kElbowR : kElbowL, turned(0.20f, -out * 0.05f)), put(side ? kWristR : kWristL, turned(0.04f, -out * 0.03f));
    }
    animation::localToModel(skeleton, joint.span(), m_model.span());
    easeLegs(skeleton, m_pose, m_model.span());
}

void Person::easeLegs(const animation::Skeleton& skeleton, animation::Pose& pose, Span<Transform> model) const {
    for (u32 side = 0; side < 2; ++side) {
        const u32 ankle = side ? kAnkleR : kAnkleL;
        const Vec3 hip = model[ankle - 2].translation;
        animation::applyTwoBone(skeleton, pose, model, ankle, m_ankles[side], (hip + m_ankles[side]) * 0.5f + m_soles[side].rotate({0, 0, -0.6f}), 1.0f, &m_soles[side]);
    }
}

Vec3 Person::feet() const { return m_sits ? shownFeet() : m_engine->world().get<LocalTransform>(entity)->value.translation - Vec3{0, height(), 0}; }
Vec3 Person::shownFeet() const { return m_engine->shownTransform(entity).translation - Vec3{0, height(), 0}; }
Transform Person::shownPlace() const {
    const Transform at = m_engine->shownTransform(entity);
    return {at.translation - at.rotation.rotate({0, height(), 0}), at.rotation, Vec3{m_size}};
}
bool Person::grounded() const { return m_sits || m_lies || m_engine->world().get<Character>(entity)->grounded; }

// Lying in the water when they go somewhere, or upright when they do not. Recorded motion has strokes and kicks for it
// (Walker); without it, a breaststroke by a formula.
void Person::swimming(f32 dt, bool swims, const animation::Skeleton& skeleton) {
    m_swims += ((swims ? 1.0f : 0.0f) - m_swims) * (1.0f - exp(-5.0f * dt));
    motion.settings.swim = m_swims; // for the next frame
    if (m_swims < 0.01f || (motion.ready() && motion.swims())) return;
    const f32 speed = saturate(length(m_velocity) / 1.4f);
    m_ahead += (speed - m_ahead) * (1.0f - exp(-3.0f * dt));
    m_stroke = modulo(m_stroke + dt * lerp(3.2f, 4.6f, m_ahead), kTwoPi);
    const auto turned = [](f32 x, f32 z = 0.0f) { return Quat::fromAxisAngle({0, 0, 1}, z) * Quat::fromAxisAngle({1, 0, 0}, x); };
    const auto put = [&](u32 joint, Quat rotation) { m_pose.joints[joint].rotation = slerp(m_pose.joints[joint].rotation, rotation, m_swims); };
    const f32 lies = lerp(0.18f, 1.25f, m_ahead), pulls = max(sin(m_stroke), 0.0f), reach = 0.5f + 0.5f * cos(m_stroke);
    put(kHips, turned(-lies)), put(kSpine, turned(0.06f)), put(kChest, turned(0.1f)), put(kNeck, turned(lies * 0.35f)), put(kHead, turned(lies * 0.4f));
    m_pose.joints[kHips].translation.y += m_swims * (0.3f * m_ahead + 0.03f * sin(m_stroke));
    for (u32 side = 0; side < 2; ++side) {
        const f32 out = side ? 1.0f : -1.0f, kick = sin(m_stroke * 2.0f + (side ? kPi : 0.0f));
        const f32 raised = lerp(0.9f + 0.25f * reach, 1.5f + 1.35f * reach, m_ahead), aside = lerp(0.55f + 0.35f * sin(m_stroke), 0.12f + 1.0f * pulls, m_ahead);
        put(side ? kShoulderR : kShoulderL, turned(raised, out * aside));
        put(side ? kElbowR : kElbowL, turned(lerp(0.7f, 0.15f + 0.9f * pulls, m_ahead)));
        put(side ? kThighR : kThighL, turned(lerp(0.35f + 0.3f * kick, 0.12f + 0.28f * kick, m_ahead), out * 0.08f));
        put(side ? kKneeR : kKneeL, turned(lerp(-0.7f + 0.3f * kick, -0.25f + 0.2f * kick, m_ahead)));
        put(side ? kAnkleR : kAnkleL, turned(-0.7f * m_ahead));
    }
    animation::localToModel(skeleton, m_pose.joints.span(), m_model.span());
}

bool Person::onLadder() const {
    const Character* const on = m_engine && !m_sits && !m_lies ? m_engine->world().get<Character>(entity) : nullptr;
    return on && on->climbing;
}

// Hand over hand: each hand goes up with the foot of the other side. On a ladder that says where its rungs are they take hold of
// those (Climber); on others a rung at a time by a formula.
void Person::climbing(f32 dt, bool climbs, const animation::Skeleton& skeleton) {
    const Character* const who = m_engine->world().get<Character>(entity);
    if (climbs && who->on != m_ladder) m_ladder = who->on;
    const Ladder* const ladder = m_engine->world().alive(m_ladder) ? m_engine->world().get<Ladder>(m_ladder) : nullptr;
    if (!ladder) climber.reset();
    else climber.update(dt, climbs ? ladder : nullptr, inverse(shownPlace()) * m_engine->shownTransform(m_ladder), m_size, climbs && who->stepsOver, m_model.span());
    if (climber.climbs()) {
        climber.pose(skeleton, m_pose, m_model.span());
        m_climbs = 0.0f;
        return;
    }
    m_climbs += ((climbs && !who->stepsOver ? 1.0f : 0.0f) - m_climbs) * (1.0f - exp(-9.0f * dt));
    if (m_climbs < 0.01f) return;
    if (const Character* const on = m_engine->world().get<Character>(entity); on && climbs) m_rung = modulo(m_rung + on->achieved.y / m_size * dt * (kTwoPi / 0.6f), kTwoPi);
    const auto turned = [](f32 x, f32 z = 0.0f) { return Quat::fromAxisAngle({0, 0, 1}, z) * Quat::fromAxisAngle({1, 0, 0}, x); };
    const auto put = [&](u32 joint, Quat rotation) { m_pose.joints[joint].rotation = slerp(m_pose.joints[joint].rotation, rotation, m_climbs); };
    put(kHips, turned(-0.08f)), put(kSpine, turned(0.02f, 0.05f * sin(m_rung))), put(kChest, turned(0.04f)), put(kNeck, turned(0.1f)), put(kHead, turned(0.18f));
    for (u32 side = 0; side < 2; ++side) {
        const f32 out = side ? 1.0f : -1.0f, hand = 0.5f + 0.5f * sin(m_rung + (side ? kPi : 0.0f)), foot = 1.0f - hand;
        put(side ? kShoulderR : kShoulderL, turned(lerp(1.35f, 2.25f, hand), out * 0.1f)), put(side ? kElbowR : kElbowL, turned(lerp(1.15f, 0.45f, hand)));
        put(side ? kThighR : kThighL, turned(lerp(0.4f, 1.15f, foot), out * 0.12f)), put(side ? kKneeR : kKneeL, turned(lerp(-0.55f, -1.45f, foot))), put(side ? kAnkleR : kAnkleL, turned(lerp(0.12f, 0.25f, foot)));
    }
    animation::localToModel(skeleton, m_pose.joints.span(), m_model.span());
}

void Person::posed(ecs::World&, ecs::Entity, const animation::Skeleton& skeleton, Span<Transform> local, void* user) {
    Person& person = *static_cast<Person*>(user);
    Engine& engine = *person.m_engine;
    const f32 dt = static_cast<f32>(engine.time().delta);
    if (person.m_kit->revision != person.m_revision) person.redress();
    else if (person.m_model.size() != skeleton.jointCount()) person.refit();
    const f32 size = person.m_size;
    if (person.m_sits) {
        const Vec3 ahead = engine.shownTransform(person.entity).rotation.rotate({0, 0, -1});
        person.yaw = atan2(-ahead.x, -ahead.z);
    } else if (person.led) {
        const Vec3 ahead = engine.world().get<LocalTransform>(person.entity)->value.rotation.rotate({0, 0, -1});
        person.yaw = atan2(-ahead.x, -ahead.z);
        person.m_velocity = engine.world().get<Character>(person.entity)->velocity;
    }
    const Vec3 feet = person.shownFeet(), facing = engine.shownTransform(person.entity).rotation.rotate({0, 0, -1});
    const f32 shownYaw = atan2(-facing.x, -facing.z);
    if (physics::CharacterController* const walker = person.controller(); walker && dt > 0.0f) {
        const Vec3 carried = walker->groundVelocity();
        // The feet stand on the platform, wherever it goes.
        const Entity ground = walker->grounded() ? engine.entityOf(walker->groundBody()) : Entity{};
        if (!ground.isNull()) {
            const Transform place = engine.shownTransform(ground);
            if (ground == person.m_ground) {
                const Transform now{place.translation / size, place.rotation, place.scale};
                person.gait.carry(person.m_groundPlace, now), person.motion.carry(person.m_groundPlace, now);
            }
            person.m_groundPlace = Transform{place.translation / size, place.rotation, place.scale};
        }
        person.m_ground = ground;
        physics::QueryFilter filter;
        filter.dynamics = false;
        filter.ignore = walker->body();
        const physics::BodyId under = walker->groundBody();
        filter.dynamics = walker->grounded() && engine.physics().alive(under) && engine.physics().body(under).type == physics::BodyType::Dynamic; // ships, rafts
        const auto height = [&](Vec3 at) {
            physics::RayHit hit;
            const bool found = engine.physics().raycast({at.x * size, feet.y + 0.45f * size, at.z * size}, {0, -1, 0}, 0.9f * size, hit, filter);
            const bool holds = found && (hit.body == under || engine.physics().body(hit.body).type != physics::BodyType::Dynamic);
            return (holds && hit.normal.y > 0.6f ? hit.position.y : feet.y) / size;
        };
        person.m_crouch += ((person.m_crouches ? 0.47f : 0.0f) - person.m_crouch) * (1.0f - exp(-12.0f * dt));
        const f32 crouch = person.gait.settings.crouch;
        person.gait.settings.crouch = crouch + person.m_crouch;
        // On a ladder the legs neither walk nor fall; between it and the floor above they walk
        const Character* const self = engine.world().get<Character>(person.entity);
        const bool hangs = self && self->climbing && !self->stepsOver, stands = walker->grounded() || (self && self->climbing);
        const Vec3 speed = hangs ? Vec3{} : (walker->velocity() - Vec3{carried.x, 0, carried.z}) / size;
        if (!person.motion.ready() && person.m_kit->motions) person.motion.use(*person.m_kit->motions), person.motion.reset(feet / size, shownYaw);
        if (person.motion.ready()) {
            person.motion.settings.sink = crouch, person.motion.settings.crouch = person.m_crouches;
            person.motion.update(dt, feet / size, shownYaw, speed, height, stands);
        } else person.gait.update(dt, feet / size, shownYaw, speed, height, stands);
        person.gait.settings.crouch = crouch;
    }
    if (person.m_sits || person.m_lies) person.m_swims = person.motion.settings.swim = 0.0f;
    if (person.inBoat()) {
        person.rower.update(dt);
        person.rower.pose(skeleton, person.m_pose, person.m_model.span());
    } else if (person.m_sits) {
        person.m_pose = skeleton.restPose();
        const auto turned = [](f32 x, f32 z = 0.0f) { return Quat::fromAxisAngle({0, 0, 1}, z) * Quat::fromAxisAngle({1, 0, 0}, x); };
        Array<Transform>& joint = person.m_pose.joints;
        const f32 bent = person.m_kit->built.animal; // legs that are bent already
        joint[kSpine].rotation = turned(-0.05f), joint[kHead].rotation = turned(0.04f);
        for (u32 side = 0; side < 2; ++side) {
            const f32 out = side ? 1.0f : -1.0f;
            // The thighs lie over the back, the shins hang down beside it
            const Quat thigh = turned(0.95f - 0.3f * bent, out * person.astride);
            joint[side ? kThighR : kThighL].rotation = thigh, joint[side ? kKneeR : kKneeL].rotation = conjugate(thigh) * turned(-0.42f + 0.45f * bent, out * 0.1f), joint[side ? kAnkleR : kAnkleL].rotation = turned(0.35f);
            joint[side ? kShoulderR : kShoulderL].rotation = turned(0.55f, out * 0.1f), joint[side ? kElbowR : kElbowL].rotation = turned(0.75f, -out * 0.25f);
        }
        animation::localToModel(skeleton, joint.span(), person.m_model.span());
        person.carried(skeleton, 0.0f);
    } else {
        if (person.motion.ready()) person.motion.pose(skeleton, person.m_pose, person.m_model.span());
        else person.gait.pose(skeleton, person.m_pose, person.m_model.span());
        if (!person.m_lies) person.easing(dt, skeleton);
        else person.m_ease = 0.0f;
        person.carried(skeleton, 1.0f);
        if (!person.m_lies) {
            const Character& character = *engine.world().get<Character>(person.entity);
            person.swimming(dt, character.swimming, skeleton);
            person.climbing(dt, character.climbing, skeleton);
        }
    }
    if (person.adjust && !person.m_lies) person.adjust(person, person.m_pose, person.m_model.span(), dt, person.user);
    person.lying(dt, skeleton);
    person.m_auras.update(engine, person.m_kit->auras.span(), person.m_kit->revision, person.shownPlace(), person.m_model.span(), length(person.m_velocity), dt);
    for (u32 i = 0; i < local.size(); ++i) local[i] = person.m_pose.joints[i];
    person.sway(dt, skeleton, local);
}

} // namespace nt::characters
