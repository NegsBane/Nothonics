// Levels, saved games, languages and options of a whole engine, without a GPU.

#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Runtime/Assets.h>
#include <Nothonics/Runtime/GameOptions.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::runtime;

namespace {

struct Chest {
    i32 coins = 5;
    bool open = false;
    Entity owner;
};

String folderFor(const char* name) {
    String folder;
    platform::knownFolderPath(platform::KnownFolder::Temp, folder);
    folder = platform::pathJoin(platform::pathJoin(folder, "NothonicsRuntimeTests"), name);
    platform::deleteDirectory(folder.cStr(), true);
    platform::createDirectory(folder.cStr());
    return folder;
}

void writeText(const String& folder, const char* name, StringView text) { platform::writeFile(platform::pathJoin(folder, name).cStr(), text.data(), text.size()); }

constexpr const char* kHarbor = R"({"entities": [
    {"name": "Ground", "position": [0, -0.5, 0], "components": {"Collider": {"shape": "Box", "halfExtents": [50, 0.5, 50]}}},
    {"name": "Crates", "children": [
        {"name": "Crate", "position": [0, 0.5, 0], "components": {"Saved": {}, "Chest": {}, "Collider": {"shape": "Box", "halfExtents": [0.5, 0.5, 0.5]}, "RigidBody": {}}},
        {"name": "Crate", "position": [3, 0.5, 0], "components": {"Saved": {}, "Chest": {"coins": 7}}},
        {"name": "Crate", "position": [6, 0.5, 0], "components": {"Saved": {}, "Chest": {"coins": 9}}, "children": [{"name": "Lid"}]}]},
    {"name": "Lift", "position": [0, 0, 20], "components": {"Saved": {"id": "lift"}, "Collider": {"shape": "Box", "halfExtents": [1, 0.1, 1]}, "RigidBody": {"type": "Kinematic"}}}
]})";

struct Rig {
    Engine engine;
    String folder;
    ecs::EventCursor<LevelEvent> cursor;
    String diary;

    explicit Rig(const char* name) : folder(folderFor(name)) {
        writeText(folder, "Harbor.scene", kHarbor);
        writeText(folder, "Cave.scene", R"({"entities": [{"name": "Rock", "components": {"Saved": {}, "Chest": {}}}]})");
        engine.components().add<Chest>("Chest", [](Fields& f, Chest& c) {
            f("coins", c.coins);
            f("open", c.open);
            f("owner", c.owner);
        });
        if (!engine.initialize(nullptr) || !engine.assets().mountDirectory(folder)) NT_LOG_ERROR("RuntimeTests", "could not start");
    }
    ~Rig() {
        engine.shutdown();
        platform::deleteDirectory(folder.cStr(), true);
    }
    void step(f64 dt = 1.0 / 60.0) {
        engine.update(dt);
        engine.world().read(cursor, [&](const LevelEvent& e) { diary += "LRSF"[static_cast<u32>(e.kind)]; });
    }
    // Until nothing changes any more
    bool settle() {
        for (u32 i = 0; i < 2000; ++i) {
            engine.assets().finishLoading();
            step();
            if (!engine.levels().changing() && engine.assets().loadingCount() == 0) return true;
        }
        return false;
    }
    Entity crate(u32 number) {
        u32 at = 0;
        Entity found;
        ecs::Query all = engine.world().query(ecs::QueryDesc().read<Chest>());
        all.each<const Chest>([&](Entity e, const Chest&) {
            const EntityName* name = engine.world().get<EntityName>(e);
            if (!name || name->name.view() != "Crate") return;
            const Saved* saved = engine.world().get<Saved>(e);
            const char* const ids[] = {"Crates/Crate", "Crates/Crate[1]", "Crates/Crate[2]"};
            for (at = 0; at < 3; ++at) {
                if (at == number && saved->id.view() == ids[at]) found = e;
            }
        });
        return found;
    }
    Entity named(StringView name) {
        Entity found;
        ecs::Query all = engine.world().query(ecs::QueryDesc().read<EntityName>());
        all.each<const EntityName>([&](Entity e, const EntityName& n) {
            if (n.name.view() == name) found = e;
        });
        return found;
    }
};

} // namespace

NT_TEST(Levels, OneAfterTheOther) {
    Rig game("Levels");
    Engine& engine = game.engine;
    Levels& levels = engine.levels();
    const Entity player = engine.world().create(LocalTransform{Transform::fromTranslation({0, 5, 0})}, EntityName{Name("Player")}, Collider{physics::Shape::makeSphere(0.5f), {}, {}, false}, RigidBody{});
    levels.change("Harbor.scene", {.fadeOut = 0.1f, .fadeIn = 0.1f, .atLeast = 0.3f, .waits = true});
    NT_EXPECT(levels.step() == LevelStep::FadingOut);
    f32 height = 5.0f;
    for (u32 i = 0; i < 100 && levels.step() != LevelStep::Waiting; ++i) {
        engine.assets().finishLoading();
        game.step();
        if (levels.step() == LevelStep::Loading && height == 5.0f) height = engine.world().get<LocalTransform>(player)->value.translation.y;
    }
    NT_EXPECT(levels.step() == LevelStep::Waiting && levels.cover() == 1.0f && levels.progress() == 1.0f && game.diary == "LR" && levels.path() == "Harbor.scene");
    // Nothing falls while nobody sees it.
    for (u32 i = 0; i < 30; ++i) game.step();
    NT_EXPECT(engine.world().get<LocalTransform>(player)->value.translation.y == height && engine.time().delta == 0.0);
    levels.show();
    NT_REQUIRE(game.settle());
    NT_EXPECT(game.diary == "LRS" && levels.cover() == 0.0f && !game.named("Ground").isNull());
    for (u32 i = 0; i < 200; ++i) game.step();
    NT_EXPECT(engine.world().get<LocalTransform>(player)->value.translation.y > 0.4f); // on the ground

    levels.change("Cave.scene", {.fadeOut = 0.0f, .fadeIn = 0.0f});
    NT_REQUIRE(game.settle());
    NT_EXPECT(engine.world().alive(player) && game.named("Ground").isNull() && !game.named("Rock").isNull() && levels.count() == 1 && game.diary == "LRSLRS");
    levels.change("Nowhere.scene");
    NT_REQUIRE(game.settle());
    NT_EXPECT(game.diary == "LRSLRSLFS");

    // Beside each other
    levels.change("Harbor.scene");
    NT_REQUIRE(game.settle());
    // What the player takes along stays, and is not in its place when the level comes back.
    ecs::setParent(engine.world(), game.crate(1), player);
    const Entity taken = game.crate(1);
    levels.change("Cave.scene", {.remember = true});
    NT_REQUIRE(game.settle());
    NT_EXPECT(engine.world().alive(taken) && game.crate(1).isNull() && engine.world().get<Chest>(taken)->coins == 7);
    levels.change("Harbor.scene", {.remember = true});
    NT_REQUIRE(game.settle());
    NT_EXPECT(engine.world().alive(taken) && game.crate(1).isNull() && !game.crate(2).isNull());
    levels.forget();
    engine.world().destroyRecursive(taken);
    const Entity cave = levels.add("Cave.scene", Transform::fromTranslation({100, 0, 0}));
    NT_REQUIRE(game.settle());
    game.step();
    NT_EXPECT(levels.ready(cave) && levels.count() == 2);
    engine.world().getMut<Chest>(game.named("Rock"))->coins = 1;
    levels.remove(cave, true);
    NT_EXPECT(game.named("Rock").isNull() && levels.count() == 1);
    levels.add("Cave.scene");
    NT_REQUIRE(game.settle());
    game.step();
    NT_REQUIRE(!game.named("Rock").isNull());
    NT_EXPECT(engine.world().get<Chest>(game.named("Rock"))->coins == 1);
    levels.remove(levels.at(1), true);
    levels.forget();
    levels.add("Cave.scene");
    NT_REQUIRE(game.settle());
    game.step();
    NT_EXPECT(engine.world().get<Chest>(game.named("Rock"))->coins == 5);
}

NT_TEST(SavedState, ComesBack) {
    String text;
    Vec3 where{};
    {
        Rig game("SaveState");
        Engine& engine = game.engine;
        ecs::World& world = engine.world();
        const Entity player = world.create(LocalTransform{Transform::fromTranslation({1, 2, 3})}, EntityName{Name("Player")}, Saved{Name("player"), {}}, Chest{100, false, {}});
        engine.levels().change("Harbor.scene");
        NT_REQUIRE(game.settle());
        // A crate flies, one is open and belongs to the player, who carries it; one is gone. The lift is at the top.
        engine.physics().setVelocity(engine.bodyOf(game.crate(0)), {2, 8, 0});
        for (u32 i = 0; i < 20; ++i) game.step();
        where = world.get<LocalTransform>(game.crate(0))->value.translation;
        NT_EXPECT(where.y > 1.5f);
        *world.getMut<Chest>(game.crate(1)) = {0, true, player};
        ecs::setParent(world, game.crate(1), player);
        world.destroyRecursive(game.crate(2));
        world.getMut<LocalTransform>(game.named("lift").isNull() ? game.named("Lift") : game.named("lift"))->value.translation = {0, 10, 20};
        world.getMut<Chest>(player)->owner = game.named("Ground"); // not saved itself
        // Made by the game, with something below it
        const Entity dropped = world.create(LocalTransform{Transform::fromTranslation({9, 0, 9})}, EntityName{Name("Sack")}, Saved{}, Chest{3, false, game.crate(1)});
        const Entity knot = world.create(LocalTransform{}, EntityName{Name("Knot")}, Chest{1, false, dropped});
        ecs::setParent(world, knot, dropped);
        Array<String> warnings;
        text = engine.saveState(&warnings);
        NT_EXPECT(warnings.empty() && engine.saveState() == text);

        // In the same game, after more has happened
        const Entity later = world.create(LocalTransform{}, Saved{});
        world.getMut<Chest>(player)->coins = 0;
        NT_REQUIRE(engine.loadState(text));
        NT_REQUIRE(game.settle());
        NT_EXPECT(!world.alive(later) && world.alive(player) && world.get<Chest>(player)->coins == 100 && ecs::parentOf(world, game.crate(1)) == player);
    }
    {
        Rig game("SaveState");
        Engine& engine = game.engine;
        ecs::World& world = engine.world();
        String error;
        NT_EXPECT(!engine.loadState("{}", {}, &error) && !engine.loadState("[", {}, &error) && !error.empty());
        NT_REQUIRE(engine.loadState(text, {.fadeOut = 0.0f, .fadeIn = 0.0f}));
        while (engine.levels().changing()) {
            engine.assets().finishLoading();
            game.step(0.0);
        }
        const Entity player = game.named("Player"), sack = game.named("Sack"), knot = game.named("Knot"), crate = game.crate(0), carried = game.crate(1);
        NT_REQUIRE(!player.isNull() && !sack.isNull() && !knot.isNull() && !crate.isNull() && !carried.isNull());
        NT_EXPECT(world.get<Chest>(player)->coins == 100 && world.get<LocalTransform>(player)->value.translation == Vec3(1, 2, 3) && world.get<Chest>(player)->owner == game.named("Ground"));
        NT_EXPECT(length(world.get<LocalTransform>(crate)->value.translation - where) < 1e-3f && world.get<Chest>(crate)->coins == 5);
        NT_EXPECT(world.get<Chest>(carried)->open && world.get<Chest>(carried)->owner == player && ecs::parentOf(world, carried) == player && game.crate(2).isNull());
        NT_EXPECT(world.get<Chest>(sack)->owner == carried && ecs::parentOf(world, knot) == sack && world.get<Chest>(knot)->owner == sack);
        // It flies on.
        for (u32 i = 0; i < 4; ++i) game.step();
        NT_EXPECT(world.get<LocalTransform>(crate)->value.translation.x > where.x + 0.05f && abs(world.get<LocalTransform>(game.named("Lift"))->value.translation.y - 10.0f) < 1e-3f);
        engine.loadState(text);
        NT_REQUIRE(game.settle());

        test::fuzz(Span<const u8>(reinterpret_cast<const u8*>(text.data()), text.size()), [&](Span<const u8> damaged) {
            if (!engine.loadState(StringView(reinterpret_cast<const char*>(damaged.data()), damaged.size()), {.fadeOut = 0.0f, .fadeIn = 0.0f})) return;
            engine.assets().finishLoading();
            for (u32 i = 0; i < 4; ++i) game.step();
        });
    }
}

NT_TEST(SavedState, FarFromTheOrigin) {
    Rig game("SaveFar");
    Engine& engine = game.engine;
    engine.levels().change("Harbor.scene");
    NT_REQUIRE(game.settle());
    engine.world().create(LocalTransform{Transform::fromTranslation({70000, 1, 2})}, EntityName{Name("Far")}, Saved{Name("far"), {}});
    engine.shiftOrigin({70000, 0, 0});
    game.step();
    const f32 near = engine.world().get<LocalTransform>(game.named("Far"))->value.translation.x;
    NT_EXPECT(abs(near) < 64.0f);
    const String text = engine.saveState();
    engine.shiftOrigin({-70000, 0, 0});
    game.step();
    NT_REQUIRE(engine.loadState(text) && game.settle());
    NT_EXPECT(abs(engine.world().get<LocalTransform>(game.named("Far"))->value.translation.x - 70000.0f) < 0.1f && abs(engine.world().get<LocalTransform>(engine.levels().at(0))->value.translation.x) < 0.1f);
}

NT_TEST(Texts, InLayoutsAndMenus) {
    Rig game("Texts");
    Engine& engine = game.engine;
    writeText(game.folder, "en.strings", R"({"language": "en", "strings": {"start": "Start", "options.sound": "Loudness"}})");
    writeText(game.folder, "ar.strings", R"({"language": "ar", "strings": {"start": "ابدأ"}})");
    writeText(game.folder, "Menu.ui", R"({"root": {"children": [{"id": "start", "text": "#start"}, {"id": "other", "text": "#unknown"}, {"id": "hash", "text": "##1"}]}})");
    const Entity menu = engine.world().create(LocalTransform{}, UiLayoutAsset{engine.assets().load<UiLayout>("Menu.ui"), 0, 0.0f, true, true});
    engine.addTexts("en.strings");
    engine.addTexts("ar.strings");
    engine.setLanguage("en");
    NT_REQUIRE(game.settle());
    game.step();
    ui::View* const view = engine.layoutOf(menu);
    NT_REQUIRE(view);
    NT_EXPECT(view->text(view->find("start")) == "Start" && view->text(view->find("other")) == "#unknown" && view->text(view->find("hash")) == "#1" && !view->mirrored);

    engine.audio().createBus("Music");
    gameplay::Options options(platform::pathJoin(game.folder, "Options.json"));
    addEngineOptions(options, engine);
    options.toggle("invertY", "controls", false);
    options.load();
    options.set("musicVolume", 0.5f);
    options.set("language", 2.0f);
    NT_EXPECT(abs(engine.audio().busVolume(engine.audio().findBus("Music")) - 0.5f) < 1e-4f && engine.texts().language() == "ar");
    game.step();
    NT_EXPECT(view->text(view->find("start")) == "ابدأ" && view->mirrored);
    view->setText(view->find("start"), "42");
    engine.setLanguage("en");
    for (u32 i = 0; i < 3; ++i) {
        game.step();
        ui::Context& ui = engine.ui();
        if (ui.beginWindow("Settings")) NT_EXPECT(!drawOptions(ui, options, engine.texts()));
        ui.endWindow();
    }
    NT_EXPECT(view->text(view->find("start")) == "42" && !view->mirrored);
}

NT_TEST(Engine, TimersAndStates) {
    Rig game("Timers");
    Engine& engine = game.engine;
    u32 ticks = 0, real = 0;
    engine.timers.every(0.1, [&] { ++ticks; });
    engine.realTimers.every(0.1, [&] { ++real; });
    struct Pause final : gameplay::GameState {
        explicit Pause(Engine& e) : engine(e) {}
        void onEnter() override { engine.setPaused(true); }
        void onLeave() override { engine.setPaused(false); }
        Engine& engine;
    };
    for (u32 i = 0; i < 65; ++i) game.step();
    NT_EXPECT(ticks == 10 && real == 10);
    engine.states.push(makeUnique<Pause>(engine));
    for (u32 i = 0; i < 60; ++i) game.step();
    NT_EXPECT(engine.paused() && ticks <= 11 && real >= 20);
    engine.states.pop();
    game.step();
    NT_EXPECT(!engine.paused());
}
