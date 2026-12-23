#include "Stage.h"

#include <Nothonics/Editor/Editor.h>
#include <Nothonics/Editor/ModelEditor.h>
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
