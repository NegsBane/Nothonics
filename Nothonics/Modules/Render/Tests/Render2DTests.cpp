#include <Nothonics/Render/BitmapFont.h>
#include <Nothonics/Render/Lighting2D.h>
#include <Nothonics/Render/SpriteBatch.h>
#include <Nothonics/Test/Test.h>

#if !defined(__wasm__)
#include "RenderTestUtil.h"
#endif

using namespace nt;
using namespace nt::render;

NT_TEST(Render2D, TextFitsItsWidth) {
    const char* help = "SPACE drop   R reset   ESC menu"; // 31 characters: 185 pixels
    NT_EXPECT_EQ(fitText(help, 1000.0f, 4.0f), 4.0f);
    NT_EXPECT_EQ(fitText(help, 600.0f, 4.0f), 3.0f);
    NT_EXPECT_EQ(fitText(help, 100.0f, 4.0f), 1.0f);
    NT_EXPECT_EQ(fitText("", 100.0f, 4.0f), 4.0f);
    NT_EXPECT(wrapText(help, 185.0f, 1.0f).view() == StringView(help));
    NT_EXPECT(wrapText(help, 184.0f, 1.0f).view() == StringView("SPACE drop   R reset\nESC menu"));
    NT_EXPECT(wrapText(help, 100.0f, 1.0f).view() == StringView("SPACE drop\nR reset\nESC menu"));
    NT_EXPECT(wrapText("one two\n\nthree four", 35.0f, 1.0f).view() == StringView("one\ntwo\n\nthree\nfour"));
    NT_EXPECT(wrapText("enormous a b", 20.0f, 1.0f).view() == StringView("enormous\na b"));
}

NT_TEST(Render2D, TileMapsAndSolidAreas) {
    TileMap map(8, 6);
    u32 version = 0, first = 0, end = 0;
    NT_EXPECT(map.changes(version, first, end) && first == 0 && end == 6);
    NT_EXPECT(!map.changes(version, first, end));
    map.set(3, 2, tile(5, kTileFlipX));
    map.set(4, 4, tile(6));
    map.set(4, 4, tile(6));
    map.set(8, 0, tile(6)); // outside
    NT_EXPECT(map.changes(version, first, end) && first == 2 && end == 5);
    NT_EXPECT(tilePicture(map.at(3, 2)) == 5 && (map.at(3, 2) & kTileFlipX) && map.at(8, 0) == kNoTile && map.at(0, 6) == kNoTile);
    // An L, a hole, and a kind that is not solid.
    map.fill({0, 0, 8, 6}, kNoTile);
    map.fill({0, 0, 2, 6}, tile(1));
    map.fill({0, 4, 8, 2}, tile(1));
    map.set(5, 0, tile(2));
    map.set(4, 4, kNoTile);
    Array<TileRectangle> areas;
    map.solidAreas([](Tile t) { return tilePicture(t) == 1; }, areas);
    u32 covered[48] = {};
    for (const TileRectangle& r : areas) {
        for (u32 y = r.y; y < r.y + r.height; ++y) {
            for (u32 x = r.x; x < r.x + r.width; ++x) ++covered[y * 8 + x];
        }
    }
    for (u32 i = 0; i < 48; ++i) NT_EXPECT_EQ(covered[i], tilePicture(map.at(i % 8, i / 8)) == 1 && map.at(i % 8, i / 8) != kNoTile ? 1u : 0u);
    NT_EXPECT(areas.size() <= 4);
}

NT_TEST(Render2D, ShadowsByAngle) {
    f32 reach[kShadowAngles2D];
    const auto at = [&](f32 angle) { return reach[static_cast<u32>((angle + kPi) / kTwoPi * static_cast<f32>(kShadowAngles2D)) % kShadowAngles2D]; };
    // A wall on the left, across the seam of the angles, and a box on the right.
    const ShadowCaster2D casters[] = {ShadowCaster2D::line({-2, -1}, {-2, 1}), ShadowCaster2D::box({3, 0}, {0.5f, 0.5f})};
    castShadows2D({}, 10.0f, casters, reach);
    NT_EXPECT_NEAR(at(kPi - 0.001f), 2.0f, 0.01f);
    NT_EXPECT_NEAR(at(-kPi + 0.001f), 2.0f, 0.01f);
    NT_EXPECT_NEAR(at(kPi - 0.4f), 2.0f / cos(0.4f), 0.02f);
    NT_EXPECT(at(kPi - 0.6f) > 1e5f && at(kHalfPi) > 1e5f);
    NT_EXPECT_NEAR(at(0.001f), 3.5f, 0.01f); // the far side: the box itself is lit
    ShadowCaster2D dark = casters[1];
    dark.lit = false;
    castShadows2D({}, 10.0f, {&dark, 1}, reach);
    NT_EXPECT_NEAR(at(0.001f), 2.5f, 0.01f);
    castShadows2D({3, 0}, 10.0f, {&dark, 1}, reach); // from inside of it
    NT_EXPECT(at(0.0f) > 1e5f);
    castShadows2D({-20, 0}, 10.0f, casters, reach); // too far away
    NT_EXPECT(at(0.0f) > 1e5f);
}

#if !defined(__wasm__)

using namespace rendertest;

NT_TEST(Render2D, TilesAmongSprites) {
    Gpu gpu;
    if (!gpu) return;
    SpriteBatch sprites;
    NT_REQUIRE(static_cast<bool>(sprites.initialize(gpu.device, 1024, rhi::Format::RGBA8Srgb)));
    // Three pictures of 4 x 4 with a margin and spacing that must never be seen: red; green; blue with a white corner.
    Image picture;
    picture.width = 1 + 4 + 2 + 4 + 2 + 4 + 1;
    picture.height = 6;
    picture.pixels.resize(picture.width * picture.height * 4);
    for (u32 y = 0; y < 6; ++y) {
        for (u32 x = 0; x < picture.width; ++x) {
            const bool inside = y > 0 && y < 5 && x > 0 && x < 17 && (x - 1) % 6 < 4;
            const u32 number = (x - 1) / 6;
            const bool corner = number == 2 && (x - 1) % 6 < 2 && y < 3;
            u8* p = picture.at(x, y);
            for (u32 c = 0; c < 3; ++c) p[c] = !inside ? (c == 1 ? 0 : 255) : corner || c == number ? 255 : 0;
            p[3] = 255;
        }
    }
    TileSet set;
    set.tileWidth = set.tileHeight = 4;
    set.margin = 1;
    set.spacing = 2;
    set.animations.push({0, 2, 10.0f});
    TileMap map(4, 4);
    map.fill({0, 0, 4, 4}, tile(0));
    map.set(0, 0, tile(2));
    map.set(1, 0, tile(2, kTileFlipX));
    map.set(2, 0, tile(2, kTileFlipY));
    map.set(3, 0, tile(2, kTileFlipX | kTileFlipDiagonal));
    map.set(3, 3, kNoTile);
    rhi::Texture* target = makeTarget(gpu.device, 128, 128);
    Image white;
    white.width = white.height = 1;
    white.pixels.resize(4);
    for (u8& p : white.pixels) p = 255;
    const SpriteTexture plain = sprites.addTexture(white, true);
    rhi::ResourceState state = rhi::ResourceState::Undefined;
    Image image;
    for (u32 variant = 0; variant < 4; ++variant) { // pixels or smooth; world or screen
        set.texture = sprites.addTexture(picture, variant % 2 == 0);
        rhi::CommandList* cmd = rhi::beginFrame(gpu.device);
        rhi::cmdBarrier(cmd, rhi::TextureBarrier{target, state, rhi::ResourceState::ColorAttachment});
        state = rhi::ResourceState::ColorAttachment;
        const rhi::ColorAttachment color{rhi::textureView(target), rhi::LoadOp::Clear, rhi::StoreOp::Store, {0, 0, 0, 1}};
        rhi::RenderingDesc pass;
        pass.colors = {&color, 1};
        rhi::cmdBeginRendering(cmd, pass);
        sprites.beginFrame();
        const bool screen = variant >= 2;
        if (screen) sprites.beginScreen({128, 128});
        else sprites.begin(Camera2D{{0, 0}, 4.0f}, {128, 128});
        map.set(2, 2, tile(variant % 2)); // changes between frames
        TileMapPlace place;
        place.origin = screen ? Vec2{0, 0} : Vec2{-2, 2};
        place.tileSize = screen ? Vec2{32, 32} : Vec2{1, 1};
        place.layer = 1.0f;
        place.time = 0.05; // the first picture still
        Sprite s; // one behind the tiles, one in their layer
        s.position = screen ? Vec2{112, 112} : Vec2{1.5f, -1.5f};
        s.size = screen ? Vec2{64, 64} : Vec2{2, 2};
        sprites.draw(plain, s);
        s.position = screen ? Vec2{48, 80} : Vec2{-0.5f, -0.5f};
        s.size = screen ? Vec2{16, 16} : Vec2{0.5f, 0.5f};
        s.layer = 1.0f;
        sprites.draw(plain, s);
        sprites.drawTiles(map, set, place);
        sprites.render(cmd);
        rhi::cmdEndRendering(cmd);
        rhi::endFrame(gpu.device);
        rhi::waitIdle(gpu.device);
        NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image));
        savePng(image, String::format("tiles_%u", variant).cStr());
        NT_EXPECT_GOLDEN(image, String::format("tiles_%u", variant).cStr());
        const auto is = [&](u32 x, u32 y, u32 r, u32 g, u32 b) {
            const u8* p = image.at(x, y);
            const bool ok = abs(static_cast<i32>(p[0]) - static_cast<i32>(r)) < 4 && abs(static_cast<i32>(p[1]) - static_cast<i32>(g)) < 4 && abs(static_cast<i32>(p[2]) - static_cast<i32>(b)) < 4;
            if (!ok) NT_LOG_INFO("RenderTests", "Tiles %u: pixel %u,%u is %u,%u,%u", variant, x, y, p[0], p[1], p[2]);
            return ok;
        };
        NT_EXPECT(is(4, 4, 255, 255, 255) && is(28, 28, 0, 0, 255) && is(28, 4, 0, 0, 255) && is(4, 28, 0, 0, 255));
        NT_EXPECT(is(60, 4, 255, 255, 255) && is(36, 4, 0, 0, 255));
        NT_EXPECT(is(68, 28, 255, 255, 255) && is(68, 4, 0, 0, 255));
        NT_EXPECT(is(124, 4, 255, 255, 255) && is(100, 28, 0, 0, 255));
        NT_EXPECT(is(1, 33, 255, 0, 0) && is(31, 63, 255, 0, 0)); // up to the edges: nothing of the spacing
        NT_EXPECT(variant % 2 == 0 ? is(80, 80, 255, 0, 0) : is(80, 80, 0, 255, 0));
        NT_EXPECT(is(112, 112, 255, 255, 255)); // the sprite behind, where there is no tile
        NT_EXPECT(is(100, 90, 255, 0, 0));      // and not where there is
        NT_EXPECT(is(48, 80, 255, 255, 255));   // the one in front
        sprites.removeTexture(set.texture);
    }
    rhi::destroyTexture(gpu.device, target);
    sprites.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

NT_TEST(Render2D, LightsWithSoftShadows) {
    Gpu gpu;
    if (!gpu) return;
    Lighting2D lighting;
    NT_REQUIRE(static_cast<bool>(lighting.initialize(gpu.device, rhi::Format::RGBA8Srgb)));
    rhi::Texture* target = makeTarget(gpu.device, 256, 256);
    rhi::ResourceState state = rhi::ResourceState::Undefined;
    Image image;
    const auto draw = [&](Span<const Light2D> lights, Span<const ShadowCaster2D> casters, f32 ambient) {
        rhi::CommandList* cmd = rhi::beginFrame(gpu.device);
        lighting.begin(Camera2D{{0, 0}, 16.0f}, {256, 256}, {ambient, ambient, ambient, 1}, 1.0f);
        for (const Light2D& l : lights) lighting.add(l);
        for (const ShadowCaster2D& c : casters) lighting.addCaster(c);
        lighting.prepare(cmd);
        rhi::cmdBarrier(cmd, rhi::TextureBarrier{target, state, rhi::ResourceState::ColorAttachment});
        state = rhi::ResourceState::ColorAttachment;
        const rhi::ColorAttachment color{rhi::textureView(target), rhi::LoadOp::Clear, rhi::StoreOp::Store, {0.25f, 0.25f, 0.25f, 1}};
        rhi::RenderingDesc pass;
        pass.colors = {&color, 1};
        rhi::cmdBeginRendering(cmd, pass);
        lighting.render(cmd);
        rhi::cmdEndRendering(cmd);
        rhi::endFrame(gpu.device);
        rhi::waitIdle(gpu.device);
        return captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image);
    };
    // Light at a place, 1: as drawn.
    const auto at = [&](f32 x, f32 y) { return srgbToLinear(static_cast<f32>(image.at(static_cast<u32>((x + 8.0f) * 16.0f), static_cast<u32>((8.0f - y) * 16.0f))[0]) / 255.0f) * 4.0f; };
    NT_REQUIRE(draw({}, {}, 1.0f));
    NT_EXPECT_NEAR(at(0, 0), 1.0f, 0.03f);
    NT_REQUIRE(draw({}, {}, 0.5f));
    NT_EXPECT_NEAR(at(0, 0), 0.5f, 0.03f);
    Light2D lamp;
    lamp.position = {-4, 0};
    lamp.radius = 10.0f;
    lamp.intensity = 1.5f;
    lamp.size = 0.5f;
    const ShadowCaster2D box = ShadowCaster2D::box({0, 0}, {0.5f, 1.0f});
    NT_REQUIRE(draw({&lamp, 1}, {&box, 1}, 0.0f));
    savePng(image, "light2d");
    NT_EXPECT_GOLDEN(image, "light2d");
    NT_EXPECT_NEAR(at(-4, 0), 1.5f, 0.05f);
    NT_EXPECT_NEAR(at(-4, 5), 0.75f, 0.05f); // halfway
    NT_EXPECT(at(0, 0) > 0.5f);              // the box is lit
    NT_EXPECT(at(3, 0) < 0.01f);             // behind it is shadow
    NT_EXPECT_NEAR(at(0, 5), 0.44f, 0.05f);
    NT_EXPECT(at(7.5f, 7.5f) < 0.01f);       // out of reach
    // The edge of the shadow is wider far from the box.
    const auto edge = [&](f32 x) {
        u32 between = 0;
        for (f32 y = 0.5f; y < 5.0f; y += 1.0f / 16.0f) {
            const f32 open = 1.5f * [&] { const f32 inside = 1.0f - length(Vec2{x + 4.0f, y}) / 10.0f; return inside * inside * (3.0f - 2.0f * inside); }();
            between += at(x, y) > open * 0.08f && at(x, y) < open * 0.92f ? 1 : 0;
        }
        return between;
    };
    const u32 near = edge(0.8f), far = edge(3.5f);
    NT_LOG_INFO("RenderTests", "Edges of the shadow: %u pixels near the box, %u farther away", near, far);
    NT_EXPECT(far > near + 3);
    // A cone upwards, red; two lights add up, to twice the picture at most.
    Light2D spot;
    spot.radius = 8.0f;
    spot.color = {1, 0, 0, 1};
    spot.angle = 0.5f;
    spot.shadows = false;
    NT_REQUIRE(draw({&spot, 1}, {&box, 1}, 0.0f));
    NT_EXPECT(at(0, 3) > 0.4f && at(3, 3) < 0.01f && at(0, -3) < 0.01f && image.at(128, 80)[1] < 5);
    lamp.intensity = 5.0f;
    NT_REQUIRE(draw({&lamp, 1}, {}, 0.0f));
    NT_EXPECT_NEAR(at(-4, 0), 2.0f, 0.06f);
    rhi::destroyTexture(gpu.device, target);
    lighting.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

#endif
