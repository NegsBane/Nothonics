// Cutscenes, actions and faces of entities, without a GPU.

#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Runtime/Engine.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::runtime;

namespace {

constexpr f64 kStep = 1.0 / 60.0;

struct Stage {
    Engine engine;
    ecs::World* world = nullptr;
    animation::Skeleton skeleton;
    animation::KeyframeClip idle, wave;
    Stage() {
        if (engine.initialize(nullptr)) world = &engine.world();
        skeleton.addJoint(Name("root"), -1, Transform{});
        const auto make = [](animation::KeyframeClip& clip, f32 height, bool loops) {
            clip.joints.resize(1);
            clip.joints[0].translation.key(0.0f, Vec3{0, height, 0});
            clip.joints[0].translation.key(1.0f, Vec3{0, height, 0});
            clip.loops = loops;
            clip.updateDuration();
        };
        make(idle, 1.0f, true);
        make(wave, 3.0f, false);
    }
    Entity place(Vec3 position) { return world->create(LocalTransform{Transform::fromTranslation(position)}); }
    Entity actor(Vec3 position) {
        AnimationPlayer player;
        player.skeleton = &skeleton;
        player.clip = &idle;
        return world->create(LocalTransform{Transform::fromTranslation(position)}, player);
    }
    Vec3 position(Entity e) const { return world->get<LocalTransform>(e)->value.translation; }
    f32 height(Entity e) const { return engine.poseOf(e)->joints[0].translation.y; }
    void run(f32 seconds) {
        for (u32 i = 0; i < static_cast<u32>(seconds / static_cast<f32>(kStep) + 0.5f); ++i) engine.update(kStep);
    }
};

} // namespace

NT_TEST(Cutscene, ActorsCamerasSoundsAndEvents) {
    Stage s;
    NT_REQUIRE(s.world != nullptr);
    Cutscene scene;
    const u32 hero = scene.addActor("hero"), door = scene.addActor("door"), wide = scene.addActor("wide"), close = scene.addActor("close"), lamp = scene.addActor("lamp");
    NT_EXPECT(scene.actor("door") == door && scene.actor("nobody") == Cutscene::kNobody);
    scene.move(door).position.key(1.0f, {0, 0, 0});
    scene.move(door).position.key(2.0f, {2, 0, 0});
    scene.animate(hero, 1.0f, s.wave, {.length = 1.0f, .fadeIn = 0.25f, .fadeOut = 0.25f});
    scene.shot(2.0f, close, 1.0f); // in any order
    scene.shot(0.0f, wide).aim = hero;
    scene.property<LightSource>(lamp, [](LightSource& light, f32 v) { light.light.intensity = v; }).key(0.0f, 100.0f);
    scene.property<LightSource>(lamp, [](LightSource& light, f32 v) { light.light.intensity = v; }).key(3.0f, 400.0f);
    scene.event(0.0f, "begin");
    scene.event(2.5f, "bang", 7.0f);
    scene.event(3.5f, "bridgeGone", 0.0f, true);
    scene.subtitle(0.5f, 1.5f, "Guard", "Who goes there?");
    Array<f32> tone;
    for (u32 i = 0; i < 48000; ++i) tone.push(0.2f * sin(static_cast<f32>(i) * 0.05f));
    scene.sound(1.0f, audio::Sound::fromSamples(tone.span(), 1, 48000), door);
    NT_EXPECT_NEAR(scene.duration(), 3.5f, 1e-5f);

    const Entity heroEntity = s.actor({10, 0, 0}), doorEntity = s.place({9, 9, 9}), wideEntity = s.world->create(LocalTransform{Transform::fromTranslation({10, 0, 8})}, CameraView{}),
                 closeEntity = s.world->create(LocalTransform{Transform::fromTranslation({12, 1, 2})}, CameraView{}), lampEntity = s.world->create(LocalTransform{}, LightSource{}),
                 camera = s.world->create(LocalTransform{Transform::fromTranslation({0, 50, 0})}, CameraView{});
    s.world->getMut<CameraView>(closeEntity)->lens.fovY = 0.4f;
    CutscenePlayer player;
    player.scene = &scene;
    player.camera = camera;
    player.actors.pushAll(heroEntity, doorEntity, wideEntity, closeEntity, lampEntity);
    const Entity stage = s.world->create(LocalTransform{Transform{{10, 0, 0}, Quat::fromAxisAngle({0, 1, 0}, kPi * 0.5f), {1, 1, 1}}}, move(player));

    ecs::EventCursor<CutsceneEvent> events;
    ecs::EventCursor<SubtitleEvent> lines;
    Array<Name> seen;
    u32 spoken = 0;
    f32 value = 0.0f;
    const auto run = [&](f32 seconds) {
        for (u32 i = 0; i < static_cast<u32>(seconds / static_cast<f32>(kStep) + 0.5f); ++i) {
            s.engine.update(kStep);
            s.world->read(events, [&](const CutsceneEvent& e) {
                seen.push(e.name);
                value += e.value;
            });
            s.world->read(lines, [&](const SubtitleEvent& e) {
                ++spoken;
                NT_EXPECT(e.speaker.view() == StringView("Guard"));
                NT_EXPECT_NEAR(e.seconds, 1.0f, 1e-5f);
            });
        }
    };
    run(0.9f);
    NT_EXPECT(seen.size() == 1 && seen[0] == Name("begin"));
    NT_EXPECT_EQ(spoken, 1u);
    NT_EXPECT(distance(s.position(doorEntity), Vec3{10, 0, 0}) < 1e-4f);
    NT_EXPECT(distance(s.position(camera), Vec3{10, 0, 8}) < 1e-4f); // looks at the hero
    NT_EXPECT_NEAR(s.height(heroEntity), 1.0f, 1e-5f);
    NT_EXPECT_EQ(s.engine.audio().stats().voices, 0u);
    run(0.6f); // 1.5 s
    NT_EXPECT(distance(s.position(doorEntity), Vec3{10, 0, -1}) < 0.05f); // the stage is turned
    NT_EXPECT_NEAR(s.height(heroEntity), 3.0f, 1e-4f);
    NT_EXPECT_NEAR(s.world->get<LightSource>(lampEntity)->light.intensity, 250.0f, 260.0f);
    run(1.0f); // 2.5 s: half way between the shots
    NT_EXPECT_NEAR(s.position(camera).x, 11.0f, 0.1f);
    NT_EXPECT_NEAR(s.height(heroEntity), 1.0f, 1e-5f);
    run(1.2f);
    const Name order[] = {Name("begin"), Name("bang"), Name("bridgeGone"), Name("end")};
    NT_REQUIRE(seen.size() == 4);
    for (u32 i = 0; i < 4; ++i) NT_EXPECT(seen[i] == order[i]);
    NT_EXPECT_EQ(value, 7.0f);
    NT_EXPECT_NEAR(s.world->get<CameraView>(camera)->lens.fovY, 0.4f, 1e-4f);
    NT_EXPECT(!s.world->get<CutscenePlayer>(stage)->playing);
    // Over: the game has its actors back.
    s.world->getMut<LocalTransform>(camera)->value.translation = {1, 2, 3};
    run(0.2f);
    NT_EXPECT(s.position(camera) == (Vec3{1, 2, 3}));

    // Again, and somebody presses the button.
    seen.clear();
    CutscenePlayer& again = *s.world->getMut<CutscenePlayer>(stage);
    again.time = 0.0f;
    again.playing = true;
    run(0.5f);
    s.world->getMut<CutscenePlayer>(stage)->skip = true;
    run(0.1f);
    NT_REQUIRE(seen.size() == 3);
    NT_EXPECT(seen[1] == Name("bridgeGone") && seen[2] == Name("end"));
    NT_EXPECT(distance(s.position(doorEntity), Vec3{10, 0, -2}) < 1e-3f);
    // Scrubbing while it stands
    CutscenePlayer& scrub = *s.world->getMut<CutscenePlayer>(stage);
    scrub.time = 1.75f;
    scrub.playing = false;
    run(0.05f);
    NT_EXPECT(distance(s.position(doorEntity), Vec3{10, 0, -1.5f}) < 1e-3f);
    NT_EXPECT(distance(s.position(camera), Vec3{10, 0, 8}) < 1e-4f);
    s.world->destroy(stage);
    run(0.05f);
}

NT_TEST(Cutscene, ActionsAndFacesOfEntities) {
    Stage s;
    NT_REQUIRE(s.world != nullptr);
    const Entity hero = s.actor({});
    animation::Action action;
    action.addSection("wave", s.wave);
    const animation::ActionId id = s.engine.actionsOf(hero)->play(action);
    s.run(0.5f);
    NT_EXPECT_NEAR(s.height(hero), 3.0f, 1e-4f);
    ecs::EventCursor<ActionEnded> cursor;
    u32 ended = 0;
    for (u32 i = 0; i < 60; ++i) {
        s.engine.update(kStep);
        s.world->read(cursor, [&](const ActionEnded& e) { ended += e.entity == hero && e.id == id && !e.interrupted ? 1 : 0; });
    }
    NT_EXPECT_EQ(ended, 1u);
    NT_EXPECT_NEAR(s.height(hero), 1.0f, 1e-5f);
    NT_EXPECT(s.engine.actionsOf(s.place({})) == nullptr);

    const Name morphs[] = {Name("viseme_AA"), Name("smile")};
    animation::FaceRig rig;
    rig.setMorphNames(morphs);
    rig.findVisemes();
    const animation::FaceRig::Part parts[] = {{"smile", 1.0f}};
    rig.addExpression("smile", parts);
    s.world->add(hero, FaceAnimator{&rig});
    animation::LipSyncTrack track;
    track.duration = 1.0f;
    track.keys.push({0.0f, animation::Viseme::AA, 1.0f});
    s.engine.faceOf(hero)->setExpression(0, 0.5f, 0.0f);
    s.engine.faceOf(hero)->speak(track);
    s.run(0.5f);
    const animation::Pose& pose = *s.engine.poseOf(hero);
    NT_REQUIRE(pose.morphs.size() == 2);
    NT_EXPECT(pose.morphs[0] > 0.95f);
    NT_EXPECT_NEAR(pose.morphs[1], 0.5f, 1e-5f);
    s.run(1.0f);
    NT_EXPECT(s.engine.poseOf(hero)->morphs[0] < 0.05f);
}
