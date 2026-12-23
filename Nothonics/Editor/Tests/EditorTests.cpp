#include "Stage.h"

#include <Nothonics/Core/Console.h>
#include <Nothonics/Platform/Crash.h>
#include <Nothonics/Editor/AnimationEditor.h>
#include <Nothonics/Editor/CutsceneEditor.h>
#include <Nothonics/Editor/EffectEditor.h>
#include <Nothonics/Editor/Editor.h>
#include <Nothonics/Editor/LayoutEditor.h>
#include <Nothonics/Editor/MaterialEditor.h>
#include <Nothonics/Editor/ModelEditor.h>
#include <Nothonics/Editor/NavigationEditor.h>
#include <Nothonics/Editor/TerrainEditor.h>
#include <Nothonics/Render/Image.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::editor;
using platform::Event, platform::EventType, platform::Key, platform::MouseButton;

namespace {

// The whole editor in a window that nobody sees, with hands on the mouse and the keyboard
struct Hands final : runtime::Game {
    Editor editor;
    runtime::Engine* engine = nullptr;
    ::nt::test::Context* context = nullptr;
    void (*script)(Hands& hands) = nullptr; // called once per frame
    u32 frame = 0;
    u32 step = 0, wait = 0;
    bool finished = false;
    String picture; // to take at the end of this frame
    render::TextureCapture capture;
    String waiting;

    Hands(EditorDesc desc, void (*s)(Hands&)) : editor(move(desc)), script(s) {}
    void onTypes(runtime::ComponentTypes& types) override { editor.onTypes(types); }
    bool onStart(runtime::Engine& e) override { return engine = &e, editor.onStart(e); }
    void onEvent(runtime::Engine& e, const Event& event) override {
        // Not those of the real mouse, which may be anywhere
        if (event.window && (event.type == EventType::MouseMove || event.type == EventType::MouseEnter || event.type == EventType::MouseLeave)) return;
        editor.onEvent(e, event);
    }
    void onUpdate(runtime::Engine& e, f64) override {
        ++frame;
        if (wait > 0) --wait;
        else if (!finished) script(*this);
        if (finished && waiting.empty()) requestQuit();
        editor.onUpdate(e, 1.0 / 60.0);
        if (editor.quitRequested()) requestQuit();
    }
    void onUi(runtime::Engine& e, ui::Context& ui) override {
        if (ui.scale() != 1.0f) uiScale /= ui.scale(); // the places below are in pixels
        editor.onUi(e, ui);
    }
    void onPrepare(runtime::Engine& e, rhi::CommandList* commands) override {
        editor.onPrepare(e, commands);
        render::Image image;
        if (!waiting.empty() && capture.poll(image)) {
            platform::createDirectory("RenderTestOutput");
            render::writePng(String::format("RenderTestOutput/editor_%s.png", waiting.cStr()).cStr(), image);
            waiting.clear();
        }
    }
    void onRender(runtime::Engine& e, rhi::CommandList* commands, rhi::Texture* target) override {
        if (picture.empty() || !waiting.empty()) return;
        capture.start(e.device(), commands, target, rhi::ResourceState::ColorAttachment);
        waiting = move(picture);
        picture.clear();
    }
    void onStop(runtime::Engine& e) override { editor.onStop(e); }

    void send(const Event& event) {
        if (!engine->handleEvent(event)) editor.onEvent(*engine, event);
    }
    void move_(Vec2 p) {
        Event e{};
        e.type = EventType::MouseMove;
        e.mouseMove = {static_cast<i32>(p.x), static_cast<i32>(p.y)};
        send(e);
    }
    void button(Vec2 p, bool down, MouseButton which = MouseButton::Left, u8 modifiers = 0) {
        Event e{};
        e.type = down ? EventType::MouseButtonDown : EventType::MouseButtonUp;
        e.mouseButton = {which, modifiers, static_cast<i32>(p.x), static_cast<i32>(p.y)};
        send(e);
    }
    void key(Key k, u8 modifiers = 0) {
        Event e{};
        e.type = EventType::KeyDown;
        e.key = {k, false, modifiers};
        send(e);
        e.type = EventType::KeyUp;
        send(e);
    }
    Vec2 onScreen(Vec3 point) {
        Vec2 pixel{-1, -1};
        editor.viewport(0).project(point, pixel);
        return pixel;
    }
    Document& document() { return editor.work().document; }
    void type(const char* ascii) {
        for (; *ascii; ++ascii) {
            Event e{};
            e.type = EventType::TextInput;
            e.text.codepoint = static_cast<u8>(*ascii);
            e.text.utf8[0] = *ascii;
            send(e);
        }
    }
    void next(u32 frames = 0) { ++step, wait = frames; }
    void take(const char* name) { picture = name; }
};

bool runHands(Hands& hands) {
    platform::installCrashHandler({.onCrash = [](const char* report, void*) { consolePrint(ConsoleStream::Output, "%s\n", report); }});
    runtime::GameDesc desc;
    desc.title = "Editor test";
    desc.width = 1400;
    desc.height = 860;
    desc.hidden = true;
    desc.shaderReload = false;
    desc.frames = 4000;
    desc.engine.editing = true;
    desc.engine.audio.device = false;
    static String folder;
    folder = hands.editor.folder();
    desc.assetFolder = folder.cStr();
    return runtime::runGame(hands, desc) == 0;
}

void fill(TestFolder& folder) {
    folder.writeCrate("Models/Crate.glb");
    folder.write("Materials/Red.material", R"({"baseColor": [0.8, 0.05, 0.03], "roughness": 0.4})");
    folder.write("Scripts/Spin.script", "prop speed = 90\nprop label = \"round\"\nfn update(dt) { self.rotation.y = self.rotation.y + speed * dt }\n");
    folder.write("Levels/First.scene", R"({"entities": [
        {"name": "Sun", "rotation": [-50, 35, 0], "position": [-3, 5, 0], "components": {"Sun": {}}},
        {"name": "Ground", "position": [0, -0.5, 0], "components": {"Primitive": {"size": [40, 1, 40]}, "Collider": {"shape": "Box", "halfExtents": [20, 0.5, 20]}}},
        {"name": "Camera", "position": [0, 3, 12], "rotation": [-12, 0, 0], "components": {"Camera": {}}},
        {"name": "Ball", "position": [0, 1, 0], "components": {"Primitive": {"shape": "Sphere", "size": [2, 2, 2], "material": "@Materials/Red.material"}, "Collider": {"shape": "Sphere", "radius": 1}, "RigidBody": {}}},
        {"name": "Tower", "position": [4, 0, -3], "children": [
            {"name": "Lower", "position": [0, 1, 0], "components": {"Primitive": {"size": [2, 2, 2]}, "Script": {"script": "@Scripts/Spin.script"}}},
            {"name": "Upper", "position": [0, 3, 0], "components": {"Primitive": {"shape": "Cone", "size": [2, 2, 2]}}}]}]})");
}

} // namespace

NT_TEST(Editor, WorkInTheScene) {
    TestFolder folder("NothonicsEditorTests");
    fill(folder);
    EditorDesc desc;
    desc.folder = folder.path;
    desc.scene = "Levels/First.scene";
    desc.remember = false;
    static bool passed;
    passed = false;
    Hands hands(move(desc), [](Hands& h) {
        ::nt::test::Context& ntTestContext = *h.context;
        Workspace& work = h.editor.work();
        const auto named = [&](StringView name) {
            Array<NodeId> all;
            h.document().all(all);
            for (const NodeId node : all) {
                if (h.document().find(node)->name == name) return node;
            }
            return kNoNode;
        };
        const NodeId ball = named("Ball");
        static Vec2 from, to;
        static f32 height;
        switch (h.step) {
        case 0: return h.next(30);
        case 1:
            h.take("first");
            return h.next(3);
        case 2: // selects with a click
            from = h.onScreen({0, 1, 0});
            h.move_(from);
            h.button(from, true);
            h.button(from, false);
            return h.next(2);
        case 3: {
            NT_EXPECT(work.selection().size() == 1 && work.primary() == ball);
            h.take("selected");
            // The arrow to the right
            const Viewport& view = h.editor.viewport(0);
            const f32 size = Gizmo::kSize * view.scale * view.unitsPerPixel({0, 1, 0});
            from = h.onScreen({size * 0.8f, 1, 0});
            to = h.onScreen({size * 0.8f + 3.0f, 1, 0});
            h.move_(from);
            h.button(from, true);
            return h.next(1);
        }
        case 4:
            h.move_((from + to) * 0.5f);
            return h.next(1);
        case 5:
            h.move_(to);
            return h.next(1);
        case 6:
            h.take("dragging");
            h.button(to, false);
            return h.next(2);
        case 7:
            NT_EXPECT_NEAR(distance(h.document().find(ball)->place.translation, Vec3{3, 1, 0}), 0.0f, 0.05f);
            NT_EXPECT(h.document().undoLabel() == "Move" && h.document().stepsDone() == 1);
            h.key(Key::Z, platform::kModifierControl);
            NT_EXPECT_NEAR(distance(h.document().find(ball)->place.translation, Vec3{0, 1, 0}), 0.0f, 1e-6f);
            NT_EXPECT(!h.document().modified());
            // Up it goes, and plays: it falls there, not here
            h.document().edit(ball).place.translation.y = 6.0f;
            h.document().commit("Up");
            h.key(Key::F5);
            NT_EXPECT(h.editor.play().running());
            return h.next(90);
        case 8: {
            NT_REQUIRE(h.editor.play().running());
            height = 1e6f;
            f32 turned = 0.0f;
            h.editor.play().engine().world().query(ecs::QueryDesc().read<runtime::EntityName>().read<ecs::LocalTransform>()).each<const runtime::EntityName, const ecs::LocalTransform>([&](Entity, const runtime::EntityName& name, const ecs::LocalTransform& at) {
                if (name.name.view() == "Ball") height = at.value.translation.y;
                if (name.name.view() == "Lower") turned = abs(at.value.rotation.y);
            });
            NT_EXPECT(height < 5.0f && turned > 0.1f);
            NT_EXPECT_NEAR(h.document().find(ball)->place.translation.y, 6.0f, 0.0f);
            h.take("playing");
            return h.next(3);
        }
        case 9:
            h.key(Key::F6);
            NT_EXPECT(h.editor.play().paused());
            h.key(Key::F5);
            NT_EXPECT(!h.editor.play().running());
            // Four views, everything selected, turning
            h.editor.setViewCount(4);
            h.key(Key::A, platform::kModifierControl);
            h.key(Key::E);
            h.key(Key::F);
            work.select(named("Lower"));
            return h.next(30);
        case 10:
            h.take("four_views");
            return h.next(3);
        default:
            passed = true;
            h.finished = true;
            return;
        }
    });
    hands.context = &ntTestContext;
    if (!runHands(hands)) return test::skipTest("no GPU");
    NT_EXPECT(passed);
}

NT_TEST(Editor, ModelBuilder) {
    TestFolder folder("NothonicsEditorModelTests");
    fill(folder);
    folder.write("Models/Table.model", newModel());
    render::Image squares;
    squares.width = squares.height = 64;
    squares.pixels.resize(64 * 64 * 4);
    for (u32 i = 0; i < 64 * 64; ++i) {
        const bool light = ((i / 8) ^ (i / 512)) & 1;
        const u8 color[] = {static_cast<u8>(light ? 230 : 60), static_cast<u8>(light ? 220 : 90), static_cast<u8>(light ? 200 : 140), 255};
        __builtin_memcpy(squares.pixels.data() + i * 4, color, 4);
    }
    platform::createDirectory(platform::pathJoin(folder.path, "Textures").cStr());
    render::writePng(platform::pathJoin(folder.path, "Textures/Squares.png").cStr(), squares);
    folder.write("Materials/Squares.material", R"({"baseColorTexture": "@Textures/Squares.png"})");
    EditorDesc desc;
    desc.folder = folder.path;
    desc.scene = "Levels/First.scene";
    desc.remember = false;
    static bool passed;
    passed = false;
    Hands hands(move(desc), [](Hands& h) {
        ::nt::test::Context& ntTestContext = *h.context;
        ModelEditor* const editor = static_cast<ModelEditor*>(h.editor.shownAsset());
        const auto at = [&](Vec3 point) {
            Vec2 pixel{-1, -1};
            editor->view.project(point, pixel);
            return pixel;
        };
        const auto click = [&](Vec2 p, u8 modifiers = 0) {
            h.move_(p);
            h.button(p, true, MouseButton::Left, modifiers);
            h.button(p, false, MouseButton::Left, modifiers);
        };
        static Vec2 from, to;
        switch (h.step) {
        case 0:
            NT_EXPECT(h.editor.openAsset("Models/Table.model") && h.editor.shownAsset() != nullptr);
            return h.next(40);
        case 1:
            h.take("model");
            click(at({0, 1, 0})); // the top
            return h.next(2);
        case 2: {
            NT_REQUIRE(editor->work.selection().items.size() == 1);
            NT_EXPECT_NEAR(editor->work.mesh().faceNormal(editor->work.selection().items[0]).y, 1.0f, 1e-5f);
            // Pulled up by the arrow, with Shift: something new comes out
            const f32 size = Gizmo::kSize * editor->view.scale * editor->view.unitsPerPixel({0, 1, 0});
            from = at({0, 1 + size * 0.8f, 0});
            to = at({0, 1.6f + size * 0.8f, 0});
            h.move_(from);
            h.button(from, true, MouseButton::Left, platform::kModifierShift);
            return h.next(1);
        }
        case 3:
            h.move_((from + to) * 0.5f);
            return h.next(1);
        case 4:
            h.move_(to);
            return h.next(1);
        case 5:
            h.button(to, false);
            NT_EXPECT_EQ(editor->work.mesh().faceCount(), 10u);
            NT_EXPECT_NEAR(editor->work.mesh().bounds().max.y, 1.6f, 0.03f);
            h.key(Key::I); // inset
            NT_EXPECT_EQ(editor->work.mesh().faceCount(), 14u);
            h.key(Key::Num2);
            NT_EXPECT_EQ(editor->work.selection().edges.size(), 4u);
            h.key(Key::B, platform::kModifierControl);
            return h.next(3);
        case 6:
            h.take("model_bevel");
            return h.next(3);
        case 7: {
            geometry::EditableModel look;
            look.materials = editor->work.model().materials;
            look.materials[0].file = "Materials/Squares.material";
            look.subdivisions = 2;
            editor->work.setProperties(look, "Look");
            h.key(Key::Num1);
            h.key(Key::A, platform::kModifierControl);
            editor->work.run(ToolSettings::of(ModelTool::Unwrap));
            h.key(Key::U);
            return h.next(20);
        }
        case 8:
            h.take("model_uvs");
            return h.next(3);
        case 9:
            // Undo is that of the model, saving its file, and a click in the list of objects leads back to the scene
            h.key(Key::Z, platform::kModifierControl);
            NT_EXPECT(!h.document().canUndo() && editor->modified());
            h.key(Key::S, platform::kModifierControl);
            NT_EXPECT(!editor->modified());
            h.editor.work().selectAll();
            return h.next(3);
        case 10:
            NT_EXPECT(h.editor.shownAsset() == nullptr);
            NT_EXPECT(h.editor.work().place("Models/Table.model", Transform::fromTranslation({-4, 0, 0})) != kNoNode);
            return h.next(40);
        case 11:
            h.take("model_in_scene");
            return h.next(3);
        case 12:
            NT_EXPECT(h.editor.openAsset("Models/Table.model"));
            h.key(Key::F5); // which plays the scene
            NT_EXPECT(h.editor.play().running() && !h.editor.shownAsset());
            return h.next(10);
        case 13:
            h.key(Key::F5);
            h.editor.openAsset("Models/Table.model");
            return h.next(3);
        case 14:
            h.key(Key::W, platform::kModifierControl); // closes it
            NT_EXPECT(!h.editor.shownAsset());
            return h.next(3);
        default:
            passed = true;
            h.finished = true;
            return;
        }
    });
    hands.context = &ntTestContext;
    if (!runHands(hands)) return test::skipTest("no GPU");
    NT_EXPECT(passed);
}

NT_TEST(Editor, TerrainMaker) {
    TestFolder folder("NothonicsEditorTerrainTests");
    fill(folder);
    folder.write("Terrain/Land.terrain", newTerrain());
    EditorDesc desc;
    desc.folder = folder.path;
    desc.scene = "Levels/First.scene";
    desc.remember = false;
    static bool passed;
    passed = false;
    Hands hands(move(desc), [](Hands& h) {
        ::nt::test::Context& ntTestContext = *h.context;
        TerrainEditor* const editor = static_cast<TerrainEditor*>(h.editor.shownAsset());
        const auto at = [&](f32 x, f32 z) {
            Vec2 pixel{-1, -1};
            editor->view.project({x, editor->work.ground.land.field.sample(x, z), z}, pixel);
            return pixel;
        };
        // Once, and then on in the next frame: the picture is taken at the end of this one.
        const auto look = [&](const char* name) {
            static String last;
            if (last == name) return false;
            last = name;
            h.take(name);
            return true;
        };
        const auto click = [&](Vec2 p) {
            h.move_(p);
            h.button(p, true);
            h.button(p, false);
        };
        switch (h.step) {
        case 0:
            NT_EXPECT(h.editor.openAsset("Terrain/Land.terrain") && h.editor.shownAsset() != nullptr);
            return h.next(20);
        case 1:
            if (look("terrain_new")) return;
            for (const LandPreset& preset : landPresets()) {
                if (StringView(preset.name) == "Mountains") editor->work.make(preset.make(editor->work.size()));
            }
            NT_EXPECT(editor->work.working());
            return h.next(5);
        case 2:
            if (editor->work.working()) return;
            NT_EXPECT(editor->modified() && editor->work.land().field.range().y > 40.0f);
            editor->view.focus = {0, 40, 0};
            editor->view.distance = 330.0f;
            editor->view.pitch = -0.6f;
            return h.next(20);
        case 3:
            if (look("terrain_land")) return;
            h.key(Key::Num2);
            NT_EXPECT(editor->mode == TerrainMode::Shape);
            editor->brush.tool = TerrainTool::Flatten;
            editor->brush.radius = 45.0f;
            editor->brush.strength = 1.0f;
            h.move_(at(20, 20));
            h.button(at(20, 20), true);
            return h.next(40);
        case 4:
            NT_EXPECT(editor->work.stroking());
            h.button(at(20, 20), false);
            NT_EXPECT(!editor->work.stroking() && editor->undoLabel() == "Flatten");
            NT_EXPECT_NEAR(editor->work.land().field.sample(10, 10), editor->work.land().field.sample(30, 30), 1.0f);
            return h.next(10);
        case 5:
            if (look("terrain_shape")) return;
            h.key(Key::Num3);
            editor->layer = 1;
            editor->brush.radius = 20.0f;
            h.move_(at(20, 20));
            h.button(at(20, 20), true);
            return h.next(30);
        case 6:
            h.button(at(20, 20), false);
            NT_EXPECT(editor->work.land().painted && editor->work.ground.land.splat.sample(editor->work.land().field.toGrid(20, 20), 1) > 0.9f);
            return h.next(5);
        case 7: {
            if (look("terrain_ground")) return;
            h.key(Key::Num4);
            terrain::TerrainPlant stones;
            stones.name = "Crates";
            stones.model = "@Models/Crate.glb";
            stones.rule.density = 0.004f;
            stones.rule.minSpacing = 8.0f;
            stones.rule.minScale = 0.8f;
            stones.rule.maxScale = 1.6f;
            stones.rule.maxSlope = 0.5f;
            stones.rule.sink = 3.0f;
            editor->work.addPlant(stones);
            terrain::TerrainPlant grass;
            grass.name = "Grass";
            grass.rule.density = 25.0f;
            grass.grass.height = 0.8f;
            editor->work.addPlant(grass);
            editor->plant = 1;
            editor->work.growNowhere(1);
            editor->view.focus = {20, editor->work.land().field.sample(20, 20), 20};
            editor->view.distance = 60.0f;
            return h.next(2);
        }
        case 8:
            h.move_(at(20, 20));
            h.button(at(20, 20), true);
            return h.next(30);
        case 9:
            h.button(at(20, 20), false);
            NT_EXPECT(editor->work.land().plants[1].growth[(256 + 20) * 513 + 256 + 20] > 250);
            return h.next(20);
        case 10:
            if (look("terrain_plants")) return;
            editor->view.distance = 16.0f;
            return h.next(20);
        case 11:
            if (look("terrain_grass")) return;
            h.key(Key::Num5);
            editor->view.distance = 200.0f;
            editor->work.addPath({});
            editor->selectedPath = 0;
            return h.next(2);
        case 12:
            click(at(-40, 10));
            click(at(20, 20));
            click(at(70, 0));
            NT_REQUIRE(editor->work.land().paths[0].points.size() == 3);
            NT_EXPECT_NEAR(editor->work.land().paths[0].points[1].x, 276.0f, 1.0f);
            // The middle one is dragged somewhere else.
            h.move_(at(20, 20));
            h.button(at(20, 20), true);
            NT_EXPECT_EQ(editor->selectedPoint, 1u);
            return h.next(1);
        case 13:
            h.move_(at(20, 40));
            return h.next(1);
        case 14:
            h.button(at(20, 40), false);
            NT_EXPECT_NEAR(editor->work.land().paths[0].points[1].z, 296.0f, 2.0f);
            // Between two: a new one
            click(at(-12, 29));
            return h.next(1);
        case 15: {
            const u32 points = editor->work.land().paths[0].points.size();
            NT_EXPECT(points == 4 || points == 3);
            terrain::TerrainPath river;
            river.kind = terrain::TerrainPath::Kind::River;
            river.points.push({200, 0, 180});
            river.points.push({260, 0, 230});
            river.points.push({330, 0, 210});
            river.width = 9.0f;
            river.depth = 3.0f;
            editor->work.addPath(river);
            terrain::TerrainPath road = editor->work.land().paths[0];
            road.layer = 1;
            editor->work.setPath(0, road, "Path");
            return h.next(20);
        }
        case 16:
            if (look("terrain_paths")) return;
            return h.next(5);
        case 17: {
            h.key(Key::S, platform::kModifierControl);
            NT_EXPECT(!editor->modified());
            // A scene has the same land.
            h.editor.showScene();
            NT_EXPECT(h.editor.work().place("Terrain/Land.terrain", Transform::fromTranslation({0, -30, 0})) != kNoNode);
            return h.next(60);
        }
        case 18:
            h.key(Key::F);
            return h.next(40);
        case 19:
            if (look("terrain_scene")) return;
            return h.next(3);
        default:
            passed = true;
            h.finished = true;
            return;
        }
    });
    hands.context = &ntTestContext;
    if (!runHands(hands)) return test::skipTest("no GPU");
    NT_EXPECT(passed);
}

NT_TEST(Editor, Panels) {
    TestFolder folder("NothonicsEditorPanelTests");
    fill(folder);
    EditorDesc desc;
    desc.folder = folder.path;
    desc.scene = "Levels/First.scene";
    desc.remember = false;
    static bool passed;
    passed = false;
    static TestFolder* files;
    files = &folder;
    // What the mouse has yet to do: a drag from one place to another (or a click, if they are the same)
    static Vec2 from, to;
    static u32 mouse, clicks;
    static MouseButton which;
    mouse = 0;
    Hands hands(move(desc), [](Hands& h) {
        ::nt::test::Context& ntTestContext = *h.context;
        Workspace& work = h.editor.work();
        if (mouse > 0) {
            const u32 step = 7 - mouse--;
            if (step == 1) h.move_(from);
            if (step == 2) h.button(from, true, which);
            if (step == 3 && !(from == to)) h.move_((from + to) * 0.5f);
            if (step == 4 && !(from == to)) h.move_(to);
            if (step == 5) h.button(to, false, which);
            if (step == 6 && clicks > 1) --clicks, mouse = 5;
            else if (step == 6) h.wait = from == to && clicks == 1 ? 40 : 2; // no second click by chance
            return;
        }
        const auto drag = [&](Vec2 a, Vec2 b) { from = a, to = b, mouse = 6, clicks = 1, which = MouseButton::Left, ++h.step; };
        const auto click = [&](Vec2 a, u32 count = 1, MouseButton button = MouseButton::Left) { from = to = a, mouse = 6, clicks = count, which = button, ++h.step; };
        const auto named = [&](StringView name) {
            Array<NodeId> all;
            h.document().all(all);
            for (const NodeId node : all) {
                if (h.document().find(node)->name == name) return node;
            }
            return kNoNode;
        };
        static NodeId ball, tower;
        static u32 count;
        const auto component = [&](NodeId node, StringView type) {
            for (const NodeComponent& c : h.document().find(node)->components) {
                if (c.type == type) return c.json;
            }
            return String();
        };
        switch (h.step) {
        case 0:
            ball = named("Ball"), tower = named("Tower");
            return h.next(20);
        case 1: return click({43, 244}); // in the tree
        case 2:
            NT_EXPECT(work.primary() == ball);
            return click({1215, 206}, 2); // the position along x
        case 3:
            h.take("inspector");
            h.type("-3.5");
            h.key(Key::Enter);
            return h.next(2);
        case 4:
            NT_EXPECT_NEAR(h.document().find(ball)->place.translation.x, -3.5f, 1e-5f);
            return click({1074, 462}); // Cast shadows
        case 5:
            NT_EXPECT(component(ball, "Primitive").view().contains("\"castShadows\""));
            return drag({43, 244}, {52, 268}); // the ball into the tower
        case 6:
            NT_EXPECT(h.document().find(ball)->parent == tower);
            NT_EXPECT_NEAR(distance(h.document().worldPlace(ball).translation, Vec3{-3.5f, 1, 0}), 0.0f, 1e-4f); // where it was
            return click({58, 747}, 2); // the folder of materials
        case 7:
            NT_EXPECT(work.files.has("Materials/Red.material"));
            h.take("materials");
            return h.next(3);
        case 8: return drag({58, 716}, h.onScreen({4, 1.2f, -2})); // on the lower box
        case 9:
            NT_EXPECT(component(named("Lower"), "Primitive").view().contains("Red.material"));
            return click({400, 678}); // up again
        case 10: return click({52, 779}, 2); // the folder of models
        case 11:
            count = h.document().count();
            return drag({58, 716}, h.onScreen({-6, 0, 3}));
        case 12: {
            NT_EXPECT_EQ(h.document().count(), count + 1);
            const NodeId crate = work.primary();
            NT_REQUIRE(crate != kNoNode);
            NT_EXPECT_NEAR(distance(h.document().worldPlace(crate).translation, Vec3{-6, 0, 3}), 0.0f, 0.1f);
            h.key(Key::F2);
            return h.next(3);
        }
        case 13:
            h.key(Key::A, platform::kModifierControl);
            h.type("Box of tea");
            h.key(Key::Enter);
            return h.next(3);
        case 14:
            NT_EXPECT(named("Box of tea") != kNoNode);
            NT_EXPECT(h.document().modified());
            h.key(Key::S, platform::kModifierControl);
            NT_EXPECT(!h.document().modified());
            NT_EXPECT(files->read("Levels/First.scene").view().contains("Box of tea"));
            return click(h.onScreen({-6, 4, 3}), 1, MouseButton::Right);
        case 15:
            h.take("context_menu");
            return h.next(3);
        case 16:
            h.key(Key::Escape);
            work.duplicate();
            return h.next(3);
        case 17:
            NT_EXPECT(!h.editor.onClose(*h.engine)); // there are changes
            return h.next(5);
        case 18:
            h.take("close");
            return h.next(3);
        default:
            passed = true;
            h.finished = true;
            return;
        }
    });
    hands.context = &ntTestContext;
    if (!runHands(hands)) return test::skipTest("no GPU");
    NT_EXPECT(passed);
}

namespace {

// A game with something of its own
struct Hopper {
    f32 height = 2.0f;
    u32 hops = 0;
};
void describeHopper(runtime::Fields& f, Hopper& h) { f("height", h.height); }

struct HoppingGame final : runtime::Game {
    void onTypes(runtime::ComponentTypes& types) override { types.add<Hopper>("Hopper", &describeHopper); }
    bool onStart(runtime::Engine& engine) override { return engine.levels().change(startScene.empty() ? "Levels/First.scene" : startScene.view(), {.fadeOut = 0.0f, .fadeIn = 0.0f}), true; }
    void onUpdate(runtime::Engine& engine, f64) override {
        engine.world().query(ecs::QueryDesc().write<Hopper>().write<ecs::LocalTransform>()).each<Hopper, ecs::LocalTransform>([&](Entity, Hopper& h, ecs::LocalTransform& at) {
            at.value.translation.y = h.height;
            ++h.hops;
        });
        ++updates;
    }
    static inline u32 made = 0, gone = 0, updates = 0;
};

} // namespace

NT_TEST(Editor, GameWithComponents) {
    TestFolder folder("NothonicsEditorGameTests");
    fill(folder);
    EditorDesc desc;
    desc.folder = folder.path;
    desc.remember = false;
    desc.game = {[]() -> runtime::Game* { return ++HoppingGame::made, newObject<HoppingGame>(heapAllocator()); },
                 [](runtime::Game* game) { ++HoppingGame::gone, deleteObject(heapAllocator(), static_cast<HoppingGame*>(game)); }};
    folder.write(runtime::kProjectFile, R"({"title": "Hopping", "firstScene": "Levels/First.scene"})");
    static bool passed;
    passed = false;
    Hands hands(move(desc), [](Hands& h) {
        ::nt::test::Context& ntTestContext = *h.context;
        Workspace& work = h.editor.work();
        switch (h.step) {
        case 0:
            NT_EXPECT(work.path() == "Levels/First.scene"); // the project's first one
            work.create("Hare", R"({"Primitive": {}, "Hopper": {"height": 3}})", {});
            return h.next(10);
        case 1:
            h.take("own_component");
            h.key(Key::F5);
            return h.next(20);
        case 2: {
            NT_REQUIRE(h.editor.play().running());
            u32 found = 0;
            h.editor.play().engine().world().query(ecs::QueryDesc().read<Hopper>().read<ecs::LocalTransform>()).each<const Hopper, const ecs::LocalTransform>([&](Entity, const Hopper& hopper, const ecs::LocalTransform& at) {
                ++found;
                NT_EXPECT(hopper.hops > 5);
                NT_EXPECT_NEAR(at.value.translation.y, 3.0f, 1e-6f);
            });
            NT_EXPECT_EQ(found, 1u);
            // One frame at a time
            h.key(Key::F6);
            HoppingGame::updates = 0;
            return h.next(5);
        }
        case 3:
            NT_EXPECT_EQ(HoppingGame::updates, 0u);
            h.key(Key::F7);
            return h.next(5);
        case 4:
            NT_EXPECT_EQ(HoppingGame::updates, 1u);
            h.key(Key::F5);
            NT_EXPECT(!h.editor.play().running());
            // Cooks what is saved
            h.editor.cooking().launches = false;
            h.editor.startCooking();
            NT_EXPECT(!h.editor.cooking().running());
            h.key(Key::S, platform::kModifierControl);
            h.editor.startCooking();
            NT_EXPECT(h.editor.cooking().running());
            return h.next(1);
        default:
            if (h.editor.cooking().running()) return;
            platform::FileInfo info;
            NT_EXPECT(platform::fileInfo(h.editor.cooking().package().cStr(), info) == platform::FileError::None && info.size > 1000);
            passed = true;
            h.finished = true;
            return;
        }
    });
    hands.context = &ntTestContext;
    if (!runHands(hands)) return test::skipTest("no GPU");
    NT_EXPECT(passed);
    NT_EXPECT(HoppingGame::made == 2 && HoppingGame::gone == 2); // for its types, and to play
}

NT_TEST(Editor, Materials) {
    TestFolder folder("NothonicsEditorMaterialTests");
    fill(folder);
    render::Image squares;
    squares.width = squares.height = 64;
    squares.channels = 4;
    squares.pixels.resize(64 * 64 * 4);
    for (u32 i = 0; i < 64 * 64; ++i) {
        const bool light = ((i % 64) / 8 + i / 64 / 8) % 2 == 0;
        u8* const p = squares.pixels.data() + static_cast<usize>(i) * 4;
        p[0] = light ? 230 : 40, p[1] = light ? 200 : 90, p[2] = light ? 150 : 160, p[3] = 255;
    }
    platform::createDirectory(platform::pathJoin(folder.path, "Textures").cStr());
    render::writePng(platform::pathJoin(folder.path, "Textures/Wall_Color.png").cStr(), squares);
    for (u32 i = 0; i < 64 * 64; ++i) {
        u8* const p = squares.pixels.data() + static_cast<usize>(i) * 4;
        const u32 x = i % 8, z = i / 64 % 8;
        p[0] = x == 0 ? 60 : x == 7 ? 195 : 128, p[1] = z == 0 ? 195 : z == 7 ? 60 : 128, p[2] = 230;
    }
    render::writePng(platform::pathJoin(folder.path, "Textures/Wall_Normal.png").cStr(), squares);
    EditorDesc desc;
    desc.folder = folder.path;
    desc.scene = "Levels/First.scene";
    desc.remember = false;
    static bool passed;
    static TestFolder* files;
    passed = false;
    files = &folder;
    Hands hands(move(desc), [](Hands& h) {
        ::nt::test::Context& ntTestContext = *h.context;
        MaterialEditor* const editor = static_cast<MaterialEditor*>(h.editor.shownAsset());
        const auto look = [&](const char* name) {
            static String last;
            if (last == name) return false;
            last = name;
            h.take(name);
            return true;
        };
        const auto shown = [&]() -> render::MaterialDesc { return h.editor.stage().engine().scene().material(editor->shown()); };
        switch (h.step) {
        case 0:
            NT_EXPECT(h.editor.openAsset("Materials/Red.material") && h.editor.shownAsset() != nullptr);
            return h.next(30);
        case 1: {
            if (look("material_red")) return;
            NT_EXPECT_NEAR(shown().baseColor.r, 0.8f, 1e-6f);
            runtime::MaterialFile next = editor->material();
            next.baseColor = "@Textures/Wall_Color.png";
            next.desc.baseColor = {1, 1, 1, 1};
            next.desc.uvScale = 2.0f;
            editor->change(next, "Picture");
            NT_EXPECT(editor->findPictures(next) && next.normal == "@Textures/Wall_Normal.png" && next.metalRough.empty());
            editor->change(next, "Pictures");
            NT_EXPECT(editor->modified() && editor->undoLabel() == "Pictures");
            h.key(Key::Num2);
            NT_EXPECT(editor->shape() == MaterialShape::Box);
            return h.next(60);
        }
        case 2: {
            if (look("material_wall")) return;
            NT_EXPECT(shown().baseColorTexture != render::kNoTexture && shown().normalTexture != render::kNoTexture);
            // Dragging goes around it.
            const f32 yaw = editor->view.yaw;
            const Vec2 middle = editor->view.rect.center();
            h.move_(middle);
            h.button(middle, true);
            h.move_(middle + Vec2{80, 0});
            h.button(middle + Vec2{80, 0}, false);
            NT_EXPECT(abs(editor->view.yaw - yaw) > 0.1f);
            // A shader of its own
            String error;
            NT_EXPECT(editor->makeShader(&error) && editor->material().shader == "@Shaders/Red.shader");
            NT_EXPECT(files->read("Shaders/Red.slang").view().contains("materialPixel"));
            h.key(Key::Num1);
            return h.next(30);
        }
        case 3:
            if (shown().shader == render::kStandardShader && h.frame < 3500) return; // being compiled
            NT_EXPECT(shown().shader != render::kStandardShader && shown().custom[0].x == 8.0f);
            return h.next(20);
        case 4:
            if (look("material_shader")) return;
            // Its code changes: the new one takes its place.
            files->write("Shaders/Red.slang", "#define NT_MATERIAL_SURFACE 1\n#include \"Render/Material.slang\"\nvoid materialPixel(inout Surface s, MaterialInput input) { s.albedo = float3(0, 1, 0); s.roughness = 0.2; }\n");
            h.editor.stage().engine().assets().reload("Shaders/Red.shader");
            return h.next(5);
        case 5:
            if (h.editor.stage().engine().assets().loadingCount() > 0) return;
            return h.next(20);
        case 6:
            if (look("material_green")) return;
            h.key(Key::Z, platform::kModifierControl);
            NT_EXPECT(editor->material().shader.empty() && !editor->material().normal.empty());
            editor->showOn(MaterialShape::Model, "Models/Crate.glb");
            return h.next(40);
        case 7:
            if (look("material_model")) return;
            NT_EXPECT(shown().shader == render::kStandardShader);
            h.key(Key::S, platform::kModifierControl);
            NT_EXPECT(!editor->modified() && files->read("Materials/Red.material").view().contains("Wall_Normal.png"));
            h.editor.showScene();
            return h.next(20);
        default:
            passed = true;
            h.finished = true;
            return;
        }
    });
    hands.context = &ntTestContext;
    if (!runHands(hands)) return test::skipTest("no GPU");
    NT_EXPECT(passed);
}

NT_TEST(Editor, Animations) {
    TestFolder folder("NothonicsEditorAnimationTests");
    fill(folder);
    folder.writeArm("Models/Arm.glb");
    EditorDesc desc;
    desc.folder = folder.path;
    desc.scene = "Levels/First.scene";
    desc.remember = false;
    static bool passed;
    static TestFolder* files;
    passed = false;
    files = &folder;
    Hands hands(move(desc), [](Hands& h) {
        ::nt::test::Context& ntTestContext = *h.context;
        AnimationEditor* const editor = static_cast<AnimationEditor*>(h.editor.shownAsset());
        const auto look = [&](const char* name) {
            static String last;
            if (last == name) return false;
            last = name;
            h.take(name);
            return true;
        };
        switch (h.step) {
        case 0:
            NT_EXPECT(h.editor.openAsset("Models/Arm.glb") && h.editor.shownAsset() != nullptr);
            return h.next(40);
        case 1: {
            NT_EXPECT(editor->ofModel() && editor->clip().animation == "Wave" && !editor->modified());
            NT_EXPECT_NEAR(editor->duration(), 1.0f, 1e-3f);
            NT_EXPECT(editor->playing && editor->timeline.time > 0.0f);
            h.key(Key::Space);
            NT_EXPECT(!editor->playing);
            editor->timeline.time = 0.25f;
            editor->showSkeleton = true;
            return h.next(20);
        }
        case 2: {
            if (look("animation_model")) return;
            // Two at once, half of each
            editor->other = "Bow";
            editor->timeline.time = 0.5f;
            return h.next(20);
        }
        case 3: {
            if (look("animation_mixed")) return;
            editor->other.clear();
            const String made = editor->makeClip();
            NT_EXPECT(made == "Models/Wave.clip" && files->read(made).view().contains("@Models/Arm.glb"));
            NT_EXPECT(h.editor.openAsset(made));
            return h.next(40);
        }
        case 4: {
            NT_EXPECT(!editor->ofModel() && editor->duration() > 0.9f);
            // The strip lies at the bottom: a double click on its second row makes an event.
            const f32 x = editor->timeline.pixelOf(0.5f), y = editor->timeline.rowMiddle(1);
            h.move_({x, y});
            return h.next(2);
        }
        case 5: {
            const Vec2 p{editor->timeline.pixelOf(0.5f), editor->timeline.rowMiddle(1)};
            h.button(p, true);
            h.button(p, false);
            return h.next(1);
        }
        case 6: {
            const Vec2 p{editor->timeline.pixelOf(0.5f), editor->timeline.rowMiddle(1)};
            h.button(p, true);
            h.button(p, false);
            return h.next(2);
        }
        case 7: {
            NT_REQUIRE(editor->clip().events.size() == 1);
            NT_EXPECT_NEAR(editor->clip().events[0].time, 0.5f, 0.01f);
            NT_EXPECT(editor->modified());
            // It is dragged to another place.
            const Vec2 p{editor->timeline.pixelOf(editor->clip().events[0].time), editor->timeline.rowMiddle(1)};
            h.move_(p);
            h.button(p, true);
            return h.next(1);
        }
        case 8:
            h.move_({editor->timeline.pixelOf(0.8f), editor->timeline.rowMiddle(1)});
            return h.next(2);
        case 9:
            h.button({editor->timeline.pixelOf(0.8f), editor->timeline.rowMiddle(1)}, false);
            NT_EXPECT_NEAR(editor->clip().events[0].time, 0.8f, 0.02f);
            return h.next(10);
        case 10: {
            if (look("animation_clip")) return;
            h.key(Key::Z, platform::kModifierControl);
            NT_EXPECT_NEAR(editor->clip().events[0].time, 0.5f, 0.01f);
            h.key(Key::Y, platform::kModifierControl);
            h.key(Key::S, platform::kModifierControl);
            NT_EXPECT(!editor->modified() && files->read("Models/Wave.clip").view().contains("\"events\""));
            h.editor.showScene();
            return h.next(10);
        }
        default:
            passed = true;
            h.finished = true;
            return;
        }
    });
    hands.context = &ntTestContext;
    if (!runHands(hands)) return test::skipTest("no GPU");
    NT_EXPECT(passed);
}

NT_TEST(Editor, Effects) {
    TestFolder folder("NothonicsEditorEffectTests");
    fill(folder);
    folder.write("Effects/Fire.effect", newEffect());
    // All to begin with can be written and read, and have their parts in order.
    for (const EffectTemplate& t : effectTemplates()) {
        render::EffectFile made, back;
        t.make(made);
        String text, again, error;
        render::writeEffectFile(made, text);
        NT_EXPECT(render::readEffectFile({reinterpret_cast<const u8*>(text.data()), text.size()}, back, &error));
        render::writeEffectFile(back, again);
        NT_EXPECT(text == again && !made.emitters.empty());
    }
    EditorDesc desc;
    desc.folder = folder.path;
    desc.scene = "Levels/First.scene";
    desc.remember = false;
    static bool passed;
    static TestFolder* files;
    passed = false;
    files = &folder;
    Hands hands(move(desc), [](Hands& h) {
        ::nt::test::Context& ntTestContext = *h.context;
        EffectEditor* const editor = static_cast<EffectEditor*>(h.editor.shownAsset());
        const auto look = [&](const char* name) {
            static String last;
            if (last == name) return false;
            last = name;
            h.take(name);
            return true;
        };
        const auto like = [&](u32 number) {
            render::EffectFile next;
            effectTemplates()[number].make(next);
            editor->change(next, effectTemplates()[number].name);
        };
        static u32 before;
        switch (h.step) {
        case 0:
            NT_EXPECT(h.editor.openAsset("Effects/Fire.effect") && h.editor.shownAsset() != nullptr);
            return h.next(30);
        case 1: {
            NT_EXPECT(!editor->modified() && editor->effect().emitters.size() == 3 && editor->playing && editor->particleCount() > 0);
            editor->showAt(1.5f);
            NT_EXPECT(!editor->playing);
            before = editor->particleCount();
            return h.next(20);
        }
        case 2: {
            if (look("effect_fire")) return;
            // It stands still, and the same moment looks the same each time.
            NT_EXPECT(editor->particleCount() == before && before > 15);
            editor->showAt(0.2f);
            NT_EXPECT(editor->particleCount() < before);
            editor->showAt(1.5f);
            NT_EXPECT(editor->particleCount() == before);
            // Three times as many embers: seen at once
            render::EffectFile next = editor->effect();
            next.emitters[1].values.rate *= 3.0f;
            editor->change(next, "More");
            return h.next(3);
        }
        case 3: {
            NT_EXPECT(editor->particleCount() > before + 10);
            h.key(Key::Z, platform::kModifierControl);
            NT_EXPECT(!editor->modified());
            like(2);
            NT_EXPECT(!editor->effect().loops && editor->total() < 0.2f && editor->length() > 2.0f);
            editor->showAt(0.35f);
            return h.next(10);
        }
        case 4: {
            if (look("effect_explosion")) return;
            // A double click on the row of the sparks: a second burst
            h.move_({editor->timeline.pixelOf(0.8f), editor->timeline.rowMiddle(2)});
            return h.next(2);
        }
        case 5:
        case 6: {
            const Vec2 p{editor->timeline.pixelOf(0.8f), editor->timeline.rowMiddle(2)};
            h.button(p, true);
            h.button(p, false);
            return h.next(1);
        }
        case 7: {
            NT_REQUIRE(editor->effect().emitters[2].values.bursts.size() == 2);
            NT_EXPECT_NEAR(editor->effect().emitters[2].values.bursts[1].time, 0.8f, 0.03f);
            NT_EXPECT(editor->selected() == 2);
            h.key(Key::Delete);
            NT_EXPECT(editor->effect().emitters.size() == 4 && editor->effect().emitters[2].values.bursts.size() == 1);
            // Those that start others keep them when one goes.
            like(6);
            editor->select(0);
            editor->addEmitter();
            NT_EXPECT(editor->effect().emitters.size() == 3 && editor->selected() == 2);
            render::EffectFile next = editor->effect();
            next.emitters[0].values.sub.push({render::SubEmitter::When::Birth, 2, 1, 0.0f});
            editor->change(next, "Two");
            editor->select(1);
            editor->removeEmitter();
            NT_EXPECT(editor->effect().emitters.size() == 2 && editor->effect().emitters[0].values.sub.size() == 1 && editor->effect().emitters[0].values.sub[0].emitter == 1);
            like(5);
            editor->select(0);
            editor->showAt(1.6f);
            return h.next(10);
        }
        case 8: {
            if (look("effect_fountain")) return;
            NT_EXPECT(editor->particleCount() > 200);
            // The handle at its beginning
            h.key(Key::W);
            Vec2 at;
            NT_REQUIRE(editor->view.project({0, 0, 0}, at));
            h.move_(at + Vec2{0, -40});
            h.button(at + Vec2{0, -40}, true);
            h.move_(at + Vec2{0, -90});
            h.button(at + Vec2{0, -90}, false);
            NT_EXPECT(editor->effect().emitters[0].values.offset.y > 0.05f && abs(editor->effect().emitters[0].values.offset.x) < 1e-4f);
            h.key(Key::Z, platform::kModifierControl);
            NT_EXPECT(editor->effect().emitters[0].values.offset.y == 0.0f);
            like(4);
            editor->moves = true;
            editor->showAt(1.9f);
            return h.next(10);
        }
        case 9: {
            if (look("effect_magic")) return;
            h.key(Key::S, platform::kModifierControl);
            NT_EXPECT(!editor->modified() && files->read("Effects/Fire.effect").view().contains("Wisps"));
            h.editor.showScene();
            return h.next(10);
        }
        default:
            passed = true;
            h.finished = true;
            return;
        }
    });
    hands.context = &ntTestContext;
    if (!runHands(hands)) return test::skipTest("no GPU");
    NT_EXPECT(passed);
}

NT_TEST(Editor, Cutscenes) {
    TestFolder folder("NothonicsEditorCutsceneTests");
    fill(folder);
    folder.write("Levels/Hall.scene", R"({"entities": [
        {"name": "Sun", "rotation": [-50, 30, 0], "components": {"Sun": {}}},
        {"name": "Ground", "position": [0, -0.5, 0], "scale": [30, 1, 30], "components": {"Primitive": {"material": "@Materials/Red.material"}}},
        {"name": "Hall", "position": [-3, 0, 0], "children": [{"name": "Lamp", "position": [0, 2, 1], "components": {"Light": {"intensity": 100}}}]},
        {"name": "Door", "position": [2, 1, 0], "components": {"Primitive": {"size": [1, 2, 0.2]}}},
        {"name": "Camera", "position": [0, 6, 14], "rotation": [-20, 0, 0], "components": {"Camera": {}}},
        {"name": "Wide", "position": [0, 3, 9], "rotation": [-15, 0, 0], "components": {"Camera": {"active": false}}},
        {"name": "Close", "position": [2, 1.5, 4], "components": {"Camera": {"active": false}}},
        {"name": "Stage", "position": [2, 0, 0], "components": {"Cutscene": {"cutscene": "@Cutscenes/Intro.cutscene"}}}]})");
    folder.write("Cutscenes/Intro.cutscene", newCutscene());
    { // a quarter of a second of silence
        constexpr u32 kBytes = 4000;
        Array<u8> wav;
        const auto text = [&](const char* t) { for (; *t; ++t) wav.push(static_cast<u8>(*t)); };
        const auto number = [&](u32 v, u32 bytes) { for (u32 i = 0; i < bytes; ++i) wav.push(static_cast<u8>(v >> (8 * i))); };
        text("RIFF"), number(36 + kBytes, 4), text("WAVEfmt "), number(16, 4), number(1, 2), number(1, 2), number(8000, 4), number(16000, 4), number(2, 2), number(16, 2), text("data"), number(kBytes, 4);
        for (u32 i = 0; i < kBytes; ++i) wav.push(0);
        platform::createDirectory(platform::pathJoin(folder.path, "Sounds").cStr());
        platform::writeFile(platform::pathJoin(folder.path, "Sounds/Creak.wav").cStr(), wav.data(), wav.size());
    }
    EditorDesc desc;
    desc.folder = folder.path;
    desc.scene = "Levels/First.scene";
    desc.remember = false;
    static bool passed;
    static TestFolder* files;
    passed = false;
    files = &folder;
    Hands hands(move(desc), [](Hands& h) {
        ::nt::test::Context& ntTestContext = *h.context;
        CutsceneEditor* const editor = static_cast<CutsceneEditor*>(h.editor.shownAsset());
        using Track = CutsceneEditor::Track;
        const auto look = [&](const char* name) {
            static String last;
            if (last == name) return false;
            last = name;
            h.take(name);
            return true;
        };
        const auto place = [&](const char* name) { return h.editor.stage().world().get<ecs::LocalTransform>(editor->entityOf(editor->cutscene().find(name)))->value; };
        static u32 door, lamp;
        switch (h.step) {
        case 0:
            NT_EXPECT(h.editor.openAsset("Cutscenes/Intro.cutscene") && h.editor.shownAsset() != nullptr);
            return h.next(10);
        case 1: {
            // Without a scene of its own it shows the one that is open.
            NT_EXPECT(!editor->modified() && editor->shownScene() == "Levels/First.scene" && !editor->names().empty());
            runtime::CutsceneFile next = editor->cutscene();
            next.editScene = "Levels/Hall.scene";
            editor->change(next, "Scene");
            return h.next(20);
        }
        case 2: {
            NT_REQUIRE(editor->names().size() == 9);
            NT_EXPECT_NEAR(editor->duration(), 5.0f, 1e-5f);
            door = editor->addActor("Door");
            lamp = editor->addActor("Lamp");
            NT_EXPECT(editor->addActor("Door") == door && editor->cutscene().actors.size() == 2);
            return h.next(5);
        }
        case 3: {
            // The door: a key where it is, then the handle at another time
            editor->pick({Track::Actor, door});
            h.key(Key::K);
            NT_EXPECT(editor->picked().track == Track::Position && editor->cutscene().actors[door].position.keys.size() == 1 && editor->cutscene().actors[door].rotation.keys.size() == 1);
            NT_EXPECT(distance(editor->cutscene().actors[door].position.keys[0].value.xyz(), Vec3{0, 1, 0}) < 1e-4f); // from the entity "Stage"
            editor->showAt(2.0f);
            h.key(Key::W);
            Vec2 at;
            NT_REQUIRE(editor->view.project({2, 1, 0}, at));
            h.move_(at + Vec2{0, -40});
            h.button(at + Vec2{0, -40}, true);
            h.move_(at + Vec2{0, -60});
            h.move_(at + Vec2{0, -90});
            h.button(at + Vec2{0, -90}, false);
            const runtime::CutsceneFile::Keys& way = editor->cutscene().actors[door].position;
            NT_REQUIRE(way.keys.size() == 2);
            NT_EXPECT(way.keys[1].time == 2.0f && way.keys[1].value.y > 1.2f && abs(way.keys[1].value.x) < 1e-3f);
            return h.next(3);
        }
        case 4: {
            const f32 high = editor->cutscene().actors[door].position.keys[1].value.y;
            NT_EXPECT_NEAR(place("Door").translation.y, high, 1e-3f);
            editor->showAt(1.0f);
            return h.next(3);
        }
        case 5: {
            NT_EXPECT_NEAR(place("Door").translation.y, (1.0f + editor->cutscene().actors[door].position.keys[1].value.y) * 0.5f, 1e-3f);
            // Both changes away: it stands where the scene has it, also at another time.
            h.key(Key::Z, platform::kModifierControl);
            NT_EXPECT(editor->cutscene().actors[door].position.keys.size() == 1);
            h.key(Key::Z, platform::kModifierControl);
            NT_EXPECT(editor->cutscene().actors[door].position.empty());
            return h.next(3);
        }
        case 6: {
            NT_EXPECT(distance(place("Door").translation, Vec3{2, 1, 0}) < 1e-4f);
            h.key(Key::Y, platform::kModifierControl);
            h.key(Key::Y, platform::kModifierControl);
            NT_EXPECT(editor->cutscene().actors[door].position.keys.size() == 2);
            // Half a turn, and further: it does not go back.
            editor->pick({Track::Actor, door});
            editor->showAt(2.0f);
            runtime::CutsceneFile next = editor->cutscene();
            next.actors[door].rotation.set(2.0f, {0, 170, 0, 0});
            editor->change(next, "Turn");
            editor->showAt(0.0f);
            // The lamp gets brighter
            NT_EXPECT(editor->addProperty(lamp, "Light", "intensity") && !editor->addProperty(lamp, "Light", "nothing"));
            NT_EXPECT(editor->picked().track == Track::Property && editor->cutscene().actors[lamp].properties[0].keys.keys[0].value.x == 100.0f);
            next = editor->cutscene();
            next.actors[lamp].properties[0].keys.set(4.0f, {900, 0, 0, 0});
            editor->change(next, "Brighter");
            editor->showAt(2.0f);
            return h.next(3);
        }
        case 7: {
            NT_EXPECT_NEAR(h.editor.stage().world().get<runtime::LightSource>(editor->entityOf(lamp))->light.intensity, 500.0f, 1.0f);
            // Shots of the two cameras in turn, a sound, a subtitle, an event
            editor->add({Track::Camera}, 0.0f);
            editor->add({Track::Camera}, 2.5f);
            NT_REQUIRE(editor->cutscene().shots.size() == 2);
            NT_EXPECT(editor->cutscene().shots[0].camera != editor->cutscene().shots[1].camera);
            editor->add({Track::Sounds}, 1.0f);
            editor->add({Track::Subtitles}, 1.5f);
            editor->add({Track::Events}, 3.0f);
            runtime::CutsceneFile next = editor->cutscene();
            next.shots[1].glide = 1.0f;
            next.subtitles[0].speaker = "Guard";
            next.subtitles[0].text = "Who goes there?";
            editor->change(next, "Words");
            editor->pick({Track::Position, door, 0, 1});
            return h.next(20);
        }
        case 8:
            if (look("cutscene_timeline")) return;
            // The event, dragged along the strip
            h.move_({editor->timeline.pixelOf(3.0f), editor->timeline.rowMiddle(3)});
            return h.next(2);
        case 9: {
            const Vec2 from{editor->timeline.pixelOf(3.0f), editor->timeline.rowMiddle(3)}, to{editor->timeline.pixelOf(3.6f), from.y};
            if (editor->picked().track != Track::Events) return h.button(from, true); // seen in the next frame
            h.move_(to);
            return h.next(2);
        }
        case 10:
            h.button({editor->timeline.pixelOf(3.6f), editor->timeline.rowMiddle(3)}, false);
            return h.next(2);
        case 11: {
            NT_EXPECT_NEAR(editor->cutscene().events[0].time, 3.6f, 0.03f);
            NT_EXPECT(editor->picked().track == Track::Events && editor->picked().item == 0);
            h.move_({editor->timeline.pixelOf(4.5f), editor->timeline.rowMiddle(1)});
            return h.next(2);
        }
        case 12:
        case 13: {
            const Vec2 p{editor->timeline.pixelOf(4.5f), editor->timeline.rowMiddle(1)};
            h.button(p, true);
            h.button(p, false);
            return h.next(1);
        }
        case 14: {
            NT_EXPECT(editor->cutscene().subtitles.size() == 2);
            h.key(Key::Delete);
            NT_EXPECT(editor->cutscene().subtitles.size() == 1);
            h.key(Key::C);
            editor->showAt(1.6f);
            return h.next(5);
        }
        case 15: {
            // Through the first of the cameras, as the game will show it
            const u32 camera = editor->cutscene().shots[0].camera;
            NT_EXPECT(editor->through && distance(editor->eye().position, place(editor->cutscene().actors[camera].name.cStr()).translation) < 1e-3f);
            if (look("cutscene_through")) return;
            editor->showAt(3.0f);
            return h.next(3);
        }
        case 16: {
            const Vec3 a{0, 3, 9}, b{2, 1.5f, 4};
            NT_EXPECT(distance(editor->eye().position, (a + b) * 0.5f) < 1e-2f); // in the middle of the way
            h.key(Key::C);
            h.key(Key::Home);
            h.key(Key::Space);
            NT_EXPECT(editor->playing);
            return h.next(90);
        }
        case 17: {
            NT_EXPECT_NEAR(editor->timeline.time, 1.5f, 0.1f);
            h.key(Key::Space);
            // An actor that goes takes its shots along.
            const u32 camera = editor->cutscene().shots[0].camera, count = editor->cutscene().actors.size();
            editor->removeActor(camera);
            NT_EXPECT(editor->cutscene().actors.size() == count - 1 && editor->cutscene().shots.size() == 1 && editor->cutscene().shots[0].camera < count - 1);
            h.key(Key::Z, platform::kModifierControl);
            NT_EXPECT(editor->cutscene().shots.size() == 2);
            // Without its property the lamp shines as in the scene.
            editor->showAt(4.0f);
            editor->pick({Track::Property, lamp, 0});
            editor->removePicked();
            NT_EXPECT(editor->cutscene().actors[lamp].properties.empty());
            return h.next(20);
        }
        case 18: {
            NT_EXPECT_NEAR(h.editor.stage().world().get<runtime::LightSource>(editor->entityOf(lamp))->light.intensity, 100.0f, 1e-3f);
            h.key(Key::S, platform::kModifierControl);
            NT_EXPECT(!editor->modified() && files->read("Cutscenes/Intro.cutscene").view().contains("Who goes there?"));
            h.editor.showScene();
            return h.next(10);
        }
        default:
            passed = true;
            h.finished = true;
            return;
        }
    });
    hands.context = &ntTestContext;
    if (!runHands(hands)) return test::skipTest("no GPU");
    NT_EXPECT(passed);
}

NT_TEST(LayoutFile, KeepsEverything) {
    String text = newLayout();
    LayoutFile first, second;
    String error, written, again;
    NT_REQUIRE(readLayoutFile({reinterpret_cast<const u8*>(text.data()), text.size()}, first, &error));
    writeLayoutFile(first, written);
    NT_REQUIRE(readLayoutFile({reinterpret_cast<const u8*>(written.data()), written.size()}, second, &error));
    writeLayoutFile(second, again);
    NT_EXPECT(written == again && first.styles.size() == 2 && first.root.count() == 6);
    const LayoutElement& start = first.root.children[0].children[1];
    NT_EXPECT(start.text("id") == "start" && start.find("fill") == nullptr);
    NT_EXPECT(first.valueOf(start, {}, "fill") == "\"#2C3550\"" && first.valueOf(start, "hovered", "scale") == "1.04" && first.valueOf(start, "hovered", "text").empty());
    LayoutElement e;
    e.set("hovered", "scale", "2");
    e.set("hovered", "fill", "\"#FFFFFF\"");
    NT_EXPECT(e.find("hovered", "scale") == "2" && e.find("hovered", "fill") == "\"#FFFFFF\"");
    e.set("hovered", "scale", {});
    e.set("hovered", "fill", {});
    NT_EXPECT(e.properties.empty());
    const StringView wrong[] = {"{}", "{\"root\": 3}", "{\"root\": {\"children\": 1}}", "{\"root\": {\"children\": [1]}}", "{\"root\": {}, \"styles\": {\"a\": 1}}", "{\"root\": {"};
    for (const StringView& w : wrong) {
        LayoutFile file;
        NT_EXPECT(!readLayoutFile({reinterpret_cast<const u8*>(w.data()), w.size()}, file, &error));
    }
}

NT_TEST(Editor, Layouts) {
    TestFolder folder("NothonicsEditorLayoutTests");
    fill(folder);
    folder.write("Interface/Menu.ui", newLayout());
    render::Image heart;
    heart.width = heart.height = 16;
    heart.channels = 4;
    heart.pixels.resize(16 * 16 * 4);
    for (u32 i = 0; i < 16 * 16; ++i) {
        const f32 x = (static_cast<f32>(i % 16) - 7.5f) / 7.0f, y = (6.0f - static_cast<f32>(i / 16)) / 7.0f, a = x * x + y * y - 0.6f;
        const bool in = a * a * a - x * x * y * y * y < 0.0f;
        u8* const p = heart.pixels.data() + static_cast<usize>(i) * 4;
        p[0] = 230, p[1] = 50, p[2] = 70, p[3] = in ? 255 : 0;
    }
    platform::createDirectory(platform::pathJoin(folder.path, "Textures").cStr());
    render::writePng(platform::pathJoin(folder.path, "Textures/Heart.png").cStr(), heart);
    EditorDesc desc;
    desc.folder = folder.path;
    desc.scene = "Levels/First.scene";
    desc.remember = false;
    static bool passed;
    static TestFolder* files;
    passed = false;
    files = &folder;
    Hands hands(move(desc), [](Hands& h) {
        ::nt::test::Context& ntTestContext = *h.context;
        LayoutEditor* const editor = static_cast<LayoutEditor*>(h.editor.shownAsset());
        const auto look = [&](const char* name) {
            static String last;
            if (last == name) return false;
            last = name;
            h.take(name);
            return true;
        };
        const auto path = [](Span<const u32> numbers) {
            LayoutEditor::Path p;
            for (const u32 n : numbers) p.push(n);
            return p;
        };
        const u32 kColumn[] = {0}, kStart[] = {0, 1}, kOptions[] = {0, 2};
        const auto drag = [&](Vec2 from, Vec2 to) {
            h.move_(from);
            h.button(from, true);
            h.move_((from + to) * 0.5f);
            h.move_(to);
            h.button(to, false);
        };
        static Vec2 place;
        switch (h.step) {
        case 0:
            NT_EXPECT(h.editor.openAsset("Interface/Menu.ui") && h.editor.shownAsset() != nullptr);
            return h.next(10);
        case 1: {
            NT_EXPECT(!editor->modified() && editor->problem().empty());
            // A click takes the innermost one, Escape what it is in.
            place = editor->rectOf(path(kStart)).center();
            NT_REQUIRE(!editor->rectOf(path(kStart)).empty());
            h.move_(place);
            h.button(place, true);
            h.button(place, false);
            NT_EXPECT(editor->isSelected(path(kStart)) && editor->selection().text("id") == "start" && !editor->modified());
            return h.next(5);
        }
        case 2: {
            if (look("layout_menu")) return;
            // Start below Options
            const Vec2 to{place.x, editor->rectOf(path(kOptions)).center().y + 4.0f};
            drag(place, to);
            NT_EXPECT(editor->isSelected(path(kOptions)) && editor->selection().text("id") == "start");
            NT_EXPECT(editor->element(path(kStart))->text("id") == "options");
            h.key(Key::Z, platform::kModifierControl);
            NT_EXPECT(!editor->modified() && editor->element(path(kStart))->text("id") == "start");
            h.key(Key::Escape);
            NT_EXPECT(editor->isSelected(path(kColumn)));
            return h.next(3);
        }
        case 3: {
            // The column to the lower right corner of the screen: it is held by that corner from then on.
            const ui::Rect column = editor->rectOf(path(kColumn)), screen = editor->rectOf({});
            const Vec2 grip{column.min.x + 3.0f, editor->rectOf(path(kStart)).max.y + 3.0f}; // between two buttons
            h.move_(grip);
            h.button(grip, true);
            NT_EXPECT(editor->isSelected(path(kColumn)));
            const Vec2 by = screen.max - column.max - Vec2{40, 2};
            h.move_(grip + by);
            h.button(grip + by, false);
            NT_EXPECT(*editor->selection().find("anchor") == "[1,1]");
            return h.next(3);
        }
        case 4: {
            const ui::Rect column = editor->rectOf(path(kColumn)), screen = editor->rectOf({});
            NT_EXPECT_NEAR(screen.max.x - column.max.x, 40.0f, 1.5f);
            NT_EXPECT_NEAR(screen.max.y - column.max.y, 0.0f, 1.0f); // it snaps to the edge
            h.key(Key::Z, platform::kModifierControl);
            // Wider, by its handle, to both sides as it is in the middle
            return h.next(3);
        }
        case 5: {
            const ui::Rect column = editor->rectOf(path(kColumn));
            const Vec2 handle{column.max.x, column.center().y};
            drag(handle, handle + Vec2{30, 0});
            return h.next(3);
        }
        case 6: {
            const ui::Rect column = editor->rectOf(path(kColumn));
            NT_EXPECT(editor->selection().find("width") && *editor->selection().find("width") != "340");
            NT_EXPECT_NEAR(column.center().x, editor->rectOf({}).center().x, 1.5f);
            // New things: a button takes the style that is there, and goes after the chosen one
            editor->select(path(kStart));
            editor->addPreset(1);
            NT_EXPECT(editor->isSelected(path(kOptions)) && editor->selection().text("style") == "button" && editor->selection().text("text") == "Button");
            h.key(Key::Delete);
            NT_EXPECT(editor->element(path(kOptions))->text("id") == "options");
            // A style of an element, and a template
            editor->select(path(kColumn));
            const f32 before = editor->rectOf(path(kColumn)).width();
            NT_EXPECT(editor->makeStyle("list") == "list" && editor->makeStyle("list").empty());
            NT_EXPECT(!editor->selection().find("width") && editor->layout().style("list")->find("width"));
            NT_EXPECT_NEAR(editor->rectOf(path(kColumn)).width(), before, 0.5f);
            NT_EXPECT(editor->makeTemplate("menu") && !editor->makeTemplate("menu"));
            // A picture in the corner
            editor->select({});
            editor->addPreset(2);
            LayoutFile next = editor->layout();
            next.images.push({String("heart"), String("{\"image\": \"@Textures/Heart.png\", \"pixelArt\": true}")});
            LayoutElement& picture = next.root.children[1];
            picture.set("image", "\"heart\"");
            picture.set("fill", {});
            picture.set("anchor", "[0, 0]");
            picture.set("margin", "[24, 24, 0, 0]");
            editor->change(next, "Picture");
            editor->select(path(kOptions));
            editor->setProperty("hovered", "fill", "\"#CC3344\"", "Red");
            return h.next(20);
        }
        case 7: {
            if (look("layout_edited")) return;
            NT_EXPECT(editor->problem().empty());
            // Trying it: the button changes under the mouse, and reacts.
            h.key(Key::T);
            NT_EXPECT(editor->trying);
            h.move_(editor->rectOf(path(kOptions)).center());
            return h.next(20);
        }
        case 8: {
            NT_EXPECT(editor->shown().hovered() == editor->shown().find("options"));
            if (look("layout_tried")) return;
            h.key(Key::Escape);
            if (editor->trying) h.key(Key::Escape);
            NT_EXPECT(!editor->trying);
            // On a phone, one template alone
            editor->screen = 7;
            editor->showTemplate(0);
            return h.next(10);
        }
        case 9: {
            if (look("layout_template")) return;
            const ui::Rect all = editor->pictureIn(editor->view.rect);
            NT_EXPECT(all.height() > all.width() * 2.0f && !editor->rectOf({}).empty());
            NT_EXPECT_NEAR(editor->rectOf({}).center().x, all.center().x, 2.0f);
            editor->showTemplate(-1);
            h.key(Key::S, platform::kModifierControl);
            NT_EXPECT(!editor->modified() && files->read("Interface/Menu.ui").view().contains("\"heart\""));
            // A damaged one is not taken.
            LayoutFile next = editor->layout();
            next.root.children[0].set("width", "\"wide\"");
            editor->change(next, "Damage");
            return h.next(5);
        }
        case 10:
            NT_EXPECT(!editor->problem().empty());
            h.key(Key::Z, platform::kModifierControl);
            h.editor.showScene();
            return h.next(10);
        default:
            passed = true;
            h.finished = true;
            return;
        }
    });
    hands.context = &ntTestContext;
    if (!runHands(hands)) return test::skipTest("no GPU");
    NT_EXPECT(passed);
}

NT_TEST(Editor, Navigation) {
    TestFolder folder("NothonicsEditorNavigationTests");
    fill(folder);
    folder.write("Materials/Water.material", R"({"baseColor": [0.05, 0.2, 0.6], "roughness": 0.1})");
    folder.write("Levels/Yard.scene", R"({"entities": [
        {"name": "Sun", "rotation": [-50, 35, 0], "position": [-3, 5, 0], "components": {"Sun": {}}},
        {"name": "Ground", "position": [0, -0.5, 0], "components": {"Primitive": {"size": [24, 1, 24]}, "Collider": {"shape": "Box", "halfExtents": [12, 0.5, 12]}}},
        {"name": "Pond", "position": [-7, -0.45, 6], "components": {"Primitive": {"size": [6, 1, 6], "material": "@Materials/Water.material"}, "Collider": {"shape": "Box", "halfExtents": [3, 0.5, 3]}}},
        {"name": "Wall", "position": [2, 1, 0], "components": {"Primitive": {"size": [20, 2, 0.6]}, "Collider": {"shape": "Box", "halfExtents": [10, 1, 0.3]}}},
        {"name": "Roof", "position": [6, 1.5, -7], "components": {"Primitive": {"size": [6, 3, 6]}, "Collider": {"shape": "Box", "halfExtents": [3, 1.5, 3]}}},
        {"name": "Ball", "position": [0, 1, 8], "components": {"Primitive": {"shape": "Sphere", "size": [2, 2, 2], "material": "@Materials/Red.material"}, "Collider": {"shape": "Sphere", "radius": 1}, "RigidBody": {}}}]})");
    folder.write("Levels/Ground.navmesh", newNavigation());
    EditorDesc desc;
    desc.folder = folder.path;
    desc.scene = "Levels/First.scene";
    desc.remember = false;
    static bool passed;
    static TestFolder* files;
    passed = false;
    files = &folder;
    Hands hands(move(desc), [](Hands& h) {
        ::nt::test::Context& ntTestContext = *h.context;
        NavigationEditor* const editor = static_cast<NavigationEditor*>(h.editor.shownAsset());
        const auto look = [&](const char* name) {
            static String last;
            if (last == name) return false;
            last = name;
            h.take(name);
            return true;
        };
        const auto at = [&](Vec3 p) {
            Vec2 pixel{-1, -1};
            editor->view.project(p, pixel);
            return pixel;
        };
        const auto draw = [&](Vec3 from, Vec3 to) {
            h.move_(at(from));
            h.button(at(from), true);
            h.move_(at(to));
            h.button(at(to), false);
        };
        if (h.step > 1 && editor && editor->working()) return;
        switch (h.step) {
        case 0:
            NT_EXPECT(h.editor.openAsset("Levels/Ground.navmesh") && h.editor.shownAsset() != nullptr);
            return h.next(10);
        case 1: {
            NT_EXPECT(!editor->working() && editor->ground().polygons().empty());
            navigation::NavMeshSource next = editor->source();
            next.scene = "Levels/Yard.scene";
            editor->change(next, "Scene");
            return h.next(30);
        }
        case 2: {
            // Not on the ball, which moves; the roof is there, but nothing leads to it.
            const navigation::NavMesh& ground = editor->ground();
            NT_EXPECT(ground.nearest({0, 0, 8}, 0.3f).valid() && ground.nearest({6, 3, -7}, 0.3f).valid() && !ground.nearest({2, 0, 0}, 0.4f).valid() && editor->parts() == 2);
            NT_EXPECT(ground.cost(ground.nearest({-7, 0.05f, 6}).polygon) == 1.0f);
            editor->addArea("Water");
            navigation::NavMeshSource next = editor->source();
            next.areas[1].cost = 5.0f;
            editor->change(next, "Cost");
            editor->view.pitch = -0.9f;
            editor->view.distance = 34.0f;
            editor->view.focus = {0, 0, 0};
            return h.next(30);
        }
        case 3: {
            const navigation::NavMesh& ground = editor->ground();
            NT_EXPECT(ground.cost(ground.nearest({-7, 0.05f, 6}).polygon) == 5.0f && ground.cost(ground.nearest({5, 0, 6}).polygon) == 1.0f);
            // The way around the wall
            h.key(Key::T);
            NT_EXPECT(editor->tool == NavigationEditor::Tool::Way);
            draw({9, 0, 3}, {1, 0, -4});
            NT_EXPECT(editor->way().complete && editor->way().length() > 17.0f && editor->way().length() < 30.0f);
            return h.next(5);
        }
        case 4:
            if (look("navigation_way")) return;
            draw({9, 0, 3}, {6, 3, -7});
            NT_EXPECT(!editor->way().empty() && !editor->way().complete);
            // A ladder to the roof
            h.key(Key::L);
            draw({1, 0, -7}, {4, 3, -7});
            NT_EXPECT(editor->source().links.size() == 1 && editor->picked().kind == NavigationEditor::Kind::To);
            h.key(Key::Escape);
            return h.next(5);
        case 5:
            NT_EXPECT(editor->tool == NavigationEditor::Tool::Select && editor->parts() == 1 && editor->way().complete);
            // A zone that nobody can enter, across the gap beside the wall
            editor->addArea("Closed");
            {
                navigation::NavMeshSource next = editor->source();
                next.areas[2].blocked = true;
                editor->change(next, "Block");
            }
            editor->addZone({-10, 0.5f, 0});
            {
                navigation::NavMeshSource next = editor->source();
                next.zones[0].area = "Closed";
                next.zones[0].size = {6, 2, 2};
                editor->change(next, "Zone");
            }
            return h.next(30);
        case 6:
            NT_EXPECT(!editor->way().complete && editor->parts() == 2 && editor->bounds().max.y > 4.0f);
            if (look("navigation_zone")) return;
            // Moved away with its handle, the way is open again.
            h.editor.setMode(GizmoMode::Move);
            h.move_(at({-10, 0.5f, 0}));
            return h.next(3);
        case 7: {
            Vec3 along{-9.0f, 0.5f, 0};
            const f32 reach = Gizmo::kSize * 0.6f * editor->view.scale * editor->view.unitsPerPixel({-10, 0.5f, 0});
            along.x = -10.0f + reach;
            const Vec2 from = at(along), to = at({along.x + 12.0f, 0.5f, 0});
            h.move_(from);
            h.button(from, true);
            h.move_(to);
            h.button(to, false);
            NT_EXPECT_NEAR(editor->source().zones[0].center.x, 2.0f, 0.6f);
            return h.next(30);
        }
        case 8: {
            NT_EXPECT(editor->way().complete && editor->modified());
            editor->showParts = true;
            // Saved with the ground beside it, which a game can load
            h.key(Key::S, platform::kModifierControl);
            NT_EXPECT(!editor->modified());
            const auto load = [](StringView path, Array<u8>& out) { return platform::readFile(platform::pathJoin(files->path, path.removePrefix(1)).cStr(), out) == platform::FileError::None; };
            Array<u8> file;
            platform::readFile(platform::pathJoin(files->path, "Levels/Ground.navmesh").cStr(), file);
            navigation::NavMesh mesh;
            String error;
            NT_EXPECT(navigation::loadNavMesh(file.span(), load, mesh, &error) && error.empty());
            NT_EXPECT(mesh.polygons().size() == editor->ground().polygons().size() && mesh.links().size() == 1 && mesh.areas().size() == 3);
            // Names go along; what is removed is the usual ground.
            editor->renameArea(2, "Lava");
            NT_EXPECT(editor->source().zones[0].area == "Lava");
            editor->removeArea(2);
            NT_EXPECT(editor->source().zones[0].area.empty());
            h.key(Key::Z, platform::kModifierControl);
            h.key(Key::Z, platform::kModifierControl);
            NT_EXPECT(editor->source().zones[0].area == "Closed" && !editor->modified());
            return h.next(30);
        }
        case 9:
            NT_EXPECT(!editor->modified()); // the same ground again
            if (look("navigation_parts")) return;
            h.editor.showScene();
            return h.next(10);
        default:
            passed = true;
            h.finished = true;
            return;
        }
    });
    hands.context = &ntTestContext;
    if (!runHands(hands)) return test::skipTest("no GPU");
    NT_EXPECT(passed);
}
