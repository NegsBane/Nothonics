#if !defined(__wasm__)

#include "RenderTestUtil.h"
#include <Nothonics/Render/Water.h>

using namespace rendertest;

namespace {

// The test scene in a renderer of its own, drawn again and again with other settings.
struct StyleStage {
    static constexpr u32 kWidth = 640, kHeight = 360;
    TestScene t; // goes before the device does
    Renderer renderer;
    rhi::Texture* target = nullptr;

    bool start(rhi::Device* device, bool meshlets) {
        if (!t.build(device, 7, meshlets) || !renderer.initialize(device, {rhi::Format::RGBA8Srgb})) return false;
        renderer.settings.manualEv100 = 14.0f;
        renderer.settings.autoExposure = false;
        target = makeTarget(device, kWidth, kHeight);
        return target != nullptr;
    }
    bool draw(ArtStyle style, Image& image, const char* name, u32 frames = 4) {
        renderer.settings.style = style;
        renderFrames(renderer.device(), renderer, t.scene, t.camera, target, frames);
        if (!captureTexture(renderer.device(), target, rhi::ResourceState::ColorAttachment, image)) return false;
        savePng(image, name);
        return true;
    }
    void stop() {
        rhi::destroyTexture(renderer.device(), target);
        renderer.shutdown();
    }
};

u32 pixelsApart(const Image& a, const Image& b, f32 by) {
    u32 count = 0;
    for (u32 y = 0; y < a.height; ++y) {
        for (u32 x = 0; x < a.width; ++x) count += abs(brightness(a, x, y) - brightness(b, x, y)) > by;
    }
    return count;
}

} // namespace

NT_TEST(RenderStyle, Names) {
    for (u32 i = 0; i < kArtStyles; ++i) {
        ArtStyle found = ArtStyle::Realistic;
        NT_EXPECT(findArtStyle(artStyleName(static_cast<ArtStyle>(i)), found) && found == static_cast<ArtStyle>(i));
    }
    ArtStyle style = ArtStyle::Realistic;
    NT_EXPECT(findArtStyle("aNIME", style) && style == ArtStyle::Anime);
    NT_EXPECT(!findArtStyle("Oil", style) && !findArtStyle("", style) && style == ArtStyle::Anime);
    NT_EXPECT(RenderSettings{}.style == ArtStyle::Realistic);
}

// Every way to draw gives the same drawn picture, and switching back leaves nothing of it behind.
NT_TEST(RenderStyle, AnimeInEveryPath) {
    Gpu gpu;
    if (!gpu) return;
    const rhi::Features& features = rhi::deviceInfo(gpu.device).features;
    StyleStage s;
    NT_REQUIRE(s.start(gpu.device, features.meshShaders));
    s.renderer.settings.taa = false; // each picture stands alone
    Image before, anime, other;
    NT_REQUIRE(s.draw(ArtStyle::Realistic, before, "style_realistic"));
    NT_REQUIRE(s.draw(ArtStyle::Anime, anime, "style_anime"));
    NT_EXPECT(pixelsApart(before, anime, 0.05f) > before.width * before.height / 20);
    NT_REQUIRE(s.draw(ArtStyle::Realistic, other, "style_realistic_again"));
    NT_EXPECT(pixelsApart(before, other, 0.02f) < 200u); // shadows have noise

    s.renderer.settings.path = RenderPath::Deferred;
    NT_REQUIRE(s.draw(ArtStyle::Anime, other, "style_anime_deferred"));
    NT_EXPECT(pixelsApart(anime, other, 0.1f) < 1200u);
    if (features.localRead) {
        s.renderer.settings.path = RenderPath::TiledDeferred;
        NT_REQUIRE(s.draw(ArtStyle::Anime, other, "style_anime_tiled"));
        NT_EXPECT(pixelsApart(anime, other, 0.1f) < 1200u);
    }
    s.renderer.settings.path = RenderPath::Forward;
    if (features.meshShaders) {
        s.renderer.settings.meshShaders = true;
        NT_REQUIRE(s.draw(ArtStyle::Anime, other, "style_anime_meshlets"));
        NT_EXPECT(pixelsApart(anime, other, 0.1f) < 1200u);
        s.renderer.settings.meshShaders = false;
    }
    s.renderer.settings.msaa = true;
    NT_REQUIRE(s.draw(ArtStyle::Anime, other, "style_anime_msaa"));
    s.renderer.settings.msaa = false;
    s.renderer.settings.taa = true;
    NT_REQUIRE(s.draw(ArtStyle::Anime, other, "style_anime_taa", 12));
    NT_EXPECT_GOLDEN(other, "anime");
    s.stop();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

// Lines darken the edges of things and nothing else.
NT_TEST(RenderStyle, LinesAreWhereThingsEnd) {
    Gpu gpu;
    if (!gpu) return;
    StyleStage s;
    NT_REQUIRE(s.start(gpu.device, false));
    s.renderer.settings.taa = false;
    s.renderer.settings.shadows = ShadowMode::Off;
    Image with, without;
    NT_REQUIRE(s.draw(ArtStyle::Anime, with, "style_lines"));
    s.renderer.settings.anime.lineWidth = 0.0f;
    NT_REQUIRE(s.draw(ArtStyle::Anime, without, "style_no_lines"));
    u32 darker = 0, brighter = 0;
    for (u32 y = 0; y < with.height; ++y) {
        for (u32 x = 0; x < with.width; ++x) {
            const f32 change = brightness(with, x, y) - brightness(without, x, y);
            darker += change < -0.05f, brighter += change > 0.05f;
        }
    }
    NT_LOG_INFO("RenderTests", "Lines: %u pixels darker, %u brighter", darker, brighter);
    NT_EXPECT(darker > 500u && darker < with.width * with.height / 12);
    NT_EXPECT(brighter < 20u);
    // The middle of the sphere in the middle has none
    NT_EXPECT(abs(brightness(with, 320, 180) - brightness(without, 320, 180)) < 0.02f);
    s.stop();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

// A material with a picture of tufts is drawn in them, in this style only, and the same in every path.
NT_TEST(RenderStyle, HairIsDrawnInTufts) {
    Gpu gpu;
    if (!gpu) return;
    StyleStage s;
    NT_REQUIRE(s.start(gpu.device, false));
    s.renderer.settings.taa = false;
    // A coat of one gray, whose tufts are light on the left and dark on the right
    Image coat, tufts;
    Image* const images[] = {&coat, &tufts};
    for (Image* const image : images) image->width = image->height = 64, image->channels = 4, image->pixels.resize(64 * 64 * 4);
    for (u32 y = 0; y < 64; ++y) {
        for (u32 x = 0; x < 64; ++x) {
            const u8 colors[] = {120, 120, 120, 255}, numbers[] = {static_cast<u8>(x < 32 ? 220 : 60), 128, 0, 255};
            for (u32 c = 0; c < 4; ++c) coat.at(x, y)[c] = colors[c], tufts.at(x, y)[c] = numbers[c];
        }
    }
    MaterialDesc fur;
    fur.roughness = 0.9f;
    fur.baseColorTexture = s.t.scene.addTexture(coat, true);
    const MaterialId id = s.t.scene.addMaterial(fur);
    s.t.scene.addInstance(s.t.cube, id, trs({0, 1.5f, 2.0f}, 2.5f));
    Image plain, anime, real, other;
    NT_REQUIRE(s.draw(ArtStyle::Realistic, plain, "style_fur_plain"));
    fur.tuftTexture = s.t.scene.addTexture(tufts, false);
    s.t.scene.setMaterial(id, fur);
    NT_REQUIRE(s.draw(ArtStyle::Realistic, real, "style_fur_realistic"));
    NT_EXPECT(pixelsApart(plain, real, 0.02f) < 200u);
    NT_REQUIRE(s.draw(ArtStyle::Anime, anime, "style_fur"));
    // The front of the cube has both tones: its brightest pixels are far from its darkest
    f32 least = 1.0f, most = 0.0f;
    for (u32 x = 270; x < 370; x += 2) least = min(least, brightness(anime, x, 150)), most = max(most, brightness(anime, x, 150));
    NT_LOG_INFO("RenderTests", "Tufts: from %.2f to %.2f", static_cast<f64>(least), static_cast<f64>(most));
    NT_EXPECT(most > least * 1.4f);
    s.renderer.settings.path = RenderPath::Deferred;
    NT_REQUIRE(s.draw(ArtStyle::Anime, other, "style_fur_deferred"));
    NT_EXPECT(pixelsApart(anime, other, 0.1f) < 1200u);
    s.renderer.settings.path = RenderPath::Forward;
    // Painted whole: the picture says how bright each half is, whatever the coat has there
    for (u32 y = 0; y < 64; ++y) {
        for (u32 x = 0; x < 64; ++x) tufts.at(x, y)[0] = static_cast<u8>(x < 32 ? 190 : 126), tufts.at(x, y)[3] = 128;
    }
    fur.tuftTexture = s.t.scene.addTexture(tufts, false);
    s.t.scene.setMaterial(id, fur);
    NT_REQUIRE(s.draw(ArtStyle::Anime, other, "style_fur_painted"));
    least = 1.0f, most = 0.0f;
    for (u32 x = 270; x < 370; x += 2) least = min(least, brightness(other, x, 150)), most = max(most, brightness(other, x, 150));
    NT_LOG_INFO("RenderTests", "Painted: from %.2f to %.2f", static_cast<f64>(least), static_cast<f64>(most));
    NT_EXPECT(most > least * 1.6f);
    s.stop();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

// Clouds are only in the picture of the computed sky: the light stays, and so does a sky that the game has painted itself.
NT_TEST(RenderStyle, CloudsAreOnlySeen) {
    Gpu gpu;
    if (!gpu) return;
    StyleStage s;
    NT_REQUIRE(s.start(gpu.device, false));
    s.renderer.settings.taa = s.renderer.settings.bloom = false; // (clouds glow a little into what is beside them)
    s.t.camera.lookAt({0.0f, 4.0f, 0.0f});
    const auto apart = [](const Image& a, const Image& b, u32 from, u32 to) {
        u32 count = 0;
        for (u32 y = from; y < to; ++y) {
            for (u32 x = 0; x < a.width; ++x) count += abs(brightness(a, x, y) - brightness(b, x, y)) > 0.02f;
        }
        return count;
    };
    Image real, clear, many, again;
    NT_REQUIRE(s.draw(ArtStyle::Realistic, real, "style_sky_realistic"));
    s.renderer.settings.anime.clouds = 0.0f;
    NT_REQUIRE(s.draw(ArtStyle::Anime, clear, "style_sky_clear"));
    s.renderer.settings.anime.clouds = 1.0f;
    NT_REQUIRE(s.draw(ArtStyle::Anime, many, "style_sky_clouds"));
    NT_EXPECT(apart(clear, many, 0, 120) > clear.width * 20u);
    NT_EXPECT(apart(clear, many, 300, clear.height) < 400u); // the ground; shadows have noise
    NT_REQUIRE(s.draw(ArtStyle::Realistic, again, "style_sky_realistic_again"));
    NT_EXPECT(pixelsApart(real, again, 0.02f) < 200u);
    // A grey roof of clouds, as a game sets it for rain
    Image grey;
    grey.width = 16, grey.height = 8, grey.channels = 3, grey.type = asset::SampleType::F32;
    grey.pixels.resize(16 * 8 * 12);
    for (u32 y = 0; y < 8; ++y) {
        for (u32 x = 0; x < 16; ++x) *reinterpret_cast<Vec3*>(grey.at(x, y)) = Vec3{6000.0f, 6500.0f, 7000.0f};
    }
    NT_REQUIRE(s.t.scene.setSkybox(grey));
    NT_REQUIRE(s.draw(ArtStyle::Anime, many, "style_sky_grey"));
    NT_EXPECT(abs(brightness(many, 40, 20) - brightness(many, 600, 100)) < 0.03f);
    s.stop();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

// Water in the drawn style: the same waves, from above and from inside.
NT_TEST(RenderStyle, WaterIsPainted) {
    Gpu gpu;
    if (!gpu) return;
    StyleStage s;
    NT_REQUIRE(s.start(gpu.device, false));
    s.renderer.settings.taa = false;
    WaterRenderer water;
    NT_REQUIRE(water.initialize(s.renderer));
    WaterDesc desc;
    desc.center = {0.0f, 0.5f, 0.0f};
    desc.size = 80.0f;
    makeSea(desc.waves, SeaState{.height = 0.15f, .length = 4.0f});
    water.add(desc);
    water.setTime(3.0);
    s.renderer.addFeature(&water);
    Image real, painted, again;
    NT_REQUIRE(s.draw(ArtStyle::Realistic, real, "style_water_realistic"));
    NT_REQUIRE(s.draw(ArtStyle::Anime, painted, "style_water"));
    NT_EXPECT(pixelsApart(real, painted, 0.05f) > real.width * real.height / 20);
    NT_REQUIRE(s.draw(ArtStyle::Realistic, again, "style_water_realistic_again"));
    NT_EXPECT(pixelsApart(real, again, 0.02f) < 200u);
    s.t.camera.position = {0.0f, -0.6f, 6.0f};
    s.t.camera.lookAt({0.0f, 0.3f, 0.0f});
    NT_REQUIRE(s.draw(ArtStyle::Realistic, real, "style_water_below_realistic"));
    NT_REQUIRE(s.draw(ArtStyle::Anime, painted, "style_water_below"));
    s.renderer.removeFeature(&water);
    water.shutdown();
    s.stop();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

// Water that is no sea: a mesh with a material of water shows its bed, moves with the time and with the current, has rings, and
// where it sees no sky it takes no color from one. A sea that stands higher covers it.
NT_TEST(RenderStyle, WaterSheets) {
    Gpu gpu;
    if (!gpu) return;
    StyleStage s;
    NT_REQUIRE(s.start(gpu.device, false));
    s.renderer.settings.taa = false;
    geometry::Mesh sheet;
    constexpr u32 kAcross = 9;
    for (u32 y = 0; y < kAcross; ++y) {
        for (u32 x = 0; x < kAcross; ++x) {
            const f32 u = static_cast<f32>(x) - 4.0f, v = static_cast<f32>(y) - 4.0f;
            sheet.positions.push(Vec3{u, 0, v}), sheet.normals.push(Vec3{0, 1, 0}), sheet.tangents.push(Vec4{1, 0, 0, -1});
            sheet.uvs.push(Vec2{1.0f, 0.0f}), sheet.uvs2.push(Vec2{4.0f - max(abs(u), abs(v)), 1.0f});
        }
    }
    for (u32 y = 0; y + 1 < kAcross; ++y) {
        for (u32 x = 0; x + 1 < kAcross; ++x) {
            const u32 a = y * kAcross + x;
            sheet.indices.pushAll(a, a + kAcross, a + 1), sheet.indices.pushAll(a + 1, a + kAcross, a + kAcross + 1);
        }
    }
    const MeshId mesh = s.t.scene.addMesh(sheet, "Sheet");
    WaterSheetLook look;
    look.told = true;
    const MaterialId id = s.t.scene.addMaterial(waterSheet(look));
    NT_EXPECT(s.t.scene.hasWater());
    WaterRenderer water;
    NT_REQUIRE(water.initialize(s.renderer));
    NT_EXPECT(water.drawsWater());
    s.renderer.addFeature(&water);
    Image bare, wet, later, ringed, dark, frozen, covered;
    water.setTime(3.0);
    NT_REQUIRE(s.draw(ArtStyle::Anime, bare, "style_sheet_none"));
    s.t.scene.addInstance(mesh, id, trs({0, 0.6f, 0}, 1.0f));
    constexpr ArtStyle kStyles[] = {ArtStyle::Realistic, ArtStyle::PixelArt, ArtStyle::Anime}; // (the last one stays in `wet`)
    for (const ArtStyle style : kStyles) NT_REQUIRE(s.draw(style, wet, style == ArtStyle::Anime ? "style_sheet" : style == ArtStyle::PixelArt ? "style_sheet_pixels" : "style_sheet_realistic"));
    const u32 seen = pixelsApart(bare, wet, 0.03f);
    NT_EXPECT(seen > wet.width * wet.height / 12);
    water.setTime(3.6);
    NT_REQUIRE(s.draw(ArtStyle::Anime, later, "style_sheet_later"));
    NT_EXPECT(pixelsApart(wet, later, 0.03f) > seen / 40);
    water.setTime(3.0);
    const WaterRing ring{{0.0f, 2.0f}, 0.8f, 1.0f};
    water.setRings(Span<const WaterRing>(&ring, 1));
    NT_REQUIRE(s.draw(ArtStyle::Anime, ringed, "style_sheet_ring"));
    NT_EXPECT(pixelsApart(wet, ringed, 0.02f) > 40u);
    water.setRings({});
    look.ice = 1.0f;
    s.t.scene.setMaterial(id, waterSheet(look));
    NT_REQUIRE(s.draw(ArtStyle::Anime, frozen, "style_sheet_ice"));
    NT_EXPECT(pixelsApart(wet, frozen, 0.05f) > seen / 20);
    look.ice = 0.0f, look.sky = 0.0f;
    s.t.scene.setMaterial(id, waterSheet(look));
    NT_REQUIRE(s.draw(ArtStyle::Anime, dark, "style_sheet_cave"));
    f64 blue[2] = {};
    for (u32 y = 0; y < wet.height; ++y) {
        for (u32 x = 0; x < wet.width; ++x) blue[0] += static_cast<f64>(wet.at(x, y)[2]), blue[1] += static_cast<f64>(dark.at(x, y)[2]);
    }
    NT_EXPECT(blue[1] < blue[0]);
    WaterDesc sea;
    sea.center = {0.0f, 1.0f, 0.0f}, sea.size = 80.0f;
    water.add(sea);
    NT_REQUIRE(s.draw(ArtStyle::Anime, covered, "style_sheet_under_a_sea"));
    s.renderer.removeFeature(&water);
    water.shutdown();
    s.stop();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

// What a material is drawn as (Drawn): plain cloth has no weave, and skin is the same in every path.
NT_TEST(RenderStyle, PlainAndSkin) {
    Gpu gpu;
    if (!gpu) return;
    StyleStage s;
    NT_REQUIRE(s.start(gpu.device, false));
    s.renderer.settings.taa = false;
    // A picture of broad stripes
    Image weave;
    weave.width = weave.height = 64, weave.channels = 4, weave.pixels.resize(64 * 64 * 4);
    for (u32 y = 0; y < 64; ++y) {
        for (u32 x = 0; x < 64; ++x) {
            const u8 light = x / 16 % 2 ? 200 : 60, colors[] = {light, light, light, 255};
            for (u32 c = 0; c < 4; ++c) weave.at(x, y)[c] = colors[c];
        }
    }
    MaterialDesc cloth;
    cloth.roughness = 0.9f;
    cloth.baseColorTexture = s.t.scene.addTexture(weave, true);
    const MaterialId id = s.t.scene.addMaterial(cloth);
    s.t.scene.addInstance(s.t.cube, id, trs({0, 1.5f, 2.0f}, 2.5f));
    const auto spread = [](const Image& image) {
        f32 least = 1.0f, most = 0.0f;
        for (u32 x = 270; x < 370; x += 2) least = min(least, brightness(image, x, 150)), most = max(most, brightness(image, x, 150));
        return most - least;
    };
    Image real, again, anime, other;
    NT_REQUIRE(s.draw(ArtStyle::Realistic, real, "style_cloth_realistic"));
    NT_REQUIRE(s.draw(ArtStyle::Anime, anime, "style_cloth_shapes"));
    const f32 striped = spread(anime);
    constexpr Drawn kKinds[] = {Drawn::Plain, Drawn::Skin};
    for (const Drawn drawn : kKinds) {
        cloth.drawn = drawn;
        s.t.scene.setMaterial(id, cloth);
        s.renderer.settings.path = RenderPath::Forward;
        NT_REQUIRE(s.draw(ArtStyle::Realistic, again, "style_cloth_realistic"));
        NT_EXPECT(pixelsApart(real, again, 0.02f) < 200u);
        NT_REQUIRE(s.draw(ArtStyle::Anime, anime, drawn == Drawn::Plain ? "style_cloth" : "style_skin"));
        if (drawn == Drawn::Plain) NT_EXPECT(spread(anime) < striped * 0.3f);
        s.renderer.settings.path = RenderPath::Deferred;
        NT_REQUIRE(s.draw(ArtStyle::Anime, other, drawn == Drawn::Plain ? "style_cloth_deferred" : "style_skin_deferred"));
        NT_EXPECT(pixelsApart(anime, other, 0.1f) < 1200u);
    }
    s.stop();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

// Pixel art: squares of one size and one color each, few colors, in every path, and nothing of it is left afterwards.
NT_TEST(RenderStyle, PixelArtIsSquaresOfFewColors) {
    Gpu gpu;
    if (!gpu) return;
    StyleStage s;
    NT_REQUIRE(s.start(gpu.device, false));
    Image before, first, again, other;
    s.renderer.settings.taa = false;
    NT_REQUIRE(s.draw(ArtStyle::Realistic, before, "style_pixel_before"));
    s.renderer.settings.taa = true; // which this style leaves out
    s.renderer.settings.pixel.rows = 90.0f; // of 360: squares of 4
    constexpr u32 kSquare = 4;
    const RenderPath paths[] = {RenderPath::Forward, RenderPath::Deferred};
    for (const RenderPath path : paths) {
        s.renderer.settings.path = path;
        NT_REQUIRE(s.draw(ArtStyle::PixelArt, other, path == RenderPath::Forward ? "style_pixel" : "style_pixel_deferred"));
        u32 uneven = 0;
        Array<u32> colors;
        for (u32 y = 0; y < other.height; ++y) {
            for (u32 x = 0; x < other.width; ++x) {
                const u8 *p = other.at(x, y), *corner = other.at(x / kSquare * kSquare, y / kSquare * kSquare);
                uneven += p[0] != corner[0] || p[1] != corner[1] || p[2] != corner[2];
                if (x % kSquare || y % kSquare) continue;
                const u32 color = static_cast<u32>(p[0]) << 16 | static_cast<u32>(p[1]) << 8 | p[2];
                bool known = false;
                for (const u32 c : colors) known = known || c == color;
                if (!known) colors.push(color);
            }
        }
        NT_LOG_INFO("RenderTests", "Pixel art: %u colors, %u uneven pixels", colors.size(), uneven);
        NT_EXPECT_EQ(uneven, 0u);
        NT_EXPECT(colors.size() > 8u && colors.size() < 160u);
        if (path == RenderPath::Forward) first = other;
        else NT_EXPECT(pixelsApart(first, other, 0.1f) < 6000u); // some hundred squares
    }
    // The picture stands still while nothing moves
    s.renderer.settings.path = RenderPath::Forward;
    s.renderer.settings.pixel.drawn.clouds = 0.0f; // they drift
    NT_REQUIRE(s.draw(ArtStyle::PixelArt, first, "style_pixel_still"));
    NT_REQUIRE(s.draw(ArtStyle::PixelArt, again, "style_pixel_still_again", 7));
    // (The light of lamps differs by a rounding from frame to frame, in all styles: a square just between two shades may tip)
    NT_EXPECT(pixelsApart(first, again, 0.0f) < again.width * again.height / 200);
    NT_EXPECT_EQ(pixelsApart(first, again, 0.1f), 0u);
    NT_EXPECT_GOLDEN(again, "pixel_art");
    s.renderer.settings.taa = false;
    NT_REQUIRE(s.draw(ArtStyle::Realistic, other, "style_pixel_after"));
    NT_EXPECT(pixelsApart(before, other, 0.02f) < 200u);
    s.stop();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

// The outline of a marked thing lies on the same squares, also where the picture is no whole number of them wide.
NT_TEST(RenderStyle, PixelArtOutlinesInSquares) {
    Gpu gpu;
    if (!gpu) return;
    StyleStage s;
    NT_REQUIRE(s.start(gpu.device, false));
    s.renderer.settings.pixel.rows = 50.0f;
    constexpr u32 kSquare = 7;
    s.t.scene.outlines[1] = {{0, 1, 0, 1}, 2.0f, 0.0f, 0.0f};
    for (InstanceId i = 0; i < s.t.scene.instanceHighWater(); ++i) {
        if (s.t.scene.instanceAlive(i) && s.t.scene.instanceMesh(i) == s.t.sphere) s.t.scene.setInstanceOutline(i, 1);
    }
    NT_REQUIRE(s.t.scene.outlinedInstances() > 0u);
    Image image;
    NT_REQUIRE(s.draw(ArtStyle::PixelArt, image, "style_pixel_outlines"));
    u32 uneven = 0, green = 0;
    for (u32 y = 0; y < image.height; ++y) {
        for (u32 x = 0; x < image.width; ++x) {
            const u8 *p = image.at(x, y), *corner = image.at(x / kSquare * kSquare, y / kSquare * kSquare);
            uneven += p[0] != corner[0] || p[1] != corner[1] || p[2] != corner[2];
            green += p[0] == 0 && p[1] == 255 && p[2] == 0;
        }
    }
    NT_EXPECT_EQ(uneven, 0u);
    NT_EXPECT(green > kSquare * kSquare * 20);
    s.stop();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

#endif
