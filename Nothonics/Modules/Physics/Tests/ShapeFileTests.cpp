#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/VersionedFile.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Physics/World.h>
#include <Nothonics/Physics/ShapeFile.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::physics;

namespace {

Span<const u8> bytesOf(StringView text) { return {reinterpret_cast<const u8*>(text.data()), text.size()}; }

// A table: a top and a leg, in nodes of their own.
geometry::ModelData table() {
    geometry::ModelData model;
    model.meshes.push(geometry::makeCube(Vec3{2.0f, 0.2f, 1.0f}).toMesh());
    model.meshes.push(geometry::makeCube(Vec3{0.2f, 1.0f, 0.2f}).toMesh());
    const char* const names[] = {"Top", "Leg"};
    for (u32 i = 0; i < 2; ++i) {
        geometry::NodeInfo& node = model.nodes.emplace();
        node.name = names[i];
        node.mesh = static_cast<i32>(i);
        node.local = Mat4::translation({0, i ? 0.5f : 1.1f, 0});
        model.roots.push(static_cast<i32>(i));
    }
    return model;
}

} // namespace

NT_TEST(ShapeFile, EveryKind) {
    Array<u8> model;
    geometry::encodeModel(table(), model);
    const auto load = [&](StringView path, Array<u8>& out) {
        out = model;
        return path == "@Table.glb";
    };
    struct Case {
        const char* text;
        Shape::Type type;
        Vec3 low, high;
    };
    const Case cases[] = {
        {R"({"shape": "sphere", "radius": 0.5})", Shape::Type::Sphere, Vec3{-0.5f}, Vec3{0.5f}},
        {R"({"shape": "box", "halfExtents": [1, 2, 3]})", Shape::Type::Box, {-1, -2, -3}, {1, 2, 3}},
        {R"({"shape": "capsule", "halfHeight": 1, "radius": 0.25})", Shape::Type::Capsule, {-0.25f, -1.25f, -0.25f}, {0.25f, 1.25f, 0.25f}},
        {R"({"shape": "hull", "model": "@Table.glb"})", Shape::Type::ConvexHull, {-1, 0, -0.5f}, {1, 1.2f, 0.5f}},
        {R"({"shape": "hull", "model": "@Table.glb", "node": "Leg", "scale": 2})", Shape::Type::ConvexHull, {-0.2f, -1, -0.2f}, {0.2f, 1, 0.2f}},
        {R"({"shape": "hulls", "model": "@Table.glb"})", Shape::Type::Compound, {-1, 0, -0.5f}, {1, 1.2f, 0.5f}},
        {R"({"shape": "mesh", "model": "@Table.glb"})", Shape::Type::TriangleMesh, {-1, 0, -0.5f}, {1, 1.2f, 0.5f}},
        {R"({"parts": [{"shape": "sphere", "radius": 1, "position": [0, 2, 0]}, {"shape": "box", "halfExtents": [1, 1, 1]}]})", Shape::Type::Compound, {-1, -1, -1}, {1, 3, 1}},
    };
    for (const Case& c : cases) {
        ShapeData shape, same;
        String error;
        if (!NT_EXPECT(loadShape(bytesOf(c.text), load, shape, &error))) {
            NT_LOG_ERROR("PhysicsTests", "%s: %s", c.text, error.cStr());
            continue;
        }
        Array<u8> file;
        encodeShape(shape, file);
        NT_REQUIRE(loadShape(file.span(), load, same, &error));
        const ShapeData* const both[] = {&shape, &same};
        for (const ShapeData* data : both) {
            const Aabb box = data->shape().bounds();
            NT_EXPECT(data->shape().type == c.type && data->sizeInBytes() > 0);
            if (!NT_EXPECT(length(box.min - c.low) < 0.02f && length(box.max - c.high) < 0.02f)) {
                NT_LOG_ERROR("PhysicsTests", "%s: %.3f %.3f %.3f to %.3f %.3f %.3f", c.text, box.min.x, box.min.y, box.min.z, box.max.x, box.max.y, box.max.z);
            }
        }
        const MassProperties a = computeMassProperties(shape.shape()), b = computeMassProperties(same.shape());
        NT_EXPECT(a.mass == b.mass && length(a.center - b.center) == 0.0f);
        // Something falls on both, in the same way.
        f32 heights[2] = {};
        for (u32 i = 0; i < 2; ++i) {
            World world;
            BodyDesc ground;
            ground.type = BodyType::Static;
            ground.shape = i ? same.shape() : shape.shape();
            world.createBody(ground);
            BodyDesc ball;
            ball.shape = Shape::makeSphere(0.1f);
            ball.position = {0.02f, 4, 0.01f};
            const BodyId id = world.createBody(ball);
            for (u32 step = 0; step < 50; ++step) world.step(1.0f / 60.0f);
            heights[i] = world.position(id).y;
        }
        NT_EXPECT(heights[0] == heights[1] && heights[0] > c.high.y * 0.5f);
        // Damaged files are refused, or are shapes that can be used.
        test::fuzz(file.span().subspan(24), [&](Span<const u8> damaged) {
            Array<u8> whole;
            writeVersionedFile({fileType("SHPE"), 1, 1, {}}, damaged, whole);
            ShapeData d;
            if (loadShape(whole.span(), load, d)) d.shape().bounds();
        }, 300);
    }
    const char* const wrong[] = {R"({"shape": "cone"})", R"({"shape": "sphere"})", R"({"shape": "box", "halfExtents": [1, 0, 1]})", R"({"shape": "hull"})",
                                 R"({"shape": "hull", "model": "@Table.glb", "node": "Drawer"})", R"({"parts": []})", R"({"parts": [{"parts": []}]})"};
    for (const char* bad : wrong) {
        ShapeData shape;
        String error;
        NT_EXPECT(!loadShape(bytesOf(bad), load, shape, &error) && !error.empty());
    }
}
