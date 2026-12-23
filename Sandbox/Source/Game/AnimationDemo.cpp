#include <Game/AnimationDemo.h>

#include <Nothonics/Math/Scalar.h>

namespace sandbox {

using namespace nt;
using namespace nt::runtime;
using namespace nt::animation;

namespace {
Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }
constexpr Vec3 kX{1, 0, 0}, kY{0, 1, 0}, kZ{0, 0, 1};
constexpr Vec3 kPlaces[3] = {{-3.0f, 0.3f, 0}, {0, 0.3f, 0}, {3.0f, 0.3f, 0}};
constexpr StringView kClips[] = {"Stand", "Walk", "Run", "Walk back", "Walk left", "Walk right", "Jump", "Wave", "Bow"};
} // namespace

void AnimationDemo::makeClips() {
    const Skeleton& skeleton = m_kit.skeleton;
    bakeGait(skeleton, {}, m_idle);
    bakeGait(skeleton, {0, 0, -1.6f}, m_walk);
    bakeGait(skeleton, {0, 0, -4.8f}, m_run);
    bakeGait(skeleton, {0, 0, 1.2f}, m_back);
    bakeGait(skeleton, {-1.2f, 0, 0}, m_left);
    bakeGait(skeleton, {1.2f, 0, 0}, m_right);

    // By hand: a pose at each of some times, everything else as when standing
    const Pose stand = [&] {
        Pose pose;
        m_idle.sample(0.0f, skeleton, pose);
        return pose;
    }();
    const auto begin = [&](KeyframeClip& clip) {
        clip.joints.clear();
        clip.joints.resize(kJointCount);
        clip.loops = false;
        for (u32 i = 0; i < kJointCount; ++i) clip.joints[i].rotation.key(0.0f, stand.joints[i].rotation);
        clip.joints[kHips].translation.key(0.0f, stand.joints[kHips].translation);
    };
    const auto end = [&](KeyframeClip& clip, f32 time) {
        for (u32 i = 0; i < kJointCount; ++i) clip.joints[i].rotation.key(time, stand.joints[i].rotation);
        clip.joints[kHips].translation.key(time, stand.joints[kHips].translation);
        clip.updateDuration();
    };
    // Crouch, up, and down again
    begin(m_jump);
    constexpr f32 times[] = {0.16f, 0.3f, 0.52f, 0.74f, 0.84f};
    constexpr f32 height[] = {-0.2f, 0.06f, 0.5f, 0.04f, -0.22f}, knee[] = {1.05f, 0.05f, 0.95f, 0.2f, 1.1f}, thigh[] = {0.75f, 0.02f, 0.65f, 0.12f, 0.8f}, arm[] = {-0.8f, 2.2f, 1.6f, 0.6f, 0.2f}, lean[] = {-0.35f, 0.03f, -0.1f, 0.0f, -0.35f};
    for (u32 i = 0; i < 5; ++i) {
        m_jump.joints[kHips].translation.key(times[i], stand.joints[kHips].translation + Vec3{0, height[i], 0});
        m_jump.joints[kSpine].rotation.key(times[i], about(kX, lean[i]));
        for (u32 side = 0; side < 2; ++side) {
            const f32 m = side ? 1.0f : -1.0f;
            m_jump.joints[side ? kThighR : kThighL].rotation.key(times[i], about(kX, thigh[i]));
            m_jump.joints[side ? kKneeR : kKneeL].rotation.key(times[i], about(kX, -knee[i]));
            m_jump.joints[side ? kAnkleR : kAnkleL].rotation.key(times[i], about(kX, i == 1 || i == 2 || i == 3 ? -0.6f : knee[i] - thigh[i]));
            m_jump.joints[side ? kShoulderR : kShoulderL].rotation.key(times[i], about(kZ, m * 0.25f) * about(kX, arm[i]));
            m_jump.joints[side ? kElbowR : kElbowL].rotation.key(times[i], about(kX, 0.5f));
        }
    }
    end(m_jump, 1.15f);
    begin(m_wave);
    for (u32 i = 0; i < 7; ++i) {
        const f32 t = 0.35f + 0.22f * static_cast<f32>(i), out = i % 2 ? 0.42f : -0.3f;
        m_wave.joints[kShoulderR].rotation.key(t, about(kZ, 1.75f) * about(kY, 0.5f));
        m_wave.joints[kElbowR].rotation.key(t, about(kZ, 1.05f + out));
        m_wave.joints[kWristR].rotation.key(t, about(kZ, out * 0.5f));
        m_wave.joints[kHead].rotation.key(t, about(kZ, -0.12f) * about(kY, -0.1f));
        m_wave.joints[kChest].rotation.key(t, about(kZ, 0.05f));
    }
    end(m_wave, 2.1f);
    begin(m_bow);
    for (u32 i = 0; i < 2; ++i) {
        const f32 t = i ? 1.25f : 0.6f;
        m_bow.joints[kHips].rotation.key(t, about(kX, -0.35f));
        m_bow.joints[kSpine].rotation.key(t, about(kX, -0.45f));
        m_bow.joints[kChest].rotation.key(t, about(kX, -0.3f));
        m_bow.joints[kHead].rotation.key(t, about(kX, -0.25f));
        m_bow.joints[kThighL].rotation.key(t, stand.joints[kThighL].rotation * about(kX, 0.35f));
        m_bow.joints[kThighR].rotation.key(t, stand.joints[kThighR].rotation * about(kX, 0.35f));
        m_bow.joints[kShoulderR].rotation.key(t, about(kX, 0.55f) * about(kY, 0.7f));
        m_bow.joints[kElbowR].rotation.key(t, about(kX, 1.5f));
        m_bow.joints[kShoulderL].rotation.key(t, about(kZ, -0.5f) * about(kX, -0.4f));
    }
    end(m_bow, 1.9f);
}

void AnimationDemo::makeGraph() {
    m_space = {};
    m_space.add(m_idle, Vec2{0, 0});
    m_space.add(m_walk, Vec2{0, 1.6f});
    m_space.add(m_run, Vec2{0, 4.8f});
    m_space.add(m_back, Vec2{0, -1.2f});
    m_space.add(m_left, Vec2{-1.2f, 0});
    m_space.add(m_right, Vec2{1.2f, 0});
    m_space.finish();
    m_graph = {};
    m_sideways = m_graph.addFloat("sideways");
    m_forwards = m_graph.addFloat("forwards");
    m_jumps = m_graph.addTrigger("jump");
    const u32 moving = m_graph.addState("moving", m_space, m_sideways, m_forwards), air = m_graph.addState("jumping", m_jump);
    m_graph.addTransition(moving, air, 0.12f).when(m_jumps);
    m_graph.addTransition(air, moving, 0.22f).atEnd();
    m_upper = {};
    m_upper.set(m_kit.skeleton, kSpine, 1.0f, 2);
    m_waving = {};
    m_waving.addSection("wave", m_wave);
    m_waving.mask = &m_upper;
    m_waving.fadeIn = 0.2f, m_waving.fadeOut = 0.35f;
    m_bowing = {};
    m_bowing.addSection("bow", m_bow);
    m_bowing.fadeIn = 0.2f, m_bowing.fadeOut = 0.35f;
}

ecs::Entity AnimationDemo::figure(Vec3 at, const Clip* clip) {
    SkinnedMeshRenderer renderer;
    renderer.mesh = &m_kit.mesh;
    renderer.materials = m_kit.materials;
    const LocalTransform place{Transform{at, about(kY, kPi), Vec3{1.0f}}};
    if (clip) {
        AnimationPlayer player;
        player.skeleton = &m_kit.skeleton, player.clip = clip;
        return world().create(LocalTransform(place), move(renderer), move(player));
    }
    return world().create(LocalTransform(place), move(renderer), Animator{&m_kit.skeleton, &m_graph});
}

bool AnimationDemo::build() {
    camera.place({0.0f, 2.1f, 6.6f}, {0.0f, 1.25f, 0.0f});
    m_jumpKey = button("jump", platform::Key::Space, platform::GamepadButton::A);
    ground(40.0f);
    m_kit.make(engine(), {});
    makeClips();
    makeGraph();
    const render::MaterialId stone = paint(0x8D99A6, 0.8f);
    m_pedestal.buildCylinder(0.95f, 0.15f);
    for (const Vec3 at : kPlaces) {
        thing({at.x, 0.15f, at.z}, physics::Shape::makeConvexHull(m_pedestal), cylinder(0.95f, 0.3f), stone, 0.0f);
        world().create(LocalTransform{Transform::fromTranslation(at + Vec3{0, 0.9f, 0})}, Collider{physics::Shape::makeCapsule(0.6f, 0.3f), {}, {}, false}); // whoever stands there
    }
    m_clipFigure = figure(kPlaces[0], &m_walk);
    m_blendFigure = figure(kPlaces[1], nullptr);
    m_reachFigure = figure(kPlaces[2], &m_idle);
    world().add(m_reachFigure, PoseModifier{&AnimationDemo::bend, this});
    for (u32 i = 0; i < 2; ++i) m_steps[i] = decor(kPlaces[2] + Vec3{i ? -0.1f : 0.1f, 0, 0}, cube({0.19f, 0.3f, 0.45f}), paint(i ? 0xE4572E : 0x2E86AB, 0.5f));
    m_ball = decor({}, sphere(0.07f), glow(0xFFD23F, 3000.0f));
    const FootPlacement::Leg legs[] = {{kAnkleL}, {kAnkleR}};
    m_feet = {};
    m_feet.setup(kHips, legs);
    return true;
}

// The third figure: its feet on the steps, its hand at the ball, and its eyes on it.
void AnimationDemo::bend(ecs::World& world, Entity entity, const Skeleton& skeleton, Span<Transform> local, void* user) {
    AnimationDemo& demo = *static_cast<AnimationDemo*>(user);
    Pose pose;
    pose.resize(local.size());
    for (u32 i = 0; i < local.size(); ++i) pose.joints[i] = local[i];
    Array<Transform> model;
    model.resize(local.size());
    localToModel(skeleton, local, model.span());
    const Transform place = world.get<LocalTransform>(entity)->value;
    const f32 dt = static_cast<f32>(demo.engine().time().delta);
    if (demo.m_ground) {
        demo.m_feet.apply(skeleton, pose, model.span(), dt, 1.0f, [&](Vec3 point, f32& height, Vec3& normal) {
            const Vec3 at = place.transformPoint(point);
            height = world.get<LocalTransform>(demo.m_steps[at.x > kPlaces[2].x ? 0 : 1])->value.translation.y + 0.15f - place.translation.y;
            normal = kY;
            return true;
        });
    }
    const Vec3 target = inverse(place).transformPoint(demo.m_target);
    applyLookAt(skeleton, pose, model.span(), kHead, {0, 0, -1}, target, demo.m_reach, 1.2f, 2);
    // One hand is under the ball, palm up, and gives it to the other one when it is far enough on that side
    if (target.x * (demo.m_holding ? 1.0f : -1.0f) < -0.06f) demo.m_holding ^= 1;
    for (u32 side = 0; side < 2; ++side) {
        f32& holds = demo.m_hands[side];
        holds = demo.m_holding == side ? min(holds + dt * 2.2f, 1.0f) : max(holds - dt * 2.2f, 0.0f);
        const f32 out = side ? 1.0f : -1.0f;
        const Vec3 shoulder = model[side ? kShoulderR : kShoulderL].translation, away = target - shoulder;
        const Vec3 fingers = normalize(Vec3{away.x, 0, away.z}), across = cross(kY, fingers) * out;
        const Quat palm = Quat::fromMat3(Mat3::fromColumns(kY * -out, -fingers, across));
        applyTwoBone(skeleton, pose, model.span(), side ? kWristR : kWristL, target - fingers * 0.075f - kY * 0.092f, shoulder + Vec3{0.35f * out, -0.6f, 0.25f}, demo.m_reach * smoothstep(0.0f, 1.0f, holds), &palm);
    }
    for (u32 i = 0; i < local.size(); ++i) local[i] = pose.joints[i];
}

void AnimationDemo::drawBones(Entity figure) {
    const Transform place = world().get<LocalTransform>(figure)->value;
    render::DebugDraw& draw = engine().debugDraw();
    for (u32 i = 1; i < kJointCount; ++i) {
        const Vec3 a = place.transformPoint(engine().jointTransform(figure, static_cast<u32>(m_kit.skeleton.parents[i])).translation), b = place.transformPoint(engine().jointTransform(figure, i).translation);
        draw.line(a, b, {1, 0.75f, 0.1f, 1}, 0.0f, false);
        draw.sphere(b, 0.018f, {1, 1, 1, 1}, 8, 0.0f, false);
    }
}

void AnimationDemo::frame(f32) {
    const f32 time = seconds();
    const Clip* const clips[] = {&m_idle, &m_walk, &m_run, &m_back, &m_left, &m_right, &m_jump, &m_wave, &m_bow};
    AnimationPlayer& player = *world().getMut<AnimationPlayer>(m_clipFigure);
    if (player.clip != clips[m_clip]) player.clip = clips[m_clip], player.time = 0.0f;
    player.speed = m_tempo;
    if (!player.playing) player.time = 0.0f, player.playing = true;

    if (m_auto) {
        m_speed = 2.0f + 2.8f * sin(time * 0.45f);
        m_across = m_speed < 1.0f ? 1.0f * sin(time * 0.9f) : 0.0f;
    }
    StateMachine& machine = *engine().machineOf(m_blendFigure);
    machine.setFloat(m_forwards, m_speed);
    machine.setFloat(m_sideways, m_across);
    if (m_jumpKey->pressed() || (m_auto && time - m_lastJump > 7.0f)) machine.trigger(m_jumps), m_lastJump = time;
    if (m_auto && frames() % 420 == 200) engine().actionsOf(m_blendFigure)->play(m_waving);

    m_target = kPlaces[2] + Vec3{0.4f * sin(time * 0.7f), 1.28f + 0.14f * sin(time * 0.9f + 1.0f), 0.38f + 0.04f * cos(time)};
    world().getMut<LocalTransform>(m_ball)->value.translation = m_target;
    for (u32 i = 0; i < 2; ++i) world().getMut<LocalTransform>(m_steps[i])->value.translation.y = 0.3f + (m_ground ? 0.14f * (0.5f + 0.5f * sin(time * 0.8f + 2.5f * static_cast<f32>(i))) : 0.0f) - 0.15f;
    if (m_bones) {
        const Entity all[] = {m_clipFigure, m_blendFigure, m_reachFigure};
        for (const Entity entity : all) drawBones(entity);
    }
}

void AnimationDemo::overlay(ui::Context& ui) {
    const StateMachine& machine = *engine().machineOf(m_blendFigure);
    writeAt(ui, kPlaces[0] + Vec3{0, 2.2f, 0}, 24.0f, String::format("Clip: %s", String(kClips[m_clip]).cStr()));
    const String state = machine.transitioning() ? String::format("State: %s (%.0f%%)", m_graph.stateName(machine.state()).cStr(), machine.transitionProgress() * 100.0f) : String::format("State: %s", m_graph.stateName(machine.state()).cStr());
    writeAt(ui, kPlaces[1] + Vec3{0, 2.2f, 0}, 24.0f, state);
    writeAt(ui, kPlaces[2] + Vec3{0, 2.2f, 0}, 24.0f, "Inverse kinematics");
}

void AnimationDemo::widgets(ui::Context& ui) {
    ui.heading("One clip");
    ui.combo("Clip", m_clip, kClips);
    ui.slider("Tempo", m_tempo, 0.0f, 2.0f);
    ui.heading("Blend space and state machine");
    ui.checkbox("By itself", m_auto);
    if (ui.slider("Forwards", m_speed, -1.2f, 4.8f, "%.1f m/s")) m_auto = false;
    if (ui.slider("Sideways", m_across, -1.2f, 1.2f, "%.1f m/s")) m_auto = false;
    if (ui.button("Jump")) engine().machineOf(m_blendFigure)->trigger(m_jumps);
    ui.sameLine();
    if (ui.button("Wave")) engine().actionsOf(m_blendFigure)->play(m_waving);
    ui.sameLine();
    if (ui.button("Bow")) engine().actionsOf(m_blendFigure)->play(m_bowing);
    ui.heading("Feet, hand and eyes");
    ui.slider("Hand and eyes", m_reach, 0.0f, 1.0f);
    ui.checkbox("Feet on the steps", m_ground);
    ui.separator();
    ui.checkbox("Bones", m_bones);
}

} // namespace sandbox
