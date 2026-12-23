#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/VersionedFile.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Navigation/NavMeshFile.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::navigation;

namespace {

Span<const u8> bytesOf(StringView text) { return {reinterpret_cast<const u8*>(text.data()), text.size()}; }

// Two crates side by side, the second one with a material of its own, and one a little away.
geometry::ModelData crates() {
    geometry::ModelData model;
    model.meshes.push(geometry::makeCube(Vec3{2.0f}).toMesh());
    model.meshes.push(geometry::makeCube(Vec3{2.0f}).toMesh());
    const char* const names[] = {"Wood", "Water"};
    for (const char* name : names) model.materials.emplace().name = name;
    for (u32 m = 0; m < 2; ++m) {
        model.meshes[m].submeshes.clear();
        geometry::Submesh& part = model.meshes[m].submeshes.emplace();
        part.indexCount = model.meshes[m].indices.size();
        part.material = m;
    }
    const f32 places[] = {0.0f, 2.0f, 6.0f};
    for (u32 i = 0; i < 3; ++i) {
        geometry::NodeInfo& node = model.nodes.emplace();
        node.name = String::format("Crate%u", i);
        node.mesh = i == 1 ? 1 : 0;
        node.local = Mat4::translation({places[i], 0, 0});
        model.roots.push(static_cast<i32>(i));
    }
    return model;
}

} // namespace

NT_TEST(NavMesh, NeighborsAndNearestPoints) {
    // A square, a triangle at its right side, and one that touches nothing.
    Array<Vec3> positions;
    positions.pushAll(Vec3{0, 0, 0}, Vec3{0, 0, 2}, Vec3{2, 0, 2}, Vec3{2, 0, 0}, Vec3{4, 0, 1}, Vec3{9, 3, 0}, Vec3{9, 3, 1}, Vec3{10, 3, 0});
    Array<u32> corners;
    corners.pushAll(0u, 1u, 2u, 3u, 3u, 2u, 4u, 5u, 6u, 7u);
    const u16 counts[] = {4, 3, 3};
    NavMesh mesh;
    NT_REQUIRE(mesh.build(move(positions), move(corners), counts));
    NT_EXPECT(mesh.neighbors()[2] == 1 && mesh.neighbors()[4] == 0 && mesh.neighbors()[0] == NavMesh::kNone && mesh.neighbors()[7] == NavMesh::kNone);
    const NavPoint on = mesh.nearest({1, 0.1f, 1}), beside = mesh.nearest({-1, 0, 1}), far = mesh.nearest({-5, 0, 1}), right = mesh.nearest({3, 0.5f, 1});
    NT_EXPECT(on.polygon == 0 && length(on.position - Vec3{1, 0, 1}) < 1e-5f && beside.polygon == 0 && length(beside.position - Vec3{0, 0, 1}) < 1e-5f);
    NT_EXPECT(!far.valid() && mesh.nearest({-5, 0, 1}, 10.0f).polygon == 0 && right.polygon == 1 && length(right.position - Vec3{3, 0, 1}) < 1e-5f);
    NT_EXPECT(length(mesh.center(0) - Vec3{1, 0, 1}) < 1e-6f && mesh.cost(0) == 1.0f && !NavMesh().nearest({}).valid());

    Array<Vec3> few;
    few.pushAll(Vec3{0, 0, 0}, Vec3{0, 0, 2}, Vec3{2, 0, 2});
    Array<u32> wrong;
    wrong.pushAll(0u, 1u, 3u);
    const u16 one[] = {3};
    NT_EXPECT(!mesh.build(move(few), move(wrong), one));
}

NT_TEST(NavMesh, Files) {
    Array<u8> model;
    geometry::encodeModel(crates(), model);
    const auto load = [&](StringView path, Array<u8>& out) {
        out = model;
        return path == "@Crates.glb";
    };
    NavMesh mesh, same;
    String error;
    const char* const text = R"({"model": "@Crates.glb", "areas": [{"name": "Ground"}, {"name": "Water", "cost": 4}],
        "links": [{"from": [2.5, 1, 0], "to": [5.5, 1, 0], "twoWay": false, "area": "Water"}]})";
    if (!NT_EXPECT(loadNavMesh(bytesOf(text), load, mesh, &error))) NT_LOG_ERROR("NavigationTests", "%s", error.cStr());
    Array<u8> file;
    encodeNavMesh(mesh, file);
    NT_REQUIRE(loadNavMesh(file.span(), load, same, &error));
    const NavMesh* const both[] = {&mesh, &same};
    for (const NavMesh* m : both) {
        // Only the tops, two triangles each; the first two crates are connected.
        NT_EXPECT(m->polygons().size() == 6 && m->positions().size() >= 10 && m->links().size() == 1 && !m->links()[0].twoWay && m->links()[0].area == 1);
        const NavPoint wood = m->nearest({0.2f, 1, 0.5f}), water = m->nearest({2.2f, 1, 0.5f}), away = m->nearest({6.2f, 1, 0.5f});
        NT_REQUIRE(wood.valid() && water.valid() && away.valid());
        NT_EXPECT(m->cost(wood.polygon) == 1.0f && m->cost(water.polygon) == 4.0f && m->areas()[1].name == "Water");
        u32 open = 0;
        for (const u32 n : m->neighbors()) open += n == NavMesh::kNone;
        NT_EXPECT(open == 18 - 2 * 4); // each top's diagonal, and the edge between the first two
        NT_EXPECT(m->links()[0].fromPolygon != NavMesh::kNone && m->links()[0].toPolygon == m->nearest({5.5f, 1, 0}).polygon);
    }
    NT_REQUIRE(loadNavMesh(bytesOf(R"({"model": "@Crates.glb", "node": "Crate2"})"), load, same, &error));
    NT_EXPECT(same.polygons().size() == 2 && !same.nearest({0, 1, 0}).valid());

    // The same model as a level: its crates are what stands on nothing, with a margin on top of each.
    NT_REQUIRE(loadNavMesh(bytesOf(R"({"model": "@Crates.glb", "generate": {"cellSize": 0.1, "agentRadius": 0.3, "smallestArea": 0.5}, "areas": [{"name": "Ground"}, {"name": "Water", "blocked": true}]})"), load, same, &error));
    NT_EXPECT(same.nearest({0, 1, 0}, 0.1f).valid() && same.nearest({6, 1, 0}, 0.1f).valid() && !same.nearest({2, 1, 0}, 0.9f).valid() && !same.nearest({0.8f, 1, 0}, 0.05f).valid());

    // What is edited comes back as it was, and the ground of a scene is in another file.
    NavMeshSource source, again;
    NT_REQUIRE(readNavMeshSource(bytesOf(R"({"scene": "Levels/Hall.scene", "mesh": "@Levels/_Hall.navmesh", "areas": [{"name": "Ground"}, {"name": "Mud", "cost": 3}, {"name": "Lava", "blocked": true}],
        "generate": {"cellSize": 0.1, "agentRadius": 0.3, "solid": false}, "zones": [{"center": [0, 1, 0], "size": [1, 1, 1], "turn": 45, "area": "Mud"}], "links": [{"from": [0, 1, 0], "to": [6, 1, 0], "radius": 1, "area": "Mud", "twoWay": false}]})"), source, &error));
    String written, twice;
    writeNavMeshSource(source, written);
    NT_REQUIRE(readNavMeshSource(bytesOf(written.cStr()), again, &error));
    writeNavMeshSource(again, twice);
    NT_EXPECT(written == twice && again.scene == "Levels/Hall.scene" && again.zones.size() == 1 && again.zones[0].turn == 45.0f && again.links.size() == 1 && !again.links[0].twoWay && !again.settings.solid && again.areas[2].blocked);
    NT_EXPECT(again.areaNamed("Mud") == 1 && again.areaNamed("Lava") == NavGeometry::kBlocked && again.areaNamed("Sand") == 0);
    const auto loadGround = [&](StringView path, Array<u8>& out) {
        out = file;
        return path == "@Levels/_Hall.navmesh";
    };
    NT_REQUIRE(loadNavMesh(bytesOf(written.cStr()), loadGround, same, &error));
    NT_EXPECT(same.polygons().size() == 6 && same.areas()[1].name == "Mud" && same.cost(same.nearest({2.2f, 1, 0.5f}).polygon) == 3.0f && same.links().size() == 1 && same.links()[0].toPolygon != NavMesh::kNone);

    // Zones: half of the first crate is mud, a corner of the last one is lava.
    NT_REQUIRE(loadNavMesh(bytesOf(R"({"model": "@Crates.glb", "generate": {"cellSize": 0.05, "agentRadius": 0.1, "smallestArea": 0.1}, "areas": [{"name": "Ground"}, {"name": "Mud", "cost": 3}, {"name": "Lava", "blocked": true}],
        "zones": [{"center": [-0.5, 1, 0], "size": [1, 1, 3], "area": "Mud"}, {"center": [7, 1, 1], "size": [1.4, 1, 1.4], "turn": 45, "area": "Lava"}]})"), load, same, &error));
    NT_EXPECT(same.cost(same.nearest({-0.5f, 1, 0}).polygon) == 3.0f && same.cost(same.nearest({0.5f, 1, 0}).polygon) == 1.0f);
    NT_EXPECT(!same.nearest({6.75f, 1, 0.75f}, 0.05f).valid() && same.nearest({5.3f, 1, -0.7f}, 0.05f).valid());

    const char* const wrong[] = {R"({"scene": "Levels/Hall.scene"})", R"({"model": "@Crates.glb", "generate": {}, "zones": [{"center": [0, 0, 0], "size": [1, 1, 1], "area": "Tar"}]})", R"({"model": "@Crates.glb", "generate": 3})", R"({"model": "@Crates.glb", "generate": {"agentRadius": 3}})", R"({})", R"({"model": "@Boxes.glb"})", R"({"model": "@Crates.glb", "node": "Crate9"})", R"({"model": "@Crates.glb", "areas": [{"cost": 2}]})",
                                 R"({"model": "@Crates.glb", "links": [{"from": [0, 1, 0], "to": [20, 1, 0]}]})"};
    for (const char* bad : wrong) {
        error.clear();
        NT_EXPECT(!loadNavMesh(bytesOf(bad), load, same, &error) && !error.empty());
    }
    test::fuzz(file.span().subspan(24), [&](Span<const u8> damaged) {
        Array<u8> whole;
        writeVersionedFile({fileType("NAVM"), 1, 1, {}}, damaged, whole);
        NavMesh m;
        if (loadNavMesh(whole.span(), load, m)) m.nearest({1, 1, 1});
    });
}
