#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Editor/SceneView.h>
#include <Nothonics/Geometry/EditableMesh.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::editor;

namespace {

struct Chase { // (component types need names of their own in a program)
    Entity target;
    f32 distance = 2.0f;
};
void describeChase(runtime::Fields& f, Chase& c) {
    f("target", c.target);
    f("distance", c.distance);
}

// An engine that shows a document, without a GPU
struct Stage {
    String folder;
    runtime::Engine engine;
    Document document;
    UniquePtr<SceneView> view;

    explicit Stage(const char* name) {
        String base;
        platform::knownFolderPath(platform::KnownFolder::Temp, base);
        folder = platform::pathJoin(base, name);
        platform::createDirectory(folder.cStr(), false);
        engine.components().add<Chase>("Follow", &describeChase);
        runtime::EngineDesc desc;
        desc.editing = true;
        desc.audio.device = false;
        if (!engine.initialize(nullptr, desc) || !engine.assets().mountDirectory(folder)) NT_LOG_ERROR("EditorTests", "could not start");
        view = makeUnique<SceneView>(engine, document, folder);
    }
    ~Stage() { view.reset(); }
    void file(StringView name, StringView text) { platform::writeFile(platform::pathJoin(folder, name).cStr(), text.data(), text.size()); }
    void update() {
        view->update();
        engine.update(1.0 / 60.0);
    }
    template <typename T>
    const T* get(NodeId node) {
        return engine.world().get<T>(view->entityOf(node));
    }
    Vec3 position(NodeId node) { return get<ecs::WorldTransform>(node)->matrix.translation(); }
    u32 entities() {
        u32 count = 0;
        engine.world().query(ecs::QueryDesc().read<ecs::LocalTransform>()).each<const ecs::LocalTransform>([&](Entity, const ecs::LocalTransform&) { ++count; });
        return count;
    }
};

Ray down(f32 x, f32 z) { return {{x, 50, z}, {0, -1, 0}}; }

} // namespace

NT_TEST(SceneView, FollowsTheDocument) {
    Stage stage("NothonicsSceneViewTests");
    Document& scene = stage.document;
    NT_REQUIRE(scene.read(R"({"entities": [
        {"name": "Cat", "components": {"Follow": {"target": "tail", "distance": 5}, "Unknown": {"a": 1}}},
        {"name": "Dog", "position": [10, 0, 0], "children": [
            {"id": "tail", "name": "Tail", "position": [0, 2, 0], "components": {"Primitive": {"shape": "Sphere"}, "RigidBody": {}, "Collider": {}}}]}]})", stage.engine.components()));
    stage.update();
    const NodeId cat = scene.children()[0], dog = scene.children()[1], tail = scene.children(dog)[0];
    NT_REQUIRE(!stage.view->entityOf(cat).isNull() && !stage.view->entityOf(tail).isNull());
    NT_EXPECT_EQ(stage.entities(), 3u);
    NT_REQUIRE(stage.get<Chase>(cat));
    NT_EXPECT(stage.get<Chase>(cat)->target == stage.view->entityOf(tail));
    NT_EXPECT_EQ(stage.view->problems(cat).size(), 1u);
    NT_EXPECT_NEAR(distance(stage.position(tail), Vec3{10, 2, 0}), 0.0f, 1e-5f);
    // Nothing falls while it is edited
    for (u32 i = 0; i < 30; ++i) stage.update();
    NT_EXPECT_NEAR(stage.position(tail).y, 2.0f, 1e-5f);
    NT_EXPECT_EQ(stage.view->nodeOf(stage.view->entityOf(tail)), tail);

    // Changes, and back
    scene.edit(dog).place.translation = {0, 0, 7};
    scene.edit(tail).setComponent("Primitive", R"({"size":[3,3,3]})");
    scene.edit(cat).removeComponent("Unknown");
    scene.commit("Changes");
    stage.update();
    NT_EXPECT_NEAR(distance(stage.position(tail), Vec3{0, 2, 7}), 0.0f, 1e-5f);
    NT_EXPECT(stage.get<runtime::Primitive>(tail)->shape == runtime::PrimitiveShape::Box && stage.get<runtime::Primitive>(tail)->size.x == 3.0f);
    NT_EXPECT(stage.view->problems(cat).empty());
    NT_REQUIRE(scene.move(tail, kNoNode, 0));
    scene.commit("Move");
    stage.update();
    NT_EXPECT(ecs::parentOf(stage.engine.world(), stage.view->entityOf(tail)).isNull());
    NT_EXPECT_NEAR(distance(stage.position(tail), Vec3{0, 2, 7}), 0.0f, 1e-5f);
    scene.undo();
    scene.undo();
    stage.update();
    NT_EXPECT_NEAR(distance(stage.position(tail), Vec3{10, 2, 0}), 0.0f, 1e-5f);
    NT_EXPECT(stage.get<runtime::Primitive>(tail)->shape == runtime::PrimitiveShape::Sphere);

    // Gone and there again: others find it
    scene.remove(dog);
    scene.commit("Remove");
    stage.update();
    NT_EXPECT_EQ(stage.entities(), 1u);
    NT_EXPECT(stage.view->entityOf(tail).isNull() && stage.get<Chase>(cat)->target.isNull());
    scene.undo();
    stage.update();
    NT_EXPECT_EQ(stage.entities(), 3u);
    NT_EXPECT(stage.get<Chase>(cat)->target == stage.view->entityOf(tail) && !stage.view->entityOf(tail).isNull());
    // Hidden with what is below it
    scene.edit(dog).hidden = true;
    scene.commit("Hide");
    stage.update();
    NT_EXPECT_EQ(stage.entities(), 1u);
    scene.undo();
    stage.update();
    NT_EXPECT_EQ(stage.entities(), 3u);
    NT_EXPECT(stage.get<Chase>(cat)->target == stage.view->entityOf(tail));
}

NT_TEST(SceneView, Prefabs) {
    Stage stage("NothonicsSceneViewTests");
    stage.file("Lamp.prefab", R"({"entities": [{"name": "Lamp", "position": [0, 1, 0], "components": {"Primitive": {"shape": "Cone", "size": [2, 1, 1]}, "Light": {}}, "children": [
        {"name": "Bulb", "position": [0, 3, 0], "components": {"Primitive": {"shape": "Sphere"}}}]}]})");
    Document& scene = stage.document;
    NT_REQUIRE(scene.read(R"({"entities": [
        {"id": 1, "name": "First", "prefab": "@Lamp.prefab", "components": {"Primitive": {"shape": "Box"}}, "remove": ["Light"], "changes": {"Bulb": {"position": [0, 5, 0]}}},
        {"name": "Second", "prefab": "@Lamp.prefab", "position": [9, 0, 0]},
        {"name": "Cat", "components": {"Follow": {"target": "1/Bulb"}}},
        {"name": "Lost", "prefab": "@Missing.prefab"}]})", stage.engine.components()));
    stage.update();
    const NodeId first = scene.children()[0], second = scene.children()[1], cat = scene.children()[2], lost = scene.children()[3];
    ecs::World& world = stage.engine.world();
    NT_REQUIRE(stage.get<runtime::Primitive>(first) && stage.get<runtime::Primitive>(second));
    NT_EXPECT(stage.get<runtime::Primitive>(first)->shape == runtime::PrimitiveShape::Box && stage.get<runtime::Primitive>(first)->size.x == 2.0f);
    NT_EXPECT(!stage.get<runtime::LightSource>(first) && stage.get<runtime::LightSource>(second));
    NT_EXPECT_NEAR(scene.find(first)->place.translation.y, 1.0f, 0.0f);
    NT_EXPECT_NEAR(distance(stage.position(second), Vec3{9, 0, 0}), 0.0f, 1e-5f);
    const auto bulbs = [&](NodeId node) { return ecs::childrenOf(world, stage.view->entityOf(node)); };
    NT_REQUIRE(bulbs(first).size() == 1 && bulbs(second).size() == 1);
    NT_EXPECT_NEAR(world.get<ecs::WorldTransform>(bulbs(first)[0])->matrix.translation().y, 6.0f, 1e-5f);
    NT_EXPECT(stage.get<Chase>(cat)->target == bulbs(first)[0]);
    NT_EXPECT_EQ(stage.view->nodeOf(bulbs(first)[0]), first);
    NT_EXPECT(!stage.view->problems(lost).empty() && !stage.view->entityOf(lost).isNull());
    NT_EXPECT(!scene.modified() && !scene.canUndo());
    NT_EXPECT(stage.view->usualComponent(first, "Primitive").view().contains("Cone"));
    // What the reference is stays, also when the component is written again
    {
        const runtime::ComponentTypes::Type* type = stage.engine.components().find("Follow");
        ComponentValue value(*type, scene.find(cat)->component("Follow")->json, scene, nullptr);
        value.as<Chase>().distance = 7;
        NT_EXPECT(value.text().view().contains("\"1/Bulb\""));
    }

    // Changes above it, and back to how the prefab has it
    scene.edit(first).removeComponent("Primitive");
    scene.commit("As in the prefab");
    stage.update();
    NT_EXPECT(stage.get<runtime::Primitive>(first)->shape == runtime::PrimitiveShape::Cone);
    NT_EXPECT(stage.get<Chase>(cat)->target == bulbs(first)[0]);

    // Its file changes
    stage.file("Lamp.prefab", R"({"entities": [{"name": "Lamp", "position": [0, 2, 0], "components": {"Primitive": {"shape": "Torus"}}}]})");
    stage.view->prefabChanged("Lamp.prefab");
    stage.update();
    NT_EXPECT(stage.get<runtime::Primitive>(second)->shape == runtime::PrimitiveShape::Torus);
    NT_EXPECT(bulbs(second).empty() && stage.get<Chase>(cat)->target.isNull());
    NT_EXPECT_NEAR(stage.position(first).y, 2.0f, 1e-5f);
    NT_EXPECT_NEAR(stage.position(second).y, 0.0f, 1e-5f);
}

NT_TEST(SceneView, Picking) {
    Stage stage("NothonicsSceneViewTests");
    geometry::ModelData crate;
    crate.meshes.push(geometry::makeCube(Vec3{2.0f}).toMesh());
    geometry::NodeInfo& node = crate.nodes.emplace();
    node.mesh = 0;
    node.local = Mat4::translation({0, 4, 0});
    crate.roots.push(0);
    Array<u8> model;
    geometry::encodeModel(crate, model);
    platform::writeFile(platform::pathJoin(stage.folder, "Crate.glb").cStr(), model.data(), model.size());
    Document& scene = stage.document;
    NT_REQUIRE(scene.read(R"({"entities": [
        {"name": "Ground", "components": {"Primitive": {"shape": "Plane", "size": [100, 1, 100]}}},
        {"name": "Ball", "position": [5, 1, 0], "scale": [2, 1, 1], "components": {"Primitive": {"shape": "Sphere", "size": [2, 2, 2]}}},
        {"name": "Crate", "position": [-5, 0, 0], "rotation": [0, 45, 0], "components": {"Model": {"model": "@Crate.glb"}}}]})", stage.engine.components()));
    stage.update();
    const NodeId ground = scene.children()[0], ball = scene.children()[1], box = scene.children()[2];
    Hit hit;
    NT_REQUIRE(stage.view->pick(down(5, 0), hit));
    NT_EXPECT_EQ(hit.node, ball);
    NT_EXPECT_NEAR(hit.position.y, 2.0f, 0.01f);
    NT_EXPECT_NEAR(hit.distance, 48.0f, 0.01f);
    NT_EXPECT_NEAR(hit.normal.y, 1.0f, 0.02f);
    NT_REQUIRE(stage.view->pick(down(6.9f, 0), hit)); // wider by its scale
    NT_EXPECT_EQ(hit.node, ball);
    NT_REQUIRE(stage.view->pick(down(5, 1.5f), hit));
    NT_EXPECT_EQ(hit.node, ground);
    NT_EXPECT(!stage.view->pick(down(70, 0), hit));
    // Models arrive later
    stage.view->boundsOf(box);
    NT_REQUIRE(stage.engine.assets().finishLoading());
    stage.update();
    stage.view->boundsOf(box);
    NT_REQUIRE(stage.engine.assets().finishLoading());
    NT_REQUIRE(stage.view->pick(down(-5, 1.3f), hit)); // its corner
    NT_EXPECT_EQ(hit.node, box);
    NT_EXPECT_NEAR(hit.position.y, 5.0f, 1e-3f);
    const Aabb bounds = stage.view->boundsOf(box);
    NT_EXPECT_NEAR(bounds.min.y, 3.0f, 1e-3f);
    NT_EXPECT_NEAR(bounds.max.x, -5.0f + 1.41421f, 1e-3f);
    // Not the locked ones, nor those that are left out
    const NodeId without[] = {box};
    NT_REQUIRE(stage.view->pick(down(-5, 0), hit, without));
    NT_EXPECT_EQ(hit.node, ground);
    scene.edit(ball).locked = true;
    scene.commit("Lock");
    stage.update();
    NT_REQUIRE(stage.view->pick(down(5, 0), hit));
    NT_EXPECT_EQ(hit.node, ground);
}

// Any mixture of changes, undone and done again: the entities are those that a fresh view would have.
NT_TEST(SceneView, RandomChanges) {
    Stage stage("NothonicsSceneViewTests");
    stage.file("Pair.prefab", R"({"entities": [{"name": "Pair", "components": {"Primitive": {}}, "children": [{"name": "Other", "position": [1, 0, 0]}]}]})");
    Document& scene = stage.document;
    Pcg32 random(7);
    Array<NodeId> nodes;
    for (u32 step = 0; step < 400; ++step) {
        nodes.clear();
        scene.all(nodes);
        const auto any = [&] { return nodes.empty() ? kNoNode : nodes[random.nextBelow(nodes.size())]; };
        const NodeId node = any();
        switch (random.nextBelow(9)) {
        case 0:
        case 1: scene.create("Node", any(), Transform::fromTranslation({static_cast<f32>(random.nextInt(-5, 5)), 0, 0})); break;
        case 2: {
            const NodeId made = scene.create("Pair", any());
            scene.edit(made).prefab = "Pair.prefab";
            break;
        }
        case 3: if (node && random.nextBelow(3) == 0) scene.remove(node); break;
        case 4: if (node) scene.move(node, any(), 0, random.nextBelow(2) == 0); break;
        case 5: if (node) scene.edit(node).setComponent("Follow", String::format("{\"target\":\"%s\"}", scene.referenceOf(any() ? any() : node).cStr())); break;
        case 6: if (node) scene.edit(node).removeComponent("Follow"); break;
        case 7: if (node) scene.edit(node).hidden = !scene.find(node)->hidden; break;
        default:
            for (u32 i = random.nextBelow(5); i > 0; --i) scene.undo();
            for (u32 i = random.nextBelow(3); i > 0; --i) scene.redo();
            break;
        }
        scene.commit("Step");
        stage.view->update();
        if (step % 10 != 0) continue;
        nodes.clear();
        scene.all(nodes);
        u32 shown = 0;
        for (const NodeId id : nodes) {
            bool visible = true;
            for (NodeId above = id; above != kNoNode; above = scene.find(above)->parent) visible = visible && !scene.find(above)->hidden;
            const Entity entity = stage.view->entityOf(id);
            NT_REQUIRE(entity.isNull() == !visible);
            if (!visible) continue;
            shown += scene.find(id)->prefab.empty() ? 1 : 2;
            NT_REQUIRE(stage.engine.world().alive(entity));
            NT_EXPECT(ecs::parentOf(stage.engine.world(), entity) == stage.view->entityOf(scene.find(id)->parent));
            const NodeComponent* follow = scene.find(id)->component("Follow");
            NT_REQUIRE((follow != nullptr) == (stage.get<Chase>(id) != nullptr));
            if (!follow) continue;
            JsonDocument json;
            NT_REQUIRE(json.parse(follow->json));
            NT_EXPECT(stage.get<Chase>(id)->target == stage.view->entityOf(scene.byReference(json.root()["target"].asString())));
        }
        NT_EXPECT_EQ(stage.entities(), shown);
    }
}
