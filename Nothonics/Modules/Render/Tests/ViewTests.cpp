// Several views in one frame: split screens, targets on materials, more than one scene, layers.

#if !defined(__wasm__)

#include "RenderTestUtil.h"

using namespace rendertest;

namespace {

void testStage(test::Context& ntTestContext, rhi::Tier tier) {
    Gpu gpu(tier);
    if (!gpu) return;
    Renderer renderer;
    NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
    ViewStage stage;
    NT_REQUIRE(stage.build(gpu.device, renderer));
    rhi::Texture* target = makeTarget(gpu.device, ViewStage::kWidth, ViewStage::kHeight);
    for (u32 i = 0; i < 4; ++i) {
        rhi::CommandList* cmd = rhi::beginFrame(gpu.device);
        if (i == 0) rhi::cmdBarrier(cmd, rhi::TextureBarrier{target, rhi::ResourceState::Undefined, rhi::ResourceState::ColorAttachment});
        stage.render(cmd, renderer, target);
        rhi::endFrame(gpu.device);
    }
    rhi::waitIdle(gpu.device);
    Image image;
    NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image));
    savePng(image, tier == rhi::Tier::Desktop ? "views" : "views_arrays");
    NT_EXPECT_GOLDEN(image, "views");
    const ViewRect halves[] = {ViewStage::kLeft, ViewStage::kRight};
    for (const ViewRect& rect : halves) {
        NT_EXPECT(ViewStage::shows(image, stage.main, rect, {-0.25f, 0, 0}, 2)); // the camera's picture
        NT_EXPECT(ViewStage::shows(image, stage.main, rect, {0.25f, 0, 0}, 4));
    }
    NT_EXPECT(!ViewStage::shows(image, stage.main, ViewStage::kLeft, {1.0f, 0, 0}, 5)); // not in its layers
    NT_EXPECT(ViewStage::shows(image, stage.main, ViewStage::kRight, {1.0f, 0, 0}, 5));
    NT_EXPECT(ViewStage::shows(image, stage.main, ViewStage::kInset, {0, 0, 0}, 3)); // the other scene
    // A removed view's id is used again; the main view stays.
    renderer.destroyView(stage.ids[1]);
    NT_EXPECT_EQ(renderer.createView(), stage.ids[1]);
    rhi::destroyTexture(gpu.device, target);
    stage.shutdown();
    renderer.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

// Two views side by side must look exactly as they do alone: nothing one learns may reach the other.
void testSplitScreen(test::Context& ntTestContext, const char* name, bool rayTracing) {
    Gpu gpu;
    if (!gpu || (rayTracing && !rhi::deviceInfo(gpu.device).features.rayQuery)) return;
    constexpr u32 kSize = 256;
    Image alone[2], together;
    for (u32 run = 0; run < 3; ++run) {
        TestScene t;
        NT_REQUIRE(t.build(gpu.device));
        Camera cameras[2] = {t.camera, t.camera};
        cameras[1].position = {-1.0f, 1.0f, -6.0f}; // from behind, towards other occluders
        cameras[1].lookAt({0.0f, 0.5f, 0.0f});
        Renderer renderer;
        NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
        if (rayTracing) {
            renderer.settings.shadows = ShadowMode::RayTraced;
            renderer.settings.globalIllumination = true;
        }
        const bool split = run == 2;
        RenderView views[2];
        for (u32 i = 0; i < 2; ++i) {
            views[i].scene = &t.scene;
            views[i].camera = cameras[split ? i : run];
        }
        if (split) {
            views[1].id = renderer.createView();
            views[0].rect = {0, 0, kSize, kSize};
            views[1].rect = {kSize, 0, 0, 0}; // the rest
        }
        rhi::Texture* target = makeTarget(gpu.device, split ? kSize * 2 : kSize, kSize);
        views[0].target = views[1].target = target;
        for (u32 i = 0; i < 6; ++i) {
            rhi::CommandList* cmd = rhi::beginFrame(gpu.device);
            if (i == 0) rhi::cmdBarrier(cmd, rhi::TextureBarrier{target, rhi::ResourceState::Undefined, rhi::ResourceState::ColorAttachment});
            renderer.render(cmd, {views, split ? 2u : 1u}, 1.0 / 60.0);
            rhi::endFrame(gpu.device);
        }
        rhi::waitIdle(gpu.device);
        NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, split ? together : alone[run]));
        rhi::destroyTexture(gpu.device, target);
        renderer.shutdown();
    }
    savePng(together, name);
    for (u32 side = 0; side < 2; ++side) {
        u32 different = 0;
        for (u32 y = 0; y < kSize; ++y) {
            for (u32 x = 0; x < kSize; ++x) {
                const u8* a = alone[side].at(x, y);
                const u8* b = together.at(side * kSize + x, y);
                bool same = true;
                for (u32 c = 0; c < 3; ++c) same = same && (a[c] > b[c] ? a[c] - b[c] : b[c] - a[c]) <= 3;
                different += same ? 0u : 1u;
            }
        }
        NT_LOG_INFO("RenderTests", "%s, side %u: %u of %u pixels differ", name, side, different, kSize * kSize);
        NT_EXPECT(different < kSize * kSize / 500);
    }
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

} // namespace

NT_TEST(RenderViews, TargetsScenesAndLayersBindless) { testStage(ntTestContext, rhi::Tier::Desktop); }
NT_TEST(RenderViews, TargetsScenesAndLayersArrays) { testStage(ntTestContext, rhi::Tier::Mobile); }
NT_TEST(RenderViews, SplitScreen) { testSplitScreen(ntTestContext, "split_screen", false); }
NT_TEST(RenderViews, SplitScreenRayTraced) { testSplitScreen(ntTestContext, "split_screen_rt", true); }

// The jitter of the anti-aliasing moves everything by the same part of a pixel, however far away it is.
NT_TEST(RenderViews, Jitter) {
    const Projection projections[] = {Projection::Perspective, Projection::Orthographic};
    for (const Projection projection : projections) {
        Camera camera;
        camera.projection = projection;
        camera.farPlane = 10000.0f;
        const ViewMatrices m = makeViewMatrices(camera, 640, 360, 3, true, nullptr);
        NT_EXPECT(length(m.jitter) > 0.05f && length(m.jitter) < 0.75f);
        const f32 depths[] = {1.0f, 20.0f, 5000.0f};
        for (const f32 depth : depths) {
            const Vec4 steady = m.viewProjection * Vec4{0.3f, 0.2f, -depth, 1}, moved = m.jitteredViewProjection * Vec4{0.3f, 0.2f, -depth, 1};
            NT_EXPECT_NEAR((moved.x / moved.w - steady.x / steady.w) * 320.0f, -m.jitter.x, 1e-3f);
            NT_EXPECT_NEAR((moved.y / moved.w - steady.y / steady.w) * 180.0f, -m.jitter.y, 1e-3f);
        }
    }
}

// Light clusters and shadows of an orthographic camera.
NT_TEST(RenderViews, OrthographicLights) {
    Gpu gpu;
    if (!gpu) return;
    TestScene t;
    NT_REQUIRE(t.build(gpu.device, 0));
    t.scene.sun.illuminance = 0.0f;
    t.scene.environmentIntensity = 0.0f;
    t.scene.ambient = {0, 0, 0, 1};
    LightDesc lamp;
    lamp.position = {10.0f, 1.0f, 5.0f};
    lamp.range = 3.0f;
    t.scene.addLight(lamp);
    Camera camera;
    camera.projection = Projection::Orthographic;
    camera.orthoHeight = 16.0f;
    camera.farPlane = 60.0f;
    camera.position = {8.0f, 20.0f, 5.0f};
    camera.lookAt({8.0f, 0.0f, 5.0f}, {0, 0, -1});
    Renderer renderer;
    NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
    renderer.settings.autoExposure = false;
    renderer.settings.manualEv100 = 4.0f;
    rhi::Texture* target = makeTarget(gpu.device, 160, 160);
    renderFrames(gpu.device, renderer, t.scene, camera, target, 3);
    Image image;
    NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image));
    savePng(image, "orthographic");
    NT_EXPECT_GOLDEN(image, "orthographic");
    NT_EXPECT(brightness(image, 100, 80) > 0.3f);  // under the lamp, 2 units to the right
    NT_EXPECT(brightness(image, 150, 80) < 0.05f); // out of its range
    rhi::destroyTexture(gpu.device, target);
    renderer.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

#endif
