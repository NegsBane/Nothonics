// Scripts of entities in a whole engine, without a GPU.

#include <Nothonics/Core/Log.h>
#include <Nothonics/ECS/Hierarchy.h>
#include <Nothonics/Gameplay/SaveGames.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/AsyncIo.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Runtime/Assets.h>
#include <Nothonics/Runtime/Engine.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::runtime;
using script::Value;

namespace {

struct Stage {
    Engine engine;
    String folder;
    String errors, diary;

    explicit Stage(const char* name) {
        platform::knownFolderPath(platform::KnownFolder::Temp, folder);
        folder = platform::pathJoin(platform::pathJoin(folder, "NothonicsRuntimeTests"), name);
        platform::deleteDirectory(folder.cStr(), true);
        platform::createDirectory(folder.cStr());
        if (!engine.initialize(nullptr) || !engine.assets().mountDirectory(folder)) NT_LOG_ERROR("RuntimeTests", "could not start");
        engine.scripts().onError = [this](Entity, StringView message) { errors += message, errors += "\n"; };
        engine.scripts().vm().define("note", [](script::Call& c) {
            String& diary = *static_cast<String*>(c.user);
            for (u32 i = 0; i < c.count; ++i) c.vm.print(c.args[i], diary);
            diary += ";";
            return Value();
        }, 0, 20, &diary);
    }
    ~Stage() {
        engine.shutdown();
        platform::deleteDirectory(folder.cStr(), true);
    }
    void file(const char* name, StringView text) { platform::writeFile(platform::pathJoin(folder, name).cStr(), text.data(), text.size()); }
    Entity actor(const char* path, const char* name = "Actor", Data properties = {}) {
        Script s;
        s.script = engine.assets().load<ScriptFile>(path);
        s.properties = move(properties);
        return engine.world().create(LocalTransform{}, EntityName{Name(name)}, move(s));
    }
    void steps(u32 count, f64 dt = 1.0 / 60.0) {
        for (u32 i = 0; i < count; ++i) {
            engine.assets().finishLoading();
            engine.update(dt);
        }
    }
    String take() {
        String text = move(diary);
        diary = {};
        return text;
    }
    Entity named(StringView name) {
        Entity found;
        engine.world().query(ecs::QueryDesc().read<EntityName>()).each<const EntityName>([&](Entity e, const EntityName& n) {
            if (n.name.view() == name) found = e;
        });
        return found;
    }
    Vec3 where(Entity e) { return engine.world().get<LocalTransform>(e)->value.translation; }
};

} // namespace

NT_TEST(Scripts, LiveOnEntities) {
    Stage stage("ScriptsLive");
    ecs::World& world = stage.engine.world();
    stage.file("Walker.script", R"(
prop speed = 2
prop title = "nobody"
let time = 0
fn start() { note("start ", self.name, " ", title, " ", speed) }
fn fixedUpdate(dt) { self.position.x += speed * dt }
fn update(dt) { time += dt }
fn lateUpdate(dt) { if frame() == 3 { note("late") } }
fn stop() { note("stop ", self.name) }
fn far(limit) => self.position.x > limit
)");
    Data properties;
    properties.kind = Data::Kind::Map;
    properties.set("speed", Data::of(6.0));
    properties.set("title", Data::of(StringView("king")));
    const Entity a = stage.actor("Walker.script", "A", properties), b = stage.actor("Walker.script", "B");
    stage.steps(61);
    NT_EXPECT(stage.errors.empty());
    NT_EXPECT_NEAR(stage.where(a).x, 6.1f, 0.15f);
    NT_EXPECT_NEAR(stage.where(b).x, 2.0f, 0.1f);
    const String said = stage.take();
    NT_EXPECT(said.view().contains("late;") && said.view().contains("start A king 6;") && said.view().contains("start B nobody 2;"));
    Value result;
    const Value limit(3.0);
    NT_EXPECT(stage.engine.scripts().call(a, "far", {&limit, 1}, &result) && result.isTrue());
    NT_EXPECT(stage.engine.scripts().call(b, "far", {&limit, 1}, &result) && !result.isTrue());
    NT_EXPECT(!stage.engine.scripts().call(b, "missing"));
    world.getMut<Script>(b)->active = false;
    const f32 x = stage.where(b).x;
    stage.steps(10);
    NT_EXPECT(stage.where(b).x == x);
    stage.take();
    world.removeComponent(a, ecs::componentId<Script>());
    world.destroyRecursive(b);
    stage.steps(2);
    NT_EXPECT(stage.engine.scripts().moduleOf(a) == nullptr && stage.engine.scripts().moduleOf(b) == nullptr);
    const String last = stage.take();
    NT_EXPECT(last.view().contains("stop A;")); // B was not active
}

NT_TEST(Scripts, UseEntitiesAndComponents) {
    Stage stage("ScriptsUse");
    ecs::World& world = stage.engine.world();
    stage.file("Test.script", R"(
fn start() {
    let box = create({name: "Box", position: vec(1, 2, 3), rotation: vec(0, 90, 0), parent: self,
        Collider: {shape: "Box", halfExtents: vec(1, 1, 1)}, RigidBody: {mass: 3, type: "Kinematic"}})
    note(box.name, " ", box.parent == self, " ", box.has("RigidBody"), " ", box.has("Sound"))
    note(box.RigidBody.mass, " ", box.RigidBody.type, " ", box.Sound)
    box.RigidBody.mass = 5
    box.RigidBody.type = "Dynamic"
    note(box.RigidBody.mass, " ", box.RigidBody.type)
    note(round(box.rotation.y), " ", round(box.forward.x), " ", round(box.right.z))
    box.scale = 2
    note(box.scale.x, " ", self.children.size, " ", self.child("Box") == box, " ", find("Box") == box, " ", find("Nobody"))
    note(allWith("RigidBody").size, " ", findAll("Box").size)
    self.position = vec(10, 0, 0)
    note(box.worldPosition.x, " ", box.position.x, " ", self.distance(vec(10, 4, 3)))
    let ball = create({name: "Ball", position: vec(0, 0, 5)})
    ball.lookAt(vec(5, 0, 5))
    note(round(ball.forward.x), " ", round(ball.toWorld(vec(0, 0, -2)).x), " ", round(ball.toLocal(vec(2, 0, 5)).z))
    ball.add("Collider", {shape: "Sphere", radius: 0.5})
    ball.remove("Collider")
    note(ball.has("Collider"))
    destroy(ball)
    note(ball.alive, " ", box.alive)
    wait()
    note(ball.alive, " ", ball)
}
)");
    const Entity e = stage.actor("Test.script");
    stage.steps(4);
    const String said = stage.take();
    const char* const expected = "Box true true false;3 Kinematic null;5 Dynamic;90 -1 -1;2 1 true true null;1 1;11 1 5;1 2 -2;false;false true;";
    if (!said.view().startsWith(expected)) NT_LOG_ERROR("RuntimeTests", "%s", said.cStr());
    NT_EXPECT(said.view().startsWith(expected) && said.view().contains(";false entity"));
    NT_EXPECT(stage.errors.empty());
    const Entity box = stage.named("Box");
    NT_REQUIRE(!box.isNull());
    NT_EXPECT(world.get<RigidBody>(box)->mass == 5.0f && ecs::parentOf(world, box) == e);

    // Mistakes say what is wrong.
    struct Mistake {
        const char* code;
        const char* message;
    };
    const Mistake mistakes[] = {
        {"self.Colider = 1", "Colider"},
        {"let b = find(\"Box\")\n b.RigidBody.mas = 1", "RigidBody has no \"mas\""},
        {"let b = find(\"Box\")\n b.RigidBody.mass = \"heavy\"", "must be a number"},
        {"let b = find(\"Box\")\n b.RigidBody.type = \"Heavy\"", "one of "},
        {"self.add(\"Nothing\")", "there is no component \"Nothing\""},
        {"create({Colider: {}})", "Colider"},
        {"pressed(\"nothing/here\")", "there is no action or key"},
        {"self.goTo(vec(0, 0, 0))", "NavAgent"},
        {"let e = create()\n destroy(e)\n wait()\n e.position = vec(0, 0, 0)", "this entity is gone"},
        {"let c = find(\"Box\").RigidBody\n find(\"Box\").remove(\"RigidBody\")\n c.mass = 1", "has no RigidBody any more"},
        {"while true {}", ""},
    };
    u32 number = 0;
    for (const Mistake& m : mistakes) {
        stage.errors = {};
        const String name = String::format("Mistake%u.script", number++);
        stage.file(name.cStr(), String::format("fn start() {\n %s\n}\n", m.code).view());
        const Entity wrong = stage.actor(name.cStr(), "Wrong");
        stage.steps(4);
        if (stage.errors.empty() || !stage.errors.view().contains(m.message)) NT_LOG_ERROR("RuntimeTests", "%s: %s", m.code, stage.errors.cStr());
        NT_EXPECT(!stage.errors.empty() && stage.errors.view().contains(m.message) && stage.errors.view().contains(name.view()));
        world.destroyRecursive(wrong);
    }
}

NT_TEST(Scripts, MeetBodiesAndEachOther) {
    Stage stage("ScriptsMeet");
    stage.file("Ball.script", R"(
fn onHit(other, hit) { note("hit ", other.name, " ", hit.normal.y < -0.9) }
fn onEnter(other) { note("in ", other.name); send("ballInside", {who: self}) }
fn onExit(other) { note("out ", other.name) }
)");
    stage.file("Zone.script", R"(
let count = 0
fn onEnter(other) { count += 1; game.last = other.name }
fn onBallInside(event) { note("heard ", event.who.name, " ", count) }
fn onPoke(value) { note("poked ", value) }
)");
    stage.file("Level.scene", R"({"entities": [
        {"name": "Ground", "position": [0, -0.5, 0], "components": {"Collider": {"shape": "Box", "halfExtents": [50, 0.5, 50]}}},
        {"name": "Zone", "position": [0, 3, 0], "components": {"Script": {"script": "@Zone.script"}, "Collider": {"shape": "Box", "halfExtents": [1, 0.5, 1], "trigger": true}}},
        {"name": "Ball", "position": [0, 6, 0], "components": {"Script": {"script": "@Ball.script"}, "Collider": {"shape": "Sphere", "radius": 0.5}, "RigidBody": {}}}
    ]})");
    stage.engine.levels().change("Level.scene", {.fadeOut = 0.0f, .fadeIn = 0.0f});
    stage.steps(200);
    const String said = stage.take();
    if (!said.view().contains("in Zone;")) NT_LOG_ERROR("RuntimeTests", "%s", said.cStr());
    NT_EXPECT(said.view().contains("in Zone;") && said.view().contains("heard Ball ") && said.view().contains("out Zone;") && said.view().contains("hit Ground true;"));
    NT_EXPECT(stage.errors.empty());
    const Value* last = stage.engine.scripts().game().find(stage.engine.scripts().vm().text("last"));
    NT_EXPECT(last && last->view() == "Ball");
    String heard;
    stage.engine.scripts().onEvent([&](StringView event, const Value& value) { heard += event, heard += value.isNumber() && value.number() == 7.0 ? " 7" : ""; });
    stage.engine.scripts().send("poke", Value(7.0));
    NT_EXPECT(stage.take() == "poked 7;" && heard == "poke 7");

    // Rays, pushes, speeds
    stage.file("Ray.script", R"(
fn start() {
    let hit = raycast(vec(20, 10, 0), vec(0, -1, 0))
    note(hit.entity.name, " ", raycast(vec(0, 10, 0), vec(0, 1, 0)))
    let ball = find("Ball")
    note(raycast(ball, vec(0, -1, 0)).entity.name, " ", overlap(ball, 0.4).size > 0)
    ball.velocity = vec(0, 0, 0)
    ball.push(vec(3, 0, 0))
    note(ball.velocity.x)
}
)");
    stage.actor("Ray.script");
    stage.steps(3);
    const String rays = stage.take();
    if (rays != "Ground null;Ground true;3;") NT_LOG_ERROR("RuntimeTests", "%s", rays.cStr());
    NT_EXPECT(rays == "Ground null;Ground true;3;");
    NT_EXPECT(stage.errors.empty());
}

NT_TEST(Scripts, SpawnAndImport) {
    Stage stage("ScriptsSpawn");
    stage.file("Tools.script", R"(
let calls = 0
fn twice(x) { calls += 1; return x * 2 }
)");
    stage.file("Coin.script", R"(
import "Tools.script" as tools
prop value = 1
fn start() { note("coin ", tools.twice(value)) }
fn take() { let v = value; destroy(self); return v }
fn stop() { note("gone") }
)");
    stage.file("Coin.prefab", R"({"entities": [{"name": "Coin", "components": {"Script": {"script": "@Coin.script", "properties": {"value": 5}}}}]})");
    stage.file("Maker.script", R"(
import "Tools.script" as tools
prop what = "@Coin.prefab"
fn start() {
    let coin = spawn(what, {position: vec(0, 7, 0), parent: self})
    note(coin.name, " ", coin.position.y)
    wait()
    wait()
    note(coin.script.value, " ", coin.script.take(), " ", tools.calls)
    wait()
    note(coin.alive)
}
)");
    stage.actor("Maker.script");
    stage.steps(20);
    const String said = stage.take();
    if (said != "Coin 7;coin 10;5 5 1;gone;false;") NT_LOG_ERROR("RuntimeTests", "%s", said.cStr());
    NT_EXPECT(said == "Coin 7;coin 10;5 5 1;gone;false;" && stage.errors.empty());
}

NT_TEST(Scripts, ShowInterfaces) {
    Stage stage("ScriptsShow");
    stage.file("Menu.ui", R"({"root": {"children": [{"id": "start", "button": true, "text": "Start"}, {"id": "coins", "text": "0"}]}})");
    stage.file("Menu.script", R"(
fn start() {
    self.add("Layout", {layout: "@Menu.ui"})
    self.Layout.order = 4
    wait(0.1)
    self.setText("coins", 12)
    self.setDisabled("coins", true)
}
fn onClick(id) { note("click ", id); quit() }
)");
    const Entity menu = stage.actor("Menu.script");
    stage.steps(20);
    NT_EXPECT(stage.errors.empty());
    ui::View* const view = stage.engine.layoutOf(menu);
    NT_REQUIRE(view);
    NT_EXPECT(view->text(view->find("coins")) == "12" && stage.engine.world().get<UiLayoutAsset>(menu)->order == 4 && view->name(view->find("start")) == "start");
    NT_EXPECT(!stage.engine.scripts().quitRequested());
    view->setFocus(view->find("start"));
    view->navigate(ui::Navigation::Activate);
    stage.steps(2);
    NT_EXPECT(stage.take() == "click start;" && stage.engine.scripts().quitRequested() && stage.errors.empty());
}

NT_TEST(Scripts, WaitAndPause) {
    Stage stage("ScriptsWait");
    stage.file("Clock.script", R"(
fn start() {
    note("a")
    wait(0.5)
    note("b")
    waitUntil(fn() => game.go)
    note("c")
}
fn update(dt) { game.updates = (game.updates ?? 0) + 1 }
)");
    stage.file("Menu.script", "fn update(dt) { game.menu = (game.menu ?? 0) + 1 }");
    stage.actor("Clock.script");
    const Entity menu = stage.actor("Menu.script");
    stage.engine.world().getMut<Script>(menu)->always = true;
    stage.steps(20);
    NT_EXPECT(stage.take() == "a;");
    stage.steps(20);
    NT_EXPECT(stage.take() == "b;");
    script::Vm& vm = stage.engine.scripts().vm();
    const auto number = [&](StringView name) {
        const Value* v = stage.engine.scripts().game().find(vm.text(name));
        return v && v->isNumber() ? v->number() : -1.0;
    };
    const f64 updates = number("updates"), menus = number("menu");
    stage.engine.setPaused(true);
    stage.engine.scripts().game().set(vm.text("go"), Value(true));
    stage.steps(10);
    NT_EXPECT(number("updates") == updates && number("menu") == menus + 10.0 && stage.take().empty());
    stage.engine.setPaused(false);
    stage.steps(2);
    NT_EXPECT(stage.take() == "c;" && number("updates") == updates + 2.0 && stage.errors.empty());
}

NT_TEST(Scripts, ChangeWhileTheyRun) {
    Stage stage("ScriptsChange");
    stage.file("Tools.script", "fn step() => 1");
    stage.file("Counter.script", R"(
import "Tools.script" as tools
prop size = 1
let count = 0
let color = "red"
fn update(dt) { count += tools.step() }
)");
    const Entity e = stage.actor("Counter.script");
    stage.steps(10);
    const auto value = [&](StringView name) {
        script::Module* module = stage.engine.scripts().moduleOf(e);
        Value found;
        if (module) stage.engine.scripts().vm().get(module, name, found);
        return found;
    };
    const f64 before = value("count").number();
    NT_EXPECT(before >= 9.0 && value("size").number() == 1.0);
    // The count stays; what nobody has changed is as in the file.
    stage.file("Counter.script", R"(
import "Tools.script" as tools
prop size = 3
let count = 0
let more = 8
fn reloaded() { note("reloaded ", count > 5) }
fn update(dt) { count += tools.step() }
)");
    stage.engine.assets().reload("Counter.script");
    stage.steps(5);
    NT_EXPECT(stage.take() == "reloaded true;");
    NT_EXPECT(value("count").number() > before && value("size").number() == 3.0 && value("more").number() == 8.0);
    stage.file("Tools.script", "fn step() => 100");
    stage.engine.assets().reload("Tools.script");
    stage.steps(5);
    NT_EXPECT(value("count").number() > before + 200.0 && stage.errors.empty());
    // A mistake while typing: the one before goes on.
    const f64 good = value("count").number();
    stage.file("Counter.script", "fn update(dt { count += }");
    stage.engine.assets().reload("Counter.script");
    stage.steps(5);
    NT_EXPECT(value("count").isNumber() && value("count").number() > good);
}

NT_TEST(Scripts, AreInSavedGames) {
    const char* const kHero = R"(
prop name = "?"
let coins = 0
let bag = []
let friend = null
fn start() {
    note("start")
    coins = 12
    bag.add("rope")
    bag.add({kind: "key", at: vec(1, 2, 3)})
    friend = find("Friend")
    game.day = 3
}
fn loaded() { note("loaded ", coins, " ", bag.size, " ", bag[1].at.y, " ", friend.name, " ", game.day, " ", name) }
)";
    const char* const kScene = R"({"entities": [
        {"name": "Friend", "components": {"Saved": {}}},
        {"name": "Hero", "components": {"Saved": {}, "Script": {"script": "@Hero.script", "properties": {"name": "Ada"}}}}]})";
    String text;
    {
        Stage stage("ScriptsSave");
        stage.file("Hero.script", kHero);
        stage.file("Level.scene", kScene);
        stage.engine.levels().change("Level.scene", {.fadeOut = 0.0f, .fadeIn = 0.0f});
        stage.steps(10);
        NT_EXPECT(stage.take() == "start;" && stage.errors.empty());
        Array<String> warnings;
        text = stage.engine.saveState(&warnings);
        NT_EXPECT(warnings.empty() && text.view().contains("coins"));
    }
    Stage stage("ScriptsSave");
    stage.file("Hero.script", kHero);
    stage.file("Level.scene", kScene);
    NT_REQUIRE(stage.engine.loadState(text.view(), {.fadeOut = 0.0f, .fadeIn = 0.0f}));
    stage.steps(20);
    const String said = stage.take();
    if (!said.view().endsWith("loaded 12 2 2 Friend 3 Ada;")) NT_LOG_ERROR("RuntimeTests", "%s | %s", said.cStr(), stage.errors.cStr());
    NT_EXPECT(said.view().endsWith("loaded 12 2 2 Friend 3 Ada;") && stage.errors.empty());
}

NT_ASYNC_TEST(Scripts, SaveGames) { // in a browser, saved games are there after a while
    static UniquePtr<Stage> stage;
    static UniquePtr<gameplay::SaveGames> saves;
    static String saved;
    if (step == 0) {
        stage = makeUnique<Stage>("ScriptsSaveGames");
        saves = makeUnique<gameplay::SaveGames>(platform::pathJoin(stage->folder, "Saves").view());
        stage->file("Saver.script", R"(
fn start() {
    note(saveGame("test slot", "A title"))
    game.day = 9
    let all = savedGames()
    note(all.size > 0, " ", all.firstWhere(fn(s) => s.slot == "test slot").title)
    note(loadGame("missing"))
}
)");
        stage->actor("Saver.script", "Saver");
        stage->engine.scripts().setSaveGames(saves.get());
    }
    platform::pollAsyncIo();
    stage->steps(1);
    saved += stage->take();
    if (!saved.view().endsWith("false;") && stage->errors.empty() && step < 2000) return false;
    if (saved != "true;true A title;false;") NT_LOG_ERROR("RuntimeTests", "%s | %s", saved.cStr(), stage->errors.cStr());
    NT_EXPECT(saved == "true;true A title;false;" && stage->errors.empty() && saves->exists("test slot"));
    stage.reset();
    saves.reset();
    saved = {};
    return true;
}
