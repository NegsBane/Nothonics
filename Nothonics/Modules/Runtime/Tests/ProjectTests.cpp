#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Runtime/Project.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::runtime;

NT_TEST(Project, Settings) {
    ProjectSettings settings;
    NT_EXPECT(writeProject(settings) == "{}\n");
    settings.title = "Harbor";
    settings.firstScene = "Levels/Harbor.scene";
    settings.gravity = {0, -3, 0};
    settings.vsync = false;
    const String text = writeProject(settings);
    NT_EXPECT(text.view().contains("\"@Levels/Harbor.scene\"") && !text.view().contains("width"));
    ProjectSettings back;
    String error;
    NT_REQUIRE(readProject(text, back, &error));
    NT_EXPECT(back.title == "Harbor" && back.firstScene == "Levels/Harbor.scene" && back.gravity.y == -3.0f && !back.vsync && back.width == 1600);
    NT_EXPECT(writeProject(back) == text);
    // What is not there stays, what makes no sense does not count
    back.height = 500;
    NT_EXPECT(readProject("{\"width\": 2, \"stepsPerSecond\": 0}", back) && back.width == 1600 && back.height == 900 && back.stepsPerSecond == 60.0f && back.title == "Harbor");
    NT_EXPECT(!readProject("{\"width\"", back, &error) && !error.empty() && !readProject("[]", back, &error));
}

#if !NT_PLATFORM_WEB
// A game of scenes only, from its project file
NT_TEST(Project, SceneGame) {
    String folder;
    platform::knownFolderPath(platform::KnownFolder::Temp, folder);
    folder = platform::pathJoin(folder, "NothonicsProjectTests");
    platform::createDirectory(folder.cStr(), false);
    const auto write = [&](StringView name, StringView text) { platform::writeFile(platform::pathJoin(folder, name).cStr(), text.data(), text.size()); };
    write("First.scene", R"({"entities": [{"name": "Ball", "components": {"Collider": {"shape": "Sphere"}, "RigidBody": {}}}]})");
    write("Second.scene", R"({"entities": [{"name": "Two"}, {"name": "Three"}]})");
    write(kProjectFile, R"({"firstScene": "@First.scene", "gravity": [0, 5, 0], "stepsPerSecond": 100})");
    struct Watcher final : SceneGame {
        String folder;
        Array<String> names;
        f32 height = 0.0f;
        f64 step = 0.0;
        bool onStart(Engine& engine) override { return engine.assets().mountDirectory(folder) && SceneGame::onStart(engine); }
        void onUpdate(Engine& engine, f64 delta) override {
            engine.assets().finishLoading();
            SceneGame::onUpdate(engine, delta);
        }
        void onStop(Engine& engine) override {
            step = engine.time().fixedStep;
            engine.world().query(ecs::QueryDesc().read<EntityName>().read<ecs::WorldTransform>()).each<const EntityName, const ecs::WorldTransform>([&](Entity, const EntityName& name, const ecs::WorldTransform& at) {
                names.push(String(name.name.view()));
                height = at.matrix.translation().y;
            });
            SceneGame::onStop(engine);
        }
    };
    HeadlessDesc desc;
    desc.frames = 2000;
    desc.realTime = false;
    Watcher game;
    game.folder = folder;
    NT_EXPECT_EQ(runHeadless(game, desc), 0);
    bool ball = false;
    for (const String& name : game.names) ball = ball || name == "Ball";
    NT_EXPECT(ball && game.height > 1.0f && game.step == 0.01); // it falls up
    // Another scene than the project's, as from an editor
    Watcher other;
    other.folder = folder;
    other.startScene = "Second.scene";
    NT_EXPECT_EQ(runHeadless(other, desc), 0);
    u32 found = 0;
    for (const String& name : other.names) found += name == "Two" || name == "Three" || name == "Ball" ? 1 : 0;
    NT_EXPECT_EQ(found, 2u);
}
#endif
