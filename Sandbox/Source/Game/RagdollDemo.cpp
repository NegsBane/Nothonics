#include <Game/RagdollDemo.h>

#include <Nothonics/Core/Random.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>

namespace sandbox {

using namespace nt;
using namespace nt::runtime;
using physics::Shape;

namespace {
constexpr u32 kMostDolls = 12;
Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }
} // namespace

bool RagdollDemo::build() {
    camera.place({1.0f, 3.6f, 9.5f}, {0.0f, 1.6f, 0.0f});
    takes = true;
    m_drop = button("drop", platform::Key::Space, platform::GamepadButton::A);
    m_fire = button("fire", platform::Key::F, platform::GamepadButton::X);
    m_blast = button("blast", platform::Key::B, platform::GamepadButton::B);
    m_again = button("again", platform::Key::R, platform::GamepadButton::Y);
    ground(50.0f);
    m_kits[0].make(engine(), {});
    static constexpr u32 kOther[] = {0x8A5A3B, 0x111111, 0, 0xB5483A, 0x2F4A3A};
    m_kits[1].make(engine(), {.build = 1.08f}, kOther);
    makeHumanBones(m_kits[0].skeleton, m_bones, m_rest, m_joints);
    m_binding.setup(m_kits[0].skeleton, m_joints.span(), m_rest.span());
    m_stance = m_rest;
    buildCloth();

    const render::MaterialId stone = paint(0x8D99A6, 0.8f);
    for (u32 i = 0; i < 7; ++i) block({4.0f, 0.15f + 0.3f * static_cast<f32>(i), -1.0f - 0.45f * static_cast<f32>(i)}, {3.0f, 0.3f, 0.45f}, stone);
    ball({-1.2f, 0.7f, 1.6f}, 0.7f, paint(0x2E86AB, 0.4f));
    drop({4.0f, 2.6f, -3.6f}, about({1, 0, 0}, -0.4f), {0, 0, 2.5f});
    drop({-3.6f, 5.0f, -1.5f}, about(normalize(Vec3{1, 0, 1}), 1.2f), {});
    return true;
}

void RagdollDemo::clear() {
    m_dolls.clear(); // before the world that their bones are in
}

void RagdollDemo::buildCloth() {
    render::Scene& scene = engine().scene();
    const auto fabric = [&](u32 color) {
        render::MaterialDesc desc;
        desc.baseColor = colorFromHex(color);
        desc.roughness = 0.85f;
        desc.doubleSided = true;
        return scene.addMaterial(desc);
    };
    const auto show = [&](physics::Deformable& body, render::MaterialId material) {
        SoftBody soft;
        soft.body = &body;
        soft.materials.push(material);
        world().create(move(soft));
    };
    const render::MaterialId iron = paint(0x8A8F98, 0.35f, 1.0f);

    // A flag, held at one side
    thing({-7.0f, 2.2f, -4.0f}, Shape::makeCapsule(2.15f, 0.05f), cylinder(0.05f, 4.4f), iron, 0.0f);
    physics::makeClothGrid(m_flag, 32, 20, 0.08f, 0.15f, physics::Pose{{-6.95f, 4.3f, -4.0f}, {}});
    m_flag.settings.thickness = 0.03f;
    for (u32 row = 0; row < 20; row += row == 18 ? 1 : 3) m_flag.pin(row * 32);
    show(m_flag, fabric(0xC8402B));

    // A net between four posts, to fall into: its corners hold more than cloth does
    const Vec3 corners[4] = {{-5.0f, 0, -3.0f}, {-2.2f, 0, -3.0f}, {-5.0f, 0, -0.2f}, {-2.2f, 0, -0.2f}};
    for (const Vec3 corner : corners) thing(corner + Vec3{0, 0.8f, 0}, Shape::makeCapsule(0.75f, 0.05f), cylinder(0.05f, 1.6f), iron, 0.0f);
    constexpr u32 kNet = 41;
    physics::makeClothGrid(m_net, kNet, kNet, 2.8f / 40.0f, 1.6f, physics::Pose{{-5.0f, 1.6f, -0.2f}, about({1, 0, 0}, kPi * 0.5f)});
    m_net.settings.thickness = 0.05f;
    m_net.settings.substeps = 16;
    for (u32 i = 0; i < kNet; i += 4) m_net.pin(i), m_net.pin((kNet - 1) * kNet + i), m_net.pin(i * kNet), m_net.pin(i * kNet + kNet - 1);
    show(m_net, fabric(0xE0B040));

    // A curtain to walk through, or to fall through
    block({1.0f, 3.05f, -3.5f}, {2.6f, 0.06f, 0.06f}, iron);
    physics::makeClothGrid(m_curtain, 28, 32, 0.09f, 0.2f, physics::Pose{{-0.2f, 3.0f, -3.5f}, {}});
    m_curtain.settings.thickness = 0.03f;
    for (u32 i = 0; i < 28; i += 3) m_curtain.pin(i);
    show(m_curtain, fabric(0x3E7CB1));

    // Soft all through: a block, and a ring
    physics::makeSoftBox(m_jelly, {0.6f, 0.45f, 0.6f}, 5, 60.0f, physics::Pose{{0.9f, 0.6f, 2.2f}, {}}, 4e-5f);
    render::MaterialDesc jelly;
    jelly.baseColor = colorFromHex(0x5CB85C);
    jelly.roughness = 0.15f;
    show(m_jelly, scene.addMaterial(jelly));
    m_pillowMesh = geometry::makeTorus(0.6f, 0.26f, 40, 20).toMesh();
    for (Vec3& p : m_pillowMesh.positions) p += Vec3{2.6f, 1.2f, 1.6f};
    if (physics::makeSoftMesh(m_pillow, m_pillowMesh.positions.span(), m_pillowMesh.indices.span(), 10, 30.0f, 6e-5f, &m_pillowBinding)) {
        SoftBody soft;
        soft.body = &m_pillow;
        soft.mesh = &m_pillowMesh;
        soft.binding = &m_pillowBinding;
        soft.materials.push(paint(0xE67FB0, 0.35f));
        world().create(move(soft));
    }
}

void RagdollDemo::drop(Vec3 feet, Quat turned, Vec3 velocity) {
    if (m_dolls.size() >= kMostDolls) remove(0);
    m_dolls.push(makeUnique<Doll>(*this));
    Doll& doll = *m_dolls.back();
    physics::CollisionFilter filter;
    filter.group = 100 + m_dropped;
    doll.ragdoll.create(m_bones.span(), m_rest.span(), {}, filter);
    Array<physics::Pose> poses;
    for (const physics::Pose& rest : m_rest) poses.push({feet + turned.rotate(rest.position), turned * rest.rotation});
    doll.ragdoll.setPoses(poses.span());
    for (u32 i = 0; i < doll.ragdoll.boneCount(); ++i) physics().setVelocity(doll.ragdoll.body(i), velocity);
    doll.before = move(poses);

    const PersonKit& kit = m_kits[m_dropped++ % 2];
    SkinnedMeshRenderer renderer;
    renderer.mesh = &kit.mesh;
    renderer.materials = kit.materials;
    AnimationPlayer player;
    player.skeleton = &kit.skeleton;
    doll.entity = world().create(LocalTransform{}, move(renderer), move(player), PoseModifier{&RagdollDemo::posed, &doll});
}

void RagdollDemo::remove(u32 doll) {
    world().destroy(m_dolls[doll]->entity);
    m_dolls.removeAt(doll);
}

void RagdollDemo::posed(ecs::World& world, Entity entity, const animation::Skeleton& skeleton, Span<Transform> local, void* user) {
    Doll& doll = *static_cast<Doll*>(user);
    const f32 part = doll.demo->engine().stepFraction();
    Array<physics::Pose> bones;
    bones.resize(doll.ragdoll.boneCount());
    doll.ragdoll.bonePoses(bones.span());
    for (u32 i = 0; i < bones.size(); ++i) bones[i] = {lerp(doll.before[i].position, bones[i].position, part), slerp(doll.before[i].rotation, bones[i].rotation, part)};
    // Where the hips are, so that the renderer knows where to look for it
    const Transform at = Transform::fromTranslation(bones[0].position - Vec3{0, 0.96f, 0});
    world.getMut<LocalTransform>(entity)->value = at;
    animation::Pose pose = skeleton.restPose();
    // Hands that hang loosely, not like boards
    pose.joints[kNeck].rotation = {};
    Array<Transform> model;
    model.resize(kJointCount);
    doll.demo->m_binding.toPose(skeleton, bones.span(), at, pose, model.span());
    for (u32 i = 0; i < local.size(); ++i) local[i] = pose.joints[i];
}

void RagdollDemo::step(f32) {
    for (UniquePtr<Doll>& doll : m_dolls) {
        doll->ragdoll.bonePoses(doll->before.span());
        if (m_strength > 0.01f) {
            // Tries to stay straight, as strong as the muscles are
            for (u32 i = 0; i < m_stance.size(); ++i) m_stance[i] = m_rest[i];
            doll->ragdoll.drive(m_stance.span(), 4.0f, 1.0f, 260.0f * m_strength);
        } else {
            doll->ragdoll.goLimp();
        }
    }
}

void RagdollDemo::frame(f32 dt) {
    if (m_again->pressed()) {
        while (!m_dolls.empty()) remove(0);
        forgetShots();
    }
    m_waited += dt;
    const bool due = m_rain && m_waited > 3.0f;
    if (m_drop->pressed() || due) {
        m_waited = 0.0f;
        Pcg32 random(m_dropped * 7919 + 13);
        const Vec3 at{random.nextFloat() * 5.0f - 5.0f, 4.5f + random.nextFloat() * 1.5f, random.nextFloat() * 5.0f - 3.0f};
        drop(at, about(normalize(Vec3{random.nextFloat() - 0.5f, random.nextFloat() - 0.5f, 0.3f}), random.nextFloat() * 5.0f), Vec3{random.nextFloat() - 0.5f, 0, random.nextFloat() - 0.5f} * 3.0f);
    }
    if (m_fire->pressed()) fire(0.2f, 12.0f, 18.0f);
    if (m_blast->pressed() && points) blast(pointed.position, 4.0f, 8.0f);
    const f32 gusts = 0.75f + 0.25f * sin(seconds() * 1.3f) * sin(seconds() * 0.37f + 1.0f);
    m_flag.settings.wind = Vec3{m_wind * gusts, 0, m_wind * 0.35f * sin(seconds() * 0.8f)};
    m_curtain.settings.wind = Vec3{0, 0, m_wind * 0.12f * gusts};
    engine().drawPhysics = m_drawing;
}

void RagdollDemo::widgets(ui::Context& ui) {
    ui.labelFormat("%u people, %u bodies, %u joints", m_dolls.size(), physics().bodyCount(), physics().jointCount());
    ui.labelFormat("%u particles of cloth and soft things", m_flag.particleCount() + m_net.particleCount() + m_curtain.particleCount() + m_jelly.particleCount() + m_pillow.particleCount());
    ui.slider("Muscles", m_strength, 0.0f, 1.0f);
    ui.slider("Wind", m_wind, 0.0f, 20.0f, "%.0f m/s");
    ui.checkbox("One more every 3 seconds", m_rain);
    ui.checkbox("Colliders", m_drawing);
    ui.paragraph("Left mouse button: pull somebody along. Space: one more. F: throw a ball. B: a blast under the mouse. R: clear up. WASD, Q, E and the right mouse button: fly.");
}

} // namespace sandbox
