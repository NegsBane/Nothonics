#if !defined(__wasm__)

#include <Nothonics/Platform/Time.h>

#include "RenderTestUtil.h"
#include "ChoiceMaterial.material.h"
#include "TestMaterial.material.h"

using namespace rendertest;

namespace {

constexpr Vec3 kFront{0.0f, 0.0f, 3.0f}, kBack{0.0f, 0.0f, -3.0f};
constexpr u32 kRed = 1, kGreen = 2;

void testSides(test::Context& ntTestContext, rhi::Tier tier) {
    Stage s(tier, tier == rhi::Tier::Desktop);
    if (!s) return;
    const MeshId mesh = s.t.scene.addMesh(square(1.0f));
    MaterialDesc oneSided = s.flat({1, 0, 0, 1}), twoSided = s.flat({1, 0, 0, 1});
    twoSided.doubleSided = true;
    Mat4 mirror = trs(Stage::kCenter);
    mirror(0, 0) = -1.0f;
    const RenderPath paths[] = {RenderPath::Forward, RenderPath::Deferred, RenderPath::TiledDeferred, RenderPath::Forward};
    for (u32 variant = 0; variant < (tier == rhi::Tier::Desktop ? 4u : 3u); ++variant) {
        s.renderer.settings.path = paths[variant];
        s.renderer.settings.meshShaders = variant == 3;
        for (u32 transparent = 0; transparent < 2; ++transparent) {
            oneSided.transparent = twoSided.transparent = transparent == 1;
            const MaterialId one = s.t.scene.addMaterial(oneSided), two = s.t.scene.addMaterial(twoSided);
            const InstanceId instance = s.t.scene.addInstance(mesh, one, trs(Stage::kCenter));
            NT_REQUIRE(s.draw(kFront));
            NT_EXPECT_EQ(s.channels(Stage::kCenter), kRed);
            NT_REQUIRE(s.draw(kBack));
            NT_EXPECT(s.channels(Stage::kCenter) != kRed);
            // Mirrored, triangles wind the other way, but the same side faces the camera.
            s.t.scene.setTransform(instance, mirror);
            NT_REQUIRE(s.draw(kFront));
            NT_EXPECT_EQ(s.channels(Stage::kCenter), kRed);
            NT_REQUIRE(s.draw(kBack));
            NT_EXPECT(s.channels(Stage::kCenter) != kRed);
            s.t.scene.setInstanceMaterial(instance, two);
            NT_REQUIRE(s.draw(kBack));
            NT_EXPECT_EQ(s.channels(Stage::kCenter), kRed);
            s.t.scene.setTransform(instance, trs(Stage::kCenter));
            NT_REQUIRE(s.draw(kBack));
            NT_EXPECT_EQ(s.channels(Stage::kCenter), kRed);
            s.t.scene.removeInstance(instance);
            s.t.scene.removeMaterial(one);
            s.t.scene.removeMaterial(two);
        }
    }
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(s.gpu.device), 0u);
}

void testVertexColors(test::Context& ntTestContext, rhi::Tier tier) {
    Stage s(tier, tier == rhi::Tier::Desktop);
    if (!s) return;
    geometry::Mesh plain = square(1.0f), painted = square(1.0f);
    for (u32 v = 0; v < 4; ++v) painted.colors.push(Vec4{0.0f, 1.0f, 0.0f, 1.0f});
    const MeshId white = s.t.scene.addMesh(plain), green = s.t.scene.addMesh(painted);
    const MaterialId yellow = s.t.scene.addMaterial(s.flat({1, 1, 0, 1}));
    const RenderPath paths[] = {RenderPath::Forward, RenderPath::Deferred, RenderPath::TiledDeferred, RenderPath::Forward};
    for (u32 variant = 0; variant < (tier == rhi::Tier::Desktop ? 4u : 3u); ++variant) {
        s.renderer.settings.path = paths[variant];
        s.renderer.settings.meshShaders = variant == 3;
        InstanceId instance = s.t.scene.addInstance(white, yellow, trs(Stage::kCenter));
        NT_REQUIRE(s.draw(kFront));
        NT_EXPECT_EQ(s.channels(Stage::kCenter), kRed | kGreen);
        s.t.scene.removeInstance(instance);
        instance = s.t.scene.addInstance(green, yellow, trs(Stage::kCenter));
        NT_REQUIRE(s.draw(kFront));
        NT_EXPECT_EQ(s.channels(Stage::kCenter), kGreen);
        s.t.scene.removeInstance(instance);
    }
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(s.gpu.device), 0u);
}

// The sun shines on the front. Leaves are as bright from behind, other things are dark there.
void testLeaves(test::Context& ntTestContext, rhi::Tier tier) {
    Stage s(tier, tier == rhi::Tier::Desktop);
    if (!s) return;
    s.renderer.settings.manualEv100 = 14.0f;
    const MeshId mesh = s.t.scene.addMesh(square(1.0f));
    MaterialDesc desc;
    desc.baseColor = {0.5f, 0.5f, 0.5f, 1};
    desc.doubleSided = true;
    f32 seen[2][2];
    for (u32 leaf = 0; leaf < 2; ++leaf) {
        desc.leaf = leaf == 1;
        const InstanceId instance = s.t.scene.addInstance(mesh, s.t.scene.addMaterial(desc), trs(Stage::kCenter));
        for (u32 back = 0; back < 2; ++back) {
            NT_REQUIRE(s.draw(back ? kBack : kFront));
            const u8* const p = s.image.at(Stage::kWidth / 2, Stage::kHeight / 2);
            seen[leaf][back] = static_cast<f32>(p[0]) + static_cast<f32>(p[1]) + static_cast<f32>(p[2]);
        }
        s.t.scene.removeInstance(instance);
    }
    NT_EXPECT_NEAR(seen[1][0], seen[0][0], 6.0f);
    // (Reflections still depend on where one looks from.)
    NT_EXPECT(abs(seen[0][1] - seen[0][0]) > 100.0f);
    NT_EXPECT(abs(seen[1][1] - seen[1][0]) < abs(seen[0][1] - seen[0][0]) * 0.4f);
}

} // namespace

NT_TEST(RenderMaterials, VertexColorsBindless) { testVertexColors(ntTestContext, rhi::Tier::Desktop); }
NT_TEST(RenderMaterials, VertexColorsArrays) { testVertexColors(ntTestContext, rhi::Tier::Mobile); }
NT_TEST(RenderMaterials, LeavesBindless) { testLeaves(ntTestContext, rhi::Tier::Desktop); }
NT_TEST(RenderMaterials, SidesBindless) { testSides(ntTestContext, rhi::Tier::Desktop); }
NT_TEST(RenderMaterials, SidesArrays) { testSides(ntTestContext, rhi::Tier::Mobile); }

// Leaves right in front of a camera that follows somebody give way; a wall there does not, and leaves far away do not.
NT_TEST(RenderMaterials, PlantsNearTheCameraGiveWay) {
    Stage s(rhi::Tier::Desktop);
    if (!s) return;
    const MeshId mesh = s.t.scene.addMesh(square(1.0f));
    MaterialDesc desc = s.flat({1, 0, 0, 1});
    desc.plant = true;
    const MaterialId material = s.t.scene.addMaterial(desc);
    s.t.scene.addInstance(mesh, material, trs(Stage::kCenter));
    const RenderPath paths[] = {RenderPath::Forward, RenderPath::Deferred};
    for (const RenderPath path : paths) {
        s.renderer.settings.path = path;
        constexpr f32 kClearings[] = {0.0f, 0.1f, 100.0f};
        for (const f32 clearing : kClearings) {
            s.renderer.settings.plantClearing = clearing;
            NT_REQUIRE(s.draw(kFront));
            NT_EXPECT((s.channels(Stage::kCenter + Vec3{0.25f, 0.25f, 0.0f}) == kRed) == (clearing < 1.0f));
        }
        // And in the middle of the picture as far as the one that is looked at
        s.renderer.settings.plantClearing = 0.0f;
        for (u32 far = 0; far < 2; ++far) {
            s.renderer.settings.plantAisle = far ? 100.0f : 0.2f;
            NT_REQUIRE(s.draw(kFront));
            NT_EXPECT((s.channels(Stage::kCenter + Vec3{0.1f, 0.1f, 0.0f}) == kRed) == !far);
        }
        s.renderer.settings.plantAisle = 100.0f;
        desc.plant = false, s.t.scene.setMaterial(material, desc);
        NT_REQUIRE(s.draw(kFront));
        NT_EXPECT_EQ(s.channels(Stage::kCenter + Vec3{0.25f, 0.25f, 0.0f}), kRed);
        desc.plant = true, s.t.scene.setMaterial(material, desc);
        s.renderer.settings.plantAisle = 0.0f;
    }
}

// The cloth of a tent, an arch or a post gives way where it hides whom the camera follows, and only there: around them it stays,
// and so does what is behind them, a wall that nobody said it of, and all of it for a camera that follows nobody.
NT_TEST(RenderMaterials, ThingsBeforeTheOneWhoIsFollowedGiveWay) {
    Stage s(rhi::Tier::Desktop);
    if (!s) return;
    const MeshId mesh = s.t.scene.addMesh(square(4.0f));
    const MaterialId material = s.t.scene.addMaterial(s.flat({1, 0, 0, 1}));
    const InstanceId cloth = s.t.scene.addInstance(mesh, material, trs(Stage::kCenter));
    const Vec3 middle = Stage::kCenter + Vec3{0.1f, 0.1f, 0.0f}, side = Stage::kCenter + Vec3{1.8f, 0.0f, 0.0f}, behind = Stage::kCenter - Vec3{0, 0, 2.0f}, before = Stage::kCenter + Vec3{0, 0, 0.6f};
    s.renderer.settings.yieldTo = behind, s.renderer.settings.yieldAround = 1.0f;
    NT_REQUIRE(s.draw(kFront));
    NT_EXPECT_EQ(s.channels(middle), kRed); // a wall
    s.t.scene.setYields(cloth);
    const ArtStyle styles[] = {ArtStyle::Realistic, ArtStyle::Anime, ArtStyle::PixelArt};
    const RenderPath paths[] = {RenderPath::Forward, RenderPath::Deferred, RenderPath::Forward};
    for (u32 i = 0; i < 3; ++i) {
        s.renderer.settings.style = styles[i], s.renderer.settings.path = paths[i];
        s.renderer.settings.yieldTo = behind, s.renderer.settings.yieldAround = 1.0f;
        NT_REQUIRE(s.draw(kFront));
        NT_EXPECT(s.channels(middle) != kRed && s.channels(side) == kRed);
        s.renderer.settings.yieldTo = before;
        NT_REQUIRE(s.draw(kFront));
        NT_EXPECT_EQ(s.channels(middle), kRed);
        s.renderer.settings.yieldTo = behind, s.renderer.settings.yieldAround = 0.0f;
        NT_REQUIRE(s.draw(kFront));
        NT_EXPECT_EQ(s.channels(middle), kRed);
    }
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(s.gpu.device), 0u);
}

// The same square with the standard material and with a shader of its own, in every path.
NT_TEST(RenderMaterials, CustomShader) {
    Stage s(rhi::Tier::Desktop, true);
    if (!s) return;
    const MaterialShaderId shader = s.renderer.addMaterialShader(kTestMaterialMaterial, "Test material");
    NT_REQUIRE(shader != kStandardShader);
    const MeshId mesh = s.t.scene.addMesh(square(1.0f));
    MaterialDesc custom = s.flat({1, 0, 0, 1});
    custom.shader = shader;
    custom.alphaTest = true;
    custom.displacement = 10.0f;
    custom.custom[0] = {10.0f, 1.0f, 0.5f, 0.0f}; // 10 m up, one stripe, upper half cut away
    custom.custom[1] = {0.0f, 1.0f, 0.0f, 0.0f};
    const MaterialId plain = s.t.scene.addMaterial(s.flat({1, 0, 0, 1})), striped = s.t.scene.addMaterial(custom);
    const InstanceId standard = s.t.scene.addInstance(mesh, plain, trs(Stage::kCenter));
    s.t.scene.addInstance(mesh, striped, trs(Stage::kCenter));
    const Vec3 up = Stage::kCenter + Vec3{0.0f, 10.0f, 0.0f};
    const RenderPath paths[] = {RenderPath::Forward, RenderPath::Deferred, RenderPath::TiledDeferred, RenderPath::Forward};
    for (u32 variant = 0; variant < 4; ++variant) {
        s.renderer.settings.path = paths[variant];
        s.renderer.settings.meshShaders = variant == 3;
        NT_REQUIRE(s.draw(kFront, up));
        NT_EXPECT_EQ(s.channels(up + Vec3{-0.25f, -0.25f, 0.0f}), kRed);
        NT_EXPECT_EQ(s.channels(up + Vec3{0.25f, -0.25f, 0.0f}), kGreen);
        const u32 cut = s.channels(up + Vec3{0.25f, 0.25f, 0.0f});
        NT_EXPECT(cut != kRed && cut != kGreen);
        NT_REQUIRE(s.draw(kFront));
        NT_EXPECT_EQ(s.channels(Stage::kCenter + Vec3{0.25f, 0.25f, 0.0f}), kRed);
    }
    // Transparent, and in the shadow: the displaced square darkens the ground below only with its lower half.
    s.t.scene.removeInstance(standard);
    custom.transparent = true;
    s.t.scene.setMaterial(striped, custom);
    s.renderer.settings.path = RenderPath::Forward;
    NT_REQUIRE(s.draw(kFront, up));
    NT_EXPECT_EQ(s.channels(up + Vec3{0.25f, -0.25f, 0.0f}), kGreen);
    // Without its shader it is like all others: where it is, and as red as its color says.
    NT_EXPECT(s.t.scene.usesShader(shader));
    s.renderer.removeMaterialShader(shader);
    NT_REQUIRE(s.draw(kFront));
    NT_EXPECT_EQ(s.channels(Stage::kCenter + Vec3{0.25f, 0.25f, 0.0f}), kRed);
    // The places of removed ones are used again: a shader can change as often as one likes.
    for (u32 i = 0; i < 2 * kMaxMaterialShaders; ++i) {
        const MaterialShaderId next = s.renderer.addMaterialShader(kTestMaterialMaterial, "Test material");
        NT_REQUIRE(next == shader);
        if (i + 1 < 2 * kMaxMaterialShaders) s.renderer.removeMaterialShader(next);
    }
    NT_REQUIRE(s.draw(kFront, up));
    NT_EXPECT_EQ(s.channels(up + Vec3{0.25f, -0.25f, 0.0f}), kGreen);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(s.gpu.device), 0u);
}

// One mesh that shows two materials of the scene (NT_MATERIAL_CHOICE): each half is drawn as its own, in every path, and follows when
// that one changes, as when its pictures arrive.
NT_TEST(RenderMaterials, ShaderThatChoosesMaterials) {
    Stage s(rhi::Tier::Desktop, true);
    if (!s) return;
    const MaterialShaderId shader = s.renderer.addMaterialShader(kChoiceMaterialMaterial, "Choice");
    NT_REQUIRE(shader != kStandardShader);
    geometry::Mesh mesh = square(1.0f);
    for (const Vec3& p : mesh.positions) mesh.colors.push(p.x > 0.0f ? Vec4{1, 1, 1, 1} : Vec4{0, 0, 0, 1});
    const MaterialId red = s.t.scene.addMaterial(s.flat({1, 0, 0, 1})), green = s.t.scene.addMaterial(s.flat({0, 1, 0, 1}));
    MaterialDesc both = s.flat({0, 0, 1, 1});
    both.shader = shader, both.custom[0] = {static_cast<f32>(red), static_cast<f32>(green), 0.0f, 0.0f};
    s.t.scene.addInstance(s.t.scene.addMesh(mesh), s.t.scene.addMaterial(both), trs(Stage::kCenter));
    const Vec3 left = Stage::kCenter + Vec3{-0.3f, 0.1f, 0.0f}, right = Stage::kCenter + Vec3{0.3f, 0.1f, 0.0f};
    const RenderPath paths[] = {RenderPath::Forward, RenderPath::Deferred, RenderPath::TiledDeferred, RenderPath::Forward};
    for (u32 variant = 0; variant < 4; ++variant) {
        s.renderer.settings.path = paths[variant];
        s.renderer.settings.meshShaders = variant == 3;
        NT_REQUIRE(s.draw(kFront));
        NT_EXPECT(s.channels(left) == kRed && s.channels(right) == kGreen);
    }
    s.t.scene.setMaterial(green, s.flat({1, 0, 0, 1}));
    NT_REQUIRE(s.draw(kFront));
    NT_EXPECT_EQ(s.channels(right), kRed);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(s.gpu.device), 0u);
}

// While one level of detail replaces another, both are drawn, and together they cover every pixel once.
NT_TEST(RenderMaterials, LevelsOfDetailCrossFade) {
    Stage s(rhi::Tier::Desktop, true);
    if (!s) return;
    const geometry::Mesh mesh = square(1.0f);
    // The coarser level is the same square, a little nearer, so that the pixels tell which one they show.
    geometry::Mesh both = mesh;
    for (u32 i = 0; i < 4; ++i) {
        both.positions.push(mesh.positions[i] + Vec3{0.0f, 0.0f, 0.001f});
        both.normals.push(mesh.normals[i]);
        both.uvs.push(Vec2{mesh.uvs[i].x + 1.0f, mesh.uvs[i].y});
    }
    geometry::MeshLod lod;
    lod.indices.pushAll(4u, 5u, 6u, 4u, 6u, 7u);
    lod.error = 0.01f;
    const MeshId id = s.t.scene.addMesh(both, "Fading", Span<const geometry::MeshLod>(&lod, 1));
    // Left half of the texture red: the finer level; right half green: the coarser one.
    Image picture;
    picture.width = 256;
    picture.height = 256;
    picture.channels = 4;
    picture.pixels.resize(256 * 256 * 4);
    for (u32 y = 0; y < 256; ++y) {
        for (u32 x = 0; x < 256; ++x) {
            u8* p = picture.at(x, y);
            p[0] = x < 128 ? 255 : 0;
            p[1] = x < 128 ? 0 : 255;
            p[2] = 0;
            p[3] = 255;
        }
    }
    MaterialDesc material = s.flat({1, 1, 1, 1});
    material.baseColorTexture = s.t.scene.addTexture(picture, true);
    material.uvScale = 0.49f;
    s.t.scene.addInstance(id, s.t.scene.addMaterial(material), trs(Stage::kCenter));
    const RenderPath paths[] = {RenderPath::Forward, RenderPath::Deferred, RenderPath::Forward};
    for (u32 variant = 0; variant < 3; ++variant) {
        s.renderer.settings.path = paths[variant];
        s.renderer.settings.meshShaders = variant == 2;
        // Pixels of each color over the square, by distance: where the coarser level's error is one pixel, and beyond.
        const f32 pixelsPerUnit = abs(makeViewMatrices(s.t.camera, Stage::kWidth, Stage::kHeight, 0, false, nullptr).projection(1, 1)) * 0.5f * Stage::kHeight;
        const f32 begin = pixelsPerUnit * lod.error + length(Vec3{0.5f, 0.5f, 0.0f}); // from the bounds
        const f32 shares[] = {-0.1f, 0.25f, 0.5f, 0.75f, 1.1f};
        for (f32 share : shares) {
            NT_REQUIRE(s.draw({0.0f, 0.0f, begin + pixelsPerUnit * lod.error * 0.25f * share}));
            u32 red = 0, green = 0, other = 0;
            const ViewMatrices view = makeViewMatrices(s.t.camera, Stage::kWidth, Stage::kHeight, 0, false, nullptr);
            const Vec4 corner = view.viewProjection * Vec4{Stage::kCenter + Vec3{0.45f, 0.45f, 0.0f}, 1.0f};
            const u32 halfWidth = static_cast<u32>(corner.x / corner.w * 0.5f * Stage::kWidth), halfHeight = static_cast<u32>(corner.y / corner.w * 0.5f * Stage::kHeight);
            for (u32 y = Stage::kHeight / 2 - halfHeight; y < Stage::kHeight / 2 + halfHeight; ++y) {
                for (u32 x = Stage::kWidth / 2 - halfWidth; x < Stage::kWidth / 2 + halfWidth; ++x) {
                    const u8* p = s.image.at(x, y);
                    if (p[0] > 200 && p[1] < 100) ++red;
                    else if (p[1] > 200 && p[0] < 100) ++green;
                    else ++other;
                }
            }
            const f32 coarse = static_cast<f32>(green) / static_cast<f32>(max(red + green, 1u));
            NT_LOG_INFO("RenderTests", "Cross-fade at %.2f: %.3f coarser, %u pixels, %u uncovered", static_cast<f64>(share), static_cast<f64>(coarse), red + green, other);
            NT_EXPECT_EQ(other, 0u);
            NT_EXPECT_NEAR(coarse, saturate(share), 0.06f);
        }
    }
    s.renderer.settings.lodCrossFade = false;
    NT_REQUIRE(s.draw({0.0f, 0.0f, 3.0f}));
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(s.gpu.device), 0u);
}

// A texture whose levels have a color each: which one a wall shows tells what was streamed.
NT_TEST(RenderMaterials, TextureStreaming) {
    Stage s;
    if (!s || !rhi::deviceFeatures(s.gpu.device).bindless) return;
    platform::createDirectory("RenderTestOutput/Streaming");
    asset::Texture whole;
    whole.width = 1024;
    whole.height = 512;
    whole.mips = 11;
    whole.format = asset::TextureFormat::RGBA8;
    const u8 colors[4][4] = {{255, 0, 0, 255}, {0, 255, 0, 255}, {0, 0, 255, 255}, {0, 255, 255, 255}};
    for (u32 mip = 0; mip < 11; ++mip) {
        for (u32 i = 0; i < max(1024u >> mip, 1u) * max(512u >> mip, 1u); ++i) {
            for (u32 c = 0; c < 4; ++c) whole.data.push(colors[min(mip, 3u)][c]);
        }
    }
    asset::Texture small = whole;
    Array<Array<u8>> levels;
    NT_REQUIRE(asset::splitLevels(small, 128, levels));
    NT_REQUIRE(levels.size() == 3 && small.width == 128 && small.height == 64 && small.mips == 8);
    Array<u8> file;
    asset::encodeDds(small, file);
    asset::Texture back;
    NT_REQUIRE(asset::decodeDds(file, back) && back.streamedMips == 3 && back.fullWidth == 1024 && back.fullHeight == 512);
    for (u32 mip = 0; mip < 3; ++mip) platform::writeFile(String::format("RenderTestOutput/Streaming/Wall.dds.mip%u", mip).cStr(), levels[mip].data(), levels[mip].size());
    asset::AssetManager assets;
    asset::registerLoaders(assets);
    NT_REQUIRE(assets.mountDirectory("RenderTestOutput/Streaming"));
    TexturePool& pool = s.t.scene.textures();
    pool.setAssets(&assets);
    back.levelPath = String("Wall.dds");
    const TextureId texture = s.t.scene.addTexture(back, "Streamed"), other = s.t.scene.addTexture(back, "Another");
    NT_REQUIRE(texture != kNoTexture && other != kNoTexture);
    MaterialDesc wall = s.flat({0.8f, 0.8f, 0.8f, 1});
    wall.baseColorTexture = texture;
    const InstanceId instance = s.t.scene.addInstance(s.t.scene.addMesh(square(1.0f)), s.t.scene.addMaterial(wall), trs(Stage::kCenter, 4.0f));
    auto settle = [&](f32 distance) {
        for (u32 i = 0; i < 200; ++i) {
            if (!s.draw({0, 0, distance}, Stage::kCenter, 2)) return 0u;
            assets.update();
            if (i > 3 && pool.streamingLoads() == 0) break;
            platform::sleepSeconds(0.002);
        }
        return s.draw({0, 0, distance}) ? s.channels(Stage::kCenter) : 0u;
    };
    const u64 tail = pool.streamedBytes();
    // Far away: 256 texels per meter would be far too many. The small levels do, also of the texture nobody uses.
    NT_EXPECT_EQ(settle(60.0f), 6u);
    NT_EXPECT_EQ(pool.streamedBytes(), tail);
    NT_EXPECT_EQ(pool.residentMip(texture), 3u);
    // As near as it gets, the largest: 1024 texels on 4 meters, and a meter is much more than 256 pixels.
    NT_EXPECT_EQ(settle(0.3f), 1u);
    NT_EXPECT_EQ(pool.residentMip(texture), 0u);
    NT_EXPECT_EQ(pool.residentMip(other), 3u);
    NT_EXPECT_EQ(pool.streamedBytes(), tail + levels[0].size() + levels[1].size() + levels[2].size());
    // Away again: with room to spare it stays, though the GPU shows a smaller level. Without, it goes.
    NT_EXPECT_EQ(settle(60.0f), 6u);
    NT_EXPECT_EQ(pool.residentMip(texture), 0u);
    pool.setBudget(tail + levels[2].size() + levels[1].size());
    NT_EXPECT_EQ(settle(60.0f), 6u);
    NT_EXPECT_EQ(pool.residentMip(texture), 3u);
    // Wanted, but too large for the budget: one level less.
    NT_EXPECT_EQ(settle(0.3f), 2u);
    NT_EXPECT(pool.residentMip(texture) == 1 && pool.droppedLevels() == 1 && pool.streamedBytes() <= pool.budget());
    // What the scene does not know of
    pool.setBudget(64 << 20);
    for (u32 i = 0; i < 100 && pool.residentMip(other) != 2; ++i) {
        pool.want(other, 2.4f);
        s.draw({0, 0, 60}, Stage::kCenter, 1);
        assets.update();
        platform::sleepSeconds(0.002);
    }
    NT_EXPECT_EQ(pool.residentMip(other), 2u);
    // Gone while its levels are on the way
    s.t.scene.removeInstance(instance);
    pool.want(other, 0.0f);
    s.draw({0, 0, 60}, Stage::kCenter, 1);
    s.t.scene.removeTexture(other);
    s.t.scene.removeTexture(texture);
    NT_EXPECT(pool.streamedBytes() == 0 && pool.streamedCount() == 0 && pool.streamingLoads() == 0);
    NT_REQUIRE(s.draw({0, 0, 60}));
    pool.setAssets(nullptr);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(s.gpu.device), 0u);
}

#endif
