#include "Stage.h"

#include <Nothonics/Editor/AssetEditor.h>
#include <Nothonics/Editor/ModelEditor.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/Time.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::editor;
using geometry::kNone;

namespace {

geometry::EditableModel cubeModel() {
    geometry::EditableModel model;
    model.mesh = geometry::makeCube();
    model.materials.emplace().name = "One";
    return model;
}

u32 faceTo(const geometry::EditableMesh& mesh, Vec3 way) {
    u32 best = 0;
    for (u32 f = 1; f < mesh.faceCount(); ++f) {
        if (dot(mesh.faceNormal(f), way) * 10.0f + dot(mesh.faceCenter(f), way) > dot(mesh.faceNormal(best), way) * 10.0f + dot(mesh.faceCenter(best), way)) best = f;
    }
    return best;
}

} // namespace

NT_TEST(ModelWork, Selection) {
    ModelWork work;
    work.reset(cubeModel());
    work.select(faceTo(work.mesh(), {0, 1, 0}));
    work.setElement(Element::Edge);
    NT_EXPECT(work.selection().edges.size() == 4 && work.selection().items.empty());
    work.setElement(Element::Vertex);
    NT_EXPECT_EQ(work.selection().items.size(), 4u);
    work.setElement(Element::Face);
    NT_REQUIRE(work.selection().items.size() == 1);
    NT_EXPECT_NEAR(work.mesh().faceNormal(work.selection().items[0]).y, 1.0f, 1e-5f);
    work.growSelection();
    NT_EXPECT_EQ(work.selection().items.size(), 5u);
    work.shrinkSelection();
    NT_EXPECT_EQ(work.selection().items.size(), 1u);
    work.invertSelection();
    NT_EXPECT_EQ(work.selection().items.size(), 5u);
    work.selectAll();
    NT_EXPECT_EQ(work.selection().items.size(), 6u);
    work.select(2, ModelWork::Pick::Toggle);
    work.select(3, ModelWork::Pick::Toggle);
    NT_EXPECT_EQ(work.selection().items.size(), 4u);
    work.select(3, ModelWork::Pick::Add);
    work.select(3, ModelWork::Pick::Add);
    NT_EXPECT_EQ(work.selection().items.size(), 5u);
    // None of this is a step to undo
    NT_EXPECT(!work.history().canUndo() && !work.history().modified());

    // A second part, and the way back to all of the first
    NT_EXPECT(work.run(ToolSettings::of(ModelTool::Shape)));
    NT_EXPECT(work.mesh().faceCount() == 12 && work.selection().items.size() == 6 && work.selection().items[0] == 6);
    work.select(1);
    work.selectConnected();
    NT_EXPECT_EQ(work.selection().items.size(), 6u);
    // The middle, with the face's normal as y
    work.select(faceTo(work.mesh(), {1, 0, 0}));
    const Transform turned = work.pivot(true);
    NT_EXPECT(length(turned.rotation.rotate({0, 1, 0}) - Vec3{1, 0, 0}) < 1e-3f && abs(turned.translation.x - 0.5f) < 1e-5f);
    // Loops and rings
    work.reset([] {
        geometry::EditableModel model;
        model.mesh = geometry::makeCube({1, 1, 1}, 3);
        return model;
    }());
    work.setElement(Element::Edge);
    const u32 h = work.mesh().faceHalfEdge(4);
    work.select(ModelEdge::of(work.mesh().origin(h), work.mesh().target(h)));
    work.selectLoop(true);
    NT_EXPECT_EQ(work.selection().edges.size(), 12u);
}

NT_TEST(ModelWork, Tools) {
    ModelWork work;
    work.reset(cubeModel());
    work.select(faceTo(work.mesh(), {0, 1, 0}));
    ToolSettings extrude = ToolSettings::of(ModelTool::Extrude);
    extrude.amount = 1.0f;
    NT_EXPECT(work.run(extrude) && work.mesh().isClosed() && abs(work.mesh().volume() - 2.0f) < 1e-4f);
    // The same once more, with other settings: still one step
    NT_REQUIRE(work.last() != nullptr);
    extrude.amount = 0.5f;
    NT_EXPECT(work.again(extrude) && abs(work.mesh().volume() - 1.5f) < 1e-4f && work.selection().items.size() == 1);
    work.undo();
    NT_EXPECT(work.mesh().faceCount() == 6 && !work.history().canUndo() && work.selection().items.size() == 1 && work.last() == nullptr);
    work.redo();
    NT_EXPECT(work.mesh().faceCount() == 10 && !work.again(extrude));

    NT_EXPECT(work.run(ToolSettings::of(ModelTool::Inset)));
    NT_EXPECT(work.mesh().faceCount() == 14 && work.mesh().isClosed());
    // Three cuts at once around the walls: loops of their own are selected
    work.reset(cubeModel());
    work.setElement(Element::Edge);
    work.select(ModelEdge::of(work.mesh().origin(0), work.mesh().target(0)));
    ToolSettings cut = ToolSettings::of(ModelTool::LoopCut);
    cut.count = 3;
    NT_EXPECT(work.run(cut) && work.mesh().vertexCount() == 20 && work.mesh().faceCount() == 18 && work.mesh().isClosed());
    NT_EXPECT_EQ(work.selection().edges.size(), 12u);
    for (u32 f = 0; f < work.mesh().faceCount(); ++f) {
        const f32 area = work.mesh().faceArea(f);
        NT_EXPECT(abs(area - 1.0f) < 1e-4f || abs(area - 0.25f) < 1e-4f);
    }
    NT_EXPECT(work.run(ToolSettings::of(ModelTool::Dissolve)) && work.mesh().faceCount() == 6 && work.mesh().vertexCount() == 8);
    NT_EXPECT(!work.run(ToolSettings::of(ModelTool::Bevel)) && !work.problem().empty());

    work.selectAll();
    NT_EXPECT(work.run(ToolSettings::of(ModelTool::Bevel)));
    NT_EXPECT(work.mesh().faceCount() == 26 && work.mesh().isClosed() && work.mesh().volume() < 1.0f && !work.selection().edges.empty());

    // Holes: made, filled, and pulled out
    work.reset(cubeModel());
    work.select(faceTo(work.mesh(), {0, 1, 0}));
    NT_EXPECT(work.run(ToolSettings::of(ModelTool::Delete)) && !work.mesh().isClosed());
    NT_EXPECT(work.run(ToolSettings::of(ModelTool::Fill)) && work.mesh().isClosed() && work.selection().items.size() == 1);
    work.undo();
    work.setElement(Element::Edge);
    work.selectAll();
    NT_EXPECT(work.run(extrude) && work.mesh().faceCount() == 9 && work.selection().edges.size() == 4);
    Array<u32> rim;
    work.selectedVertices(rim);
    for (const u32 v : rim) NT_EXPECT_NEAR(work.mesh().position(v).y, 1.0f, 1e-4f);
    NT_EXPECT(work.run(ToolSettings::of(ModelTool::Merge)) && work.selection().items.size() == 1 && work.mesh().isClosed()); // a roof

    // A drilled block, and parts that hang together no more
    work.reset(cubeModel());
    ToolSettings shape = ToolSettings::of(ModelTool::Shape);
    shape.shape = ModelShape::Cylinder;
    shape.size = {0.5f, 2.0f, 0.5f};
    shape.place = {0, -1.0f, 0};
    shape.segments = 32;
    NT_EXPECT(work.run(shape));
    ToolSettings combine = ToolSettings::of(ModelTool::Boolean);
    NT_EXPECT(work.run(combine) && work.mesh().isClosed() && abs(work.mesh().volume() - (1.0f - kPi * 0.0625f)) < 0.01f);
    combine.op = geometry::BooleanOp::Union;
    NT_EXPECT(work.again(combine) && work.mesh().volume() > 1.15f);
    combine.op = geometry::BooleanOp::Intersect;
    NT_EXPECT(work.again(combine) && work.mesh().volume() < 0.2f);
    work.selectAll();
    NT_EXPECT(!work.run(combine)); // there is only one part

    // Two faces across from each other become a tunnel.
    work.reset(cubeModel());
    work.select(faceTo(work.mesh(), {0, 1, 0}));
    ToolSettings inset = ToolSettings::of(ModelTool::Inset);
    work.run(inset);
    const u32 above = work.selection().items[0];
    work.select(faceTo(work.mesh(), {0, -1, 0}));
    work.run(inset);
    work.select(above, ModelWork::Pick::Add);
    NT_EXPECT(work.run(ToolSettings::of(ModelTool::Bridge)) && work.mesh().isClosed() && work.mesh().eulerCharacteristic() == 0);

    for (u32 s = 0; s < 8; ++s) {
        ToolSettings any = ToolSettings::of(ModelTool::Shape);
        any.shape = static_cast<ModelShape>(s);
        any.size = {2, 1, 3};
        any.place = {5, 1, 0};
        work.reset({});
        NT_EXPECT(work.run(any) && work.mesh().isManifold() && (work.mesh().isClosed() || any.shape == ModelShape::Plane));
        const Aabb box = work.mesh().bounds();
        NT_EXPECT_NEAR(box.min.y, 1.0f, 1e-3f);
        NT_EXPECT_NEAR(box.size().x, 2.0f, 0.02f);
        NT_EXPECT_NEAR(box.size().z, 3.0f, 0.03f);
        NT_EXPECT(any.shape == ModelShape::Plane || (abs(box.size().y - 1.0f) < 0.02f && work.mesh().volume() > 0.5f));
        NT_EXPECT(work.run(ToolSettings::of(ModelTool::Origin)) && abs(work.mesh().bounds().center().x) < 1e-3f && abs(work.mesh().bounds().min.y) < 1e-4f);
    }
}

NT_TEST(ModelWork, MovingAndUndo) {
    ModelWork work;
    work.reset(cubeModel());
    work.select(faceTo(work.mesh(), {0, 1, 0}));
    const auto top = [&] { return work.mesh().bounds().max.y; };
    work.beginMove();
    NT_EXPECT(!work.history().canUndo()); // nothing has moved
    for (u32 i = 1; i <= 5; ++i) work.moveBy({.pivot = work.pivot(false), .move = {0, static_cast<f32>(i) * 0.1f, 0}});
    work.endMove();
    NT_EXPECT_NEAR(top(), 1.0f, 1e-5f);
    work.undo();
    NT_EXPECT(abs(top() - 0.5f) < 1e-6f && !work.history().modified());
    work.redo();
    NT_EXPECT_NEAR(top(), 1.0f, 1e-5f);
    work.history().markSaved();
    work.beginMove();
    work.moveBy({.pivot = work.pivot(false), .scale = {0.5f, 1, 0.5f}});
    NT_EXPECT_NEAR(work.mesh().faceArea(work.selection().items[0]), 0.25f, 1e-4f);
    work.cancelMove();
    NT_EXPECT(!work.history().modified() && abs(work.mesh().faceArea(work.selection().items[0]) - 1.0f) < 1e-5f);

    // Sliders make one step while they are held.
    geometry::EditableModel look;
    look.materials = work.model().materials;
    for (u32 i = 0; i < 4; ++i) {
        look.materials[0].roughness = 0.1f * static_cast<f32>(i);
        work.setProperties(look, "Material", 7);
    }
    work.undo();
    NT_EXPECT(!work.history().modified());
    // A second material on one face, removed again
    look.materials.emplace().name = "Two";
    work.setProperties(look, "New material");
    ToolSettings give = ToolSettings::of(ModelTool::Material);
    give.material = 1;
    NT_EXPECT(work.run(give) && work.mesh().faceMaterial(work.selection().items[0]) == 1);
    work.select(kNone);
    work.selectMaterial(1);
    NT_EXPECT_EQ(work.selection().items.size(), 1u);
    work.removeMaterial(0);
    NT_EXPECT(work.model().materials.size() == 1 && work.model().materials[0].name == "Two" && work.mesh().faceMaterial(0) == 0);
}

NT_TEST(ModelWork, TextureCoordinates) {
    ModelWork work;
    work.reset(cubeModel());
    const auto range = [&](Vec2& low, Vec2& high) {
        low = Vec2{kMaxF32, kMaxF32}, high = -low;
        for (u32 h = 0; h < work.mesh().halfEdgeCount(); ++h) low = min(low, work.mesh().uv(h)), high = max(high, work.mesh().uv(h));
    };
    Vec2 low, high;
    NT_EXPECT(work.run(ToolSettings::of(ModelTool::Unwrap)));
    range(low, high);
    NT_EXPECT(low.x >= -1e-3f && low.y >= -1e-3f && high.x <= 1.001f && high.y <= 1.001f && high.x - low.x > 0.5f);
    // Only one face: the others keep theirs
    const Vec2 kept = work.mesh().uv(0);
    work.select(3);
    ToolSettings project = ToolSettings::of(ModelTool::Project);
    project.amount = 0.5f;
    NT_EXPECT(work.run(project) && work.mesh().uv(0).x == kept.x && work.mesh().uv(0).y == kept.y);
    Vec2 a = work.mesh().uv(work.mesh().faceHalfEdge(3)), b = work.mesh().uv(work.mesh().faceHalfEdge(3) + 2);
    NT_EXPECT(abs(abs(a.x - b.x) - 2.0f) < 1e-4f && abs(abs(a.y - b.y) - 2.0f) < 1e-4f); // two tiles per meter
    for (u32 kind = 0; kind < 6; ++kind) {
        project.projection = static_cast<UvProjection>(kind);
        NT_EXPECT(work.again(project));
    }
    Array<u32> corners;
    for (u32 i = 0; i < 4; ++i) corners.push(work.mesh().faceHalfEdge(0) + i);
    const Vec2 before = work.mesh().uv(corners[0]), next = work.mesh().uv(corners[1]);
    work.transformUvs(corners, before, {0.25f, 0}, kHalfPi, {2, 2}, "Move");
    NT_EXPECT(length(work.mesh().uv(corners[0]) - (before + Vec2{0.25f, 0})) < 1e-5f);
    NT_EXPECT_NEAR(length(work.mesh().uv(corners[1]) - work.mesh().uv(corners[0])), 2.0f * length(next - before), 1e-4f);
}

NT_TEST(ModelWork, UnderTheMouse) {
    ModelWork work;
    work.reset(cubeModel());
    u32 face = kNone;
    f32 distance = 0.0f;
    NT_EXPECT(work.raycast({{0.1f, 5, 0.2f}, {0, -1, 0}}, face, distance) && face == faceTo(work.mesh(), {0, 1, 0}) && abs(distance - 4.5f) < 1e-4f);
    NT_EXPECT(!work.raycast({{2, 5, 0}, {0, -1, 0}}, face, distance));
    NT_EXPECT(work.visible({0.5f, 0.5f, 0.5f}, {3, 3, 3}, false, {}) && !work.visible({-0.5f, -0.5f, -0.5f}, {3, 3, 3}, false, {}));
    NT_EXPECT(work.visible({0.5f, 0.5f, 0.5f}, {}, true, {0, -1, 0}) && !work.visible({0.2f, -0.5f, 0.2f}, {}, true, {0, -1, 0}));
}

NT_TEST(ModelEditor, FilesOnAStage) {
    TestFolder folder("NothonicsModelEditorTests");
    folder.write("Materials/Red.material", R"({"baseColor": [0.8, 0.05, 0.03]})");
    folder.write("Models/Box.model", newModel());
    folder.write("Models/Broken.model", "{\"points\": [1, 2]}");
    runtime::Engine engine;
    startEngine(engine, folder);
    Workspace work(engine, folder.path);
    {
        Stage stage;
        NT_REQUIRE(stage.start(nullptr, folder.path));
        String error;
        AssetEditor* const broken = makeAssetEditor("Models/Broken.model", work, stage);
        NT_REQUIRE(broken != nullptr);
        NT_EXPECT(!broken->open("Models/Broken.model", &error) && !error.empty());
        broken->dispose();
        NT_EXPECT(makeAssetEditor("Levels/First.scene", work, stage) == nullptr);

        AssetEditor* const box = makeAssetEditor("Models/Box.model", work, stage);
        NT_REQUIRE(box->open("Models/Box.model", &error));
        ModelWork& model = static_cast<ModelEditor*>(box)->work;
        NT_EXPECT(model.mesh().faceCount() == 6 && abs(model.mesh().bounds().min.y) < 1e-6f && !box->modified());
        box->show();
        stage.update(0.1);
        box->update(0.1);
        NT_EXPECT(model.run(ToolSettings::of(ModelTool::Shape)) && box->modified());
        // Not what someone else writes while there are changes here
        folder.write("Models/Box.model", newModel());
        box->readAgain();
        NT_EXPECT_EQ(model.mesh().faceCount(), 12u);
        NT_EXPECT(box->save(&error) && !box->modified());
        geometry::EditableModel back;
        const String text = folder.read("Models/Box.model");
        NT_EXPECT(geometry::readEditableModel({reinterpret_cast<const u8*>(text.cStr()), text.size()}, back) && back.mesh.faceCount() == 12);
        folder.write("Models/Box.model", newModel());
        box->readAgain();
        NT_EXPECT(model.mesh().faceCount() == 6 && !box->modified());
        box->hide();
        stage.clear();
        stage.update(0.1);
        box->dispose();
    }
    // In a scene, like any other model
    const NodeId node = work.place("Models/Box.model", {});
    NT_REQUIRE(node != kNoNode);
    for (u32 i = 0; i < 200 && work.view.boundsOf(node).isEmpty(); ++i) work.update(), engine.update(0.01), platform::sleepSeconds(0.002);
    NT_EXPECT_NEAR(work.view.boundsOf(node).max.y, 1.0f, 1e-3f);
}
