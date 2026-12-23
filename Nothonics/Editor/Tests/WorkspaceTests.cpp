#include "Stage.h"

#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::editor;

namespace {
struct Desk {
    TestFolder folder{"NothonicsWorkspaceTests"};
    runtime::Engine engine;
    UniquePtr<Workspace> work;

    Desk() {
        folder.writeCrate("Models/Crate.glb");
        folder.write("Materials/Red.material", R"({"baseColor": [1, 0, 0]})");
        folder.write("Materials/Zinc.material", R"({"metallic": 1})");
        folder.write("Lamp.prefab", R"({"entities": [{"name": "Lamp", "components": {"Primitive": {"shape": "Cone"}, "Light": {}}, "children": [{"name": "Bulb", "position": [0, 1, 0], "components": {"Primitive": {}}}]}]})");
        startEngine(engine, folder);
        work = makeUnique<Workspace>(engine, folder.path);
    }
    ~Desk() { work.reset(); }
    void update() {
        work->update();
        engine.update(1.0 / 60.0);
    }
    const Node& node(NodeId id) { return *work->document.find(id); }
};
} // namespace

NT_TEST(Workspace, Files) {
    Desk desk;
    AssetFiles& files = desk.work->files;
    NT_EXPECT(files.has("Models/Crate.glb") && !files.has("Models") && !files.has("Crate.glb"));
    Array<StringView> found;
    files.find(endingsOf("nt::runtime::RenderMaterial"), "", found);
    NT_REQUIRE(found.size() == 2);
    NT_EXPECT(found[0] == "Materials/Red.material" && found[1] == "Materials/Zinc.material");
    found.clear();
    files.find("", "cr", found);
    NT_EXPECT_EQ(found.size(), 1u);
    // Every type that a component can have as an asset is known: then the inspector shows the right files
    struct Visitor final : runtime::FieldVisitor {
        void field(const runtime::FieldRef& f) override {
            if (f.kind != runtime::FieldRef::Kind::Asset) return;
            ++assets;
            if (endingsOf(f.asset).empty()) NT_LOG_ERROR("EditorTests", "unknown: %.*s", static_cast<int>(f.asset.size()), f.asset.data()), ++unknown;
        }
        bool enter(const char*) override { return true; }
        u32 assets = 0, unknown = 0;
    } visitor;
    for (const auto& type : desk.work->types().all()) ComponentValue(*type, "{}", desk.work->document, nullptr).visit(visitor, false);
    NT_EXPECT(visitor.assets >= 10 && visitor.unknown == 0);
}

NT_TEST(Workspace, ScenesAreSavedAndOpened) {
    Desk desk;
    Workspace& work = *desk.work;
    work.newScene();
    desk.update();
    NT_EXPECT(work.document.count() == 3 && !work.document.modified() && work.path().empty());
    for (const NodeId node : work.document.children()) NT_EXPECT(work.view.problems(node).empty());
    const NodeId lamp = work.place("Lamp.prefab", Transform::fromTranslation({3, 0, 0}));
    NT_EXPECT(work.primary() == lamp && work.document.modified());
    String error;
    NT_REQUIRE(work.save("Levels/One.scene", &error));
    NT_EXPECT(!work.document.modified() && work.path() == "Levels/One.scene" && work.files.has("Levels/One.scene"));
    const String saved = desk.folder.read("Levels/One.scene");
    work.newScene();
    desk.update();
    NT_REQUIRE(work.open("Levels/One.scene", &error));
    desk.update();
    NT_EXPECT_EQ(work.document.count(), 4u);
    NT_EXPECT(work.save("Levels/Two.scene") && desk.folder.read("Levels/Two.scene") == saved);
    // Damaged ones change nothing
    desk.folder.write("Bad.scene", "{\"entities\": [");
    NT_EXPECT(!work.open("Bad.scene", &error) && !error.empty() && work.document.count() == 4 && work.path() == "Levels/Two.scene");
    NT_EXPECT(!work.open("None.scene", &error));
}

NT_TEST(Workspace, FilesBecomeThings) {
    Desk desk;
    Workspace& work = *desk.work;
    const NodeId crate = work.place("Models/Crate.glb", Transform::fromTranslation({1, 0, 0}));
    NT_REQUIRE(crate != kNoNode);
    NT_EXPECT(desk.node(crate).name == "Crate" && desk.node(crate).component("Model")->json == "{\"model\":\"@Models/Crate.glb\"}");
    NT_EXPECT(work.place("Readme.txt", {}) == kNoNode);
    NT_EXPECT(work.attach("Materials/Red.material", crate));
    NT_EXPECT(desk.node(crate).component("Model")->json == "{\"model\":\"@Models/Crate.glb\",\"materials\":[\"@Materials/Red.material\"]}");
    const NodeId box = work.create("Box", R"({"Primitive": {"size": [1, 2, 3]}})", {});
    NT_EXPECT(work.attach("Materials/Red.material", box));
    NT_EXPECT(work.attach("Materials/Zinc.material", box));
    NT_EXPECT(desk.node(box).component("Primitive")->json == "{\"size\":[1,2,3],\"material\":\"@Materials/Zinc.material\"}");
    desk.update();
    NT_REQUIRE(desk.engine.assets().finishLoading());
    desk.update();
    NT_EXPECT(work.addFittingCollider(box));
    desk.update();
    const auto* collider = desk.engine.world().get<runtime::Collider>(work.view.entityOf(box));
    NT_REQUIRE(collider != nullptr);
    NT_EXPECT(collider->shape.type == physics::Shape::Type::Box && collider->shape.box.halfExtents.y == 1.0f && collider->shape.box.halfExtents.z == 1.5f);
    NT_EXPECT(work.addFittingCollider(crate) && work.files.has("Models/Crate.collider"));
    NT_EXPECT(desk.node(crate).component("ColliderAsset") != nullptr);
    const NodeId empty = work.create("Empty", "{}", {});
    NT_EXPECT(!work.addFittingCollider(empty) && !work.attach("Materials/Red.material", empty));
}

NT_TEST(Workspace, CopiesAndGroups) {
    Desk desk;
    Workspace& work = *desk.work;
    const NodeId a = work.create("A", R"({"Primitive": {}})", Transform::fromTranslation({2, 0, 0}));
    const NodeId b = work.create("B", "{}", Transform::fromTranslation({4, 0, 0}));
    const NodeId below = work.create("Below", "{}", Transform::fromTranslation({0, 1, 0}), b);
    const NodeId both[] = {a, b, below};
    work.select(both);
    NT_EXPECT_NEAR(work.pivot(false).translation.x, 10.0f / 3.0f, 1e-5f);
    work.duplicate();
    NT_EXPECT_EQ(work.document.count(), 6u);
    NT_EXPECT_EQ(work.selection().size(), 2u);
    NT_EXPECT(desk.node(work.document.children()[1]).name == "A 2" && work.document.children()[0] == a && work.document.children()[2] == b);
    work.document.undo();
    work.update();
    NT_EXPECT(work.document.count() == 3 && work.selection().empty());

    work.select(both);
    work.group();
    const NodeId group = work.primary();
    NT_EXPECT(work.selection().size() == 1 && work.document.children(group).size() == 2 && work.document.children().size() == 1);
    NT_EXPECT_NEAR(work.document.worldPlace(below).translation.x, 4.0f, 1e-5f);
    NT_EXPECT_NEAR(work.document.worldPlace(below).translation.y, 1.0f, 1e-5f);
    String text;
    work.copy(text);
    work.removeSelection();
    NT_EXPECT_EQ(work.document.count(), 0u);
    NT_EXPECT(work.paste(text) && work.document.count() == 4 && !work.paste("Hello"));
    // One undo for each of them
    work.document.undo();
    work.document.undo();
    work.document.undo();
    NT_EXPECT(work.document.count() == 3 && work.document.children().size() == 2);
    // Moving in the world below something that is turned
    Transform turned = Transform::fromTranslation({1, 1, 1});
    turned.rotation = Quat::fromAxisAngle({0, 1, 0}, 1.0f);
    work.setWorldPlace(b, turned);
    work.setWorldPlace(below, Transform::fromTranslation({9, 8, 7}));
    work.document.commit("Move");
    NT_EXPECT_NEAR(distance(work.document.worldPlace(below).translation, Vec3{9, 8, 7}), 0.0f, 1e-5f);
}

NT_TEST(Workspace, Prefabs) {
    Desk desk;
    Workspace& work = *desk.work;
    const NodeId tower = work.create("Tower", R"({"Primitive": {"size": [2, 8, 2]}})", Transform::fromTranslation({5, 4, 0}));
    const NodeId flag = work.create("Flag", R"({"Light": {"intensity": 7}})", Transform::fromTranslation({0, 5, 0}), tower);
    NT_UNUSED(flag);
    desk.update();
    NT_REQUIRE(work.makePrefab(tower, "Prefabs/Tower.prefab"));
    desk.update();
    NT_EXPECT(work.document.count() == 1 && desk.node(tower).prefab == "Prefabs/Tower.prefab" && work.files.has("Prefabs/Tower.prefab"));
    const auto light = [&] {
        const Span<const Entity> children = ecs::childrenOf(desk.engine.world(), work.view.entityOf(tower));
        return children.size() == 1 ? desk.engine.world().get<runtime::LightSource>(children[0]) : nullptr;
    };
    NT_REQUIRE(light() != nullptr);
    NT_EXPECT_NEAR(light()->light.intensity, 7.0f, 0.0f);
    NT_EXPECT_NEAR(work.document.worldPlace(tower).translation.x, 5.0f, 0.0f);
    // A change, back to what the prefab has, and one of its components taken away
    const NodeId nodes[] = {tower};
    work.setComponent(nodes, "Primitive", R"({"shape":"Cylinder"})", "Change");
    desk.update();
    const auto* primitive = desk.engine.world().get<runtime::Primitive>(work.view.entityOf(tower));
    NT_EXPECT(primitive->shape == runtime::PrimitiveShape::Cylinder && primitive->size.y == 8.0f);
    work.setComponent(nodes, "Primitive", "{}", "Back");
    NT_EXPECT(desk.node(tower).components.empty());
    work.removeComponent(nodes, "Primitive");
    desk.update();
    NT_EXPECT(!desk.engine.world().has<runtime::Primitive>(work.view.entityOf(tower)));
    work.document.undo();
    desk.update();
    NT_REQUIRE(work.unpackPrefab(tower));
    desk.update();
    NT_EXPECT(work.document.count() == 2 && desk.node(tower).prefab.empty() && desk.node(tower).component("Primitive")->json == "{\"size\":[2,8,2]}");
    NT_EXPECT(light() != nullptr);
    while (work.document.canUndo()) work.document.undo();
    NT_EXPECT_EQ(work.document.count(), 0u);
}
