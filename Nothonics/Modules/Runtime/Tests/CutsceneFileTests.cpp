// .cutscene files, without a GPU.

#include <Nothonics/Animation/AnimationFile.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Runtime/Assets.h>
#include <Nothonics/Runtime/CutsceneFile.h>
#include <Nothonics/Runtime/Engine.h>
#include <Nothonics/Runtime/SceneFile.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::runtime;

namespace {

Span<const u8> bytesOf(StringView text) { return {reinterpret_cast<const u8*>(text.data()), text.size()}; }

constexpr const char* kIntro = R"({"editScene": "Levels/Hall.scene", "returnGlide": 0.5, "minDuration": 4, "actors": [
    {"name": "Hall/Lamp", "properties": [{"component": "Light", "member": "intensity", "keys": [[0, 100], [2, 300]]},
                                         {"component": "Light", "member": "color", "keys": [[0, [1, 0, 0]]]}]},
    {"name": "Door", "position": [[2, [2, 0, 0], "SineInOut"], [1, [0, 0, 0]]], "rotation": [[0, [0, 0, 0]], [2, [0, 270, 0]]]},
    {"name": "Wide"}, {"name": "Close", "scale": [[1, [2, 2, 2]]]}],
  "shots": [{"start": 2, "camera": "Close", "glide": 1, "aim": "Door", "aimOffset": [0, 1, 0], "ease": "Linear"}, {"start": 0, "camera": "Wide"}],
  "events": [{"time": 1.5, "name": "bang", "value": 3, "always": true}],
  "subtitles": [{"start": 0.5, "end": 3, "speaker": "Guard", "text": "Who goes there?"}]})";

} // namespace

NT_TEST(CutsceneFile, ReadsAndWrites) {
    CutsceneFile first, second;
    String error, written, again;
    NT_REQUIRE(readCutsceneFile(bytesOf(kIntro), first, &error));
    writeCutsceneFile(first, written);
    NT_REQUIRE(readCutsceneFile(bytesOf(written), second, &error));
    writeCutsceneFile(second, again);
    NT_EXPECT(written == again);
    NT_REQUIRE(second.actors.size() == 4 && second.shots.size() == 2 && second.events.size() == 1 && second.subtitles.size() == 1);
    const CutsceneFile::Actor &lamp = second.actors[0], &door = second.actors[1];
    NT_EXPECT(lamp.properties.size() == 2 && lamp.properties[0].parts == 1 && lamp.properties[1].parts == 3 && lamp.properties[1].keys.keys[0].value.x == 1.0f);
    NT_EXPECT(door.position.keys[0].time == 1.0f && door.position.keys[1].ease == Ease::SineInOut); // in order
    NT_EXPECT_NEAR(door.position.at(1.5f).x, 1.0f, 1e-5f);
    NT_EXPECT(door.position.at(1.1f).x < 0.1f && door.position.at(9.0f).x == 2.0f);
    NT_EXPECT(second.shots[0].camera == 2 && second.shots[1].camera == 3 && second.shots[1].aim == 1 && second.shots[1].ease == Ease::Linear && second.shots[0].aim == CutsceneFile::kNobody);
    NT_EXPECT(second.events[0].always && second.subtitles[0].text == "Who goes there?" && second.editScene == "Levels/Hall.scene" && second.minDuration == 4.0f);

    // Angles and rotations are the same thing.
    const Vec3 angles[] = {{10, 20, 30}, {-80, 170, 5}, {0, -90, 0}, {45, 0, -120}};
    for (const Vec3& a : angles) NT_EXPECT(distance(degreesFromRotation(rotationFromDegrees(a)), a) < 0.01f);

    const StringView wrong[] = {"{", "[]", R"({"actors": [{}]})", R"({"actors": [{"name": "A", "position": [[0, 1]]}]})", R"({"actors": [{"name": "A", "rotation": [[0, [1, 2, 3], "Never"]]}]})",
                                R"({"shots": [{"start": 0, "camera": "Nobody"}]})", R"({"sounds": [{"start": 1}]})", R"({"events": [{"time": "soon", "name": "x"}]})",
                                R"({"actors": [{"name": "A", "properties": [{"component": "Light", "member": "color", "keys": [[0, 1], [1, [1, 2]]]}]}]})", R"({"actors": [{"name": "A", "clips": [{"start": 0}]}]})"};
    for (const StringView& text : wrong) {
        CutsceneFile file;
        error.clear();
        NT_EXPECT(!readCutsceneFile(bytesOf(text), file, &error) && !error.empty());
    }
    test::fuzz(bytesOf(kIntro), [](Span<const u8> damaged) {
        CutsceneFile file;
        if (!readCutsceneFile(damaged, file)) return;
        String text;
        writeCutsceneFile(file, text);
    });
}

NT_TEST(CutsceneFile, PlaysInAScene) {
    String folder;
    platform::knownFolderPath(platform::KnownFolder::Temp, folder);
    folder = platform::pathJoin(folder, "NothonicsCutsceneTests");
    platform::createDirectory(folder.cStr());
    const auto write = [&](const char* name, StringView text) { platform::writeFile(platform::pathJoin(folder, name).cStr(), text.data(), text.size()); };
    write("Intro.cutscene", kIntro);
    write("Hall.scene", R"({"entities": [
        {"name": "Hall", "position": [5, 0, 0], "children": [{"name": "Lamp", "components": {"Light": {"intensity": 1}}}]},
        {"name": "Door", "position": [9, 9, 9]},
        {"name": "Wide", "position": [0, 2, 10], "components": {"Camera": {"active": false}}},
        {"name": "Close", "position": [0, 2, 4], "components": {"Camera": {"active": false}}},
        {"name": "Eye", "components": {"Camera": {}}},
        {"name": "Stage", "position": [10, 0, 0], "components": {"Cutscene": {"cutscene": "@Intro.cutscene"}}}]})");
    EngineDesc desc;
    desc.audio.device = false;
    desc.assets.hotReload = true;
    Engine engine;
    NT_REQUIRE(static_cast<bool>(engine.initialize(nullptr, desc)));
    engine.assets().mountDirectory(folder);
    ecs::World& world = engine.world();
    const auto scene = engine.assets().load<SceneData>("Hall.scene");
    const Entity level = world.create(LocalTransform{}, SceneAsset{scene});
    NT_REQUIRE(engine.assets().finishLoading() && scene.ready());
    const auto find = [&](const char* name) { return findByName(world, engine.sceneRootOf(level), name); };
    const auto place = [&](const char* name) { return world.get<LocalTransform>(find(name))->value; };
    const auto run = [&](u32 frames) {
        for (u32 i = 0; i < frames; ++i) engine.update(1.0 / 60.0);
    };
    run(1);
    NT_REQUIRE(!find("Stage").isNull());
    const CutscenePlayer* player = world.get<CutscenePlayer>(find("Stage"));
    NT_REQUIRE(player && player->playing && player->actors.size() == 4);
    NT_EXPECT(player->actors[0] == find("Lamp") && player->camera == find("Eye"));
    run(90); // 1.5 s
    const f32 time = world.get<CutscenePlayer>(find("Stage"))->time;
    NT_EXPECT_NEAR(time, 1.5f, 0.05f);
    NT_EXPECT_NEAR(place("Door").translation.x, 11.0f, 0.2f); // relative to the stage
    NT_EXPECT_NEAR(world.get<LightSource>(find("Lamp"))->light.intensity, 100.0f + 100.0f * time, 1.0f);
    NT_EXPECT(world.get<LightSource>(find("Lamp"))->light.color.g == 0.0f);
    // It goes all the way round, not the shorter one: past 180 degrees now
    NT_EXPECT(abs(degreesFromRotation(place("Door").rotation).y - (time * 135.0f - 360.0f)) < 2.0f || abs(degreesFromRotation(place("Door").rotation).y - time * 135.0f) < 2.0f);
    NT_EXPECT(distance(place("Eye").translation, Vec3{0, 2, 10}) < 1e-3f);

    // A changed file goes on where it was.
    CutsceneFile next;
    NT_REQUIRE(readCutsceneFile(bytesOf(kIntro), next));
    next.actors[1].position.keys[1].value = {4, 0, 0, 0};
    String text;
    writeCutsceneFile(next, text);
    write("Intro.cutscene", text);
    engine.assets().reload("Intro.cutscene");
    NT_REQUIRE(engine.assets().finishLoading());
    run(40);
    player = world.get<CutscenePlayer>(find("Stage"));
    NT_EXPECT(player->playing && player->time > 2.0f && player->time < 2.4f);
    NT_EXPECT_NEAR(place("Door").translation.x, 14.0f, 1e-3f);
    run(150);
    NT_EXPECT(!world.get<CutscenePlayer>(find("Stage"))->playing);
    // Again, as a script would do it
    world.getMut<CutsceneAsset>(find("Stage"))->playing = false;
    run(1);
    world.getMut<CutsceneAsset>(find("Stage"))->playing = true;
    run(30);
    player = world.get<CutscenePlayer>(find("Stage"));
    NT_EXPECT(player->playing && player->time > 0.4f && player->time < 0.6f);
    world.remove<CutsceneAsset>(find("Stage"));
    run(1);
    NT_EXPECT(!world.has<CutscenePlayer>(find("Stage")));
    engine.shutdown();
}
