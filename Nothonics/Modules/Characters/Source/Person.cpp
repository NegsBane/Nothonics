#include <Nothonics/Characters/Person.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::characters {

using namespace runtime;

namespace {
constexpr f32 kStanding = kHumanHeight * 0.5f - Person::kRadius, kCrouching = 0.28f;
}

void PersonKit::make(Engine& engine, const HumanoidLook& how, Span<const u32> colors) {
    static constexpr struct {
        u32 color;
        f32 roughness, metallic;
    } kUsual[static_cast<u32>(Part::Count)] = {{0xC98F6B, 0.5f, 0}, {0x3A2618, 0.7f, 0}, {0x20242A, 0.15f, 0}, {0x4F6D8F, 0.85f, 0}, {0x3C3F46, 0.9f, 0}, {0x4A2F1D, 0.6f, 0}, {0xB9BEC6, 0.32f, 1}, {0x8C2F2B, 0.9f, 0}};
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

void Person::create(Engine& engine, const PersonKit& kit, Vec3 feet, f32 facingYaw) {
    m_engine = &engine;
    m_kit = &kit;
    m_halfHeight = kStanding;
    m_crouches = false;
    m_crouch = 0.0f;
    m_velocity = {};
    yaw = facingYaw;
    Character character;
    character.desc.radius = kRadius;
    character.desc.halfHeight = kStanding;
    ecs::World& world = engine.world();
    entity = world.create(LocalTransform{Transform{feet + Vec3{0, kStanding + kRadius, 0}, Quat::fromAxisAngle({0, 1, 0}, yaw), Vec3{1.0f}}}, move(character));
    SkinnedMeshRenderer renderer;
    renderer.mesh = &kit.mesh;
    renderer.materials = kit.materials;
    AnimationPlayer player;
    player.skeleton = &kit.skeleton;
    body = world.create(LocalTransform{Transform::fromTranslation({0, -(kStanding + kRadius), 0})}, move(renderer), move(player), PoseModifier{&Person::posed, this});
    ecs::setParent(world, body, entity);
    m_model.resize(kJointCount);
    gait.reset(feet, yaw);
}

void Person::destroy() {
    if (m_engine && m_engine->world().alive(entity)) m_engine->world().destroyRecursive(entity);
    m_engine = nullptr;
}

void Person::walk(Vec3 wanted, f32 dt) {
    Character& character = *m_engine->world().getMut<Character>(entity);
    wanted.y = 0.0f;
    yaw = wrapAngle(yaw + character.turned);
    const f32 change = agility * (character.grounded ? 1.0f : 0.3f) * dt;
    const Vec3 difference = wanted - m_velocity;
    const f32 size = length(difference);
    m_velocity = size <= change ? wanted : m_velocity + difference * (change / size);
    character.velocity = m_velocity;
    m_engine->world().getMut<LocalTransform>(entity)->value.rotation = Quat::fromAxisAngle({0, 1, 0}, yaw);
}

void Person::turn(f32 toYaw, f32 radiansPerSecond, f32 dt) {
    const f32 off = wrapAngle(toYaw - yaw);
    yaw = wrapAngle(yaw + clamp(off * min(1.0f, dt * 14.0f), -radiansPerSecond * dt, radiansPerSecond * dt));
}

void Person::jump(f32 speed) {
    if (grounded()) m_engine->world().getMut<Character>(entity)->jumpSpeed = speed;
}

bool Person::crouch(bool down) {
    if (down == m_crouches) return true;
    physics::CharacterController* const walker = controller();
    if (!walker || !walker->setHalfHeight(down ? kCrouching : kStanding)) return false;
    m_crouches = down;
    m_halfHeight = down ? kCrouching : kStanding;
    ecs::World& world = m_engine->world();
    world.getMut<LocalTransform>(entity)->value.translation = walker->position();
    world.getMut<LocalTransform>(body)->value.translation.y = -(m_halfHeight + kRadius);
    return true;
}

void Person::teleport(Vec3 feet, f32 facingYaw) {
    yaw = facingYaw;
    m_velocity = {};
    m_engine->world().getMut<LocalTransform>(entity)->value = Transform{feet + Vec3{0, m_halfHeight + kRadius, 0}, Quat::fromAxisAngle({0, 1, 0}, yaw), Vec3{1.0f}};
    gait.reset(feet, yaw);
}

Vec3 Person::feet() const { return m_engine->world().get<LocalTransform>(entity)->value.translation - Vec3{0, m_halfHeight + kRadius, 0}; }
Vec3 Person::shownFeet() const { return m_engine->shownTransform(entity).translation - Vec3{0, m_halfHeight + kRadius, 0}; }
Transform Person::shownPlace() const {
    const Transform at = m_engine->shownTransform(entity);
    return {at.translation - Vec3{0, m_halfHeight + kRadius, 0}, at.rotation, Vec3{1.0f}};
}
bool Person::grounded() const { return m_engine->world().get<Character>(entity)->grounded; }

void Person::posed(ecs::World&, ecs::Entity, const animation::Skeleton& skeleton, Span<Transform> local, void* user) {
    Person& person = *static_cast<Person*>(user);
    Engine& engine = *person.m_engine;
    const f32 dt = static_cast<f32>(engine.time().delta);
    if (person.led) {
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
            if (ground == person.m_ground) person.gait.carry(person.m_groundPlace, place);
            person.m_groundPlace = place;
        }
        person.m_ground = ground;
        physics::QueryFilter filter;
        filter.dynamics = false;
        filter.ignore = walker->body();
        const auto height = [&](Vec3 at) {
            physics::RayHit hit;
            const bool found = engine.physics().raycast({at.x, feet.y + 0.45f, at.z}, {0, -1, 0}, 0.9f, hit, filter);
            return found && hit.normal.y > 0.6f ? hit.position.y : feet.y;
        };
        person.m_crouch += ((person.m_crouches ? 0.47f : 0.0f) - person.m_crouch) * (1.0f - exp(-12.0f * dt));
        const f32 crouch = person.gait.settings.crouch;
        person.gait.settings.crouch = crouch + person.m_crouch;
        person.gait.update(dt, feet, shownYaw, walker->velocity() - Vec3{carried.x, 0, carried.z}, height, walker->grounded());
        person.gait.settings.crouch = crouch;
    }
    person.gait.pose(skeleton, person.m_pose, person.m_model.span());
    if (person.adjust) person.adjust(person, person.m_pose, person.m_model.span(), dt, person.user);
    for (u32 i = 0; i < local.size(); ++i) local[i] = person.m_pose.joints[i];
}

} // namespace nt::characters
