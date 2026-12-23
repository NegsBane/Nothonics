#include <Nothonics/Asset/Image.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/VersionedFile.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Terrain/HeightmapIO.h>
#include <Nothonics/Terrain/TerrainFile.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::terrain;

NT_TEST(TerrainFile, FromTextAndBack) {
    Heightfield hills(33, 33, 2.0f);
    for (u32 z = 0; z < 33; ++z) {
        for (u32 x = 0; x < 33; ++x) hills.setHeight(x, z, 20.0f + 15.0f * sin(static_cast<f32>(x) * 0.3f) * cos(static_cast<f32>(z) * 0.2f));
    }
    asset::Image paint;
    paint.width = paint.height = 33;
    paint.pixels.resize(33 * 33 * 4);
    for (u32 i = 0; i < 33 * 33; ++i) paint.pixels[i * 4 + (i % 33 < 16 ? 0 : 1)] = 255, paint.pixels[i * 4 + 3] = 0;
    Array<u8> heights, raw, painted;
    NT_REQUIRE(exportHeightmap(hills, HeightmapFormat::Png, {0.0f, 40.0f}, heights) && exportHeightmap(hills, HeightmapFormat::Raw32, {}, raw));
    asset::encodePng(paint, painted);
    const auto load = [&](StringView path, Array<u8>& out) {
        if (path == "@T/Hills.png") out = heights;
        else if (path == "@T/Hills.r32") out = raw;
        else if (path == "@T/Paint.png") out = painted;
        else return false;
        return true;
    };
    struct Case {
        const char* text;
        f32 allowed;
        Vec3 origin;
    };
    const Case cases[] = {
        {R"({"heights": "@T/Hills.png", "highest": 40, "spacing": 2, "layers": [{"name": "Grass"}, {"name": "Rock", "minSlope": 0.5, "color": [1, 0, 0, 1]}]})", 0.003f, {-32, 0, -32}},
        {R"({"heights": "@T/Hills.r32", "lowest": 0, "highest": 40, "spacing": 2, "origin": [5, 6, 7], "layers": [{}, {}], "weights": "@T/Paint.png"})", 0.0006f, {5, 6, 7}},
        {R"({"heights": "@T/Hills.r32", "lowest": -1000, "highest": 1000})", 0.0f, {-16, 0, -16}},
    };
    for (const Case& c : cases) {
        TerrainData terrain, same;
        String error;
        const StringView text(c.text);
        if (!NT_EXPECT(loadTerrain({reinterpret_cast<const u8*>(text.data()), text.size()}, load, terrain, &error))) {
            NT_LOG_ERROR("TerrainTests", "%s", error.cStr());
            continue;
        }
        if (c.allowed > 0.0f) terrain.field.setHole(3, 4, true);
        Array<u8> file;
        encodeTerrain(terrain, file);
        NT_REQUIRE(loadTerrain(file.span(), load, same, &error));
        NT_EXPECT(length(same.field.origin() - c.origin) == 0.0f && same.field.columns() == 33 && same.field.spacing() == terrain.field.spacing() && same.field.dirty().empty());
        NT_EXPECT(same.field.hole(3, 4) == (c.allowed > 0.0f) && !same.field.hole(4, 4));
        f32 worst = 0.0f;
        for (u32 z = 0; z < 33; ++z) {
            for (u32 x = 0; x < 33; ++x) worst = max(worst, abs(same.field.height(x, z) - hills.height(x, z)));
        }
        if (!NT_EXPECT(worst <= c.allowed)) NT_LOG_ERROR("TerrainTests", "Off by %.5f", static_cast<f64>(worst));
        NT_EXPECT(same.layers.size() == terrain.layers.size() && same.splat.data().size() == terrain.splat.data().size());
        for (u32 i = 0; i < same.splat.data().size(); ++i) NT_EXPECT(same.splat.data()[i] == terrain.splat.data()[i]);
        test::fuzz(file.span().subspan(24), [&](Span<const u8> damaged) {
            Array<u8> whole;
            writeVersionedFile({fileType("TERR"), 2, 2, {}}, damaged, whole);
            TerrainData d;
            if (loadTerrain(whole.span(), load, d)) d.field.sample(0, 0);
        }, 400);
    }
    TerrainData painting;
    const StringView text(cases[1].text);
    NT_REQUIRE(loadTerrain({reinterpret_cast<const u8*>(text.data()), text.size()}, load, painting));
    NT_EXPECT(painting.splat.weight(3, 3, 0) == 1.0f && painting.splat.weight(30, 3, 1) == 1.0f);
}

namespace {

Span<const u8> bytesOf(const String& text) { return {reinterpret_cast<const u8*>(text.cStr()), text.size()}; }

TerrainData madeLand() {
    TerrainData land;
    land.field.resize(129, 129, 1.0f, {-64, 0, -64});
    for (u32 z = 0; z < 129; ++z) {
        for (u32 x = 0; x < 129; ++x) land.field.setHeight(x, z, 10.0f + 3.0f * sin(static_cast<f32>(x) * 0.08f) + static_cast<f32>(z) * 0.05f);
    }
    land.field.clearDirty();
    land.lowest = -10.0f;
    land.highest = 50.0f;
    land.layers.emplace().name = "Grass";
    land.layers.emplace().name = "Road";
    land.layers[1].strength = 0.0f;
    land.layers[0].colorTexture = "@Textures/Grass.png";
    TerrainPlant& pine = land.plants.emplace();
    pine.name = "Pine";
    pine.model = "@Models/Pine.glb";
    pine.rule.density = 0.05f;
    pine.rule.minSpacing = 3.0f;
    pine.rule.layer = 0;
    TerrainPlant& grass = land.plants.emplace();
    grass.rule.density = 4.0f;
    grass.rule.minSpacing = 0.1f;
    grass.grass.height = 0.7f;
    grass.growth.resize(129 * 129);
    for (u32 i = 0; i < grass.growth.size(); ++i) grass.growth[i] = i % 129 < 64 ? 255 : 0;
    TerrainPath& road = land.paths.emplace();
    road.width = 6.0f;
    road.side = 4.0f;
    road.layer = 1;
    road.points.pushAll(Vec3{10, 0, 20}, Vec3{60, 0, 30}, Vec3{120, 0, 25});
    TerrainPath& river = land.paths.emplace();
    river.kind = TerrainPath::Kind::River;
    river.points.pushAll(Vec3{100, 0, 120}, Vec3{70, 0, 90}, Vec3{10, 0, 80});
    return land;
}

} // namespace

NT_TEST(TerrainFile, PlantsAndPaths) {
    const TerrainData source = madeLand();
    // As a text, with the pictures beside it
    Array<u8> heights, growth;
    NT_REQUIRE(exportHeightmap(source.field, HeightmapFormat::Raw32, {}, heights));
    asset::Image picture;
    picture.width = picture.height = 129;
    picture.channels = 1;
    picture.pixels = source.plants[1].growth;
    asset::encodePng(picture, growth);
    String text;
    JsonWriter writer(text, true);
    const String painted[] = {String(), String("@_Growth.png")};
    writer.beginObject();
    writeTerrainText(writer, source, {"@_Land.r32", {}, {}, painted});
    writer.endObject();
    const auto load = [&](StringView path, Array<u8>& out) {
        out = path == "@_Land.r32" ? heights : growth;
        return path == "@_Land.r32" || path == "@_Growth.png";
    };
    JsonDocument parsed;
    TerrainData read, land, cooked;
    String error;
    NT_REQUIRE(parseAssetText(bytesOf(text), parsed, &error) && readTerrainText(parsed.root(), load, read, &error));
    NT_EXPECT(length(read.field.origin() - source.field.origin()) == 0.0f && read.splat.data().empty() && !read.painted && read.bare.empty());
    NT_EXPECT(read.plants.size() == 2 && read.plants[0].model == "@Models/Pine.glb" && read.plants[0].growth.empty() && read.plants[1].grass.height == 0.7f);
    NT_EXPECT(read.plants[1].growth.size() == 129 * 129 && read.plants[1].growth[3] == 255 && read.plants[1].growth[100] == 0);
    NT_EXPECT(read.layers[0].colorTexture == "@Textures/Grass.png" && read.layers[1].strength == 0.0f);
    NT_EXPECT(read.paths.size() == 2 && read.paths[1].kind == TerrainPath::Kind::River && read.paths[0].points.size() == 3 && length(read.paths[0].points[1] - Vec3{60, 0, 30}) == 0.0f);
    f32 most = 0.0f;
    for (u32 i = 0; i < 129 * 129; ++i) most = max(most, abs(read.field.heights()[i] - source.field.heights()[i]));
    NT_EXPECT(most == 0.0f); // nothing is dug yet

    // Loading lays the paths; the cooked file has them.
    NT_REQUIRE(loadTerrain(bytesOf(text), load, land, &error));
    Array<u8> file;
    encodeTerrain(land, file);
    NT_REQUIRE(loadTerrain(file.span(), load, cooked, &error));
    NT_EXPECT(cooked.plants.size() == 2 && cooked.paths.size() == 2 && cooked.bare.size() == land.bare.size() && cooked.layers[0].colorTexture == "@Textures/Grass.png");
    most = 0.0f;
    for (u32 i = 0; i < 129 * 129; ++i) most = max(most, abs(cooked.field.heights()[i] - land.field.heights()[i]));
    NT_EXPECT(most < 0.001f && cooked.plants[1].growth.size() == 129 * 129);
    for (u32 i = 0; i < land.bare.size(); ++i) NT_EXPECT(land.bare[i] == cooked.bare[i]);
    const Vec3 origin = land.field.origin();
    NT_EXPECT(land.splat.sample({60, 30}, 1) > 0.95f && land.splat.sample({60, 50}, 1) == 0.0f);
    NT_EXPECT(land.field.slope(origin.x + 60.0f, origin.z + 30.0f) < 0.1f);
    NT_EXPECT(land.field.sample(origin.x + 70.0f, origin.z + 90.0f) < source.field.sample(origin.x + 70.0f, origin.z + 90.0f) - 1.5f);
    const geometry::Mesh water = pathMesh(land, 1), road = pathMesh(land, 0);
    NT_REQUIRE(water.vertexCount() > 100 && road.vertexCount() > 100);
    NT_EXPECT(length(Vec3{water.positions[0].x, 0, water.positions[0].z} - Vec3{100, 0, 120}) < 5.0f && water.normals[0].y == 1.0f);

    // Version 1 had none of this.
    test::fuzz(file.span().subspan(24), [&](Span<const u8> damaged) {
        Array<u8> whole;
        writeVersionedFile({fileType("TERR"), 2, 2, {}}, damaged, whole);
        TerrainData d;
        if (!loadTerrain(whole.span(), load, d)) return;
        Array<ScatterInstance> grown;
        for (u32 p = 0; p < d.plants.size(); ++p) growPlants(d, p, {0, 0}, {8, 8}, grown);
    }, 300);
}

NT_TEST(TerrainFile, OlderFiles) {
    TerrainData plain;
    plain.field.resize(5, 4, 2.0f, {1, 2, 3});
    plain.field.fill(7.0f);
    plain.highest = 10.0f;
    Array<u8> now, before;
    encodeTerrain(plain, now);
    // The content without the text at the end, which is new: its length and "{}"
    writeVersionedFile({fileType("TERR"), 1, 1, {}}, now.span().subspan(24, now.size() - 24 - 3), before);
    TerrainData read;
    String error;
    const auto none = [](StringView, Array<u8>&) { return false; };
    if (!NT_EXPECT(loadTerrain(before.span(), none, read, &error))) NT_LOG_ERROR("TerrainTests", "%s", error.cStr());
    NT_EXPECT(read.field.columns() == 5 && read.field.rows() == 4 && abs(read.field.height(2, 2) - 7.0f) < 0.001f && read.plants.empty() && read.paths.empty());
}

NT_TEST(TerrainFile, PlantsGrowByTheirRules) {
    TerrainData land = madeLand();
    layPaths(land);
    Array<ScatterInstance> all, parts;
    growPlants(land, 0, {0, 0}, land.field.extent(), all);
    NT_EXPECT(all.size() > 500 && all.size() < 900); // 0.05 for each of 16384 square meters, without the paths
    // The same in parts, and never closer than the rule allows: at borders as well
    for (u32 z = 0; z < 4; ++z) {
        for (u32 x = 0; x < 4; ++x) growPlants(land, 0, Vec2{static_cast<f32>(x), static_cast<f32>(z)} * 32.0f, Vec2{static_cast<f32>(x + 1), static_cast<f32>(z + 1)} * 32.0f, parts);
    }
    NT_EXPECT_EQ(parts.size(), all.size());
    f32 closest = 1e9f, offGround = 0.0f;
    u32 onPaths = 0, found = 0;
    for (u32 i = 0; i < all.size(); ++i) {
        const Vec3 p = all[i].position;
        for (u32 k = 0; k < i; ++k) closest = min(closest, length(Vec2{p.x - all[k].position.x, p.z - all[k].position.z}));
        for (const ScatterInstance& q : parts) found += length(q.position - p) == 0.0f && q.scale == all[i].scale;
        offGround = max(offGround, abs(land.field.sample(p.x - 64.0f, p.z - 64.0f) - p.y));
        onPaths += land.bare[static_cast<u32>(p.z + 0.5f) * 129 + static_cast<u32>(p.x + 0.5f)];
        NT_EXPECT(all[i].scale >= 0.8f && all[i].scale <= 1.2f);
    }
    NT_EXPECT(closest >= 2.999f && offGround < 0.001f && onPaths == 0);
    NT_EXPECT_EQ(found, all.size());
    // Painted: only on the left half
    all.clear();
    growPlants(land, 1, {0, 0}, land.field.extent(), all);
    NT_EXPECT(all.size() > 20000 && all.size() < 34000);
    for (const ScatterInstance& i : all) NT_EXPECT(i.position.x <= 63.6f);
    // Steep and high ground, and holes
    land.plants[0].rule.maxSlope = 0.0f;
    all.clear();
    growPlants(land, 0, {0, 0}, land.field.extent(), all);
    NT_EXPECT(all.size() < 10);
    land.plants[1].rule.minHeight = 1000.0f;
    growPlants(land, 1, {0, 0}, land.field.extent(), all);
    NT_EXPECT(all.size() < 10);
}
