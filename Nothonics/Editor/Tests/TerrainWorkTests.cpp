#include "Stage.h"

#include <Nothonics/Editor/TerrainWork.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Terrain/TerrainFile.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::editor;
using namespace nt::terrain;

namespace {

Span<const u8> bytesOf(StringView text) { return {reinterpret_cast<const u8*>(text.data()), text.size()}; }

// 256 meters with 129 samples a side
bool begin(TerrainWork& work, StringView folder, StringView more = {}) {
    String text(R"({"samples": 129, "spacing": 2, "lowest": -10, "highest": 60, "layers": [{"name": "Grass"}, {"name": "Rock", "minSlope": 0.5}, {"name": "Road", "minHeight": 1000}])");
    text += more;
    text += "}";
    String error;
    if (work.read(bytesOf(text), "Terrain/Land.terrain", folder, &error)) return true;
    NT_LOG_ERROR("EditorTests", "%s", error.cStr());
    return false;
}

f32 difference(Span<const f32> a, Span<const f32> b) {
    if (a.size() != b.size()) return 1e9f;
    f32 worst = 0.0f;
    for (u32 i = 0; i < a.size(); ++i) worst = max(worst, abs(a[i] - b[i]));
    return worst;
}
Array<f32> copyOf(Span<const f32> values) {
    Array<f32> copy;
    copy.resize(static_cast<u32>(values.size()));
    __builtin_memcpy(copy.data(), values.data(), values.size() * sizeof(f32));
    return copy;
}
bool same(Span<const u8> a, Span<const u8> b) { return a.size() == b.size() && (a.empty() || __builtin_memcmp(a.data(), b.data(), a.size()) == 0); }

void drag(TerrainWork& work, TerrainTool tool, Vec2 from, Vec2 to, bool other = false) {
    TerrainBrush brush;
    brush.tool = tool;
    work.beginStroke(brush, from, other);
    for (u32 i = 1; i <= 30; ++i) work.stroke(lerp(from, to, static_cast<f32>(i) / 30.0f), 1.0f / 30.0f);
    work.endStroke();
}

} // namespace

NT_TEST(TerrainWork, Brushes) {
    TerrainWork work;
    NT_REQUIRE(begin(work, ""));
    const Heightfield& field = work.land().field;
    const auto at = [&](f32 x, f32 z) { return field.sample(x, z); };
    drag(work, TerrainTool::Raise, {-20, 0}, {20, 0});
    const f32 top = at(0, 0);
    NT_EXPECT(top > 1.0f && at(0, 40) == 0.0f && work.history().modified() && work.history().undoLabel() == "Raise or lower");
    // Only what has changed is kept: 4 of 9 squares lie around the middle
    NT_EXPECT(work.history().now().added > 0 && work.history().now().added <= 4u * 64 * 64 * 4);
    NT_EXPECT(difference(field.heights(), work.ground.land.field.heights()) == 0.0f && !work.ground.land.field.dirty().empty());
    drag(work, TerrainTool::Raise, {0, 0}, {0, 0}, true);
    NT_EXPECT(at(0, 0) < top);
    drag(work, TerrainTool::Raise, {0, 0}, {0, 0}, true);
    drag(work, TerrainTool::Raise, {0, 0}, {0, 0}, true);
    drag(work, TerrainTool::Raise, {0, 0}, {0, 0}, true);
    NT_EXPECT(at(0, 0) == -10.0f); // not deeper than is possible
    work.undo();
    work.undo();
    work.undo();
    work.undo();
    NT_EXPECT(at(0, 0) == top);
    work.undo();
    NT_EXPECT(at(0, 0) == 0.0f && !work.history().modified() && !work.history().canUndo());
    work.redo();
    NT_EXPECT(at(0, 0) == top && work.ground.land.field.sample(0, 0) == top);

    // A stroke that is taken back leaves nothing.
    TerrainBrush brush;
    brush.tool = TerrainTool::Noise;
    NT_EXPECT(work.beginStroke(brush, {0, 0}, false) && at(3, 3) != top);
    work.stroke({30, 30}, 0.5f);
    work.cancelStroke();
    NT_EXPECT(at(0, 0) == top && at(30, 30) == 0.0f);

    drag(work, TerrainTool::Flatten, {0, 0}, {40, 0}); // at the height where it began
    NT_EXPECT_NEAR(at(20, 0), top, 0.3f);
    const f32 steep = at(-20, 0) - at(-28, 0);
    drag(work, TerrainTool::Smooth, {-24, 0}, {-24, 0});
    NT_EXPECT(at(-20, 0) - at(-28, 0) < steep);

    // Stamps follow until they are let go.
    brush.tool = TerrainTool::Stamp;
    brush.stamp = StampShape::Mesa;
    NT_EXPECT(work.beginStroke(brush, {60, 60}, false));
    NT_EXPECT_NEAR(at(60, 60), 10.0f, 0.01f);
    work.stroke({-60, 60}, 0.1f);
    work.endStroke();
    NT_EXPECT(at(60, 60) == 0.0f && abs(at(-60, 60) - 10.0f) < 0.01f);
    // Another one on it, up to the same height above the ground there
    brush.blend = StampBlend::Max;
    brush.radius = 4.0f;
    NT_EXPECT(work.beginStroke(brush, {-60, 60}, false));
    work.endStroke();
    NT_EXPECT_NEAR(at(-60, 60), 20.0f, 0.05f);
    brush.stamp = StampShape::Picture;
    NT_EXPECT(!work.beginStroke(brush, {0, 0}, false) && !work.message.empty());

    // Steep ground slides, and what goes down is what comes from above.
    f64 before = 0.0, after = 0.0;
    for (const f32 h : field.heights()) before += static_cast<f64>(h);
    const f32 edge = at(-60, 60) - at(-60, 66);
    drag(work, TerrainTool::Weather, {-60, 60}, {-60, 60});
    for (const f32 h : field.heights()) after += static_cast<f64>(h);
    NT_EXPECT(at(-60, 60) - at(-60, 66) < edge && abs(after - before) < abs(before) * 0.0001);

    drag(work, TerrainTool::Hole, {60, -60}, {60, -60});
    NT_EXPECT(field.hasHoles() && work.ground.land.field.hole(94, 34));
    work.undo();
    NT_EXPECT(!field.hasHoles() && !work.ground.land.field.hasHoles());
    work.redo();
    NT_EXPECT(work.ground.land.field.hasHoles());
    drag(work, TerrainTool::Hole, {60, -60}, {60, -60}, true);
    NT_EXPECT(!field.hasHoles());
}

NT_TEST(TerrainWork, LayersAndPlants) {
    TerrainWork work;
    NT_REQUIRE(begin(work, "", R"(, "plants": [{"name": "A", "rule": {"layer": 0}}, {"name": "B", "rule": {"layer": 2}}], "paths": [{"layer": 2, "points": [[20, 0, 30], [200, 0, 30]]}])"));
    const TerrainData &land = work.land(), &out = work.ground.land;
    NT_EXPECT(!land.painted && out.splat.weight(64, 64, 0) == 1.0f);
    NT_EXPECT(out.splat.weight(60, 15, 2) == 1.0f); // the road

    TerrainBrush brush;
    brush.tool = TerrainTool::Paint;
    brush.layer = 1;
    brush.strength = 1.0f;
    NT_EXPECT(work.beginStroke(brush, {0, 0}, false));
    for (u32 i = 0; i < 40; ++i) work.stroke({0, 0}, 0.02f);
    work.endStroke();
    NT_EXPECT(land.painted && out.splat.weight(64, 64, 1) > 0.98f && out.splat.weight(10, 100, 0) == 1.0f && out.splat.weight(60, 15, 2) == 1.0f);
    NT_EXPECT(land.splat.weight(60, 15, 2) == 0.0f); // roads are only laid on it
    work.undo();
    NT_EXPECT(!land.painted && out.splat.weight(64, 64, 0) == 1.0f);
    work.redo();
    NT_EXPECT(land.painted && out.splat.weight(64, 64, 1) > 0.98f);

    work.addLayer({});
    NT_EXPECT(land.splat.layers() == 4 && out.splat.weight(64, 64, 1) > 0.98f);
    work.addLayer({});
    NT_EXPECT_EQ(land.layers.size(), 4u); // no more can be drawn
    // Who meant the third layer means the second when the first goes, and nobody the first
    work.removeLayer(0);
    NT_EXPECT(land.splat.layers() == 3 && out.splat.weight(64, 64, 0) == 1.0f && land.plants[0].rule.layer == -1 && land.plants[1].rule.layer == 1 && land.paths[0].layer == 1);
    NT_EXPECT(out.splat.weight(60, 15, 1) == 1.0f);
    work.undo();
    NT_EXPECT(land.splat.layers() == 4 && land.plants[1].rule.layer == 2 && out.splat.weight(60, 15, 2) == 1.0f);
    work.paintByRules();
    NT_EXPECT(!land.painted && out.splat.weight(64, 64, 3) == 1.0f); // the last one has no rules: it is everywhere

    // Plants: painted from nothing, or taken away from everywhere
    brush.tool = TerrainTool::Grow;
    brush.plant = 0;
    NT_EXPECT(!work.beginStroke(brush, {0, 0}, false) && !work.message.empty());
    drag(work, TerrainTool::Grow, {40, 40}, {40, 40}, true);
    NT_REQUIRE(land.plants[0].growth.size() == 129 * 129);
    NT_EXPECT(land.plants[0].growth[84 * 129 + 84] < 10 && land.plants[0].growth[10] == 255 && same(land.plants[0].growth.span(), out.plants[0].growth.span()));
    work.growNowhere(1);
    brush.plant = 1;
    NT_EXPECT(work.beginStroke(brush, {-40, -40}, false));
    for (u32 i = 0; i < 40; ++i) work.stroke({-40, -40}, 0.05f);
    work.endStroke();
    NT_EXPECT(land.plants[1].growth[44 * 129 + 44] == 255 && land.plants[1].growth[10] == 0);
    work.removePlant(0);
    NT_EXPECT(land.plants.size() == 1 && out.plants[0].name == "B" && out.plants[0].growth[44 * 129 + 44] == 255);
    work.undo();
    NT_EXPECT(land.plants.size() == 2 && out.plants[0].growth[84 * 129 + 84] < 10 && out.plants[1].growth[44 * 129 + 44] == 255);
    work.growEverywhere(0);
    NT_EXPECT(out.plants[0].growth.empty());

    // Sliders make one step.
    TerrainPlant next = TerrainWork::settingsOf(land.plants[1]);
    for (u32 i = 0; i < 5; ++i) next.rule.density = 0.2f + static_cast<f32>(i) * 0.1f, work.setPlant(1, next, 7);
    NT_EXPECT(work.history().undoLabel() == "Plant" && land.plants[1].growth.size() == 129 * 129);
    work.undo();
    NT_EXPECT(land.plants[1].rule.density == 0.1f && work.history().undoLabel() == "Grow everywhere");
}

NT_TEST(TerrainWork, RoadsFollowTheGround) {
    TerrainWork work;
    NT_REQUIRE(begin(work, ""));
    drag(work, TerrainTool::Raise, {-60, 0}, {60, 0});
    const Array<f32> hill = copyOf(work.land().field.heights());
    TerrainPath river;
    river.kind = TerrainPath::Kind::River;
    river.depth = 14.0f;
    river.points.push({20, 0, 20});
    river.points.push({230, 0, 30});
    work.addPath(river);
    const TerrainData& out = work.ground.land;
    NT_EXPECT(out.field.sample(0, -103) < -11.0f && out.lowest <= -12.0f && work.land().lowest == -10.0f); // below all that one can sculpt
    NT_EXPECT(difference(hill.span(), work.land().field.heights()) == 0.0f);
    // Elsewhere, there is no trace of where it was.
    for (u32 i = 0; i < 4; ++i) {
        for (Vec3& p : river.points) p.z += 25.0f;
        work.setPath(0, river, "Move", 5);
    }
    NT_EXPECT(out.field.sample(0, -100) == 0.0f && out.field.sample(0, -4) < out.field.sample(0, 40));
    // Sculpting next to it digs it again
    const f32 beside = out.field.sample(-40, 12);
    drag(work, TerrainTool::Raise, {-40, 0}, {-40, 0});
    drag(work, TerrainTool::Raise, {-40, 12}, {-40, 12});
    NT_EXPECT(out.field.sample(-40, 12) > beside && out.field.sample(-40, -5) < work.land().field.sample(-40, -5) - 8.0f);
    work.removePath(0);
    NT_EXPECT(difference(out.field.heights(), work.land().field.heights()) == 0.0f && out.lowest == -10.0f);
    for (u32 i = 0; i < 5; ++i) work.undo(); // the path is gone, two hills, moved, and new
    NT_EXPECT(work.history().undoLabel() == "Raise or lower" && difference(out.field.heights(), hill.span()) == 0.0f);
}

NT_TEST(TerrainWork, MakesLand) {
    TerrainWork work;
    NT_REQUIRE(begin(work, ""));
    for (const LandPreset& preset : landPresets()) {
        work.make(preset.make(work.size()), false);
        work.finish();
        const Vec2 range = work.land().field.range();
        NT_EXPECT(work.recipe().empty() ? range.x == range.y : range.y - range.x > 256.0f * 0.02f);
        if (!NT_EXPECT(range.x >= 256.0f * -0.05f && range.y <= 256.0f * 0.4f)) NT_LOG_ERROR("EditorTests", "%s: %.1f to %.1f", preset.name, static_cast<f64>(range.x), static_cast<f64>(range.y));
        // The sea around islands
        if (work.recipe().island) NT_EXPECT_NEAR(work.land().field.height(0, 0), work.recipe().sea, 0.5f);
    }
    // What was sculpted stays when the land is made in another way, and the way back is exact.
    const TerrainRecipe hills = landPresets()[1].make(work.size());
    work.make(hills, false);
    work.finish();
    const Array<f32> made = copyOf(work.land().field.heights());
    TerrainBrush brush;
    brush.tool = TerrainTool::Stamp;
    NT_EXPECT(work.beginStroke(brush, {0, 0}, false));
    work.endStroke();
    const f32 added = work.land().field.sample(0, 0) - made[64 * 129 + 64];
    TerrainRecipe other = hills;
    other.layers[0].seed = 99;
    other.rain = true;
    for (u32 i = 0; i < 4; ++i) { // like a slider: only the last one counts
        other.rainfall = 0.1f * static_cast<f32>(i + 1);
        work.make(other);
        NT_EXPECT(work.working() && work.recipe().rainfall == other.rainfall);
    }
    work.finish();
    NT_EXPECT(!work.working() && difference(work.land().field.heights(), made.span()) > 1.0f);
    Heightfield alone(129, 129, 2.0f, work.land().field.origin());
    makeLand(alone, other);
    NT_EXPECT_NEAR(work.land().field.sample(0, 0) - alone.sample(0, 0), added, 0.01f);
    NT_EXPECT_NEAR(work.land().field.sample(-60, 60), alone.sample(-60, 60), 0.01f);
    work.undo(); // all of it is one step
    NT_EXPECT(work.recipe().layers[0].seed == hills.layers[0].seed && work.history().undoLabel() == "Stamp");
    // Undo while something is being made: that does not come.
    work.make(other);
    work.undo();
    NT_EXPECT(!work.working() && work.history().undoLabel() == "Stamp");
    work.finish();
    NT_EXPECT(work.history().undoLabel() == "Stamp" && work.recipe().layers[0].seed == hills.layers[0].seed);

    TerrainRecipe slides;
    slides.slides = true;
    slides.loose.talusAngle = 0.1f;
    const f32 before = work.land().field.sample(0, 0);
    work.wear(slides);
    work.finish();
    NT_EXPECT(work.land().field.sample(0, 0) < before && work.history().undoLabel() == "Wear down" && !work.recipe().slides);
}

NT_TEST(TerrainWork, Files) {
    TestFolder folder("NothonicsTerrainWorkTests");
    TerrainWork work;
    NT_REQUIRE(begin(work, folder.path, R"(, "plants": [{"name": "A"}, {"name": "B"}])"));
    const auto save = [&](TerrainWork& from) {
        Array<u8> file;
        String error;
        if (!NT_EXPECT(from.writeOthers(&error))) NT_LOG_ERROR("EditorTests", "%s", error.cStr());
        from.write(file);
        folder.write("Terrain/Land.terrain", file.span());
        from.history().markSaved();
        return String(StringView(reinterpret_cast<const char*>(file.data()), file.size()));
    };
    // Flat land needs no other file.
    NT_EXPECT(save(work).view().contains("\"samples\": 129") && !platform::fileExists(platform::pathJoin(folder.path, "Terrain/_Land.r32").cStr()));

    work.make(landPresets()[1].make(work.size()));
    work.finish();
    drag(work, TerrainTool::Raise, {-20, 0}, {20, 0});
    drag(work, TerrainTool::Paint, {-20, 0}, {20, 0});
    drag(work, TerrainTool::Hole, {60, 60}, {60, 60});
    work.growNowhere(1);
    TerrainPath road;
    road.layer = 2;
    road.points.push({20, 0, 20});
    road.points.push({230, 0, 200});
    work.addPath(road);
    const String text = save(work);
    NT_EXPECT(text.view().contains("@Terrain/_Land.r32") && text.view().contains("@Terrain/_LandLayers.png") && text.view().contains("@Terrain/_LandGrowth1.png") && !text.view().contains("Growth0"));

    TerrainWork again;
    String error;
    if (!NT_EXPECT(again.read(bytesOf(text), "Terrain/Land.terrain", folder.path, &error))) NT_LOG_ERROR("EditorTests", "%s", error.cStr());
    NT_EXPECT(difference(again.land().field.heights(), work.land().field.heights()) == 0.0f && same(again.land().splat.data(), work.land().splat.data()));
    NT_EXPECT(same(again.land().field.holes(), work.land().field.holes()) && same(again.land().plants[1].growth.span(), work.land().plants[1].growth.span()) && again.land().plants[0].growth.empty());
    NT_EXPECT(again.recipe().layers.size() == 1 && again.recipe().layers[0].exponent == 1.4f && again.recipe().layers[0].seed == 11);
    NT_EXPECT(difference(again.ground.land.field.heights(), work.ground.land.field.heights()) == 0.0f && again.ground.land.lowest == work.ground.land.lowest);
    // The game makes the same of it.
    TerrainData loaded;
    const auto load = [&](StringView path, Array<u8>& data) { return platform::readFile(platform::pathJoin(folder.path, path.substr(1)).cStr(), data) == platform::FileError::None; };
    NT_REQUIRE(loadTerrain(bytesOf(text), load, loaded, &error));
    NT_EXPECT(difference(loaded.field.heights(), work.ground.land.field.heights()) == 0.0f && same(loaded.splat.data(), work.ground.land.splat.data()) && loaded.lowest == work.ground.land.lowest);

    // Nothing is written that is there already.
    const String heights = platform::pathJoin(folder.path, "Terrain/_Land.r32"), layers = platform::pathJoin(folder.path, "Terrain/_LandLayers.png");
    platform::deleteFile(heights.cStr());
    platform::deleteFile(layers.cStr());
    NT_EXPECT(save(again) == text && !platform::fileExists(heights.cStr()));
    drag(again, TerrainTool::Raise, {-20, 0}, {20, 0});
    NT_EXPECT(save(again) == text && platform::fileExists(heights.cStr()) && !platform::fileExists(layers.cStr()));

    // Files that people have made are not written over.
    Array<u8> png;
    NT_REQUIRE(exportHeightmap(work.land().field, HeightmapFormat::Png, {-10.0f, 60.0f}, png));
    folder.write("Terrain/Mine.png", png.span());
    const StringView mine = R"({"heights": "@Terrain/Mine.png", "lowest": -10, "highest": 60, "spacing": 2})";
    NT_REQUIRE(again.read(bytesOf(mine), "Terrain/Other.terrain", folder.path, &error));
    Array<u8> file;
    NT_EXPECT(again.writeOthers(&error));
    again.write(file);
    NT_EXPECT(StringView(reinterpret_cast<const char*>(file.data()), file.size()).contains("@Terrain/Mine.png"));
    again.setHeights(-20.0f, 80.0f); // the picture's black and white are others now
    NT_EXPECT(again.writeOthers(&error));
    again.write(file);
    NT_EXPECT(StringView(reinterpret_cast<const char*>(file.data()), file.size()).contains("@Terrain/_Other.r32") && folder.read("Terrain/Mine.png").size() > 0);
    NT_EXPECT(!again.read(bytesOf("{\"heights\": \"@Terrain/None.png\"}"), "Terrain/None.terrain", folder.path, &error) && !error.empty());
}

NT_TEST(TerrainWork, SizesAndHeightmaps) {
    TerrainWork work;
    NT_REQUIRE(begin(work, "", R"(, "plants": [{}], "paths": [{"points": [[100, 0, 128], [156, 0, 128]]}])"));
    drag(work, TerrainTool::Raise, {0, 40}, {0, 40});
    drag(work, TerrainTool::Paint, {0, 0}, {0, 0});
    drag(work, TerrainTool::Hole, {40, 0}, {40, 0});
    work.growNowhere(0);
    const f32 top = work.land().field.sample(0, 40);
    const auto check = [&](u32 samples, f32 size, f32 by) {
        const TerrainData& land = work.land();
        NT_EXPECT(land.field.columns() == samples && land.splat.columns() == samples && land.plants[0].growth.size() == samples * samples && work.ground.land.field.columns() == samples);
        NT_EXPECT_NEAR(work.size(), size, 0.01f);
        NT_EXPECT_NEAR(land.field.sample(0, 40 * by), top, 0.1f);
        NT_EXPECT_NEAR(land.field.origin().x + land.paths[0].points[0].x, -28.0f * by, 0.01f);
        const Vec2 g = land.field.toGrid(40.0f * by, 0.0f);
        NT_EXPECT(land.field.hole(static_cast<u32>(g.x), static_cast<u32>(g.y)) && !land.field.hole(2, 2));
    };
    work.resize(257, 512.0f, false); // more land around it
    check(257, 512.0f, 1.0f);
    work.resize(129, 1024.0f, true);
    check(129, 1024.0f, 2.0f);
    work.undo();
    work.undo();
    check(129, 256.0f, 1.0f);

    // Out and in again, at the resolution of the picture
    Array<u8> png, raw;
    NT_REQUIRE(work.exportHeights(HeightmapFormat::Png, false, png) && work.exportHeights(HeightmapFormat::Raw32, true, raw));
    const Array<f32> before = copyOf(work.land().field.heights());
    drag(work, TerrainTool::Raise, {-50, -50}, {50, 50});
    String error;
    NT_EXPECT(work.importHeights(png.span(), "Land.png", -10.0f, 60.0f, &error));
    NT_EXPECT(difference(work.land().field.heights(), before.span()) < 0.002f && work.history().undoLabel() == "Heights from Land.png");
    Heightfield large(500, 500);
    for (u32 z = 0; z < 500; ++z) {
        for (u32 x = 0; x < 500; ++x) large.setHeight(x, z, static_cast<f32>(x) * 0.1f);
    }
    Array<u8> pgm;
    NT_REQUIRE(exportHeightmap(large, HeightmapFormat::Pgm, {0.0f, 50.0f}, pgm));
    NT_EXPECT(work.importHeights(pgm.span(), "Large.pgm", 0.0f, 50.0f, &error));
    NT_EXPECT(work.land().field.columns() == 513 && abs(work.size() - 256.0f) < 0.01f && abs(work.land().field.height(512, 100) - 49.9f) < 0.01f);
    NT_EXPECT(!work.importHeights(bytesOf("nonsense"), "Bad.png", 0.0f, 1.0f, &error) && !error.empty());
    work.undo();
    NT_EXPECT_EQ(work.ground.land.field.columns(), 129u);
}
