#if !defined(__wasm__)

#include "RenderTestUtil.h"

#include <Nothonics/Platform/Time.h>

using namespace rendertest;

NT_TEST(Renderer, ForwardSceneRenders) {
    Gpu gpu;
    if (!gpu) return;
    TestScene t;
    NT_REQUIRE(t.build(gpu.device));
    Renderer renderer;
    NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
    renderer.settings.manualEv100 = 14.0f;
    renderer.settings.autoExposure = false;
    rhi::Texture* target = makeTarget(gpu.device, 960, 540);
    renderFrames(gpu.device, renderer, t.scene, t.camera, target, 4);
    Image image;
    NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image));
    savePng(image, "forward");
    NT_EXPECT_GOLDEN(image, "scene");
    // The sky is above the horizon, the ground below; neither is black.
    NT_EXPECT(brightness(image, 480, 10) > 0.2f);
    NT_EXPECT(brightness(image, 480, 520) > 0.05f);
    NT_LOG_INFO("RenderTests", "graph: %u passes (%u culled), %u -> %u textures, %u barriers, %u async", renderer.stats().graph.passes,
                renderer.stats().graph.culledPasses, renderer.stats().graph.transientTextures, renderer.stats().graph.physicalTextures,
                renderer.stats().graph.barriers, renderer.stats().graph.asyncPasses);
    rhi::destroyTexture(gpu.device, target);
    renderer.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}


namespace {

f32 averageBrightness(const Image& image) {
    f64 sum = 0.0;
    for (u32 y = 0; y < image.height; y += 4) {
        for (u32 x = 0; x < image.width; x += 4) sum += brightness(image, x, y);
    }
    return static_cast<f32>(sum / ((image.width / 4) * (image.height / 4)));
}

// Renders the test scene with `configure(renderer, scene)` applied; saves `name`.png.
template <typename Configure>
bool renderTestScene(Gpu& gpu, const char* name, Image& image, RenderStats& stats, Configure&& configure, u32 frames = 4, bool meshlets = false) {
    TestScene t;
    if (!t.build(gpu.device, 7, meshlets)) return false;
    Renderer renderer;
    if (!renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})) return false;
    renderer.settings.manualEv100 = 14.0f;
    renderer.settings.autoExposure = false;
    configure(renderer, t);
    rhi::Texture* target = makeTarget(gpu.device, 640, 360);
    renderFrames(gpu.device, renderer, t.scene, t.camera, target, frames);
    const bool ok = captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image);
    if (ok) savePng(image, name);
    stats = renderer.stats();
    NT_LOG_INFO("RenderTests", "%s: %u passes, %u async, %u textures -> %u physical", name, stats.graph.passes, stats.graph.asyncPasses,
                stats.graph.transientTextures, stats.graph.physicalTextures);
    rhi::destroyTexture(gpu.device, target);
    renderer.shutdown();
    return ok;
}

} // namespace

NT_TEST(Renderer, DeferredPathMatchesForward) {
    Gpu gpu;
    if (!gpu) return;
    Image forward, deferred;
    RenderStats stats;
    NT_REQUIRE(renderTestScene(gpu, "path_forward", forward, stats, [](Renderer& r, TestScene&) { r.settings.path = RenderPath::Forward; }));
    NT_REQUIRE(renderTestScene(gpu, "path_deferred", deferred, stats, [](Renderer& r, TestScene&) { r.settings.path = RenderPath::Deferred; }));
    NT_EXPECT_GOLDEN(deferred, "scene");
    NT_EXPECT(stats.path == RenderPath::Deferred);
    // Same lighting model: the images agree closely on average.
    NT_EXPECT(abs(averageBrightness(forward) - averageBrightness(deferred)) < 0.03f);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

// Browsers cannot count on the GPU how many draws culling leaves: each instance gets a draw, empty if it was culled. The
// CPU knows most of the empty ones, and leaves them out.
NT_TEST(Renderer, DrawsOneByOneOnlyWhatMayBeSeen) {
    Gpu gpu;
    if (!gpu) return;
    Image counted, all, bounded;
    RenderStats stats, allStats, boundedStats;
    // Many things behind the camera and far to the side: in no view's way.
    const auto crowd = [](TestScene& t) {
        MaterialDesc gray;
        const MaterialId material = t.scene.addMaterial(gray);
        for (u32 i = 0; i < 300; ++i) {
            const f32 angle = static_cast<f32>(i) * 0.7f;
            t.scene.addInstance(t.cube, material, trs({cos(angle) * 30.0f, 0.5f, 400.0f + static_cast<f32>(i)}));
        }
    };
    NT_REQUIRE(renderTestScene(gpu, "draws_counted", counted, stats, [&](Renderer&, TestScene& t) { crowd(t); }));
    NT_REQUIRE(renderTestScene(gpu, "draws_all", all, allStats, [&](Renderer& r, TestScene& t) {
        crowd(t);
        r.settings.gpuDrawCounts = false, r.settings.drawBounds = false;
    }));
    NT_REQUIRE(renderTestScene(gpu, "draws_bounded", bounded, boundedStats, [&](Renderer& r, TestScene& t) {
        crowd(t);
        r.settings.gpuDrawCounts = false;
    }));
    NT_EXPECT_EQ(stats.draws, 0u);
    NT_EXPECT(allStats.draws > 300u * 4u); // in the camera's passes and the cascades
    NT_EXPECT_EQ(allStats.drawsSaved, 0u);
    NT_EXPECT(boundedStats.draws * 4u < allStats.draws);
    NT_EXPECT_EQ(boundedStats.draws + boundedStats.drawsSaved, allStats.draws);
    // The same picture, to the last bit that noise leaves alone.
    u32 different = 0;
    for (u32 y = 0; y < counted.height; ++y) {
        for (u32 x = 0; x < counted.width; ++x) {
            different += abs(brightness(counted, x, y) - brightness(bounded, x, y)) > 0.02f;
            different += abs(brightness(all, x, y) - brightness(bounded, x, y)) > 0.02f;
        }
    }
    NT_EXPECT(different < 20u);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

NT_TEST(Renderer, TiledDeferredPathUsesLocalRead) {
    Gpu gpu;
    if (!gpu) return;
    if (!rhi::deviceInfo(gpu.device).features.localRead) return;
    Image forward, tiled;
    RenderStats stats;
    NT_REQUIRE(renderTestScene(gpu, "path_forward_ref", forward, stats, [](Renderer& r, TestScene&) { r.settings.path = RenderPath::Forward; }));
    NT_REQUIRE(renderTestScene(gpu, "path_tiled", tiled, stats, [](Renderer& r, TestScene&) { r.settings.path = RenderPath::TiledDeferred; }));
    NT_EXPECT_GOLDEN(tiled, "scene");
    NT_EXPECT(stats.path == RenderPath::TiledDeferred);
    NT_EXPECT(abs(averageBrightness(forward) - averageBrightness(tiled)) < 0.03f);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

NT_TEST(Renderer, MobileTierPicksTiledDeferred) {
    Gpu gpu(rhi::Tier::Mobile);
    if (!gpu) return;
    Image image;
    RenderStats stats;
    NT_REQUIRE(renderTestScene(gpu, "tier_mobile", image, stats, [](Renderer& r, TestScene&) {
        r.settings = qualitySettings(QualityPreset::Medium, rhi::deviceInfo(r.device()));
        r.settings.autoExposure = false;
        r.settings.manualEv100 = 14.0f;
    }));
    if (rhi::deviceInfo(gpu.device).features.localRead) NT_EXPECT(stats.path == RenderPath::TiledDeferred);
    NT_EXPECT(brightness(image, 320, 10) > 0.2f);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

NT_TEST(Renderer, MeshletPathRenders) {
    Gpu gpu;
    if (!gpu) return;
    if (!rhi::deviceInfo(gpu.device).features.meshShaders) return;
    Image vertex, meshlet;
    RenderStats stats;
    NT_REQUIRE(renderTestScene(gpu, "meshlets_reference", vertex, stats, [](Renderer&, TestScene&) {}, 4, true));
    NT_REQUIRE(renderTestScene(gpu, "meshlets", meshlet, stats, [](Renderer& r, TestScene&) { r.settings.meshShaders = true; }, 4, true));
    NT_EXPECT_GOLDEN(meshlet, "scene");
    NT_EXPECT(abs(averageBrightness(vertex) - averageBrightness(meshlet)) < 0.03f);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

NT_TEST(Renderer, RayTracedEffects) {
    Gpu gpu;
    if (!gpu) return;
    if (!rhi::deviceInfo(gpu.device).features.rayQuery) return;
    Image image;
    RenderStats stats;
    NT_REQUIRE(renderTestScene(gpu, "ray_traced", image, stats, [](Renderer& r, TestScene&) {
        r.settings.shadows = ShadowMode::RayTraced;
        r.settings.ambientOcclusion = AmbientOcclusionMode::RayTraced;
        r.settings.reflections = ReflectionMode::RayTraced;
        r.settings.globalIllumination = true;
    }, 6));
    NT_EXPECT(brightness(image, 320, 10) > 0.2f);
    NT_EXPECT(brightness(image, 320, 340) > 0.05f);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

NT_TEST(Renderer, EffectsTransparencyDecalsAndFog) {
    Gpu gpu;
    if (!gpu) return;
    Image image;
    RenderStats stats;
    NT_REQUIRE(renderTestScene(gpu, "effects", image, stats, [](Renderer& r, TestScene& t) {
        r.settings.autoExposure = true;
        r.settings.renderScale = 0.75f; // temporal upscaling
        r.settings.depthOfField = true;
        r.settings.focusDistance = 8.0f;
        r.settings.motionBlur = true;
        r.settings.volumetricFog = true;
        r.settings.vignette = 0.3f;
        r.settings.saturation = 1.2f;
        r.settings.gain = {1.1f, 1.0f, 0.9f, 1};
        t.scene.fog.enabled = true;
        t.scene.fog.density = 0.03f;
        MaterialDesc glass;
        glass.baseColor = {0.2f, 0.8f, 0.3f, 0.4f};
        glass.roughness = 0.1f;
        glass.transparent = true;
        t.scene.addInstance(t.cube, t.scene.addMaterial(glass), trs({1.0f, 0.75f, 2.0f}, 1.2f));
        Image decal;
        decal.width = decal.height = 16;
        decal.pixels.resize(16 * 16 * 4);
        for (u32 i = 0; i < 16 * 16; ++i) {
            const bool on = ((i % 16) / 4 + (i / 16) / 4) % 2 == 0;
            decal.pixels[i * 4 + 0] = on ? 255 : 20;
            decal.pixels[i * 4 + 1] = on ? 255 : 20;
            decal.pixels[i * 4 + 2] = on ? 40 : 20;
            decal.pixels[i * 4 + 3] = 255;
        }
        DecalDesc d;
        d.texture = t.scene.addDecalTexture(decal);
        d.transform = trs({-1.0f, 0.0f, 2.5f}, 2.0f);
        t.scene.addDecal(d);
    }, 12));
    NT_EXPECT(averageBrightness(image) > 0.05f);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

NT_TEST(Renderer, ReflectionProbeCapture) {
    Gpu gpu;
    if (!gpu) return;
    TestScene t;
    NT_REQUIRE(t.build(gpu.device));
    Renderer renderer;
    NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
    renderer.settings.autoExposure = false;
    renderer.settings.manualEv100 = 14.0f;
    ReflectionProbeDesc probe;
    probe.position = {0, 1.5f, 2.0f};
    probe.boxMin = {-20, -1, -20};
    probe.boxMax = {20, 20, 20};
    t.scene.reflectionProbes.push(probe);
    rhi::Texture* target = makeTarget(gpu.device, 640, 360);
    // The environment exists after the first frame; capture in the second, then render with it.
    renderFrames(gpu.device, renderer, t.scene, t.camera, target, 1);
    {
        rhi::CommandList* cmd = rhi::beginFrame(gpu.device);
        renderer.captureReflectionProbe(cmd, t.scene, 0);
        renderer.render(cmd, t.scene, t.camera, target, rhi::ResourceState::ColorAttachment, 1.0 / 60.0);
        rhi::endFrame(gpu.device);
    }
    renderFrames(gpu.device, renderer, t.scene, t.camera, target, 2);
    Image image;
    NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image));
    savePng(image, "reflection_probe");
    NT_EXPECT_GOLDEN(image, "reflection_probe");
    NT_EXPECT(brightness(image, 320, 10) > 0.2f);
    rhi::destroyTexture(gpu.device, target);
    renderer.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

NT_TEST(Renderer, QualityPresets) {
    Gpu gpu;
    if (!gpu) return;
    const QualityPreset presets[] = {QualityPreset::Low, QualityPreset::Medium, QualityPreset::High, QualityPreset::Ultra};
    const char* names[] = {"preset_low", "preset_medium", "preset_high", "preset_ultra"};
    for (u32 i = 0; i < 4; ++i) {
        Image image;
        RenderStats stats;
        const QualityPreset preset = presets[i];
        NT_REQUIRE(renderTestScene(gpu, names[i], image, stats, [preset](Renderer& r, TestScene&) {
            r.settings = qualitySettings(preset, rhi::deviceInfo(r.device()));
        }, 6));
        NT_EXPECT(averageBrightness(image) > 0.05f);
    }
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

NT_TEST(Renderer, GpuProfilerZones) {
    Gpu gpu;
    if (!gpu) return;
    TestScene t;
    NT_REQUIRE(t.build(gpu.device));
    Renderer renderer;
    NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
    if (!renderer.profiler().supported()) {
        renderer.shutdown();
        return;
    }
    rhi::Texture* target = makeTarget(gpu.device, 320, 180);
    renderFrames(gpu.device, renderer, t.scene, t.camera, target, 6);
    bool scene = false;
    for (const GpuProfiler::Zone& zone : renderer.profiler().zones()) {
        if (StringView(zone.name) == StringView("Scene")) scene = zone.milliseconds > 0.0;
    }
    NT_EXPECT(scene);
    NT_EXPECT(renderer.profiler().frameMilliseconds() > 0.0);
    rhi::destroyTexture(gpu.device, target);
    renderer.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

#include <Nothonics/Geometry/Modeling.h>
#include <Nothonics/Geometry/Primitives.h>

void testManyTextures(nt::test::Context& ntTestContext, rhi::Tier tier) {
    Gpu gpu(tier);
    if (!gpu) return;
    TestScene t;
    NT_REQUIRE(t.build(gpu.device, 0));
    Renderer renderer;
    NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
    renderer.settings.autoExposure = false;
    renderer.settings.manualEv100 = 0.0f;
    renderer.settings.bloom = false;
    renderer.settings.taa = false;
    NT_EXPECT_EQ(t.scene.textures().bindless(), rhi::deviceFeatures(gpu.device).bindless);
    TextureGrid grid;
    NT_REQUIRE(grid.build(t));
    rhi::Texture* target = makeTarget(gpu.device, 640, 360);
    renderFrames(gpu.device, renderer, t.scene, t.camera, target, 2);
    Image image;
    NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image));
    savePng(image, tier == rhi::Tier::Desktop ? "textures_bindless" : "textures_arrays");
    NT_EXPECT_GOLDEN(image, tier == rhi::Tier::Desktop ? "textures_bindless" : "textures_arrays"); // each filters in its own way
    NT_EXPECT_EQ(grid.wrongTiles(image, t.camera), 0u);
    // Replace some textures again and again: freed slots are reused, the rest must not change.
    // The sizes repeat after 8 rounds, and from then on no more memory may be needed.
    u64 bytes = 0;
    for (u32 round = 1; round <= 16; ++round) {
        for (u32 i = 0; i < TextureGrid::kCount; i += 8) t.scene.removeTexture(grid.textures[i]);
        for (u32 i = 0; i < TextureGrid::kCount; i += 8) NT_REQUIRE(grid.setTexture(t.scene, i, round));
        renderFrames(gpu.device, renderer, t.scene, t.camera, target, 1);
        if (round == 8) bytes = t.scene.textures().gpuBytes();
    }
    NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image));
    NT_EXPECT_EQ(grid.wrongTiles(image, t.camera), 0u);
    NT_EXPECT_EQ(t.scene.textures().count(), 100u);
    NT_EXPECT_EQ(t.scene.textures().gpuBytes(), bytes);
    // A removed texture leaves the material's plain color.
    t.scene.removeTexture(grid.textures[1]);
    renderFrames(gpu.device, renderer, t.scene, t.camera, target, 1);
    NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image));
    NT_EXPECT_EQ(grid.wrongTiles(image, t.camera), 1u);
    rhi::destroyTexture(gpu.device, target);
    renderer.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

NT_TEST(RenderTextures, AnySizeAndCountBindless) { testManyTextures(ntTestContext, rhi::Tier::Desktop); }
NT_TEST(RenderTextures, AnySizeAndCountArrays) { testManyTextures(ntTestContext, rhi::Tier::Mobile); }

// What is as bright as the sun on snow looks the same with temporal antialiasing: its history is not cut off.
NT_TEST(Renderer, TemporalHistoryKeepsBrightColors) {
    Gpu gpu;
    if (!gpu) return;
    Image pictures[2]; // without and with it
    for (u32 round = 0; round < 2; ++round) {
        TestScene t;
        NT_REQUIRE(t.build(gpu.device, 0));
        MaterialDesc bright;
        bright.baseColor = {0, 0, 0, 1};
        bright.emissive = {1.0f, 0.8f, 0.6f, 1};
        bright.emissiveIntensity = 40000.0f;
        const Vec3 ahead = t.camera.rotation.rotate({0, 0, -1});
        t.scene.addInstance(t.scene.addMesh(geometry::makeUvSphere(0.8f, 32, 16).toMesh()), t.scene.addMaterial(bright), Mat4::translation(t.camera.position + ahead * 2.0f));
        Renderer renderer;
        NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
        renderer.settings.autoExposure = renderer.settings.bloom = false;
        renderer.settings.taa = round == 1;
        renderer.settings.manualEv100 = 16.5f;
        rhi::Texture* target = makeTarget(gpu.device, 320, 180);
        renderFrames(gpu.device, renderer, t.scene, t.camera, target, 12);
        NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, pictures[round]));
        rhi::destroyTexture(gpu.device, target);
        renderer.shutdown();
    }
    const u32 middle = (90 * 320 + 160) * 4;
    NT_EXPECT(pictures[0].pixels[middle] > 100);
    for (u32 c = 0; c < 3; ++c) NT_EXPECT_NEAR(static_cast<f32>(pictures[1].pixels[middle + c]), static_cast<f32>(pictures[0].pixels[middle + c]), 2.0f);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

// Normal maps with two channels (BC5) light a surface like those with three.
NT_TEST(RenderTextures, CompressedNormalMaps) {
    Gpu gpu;
    if (!gpu) return;
    Image bumps;
    bumps.width = bumps.height = 128;
    bumps.channels = 1;
    bumps.pixels.resize(128 * 128);
    for (u32 i = 0; i < 128 * 128; ++i) {
        const f32 x = static_cast<f32>(i % 128) / 128.0f * kTwoPi, y = static_cast<f32>(i / 128) / 128.0f * kTwoPi;
        bumps.pixels[i] = static_cast<u8>(127.5f + 127.0f * sin(x * 2.0f) * sin(y * 2.0f));
    }
    Image normals;
    asset::normalsFromHeights(bumps, 16.0f, normals);
    Image pictures[3]; // flat, RGBA8, BC5
    for (u32 round = 0; round < 3; ++round) {
        TestScene t;
        NT_REQUIRE(t.build(gpu.device, 0));
        Renderer renderer;
        NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
        renderer.settings.autoExposure = renderer.settings.taa = renderer.settings.bloom = false;
        renderer.settings.manualEv100 = 14.0f;
        MaterialDesc material;
        material.baseColor = {0.6f, 0.6f, 0.6f, 1};
        if (round > 0) {
            asset::Texture texture;
            asset::buildTexture(normals, {.use = asset::TextureUse::Normal, .mips = true, .compress = round == 2, .quality = asset::BlockQuality::Normal}, texture);
            material.normalTexture = t.scene.addTexture(texture);
            NT_REQUIRE(material.normalTexture != kNoTexture);
        }
        t.scene.addInstance(t.scene.addMesh(rendertest::plane(6.0f), "Bumpy"), t.scene.addMaterial(material), trs({0, 50, 0}));
        t.camera.position = {0.0f, 56.0f, 0.5f};
        t.camera.lookAt({0.0f, 50.0f, 0.0f});
        rhi::Texture* target = makeTarget(gpu.device, 320, 180);
        renderFrames(gpu.device, renderer, t.scene, t.camera, target, 2);
        NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, pictures[round]));
        rhi::destroyTexture(gpu.device, target);
        renderer.shutdown();
    }
    savePng(pictures[2], "normals_bc5");
    f32 bumpy = 0.0f, off = 0.0f;
    for (u32 y = 0; y < 180; ++y) {
        for (u32 x = 0; x < 320; ++x) {
            bumpy += abs(brightness(pictures[1], x, y) - brightness(pictures[0], x, y));
            off += abs(brightness(pictures[2], x, y) - brightness(pictures[1], x, y));
        }
    }
    NT_EXPECT(bumpy > 0.02f * 320 * 180);
    NT_EXPECT(off < 0.03f * bumpy);
    NT_LOG_INFO("RenderTests", "Normal maps: %.4f changed, %.4f off", static_cast<f64>(bumpy) / (320 * 180), static_cast<f64>(off) / (320 * 180));
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

// Three unit squares side by side, facing +Z, each a submesh with its own material slot.
geometry::Mesh threeSquares() {
    geometry::Mesh mesh;
    for (u32 i = 0; i < 3; ++i) {
        const f32 x = static_cast<f32>(i) * 1.2f - 1.2f;
        const u32 v = mesh.vertexCount(), first = mesh.indices.size();
        mesh.positions.pushAll(Vec3{x - 0.5f, -0.5f, 0.0f}, Vec3{x + 0.5f, -0.5f, 0.0f}, Vec3{x + 0.5f, 0.5f, 0.0f}, Vec3{x - 0.5f, 0.5f, 0.0f});
        mesh.indices.pushAll(v, v + 1, v + 2, v, v + 2, v + 3);
        mesh.submeshes.push(geometry::Submesh{first, 6, i});
    }
    return mesh;
}

// The dominant channel of each square (0 to 2), or 3 where none is seen.
struct Squares {
    u32 channel[3];
    bool operator==(const Squares& o) const { return channel[0] == o.channel[0] && channel[1] == o.channel[1] && channel[2] == o.channel[2]; }
};
Squares lookAtSquares(const Image& image, const Camera& camera, Vec3 origin) {
    const ViewMatrices view = makeViewMatrices(camera, image.width, image.height, 0, false, nullptr);
    Squares result{};
    for (u32 i = 0; i < 3; ++i) {
        const Vec4 clip = view.viewProjection * Vec4{origin + Vec3{static_cast<f32>(i) * 1.2f - 1.2f, 0.0f, 0.0f}, 1.0f};
        const f32 x = (clip.x / clip.w * 0.5f + 0.5f) * static_cast<f32>(image.width), y = (0.5f - clip.y / clip.w * 0.5f) * static_cast<f32>(image.height);
        result.channel[i] = 3;
        if (x < 0.0f || y < 0.0f || x >= static_cast<f32>(image.width) || y >= static_cast<f32>(image.height)) continue;
        const u8* p = image.at(static_cast<u32>(x), static_cast<u32>(y));
        for (u32 c = 0; c < 3; ++c) {
            if (p[c] > p[(c + 1) % 3] + 80 && p[c] > p[(c + 2) % 3] + 80) result.channel[i] = c;
        }
    }
    return result;
}

NT_TEST(RenderMesh, PartsMaterialsAndLevelsOfDetail) {
    Gpu gpu;
    if (!gpu) return;
    TestScene t;
    NT_REQUIRE(t.build(gpu.device, 0, true));
    Renderer renderer;
    NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
    renderer.settings.autoExposure = false;
    renderer.settings.manualEv100 = 0.0f;
    renderer.settings.bloom = false;
    renderer.settings.taa = false;
    MaterialId colors[3];
    for (u32 c = 0; c < 3; ++c) {
        MaterialDesc material;
        material.unlit = true;
        material.baseColor = {c == 0 ? 1.0f : 0.0f, c == 1 ? 1.0f : 0.0f, c == 2 ? 1.0f : 0.0f, 1.0f};
        colors[c] = t.scene.addMaterial(material);
    }
    const Vec3 origin{0.0f, 50.0f, 0.0f}, moved{0.0f, 50.0f, -3.0f};
    rhi::Texture* target = makeTarget(gpu.device, 320, 180);
    auto draw = [&](f32 distance, Vec3 at) {
        t.camera.position = at + Vec3{0.0f, 0.0f, distance};
        t.camera.lookAt(at);
        renderFrames(gpu.device, renderer, t.scene, t.camera, target, 3);
        Image image;
        const bool ok = captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image);
        return ok ? lookAtSquares(image, t.camera, at) : Squares{};
    };
    const geometry::Mesh mesh = threeSquares();
    // The coarse level lacks the middle square, and says that it is off by 5 cm.
    geometry::MeshLod lod;
    lod.indices = mesh.indices;
    lod.submeshes = mesh.submeshes;
    for (u32 i = 0; i < 6; ++i) lod.indices[6 + i] = 4; // degenerate triangles
    lod.error = 0.05f;
    const RenderPath paths[] = {RenderPath::Forward, RenderPath::Deferred};
    for (u32 variant = 0; variant < 4; ++variant) {
        renderer.settings.path = paths[variant & 1];
        renderer.settings.meshShaders = variant >= 2;
        const MeshId id = t.scene.addMesh(mesh, "Squares", Span<const geometry::MeshLod>(&lod, 1));
        NT_REQUIRE(id != kInvalidMesh);
        const InstanceId instance = t.scene.addInstance(id, colors, trs(origin));
        NT_REQUIRE(instance != kInvalidId);
        NT_EXPECT(draw(4.0f, origin) == (Squares{{0, 1, 2}}));
        // From 8 m, 5 cm are about one pixel.
        renderer.settings.lodPixelError = 0.1f;
        NT_EXPECT(draw(8.0f, origin) == (Squares{{0, 1, 2}}));
        renderer.settings.lodPixelError = 2.0f;
        NT_EXPECT(draw(8.0f, origin) == (Squares{{0, 3, 2}}));
        renderer.settings.lodPixelError = 0.0f;
        NT_EXPECT(draw(8.0f, origin) == (Squares{{0, 1, 2}}));
        renderer.settings.lodPixelError = 1.0f;
        // All parts move, change their materials and go away together.
        t.scene.setTransform(instance, trs(moved));
        const MaterialId swapped[] = {colors[2], colors[0]};
        t.scene.setInstanceMaterials(instance, swapped);
        NT_EXPECT(draw(4.0f, moved) == (Squares{{2, 0, 0}}));
        t.scene.setInstanceMaterial(instance, colors[1]);
        NT_EXPECT(draw(4.0f, moved) == (Squares{{1, 1, 1}}));
        t.scene.removeInstance(instance);
        NT_EXPECT(draw(4.0f, moved) == (Squares{{3, 3, 3}}));
        t.scene.meshes().remove(id);
    }
    rhi::destroyTexture(gpu.device, target);
    renderer.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

NT_TEST(RenderMesh, PackVertices) {
    geometry::EditableMesh cube = geometry::makeCube();
    nt::Array<u32> edges;
    for (u32 h = 0; h < cube.halfEdgeCount(); ++h) {
        if (h < cube.twin(h)) edges.push(h);
    }
    geometry::bevelEdges(cube, edges.span(), 0.1f);
    geometry::Mesh mesh = cube.toMesh(0.6f);
    mesh.tangents.clear();
    nt::Array<nt::render::Vertex> vertices;
    nt::render::packVertices(mesh, vertices);
    NT_EXPECT(vertices.size() > 24u && vertices.size() == mesh.vertexCount());
    for (const nt::render::Vertex& v : vertices) {
        NT_EXPECT(abs(length(v.normal) - 1.0f) < 1e-3f);
        NT_EXPECT((v.tint & 0x7FFFFFFF) == 0 && v.tangent != 0);
    }
}

// A rope is marked, for PixelArt to keep it a square wide; a cube and a plate are not.
NT_TEST(RenderMesh, RodsAreFound) {
    const auto box = [](nt::Vec3 size) {
        geometry::Mesh mesh = geometry::makeCube().toMesh(0.6f);
        for (nt::Vec3& p : mesh.positions) p = nt::Vec3{p.x * size.x, p.y * size.y, p.z * size.z};
        nt::Array<nt::render::Vertex> vertices;
        nt::render::packVertices(mesh, vertices);
        nt::u32 marked = 0;
        for (const nt::render::Vertex& v : vertices) marked += (v.tint & nt::render::kRodVertex) != 0 ? 1 : 0;
        return marked == vertices.size() ? 1 : marked == 0 ? 0 : -1;
    };
    NT_EXPECT_EQ(box({0.02f, 3.0f, 0.02f}), 1);
    NT_EXPECT_EQ(box({0.05f, 3.0f, 0.01f}), 1); // a flat bar
    NT_EXPECT_EQ(box({1.0f, 1.0f, 1.0f}), 0);
    NT_EXPECT_EQ(box({2.0f, 3.0f, 0.02f}), 0);
}

#if NT_ENABLE_SHADER_RELOAD
// Every shader of a renderer with everything on is replaced (by the same): vertex, mesh, compute and ray tracing pipelines.
NT_TEST(Renderer, AllShadersReload) {
    Gpu gpu;
    TestScene t;
    if (!gpu || !t.build(gpu.device, 7, true)) return;
    Renderer renderer;
    NT_REQUIRE(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb}));
    renderer.settings.taa = false;
    renderer.settings.autoExposure = false;
    renderer.settings.manualEv100 = 14.0f;
    rhi::Texture* target = makeTarget(gpu.device, 480, 270);
    Image pictures[2];
    f64 seconds = 0.0;
    for (u32 pass = 0; pass < 2; ++pass) {
        for (u32 traced = 0; traced < 2; ++traced) {
            const bool rays = traced == 0 && rhi::deviceFeatures(gpu.device).rayQuery;
            renderer.settings.meshShaders = traced == 1 && rhi::deviceFeatures(gpu.device).meshShaders;
            renderer.settings.shadows = rays ? ShadowMode::RayTraced : ShadowMode::Maps;
            renderer.settings.reflections = rays ? ReflectionMode::RayTraced : ReflectionMode::ScreenSpace;
            renderer.settings.globalIllumination = rays;
            renderFrames(gpu.device, renderer, t.scene, t.camera, target, 4);
        }
        NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, pictures[pass]));
        if (pass == 1) break;
        Array<Array<u8>> code;
        Array<rhi::ShaderReplacement> replacements;
        for (u32 i = 0; i < rhi::shaderRecipeCount(gpu.device); ++i) {
            // The second line names the list of sources, which lies next to the compiled code.
            const StringView recipe = rhi::shaderRecipe(gpu.device, i);
            const usize begin = recipe.find('\n') + 1, end = recipe.find('\n', begin);
            const String file(recipe.substr(begin, end - begin).removeSuffix(2));
            Array<u8> words;
            NT_REQUIRE(platform::readFile(file.cStr(), words) == platform::FileError::None);
            code.push(static_cast<Array<u8>&&>(words));
        }
        for (u32 i = 0; i < code.size(); ++i) replacements.push({i, code[i]});
        String error;
        const f64 start = platform::secondsNow();
        const bool replaced = rhi::replaceShaders(gpu.device, replacements, error);
        seconds = platform::secondsNow() - start;
        if (!replaced) NT_LOG_ERROR("RenderTests", "%s", error.cStr());
        NT_REQUIRE(replaced);
        NT_EXPECT(replacements.size() > 40);
        NT_LOG_INFO("RenderTests", "%u shaders replaced in %.0f ms", replacements.size(), seconds * 1000.0);
    }
    u32 different = 0;
    for (u32 y = 0; y < 270; ++y) {
        for (u32 x = 0; x < 480; ++x) different += abs(brightness(pictures[0], x, y) - brightness(pictures[1], x, y)) > 0.04f ? 1 : 0;
    }
    NT_LOG_INFO("RenderTests", "%u pixels differ", different);
    NT_EXPECT(different < 480 * 270 / 100);
    rhi::destroyTexture(gpu.device, target);
    renderer.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}
#endif

#endif
