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
            writeVersionedFile({fileType("TERR"), 1, 1, {}}, damaged, whole);
            TerrainData d;
            if (loadTerrain(whole.span(), load, d)) d.field.sample(0, 0);
        }, 400);
    }
    TerrainData painting;
    const StringView text(cases[1].text);
    NT_REQUIRE(loadTerrain({reinterpret_cast<const u8*>(text.data()), text.size()}, load, painting));
    NT_EXPECT(painting.splat.weight(3, 3, 0) == 1.0f && painting.splat.weight(30, 3, 1) == 1.0f);
}
