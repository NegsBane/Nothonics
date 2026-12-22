// The renderer on WebGPU (Web tier), run in a headless browser: frames are submitted across test
// steps and the result is read back asynchronously.

#if defined(__wasm__)

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Render/DebugDraw.h>
#include <Nothonics/Render/Foliage.h>
#include <Nothonics/Render/Particles.h>
#include <Nothonics/Render/TerrainRenderer.h>
#include <Nothonics/Render/Water.h>

#include "RenderTestUtil.h"
#include "TestPost.swapChannels.h"

using namespace rendertest;

namespace {

rhi::Device* g_device = nullptr;
bool g_unavailable = false;

rhi::Device* webDevice() {
    if (!g_device && !g_unavailable) {
        Result<rhi::Device*> result = rhi::createDevice(rhi::DeviceDesc{});
        if (result) g_device = result.value();
        else g_unavailable = true;
    }
    if (!g_device) test::skipTest("no GPU");
    return g_device;
}

f32 averageBrightness(const Image& image) {
    f64 sum = 0.0;
    for (u32 y = 0; y < image.height; y += 4) {
        for (u32 x = 0; x < image.width; x += 4) sum += brightness(image, x, y);
    }
    return static_cast<f32>(sum / ((image.width / 4) * (image.height / 4)));
}

// One renderer run: a few frames of the test scene (with features), then a readback.
struct WebRun {
    TestScene* scene = nullptr;
    Renderer* renderer = nullptr;
    TerrainRenderer* terrain = nullptr;
    FoliageRenderer* foliage = nullptr;
    WaterRenderer* water = nullptr;
    ParticleSystem* particles = nullptr;
    DebugDraw* debug = nullptr;
    SkinningSystem* skinning = nullptr;
    Array<f32> heights;
    rhi::Texture* target = nullptr;
    TextureCapture* capture = nullptr;
    Image image;
    TextureGrid grid;
    u32 nullFrames = 0;
    u32 rendered = 0;

    bool start(RenderPath path, bool features, bool twistedBar = false, bool textures = false) {
        rhi::Device* device = webDevice();
        scene = newObject<TestScene>(heapAllocator());
        if (!scene->build(device, twistedBar ? 0 : 7)) return false; // no spheres in front of the bar
        if (textures && !grid.build(*scene)) return false;
        renderer = newObject<Renderer>(heapAllocator());
        if (!renderer->initialize(device, {rhi::Format::RGBA8Srgb})) return false;
        renderer->settings.autoExposure = false;
        renderer->settings.manualEv100 = 14.0f;
        renderer->settings.path = path;
        if (features) {
            terrain = newObject<TerrainRenderer>(heapAllocator());
            foliage = newObject<FoliageRenderer>(heapAllocator());
            water = newObject<WaterRenderer>(heapAllocator());
            particles = newObject<ParticleSystem>(heapAllocator());
            debug = newObject<DebugDraw>(heapAllocator());
            if (!terrain->initialize(*renderer) || !foliage->initialize(*renderer, 1u << 16) || !water->initialize(*renderer) ||
                !particles->initialize(*renderer, 1u << 14) || !debug->initialize(*renderer)) {
                return false;
            }
            heights.resize(65 * 65);
            for (u32 i = 0; i < heights.size(); ++i) heights[i] = 0.05f * (1.0f + sin(static_cast<f32>(i % 65) * 0.3f));
            TerrainDesc td;
            td.resolution = 65;
            td.heights = heights.data();
            td.origin = {-60.0f, -0.6f, -60.0f};
            td.size = 120.0f;
            td.heightScale = 4.0f;
            td.patchResolution = 16;
            if (!terrain->setTerrain(td)) return false;
            foliage->scatter({-6.0f, 2.0f}, {6.0f, 6.0f}, 30.0f, [this](f32 x, f32 z) { return terrain->heightAt(x, z); });
            WaterDesc wd;
            wd.center = {0.0f, -0.4f, -12.0f};
            wd.size = 20.0f;
            wd.resolution = 64;
            water->add(wd);
            ParticleEmitterDesc e;
            e.position = {0.0f, 1.0f, 1.0f};
            e.capacity = 512;
            particles->addEmitter(e);
            renderer->addFeature(terrain);
            renderer->addFeature(foliage);
            renderer->addFeature(water);
            renderer->addFeature(particles);
            renderer->addFeature(debug);
        }
        if (twistedBar && !addTwistedBar()) return false;
        target = makeTarget(device, 320, 180);
        capture = newObject<TextureCapture>(heapAllocator());
        return target != nullptr;
    }

    // A red bar whose upper joint is turned by almost half a turn, skinned with dual quaternions.
    bool addTwistedBar() {
        skinning = newObject<SkinningSystem>(heapAllocator());
        if (!skinning->initialize(*renderer, scene->scene)) return false;
        renderer->addFeature(skinning);
        geometry::Mesh bar;
        makeRoundBar(bar);
        MaterialDesc red;
        red.baseColor = {0.8f, 0.05f, 0.05f, 1.0f};
        const DeformableId id = skinning->add(bar, {}, scene->scene.addMaterial(red), trs({0.0f, 1.0f, 0.0f}));
        if (id == kInvalidDeformable) return false;
        const DualQuat joints[] = {DualQuat{}, DualQuat::fromRotationTranslation(Quat::fromAxisAngle({0, 1, 0}, 3.0f), {})};
        skinning->setJointDualQuats(id, joints);
        scene->camera.position = {0.0f, 1.0f, 5.0f};
        scene->camera.lookAt({0.0f, 1.0f, 0.0f});
        return true;
    }

    // Renders `frames` frames (the Web refuses a frame while its slot is still in flight: retry next
    // step), the last one starting the readback. True once the image is in.
    bool step(u32, u32 frames) {
        rhi::Device* device = webDevice();
        if (rendered < frames) {
            rhi::CommandList* cmd = rhi::beginFrame(device);
            if (!cmd) {
                ++nullFrames;
                return false;
            }
            if (rendered == 0) rhi::cmdBarrier(cmd, rhi::TextureBarrier{target, rhi::ResourceState::Undefined, rhi::ResourceState::ColorAttachment});
            if (debug) debug->line({-1, 0.1f, 2}, {1, 0.1f, 2}, {1, 0, 0, 1});
            renderer->render(cmd, scene->scene, scene->camera, target, rhi::ResourceState::ColorAttachment, 1.0 / 60.0);
            if (++rendered == frames) capture->start(device, cmd, target, rhi::ResourceState::ColorAttachment);
            rhi::endFrame(device);
            return false;
        }
        return capture->poll(image);
    }

    // Gives up (failing) when the readback never arrives.
    bool timedOut(test::Context& ntTestContext, u32 step) {
        if (step % 200000 == 0) NT_LOG_INFO("RenderTests", "waiting for the readback (step %u, %u GPU errors, lost %d, %u frames refused)", step,
                                         rhi::debugValidationMessageCount(webDevice()), rhi::isDeviceLost(webDevice()) ? 1 : 0, nullFrames);
        if (step < test::kAsyncTestPatience) return false; // a cold shader cache takes seconds, and steps race ahead on virtual time (see kAsyncTestTimeoutSteps)
        NT_EXPECT(!"the frame readback did not arrive");
        finish();
        return true;
    }

    void finish() {
        if (capture) deleteObject(heapAllocator(), capture);
        if (target) rhi::destroyTexture(webDevice(), target);
        if (skinning) skinning->shutdown();
        if (debug) debug->shutdown();
        if (particles) particles->shutdown();
        if (water) water->shutdown();
        if (foliage) foliage->shutdown();
        if (terrain) terrain->shutdown();
        if (renderer) renderer->shutdown();
        if (skinning) deleteObject(heapAllocator(), skinning);
        if (debug) deleteObject(heapAllocator(), debug);
        if (particles) deleteObject(heapAllocator(), particles);
        if (water) deleteObject(heapAllocator(), water);
        if (foliage) deleteObject(heapAllocator(), foliage);
        if (terrain) deleteObject(heapAllocator(), terrain);
        if (renderer) deleteObject(heapAllocator(), renderer);
        if (scene) deleteObject(heapAllocator(), scene);
        *this = WebRun{};
    }
};

} // namespace

NT_ASYNC_TEST(RendererWeb, ForwardWithFeatures) {
    static WebRun run;
    if (!webDevice()) return true;
    if (step == 0) {
        NT_REQUIRE_ASYNC(run.start(RenderPath::Forward, true));
        return false;
    }
    if (!run.step(step, 6)) return run.timedOut(ntTestContext, step);
    NT_EXPECT(rhi::deviceInfo(webDevice()).tier == rhi::Tier::Web);
    NT_EXPECT(run.renderer->stats().path == RenderPath::Forward);
    NT_EXPECT(brightness(run.image, 160, 5) > 0.2f);    // sky
    NT_EXPECT(brightness(run.image, 160, 170) > 0.03f); // ground
    NT_LOG_INFO("RenderTests", "Web forward: %u passes, average %.3f", run.renderer->stats().graph.passes, averageBrightness(run.image));
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(webDevice()), 0u);
    run.finish();
    return true;
}

// Multisampling with every feature, a skybox, a custom pass, FXAA and an outline.
NT_ASYNC_TEST(RendererWeb, SkyboxOutlinesAndAntiAliasing) {
    static WebRun run;
    if (!webDevice()) return true;
    if (step == 0) {
        NT_REQUIRE_ASYNC(run.start(RenderPath::Forward, true));
        RenderSettings& settings = run.renderer->settings;
        settings.taa = settings.volumetricFog = false;
        settings.msaa = settings.fxaa = true;
        settings.manualEv100 = 0.0f;
        Image panorama;
        panorama.width = 64;
        panorama.height = 32;
        panorama.channels = 3;
        panorama.type = asset::SampleType::F32;
        panorama.pixels.resize(64 * 32 * 12);
        for (u32 i = 0; i < 64 * 32; ++i) {
            const Vec3 green{0.02f, 0.5f, 0.02f};
            __builtin_memcpy(panorama.pixels.data() + i * 12, &green, 12);
        }
        run.scene->scene.sun.illuminance = 0.0f;
        NT_REQUIRE_ASYNC(run.scene->scene.setSkybox(panorama));
        const PostPassId swap = run.renderer->addPostPass({kTestPost_swapChannels, PostStage::AfterTonemap, "Swap channels"});
        NT_REQUIRE_ASYNC(swap != kInvalidId);
        run.renderer->postPass(swap).params[0] = {0.5f, 0, 0, 0}; // the left half
        run.scene->scene.outlines[1] = {{0, 0, 1, 1}, 3.0f, 1.0f, 1.0f};
        for (InstanceId i = 0; i < run.scene->scene.instanceHighWater(); ++i) {
            if (run.scene->scene.instanceMesh(i) == run.scene->sphere) run.scene->scene.setInstanceOutline(i, 1);
        }
    }
    if (!run.step(step, 4)) return run.timedOut(ntTestContext, step);
    savePng(run.image, "web_display");
    // The sky: red on the left, green on the right. Blue spheres.
    const u8* left = run.image.at(20, 8);
    const u8* right = run.image.at(300, 8);
    NT_EXPECT(left[0] > left[1] + 40);
    NT_EXPECT(right[1] > right[0] + 40);
    u32 blue = 0;
    for (u32 y = 0; y < run.image.height; ++y) {
        for (u32 x = 0; x < run.image.width; ++x) {
            const u8* p = run.image.at(x, y);
            blue += p[2] > 200 && p[0] < 60 && p[1] < 60 ? 1 : 0;
        }
    }
    NT_LOG_INFO("RenderTests", "Left %u,%u,%u, right %u,%u,%u, %u outlined pixels", left[0], left[1], left[2], right[0], right[1], right[2], blue);
    NT_EXPECT(blue > 1000);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(webDevice()), 0u);
    run.finish();
    return true;
}

NT_ASYNC_TEST(RendererWeb, DeferredPath) {
    static WebRun run;
    if (!webDevice()) return true;
    if (step == 0) {
        NT_REQUIRE_ASYNC(run.start(RenderPath::Deferred, false));
        return false;
    }
    if (!run.step(step, 4)) return run.timedOut(ntTestContext, step);
    NT_EXPECT(run.renderer->stats().path == RenderPath::Deferred);
    NT_EXPECT(brightness(run.image, 160, 5) > 0.2f);
    NT_EXPECT(averageBrightness(run.image) > 0.1f);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(webDevice()), 0u);
    run.finish();
    return true;
}

NT_ASYNC_TEST(RendererWeb, DualQuaternionSkinning) {
    static WebRun run;
    if (!webDevice()) return true;
    if (step == 0) {
        NT_REQUIRE_ASYNC(run.start(RenderPath::Forward, false, true));
        return false;
    }
    if (!run.step(step, 4)) return run.timedOut(ntTestContext, step);
    // The twisted bar is as wide in its middle as near its end.
    auto width = [](u32 y) {
        u32 count = 0;
        for (u32 x = 120; x < 200; ++x) {
            const u8* pixel = &run.image.pixels[(y * run.image.width + x) * 4];
            count += pixel[0] * 2 > pixel[1] * 3 && pixel[0] * 2 > pixel[2] * 3 ? 1u : 0u;
        }
        return count;
    };
    NT_LOG_INFO("RenderTests", "Web dual quaternion skinning: bar %u pixels wide near its end, %u in the middle", width(65), width(90));
    NT_EXPECT(width(65) > 15);
    NT_EXPECT(width(90) + 3 >= width(65));
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(webDevice()), 0u);
    run.finish();
    return true;
}

NT_ASYNC_TEST(RendererWeb, ManyTexturesOfAnySize) {
    static WebRun run;
    if (!webDevice()) return true;
    if (step == 0) {
        NT_REQUIRE_ASYNC(run.start(RenderPath::Forward, false, false, true));
        run.renderer->settings.manualEv100 = 0.0f;
        run.renderer->settings.bloom = false;
        run.renderer->settings.taa = false;
        return false;
    }
    if (!run.step(step, 4)) return run.timedOut(ntTestContext, step);
    NT_EXPECT_EQ(run.grid.wrongTiles(run.image, run.scene->camera), 0u);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(webDevice()), 0u);
    run.finish();
    return true;
}

// Several views in one frame (see ViewStage).
NT_ASYNC_TEST(RendererWeb, Views) {
    static ViewStage* stage = nullptr;
    static Renderer* renderer = nullptr;
    static TextureCapture* capture = nullptr;
    static rhi::Texture* target = nullptr;
    static u32 rendered = 0;
    rhi::Device* device = webDevice();
    if (!device) return true;
    if (step == 0) {
        renderer = newObject<Renderer>(heapAllocator());
        stage = newObject<ViewStage>(heapAllocator());
        capture = newObject<TextureCapture>(heapAllocator());
        NT_REQUIRE_ASYNC(static_cast<bool>(renderer->initialize(device, {rhi::Format::RGBA8Srgb})));
        NT_REQUIRE_ASYNC(stage->build(device, *renderer));
        target = makeTarget(device, ViewStage::kWidth, ViewStage::kHeight);
        return false;
    }
    if (rendered < 4) {
        rhi::CommandList* cmd = rhi::beginFrame(device);
        if (!cmd) return false;
        if (rendered == 0) rhi::cmdBarrier(cmd, rhi::TextureBarrier{target, rhi::ResourceState::Undefined, rhi::ResourceState::ColorAttachment});
        stage->render(cmd, *renderer, target);
        if (++rendered == 4) capture->start(device, cmd, target, rhi::ResourceState::ColorAttachment);
        rhi::endFrame(device);
        return false;
    }
    Image image;
    if (!capture->poll(image)) {
        if (step < test::kAsyncTestPatience) return false; // see WebRun::timedOut
        NT_EXPECT(!"the frame readback did not arrive");
        return true;
    }
    NT_EXPECT(ViewStage::shows(image, stage->main, ViewStage::kLeft, {-0.25f, 0, 0}, 2));
    NT_EXPECT(ViewStage::shows(image, stage->main, ViewStage::kLeft, {0.25f, 0, 0}, 4));
    NT_EXPECT(!ViewStage::shows(image, stage->main, ViewStage::kLeft, {1.0f, 0, 0}, 5));
    NT_EXPECT(ViewStage::shows(image, stage->main, ViewStage::kRight, {1.0f, 0, 0}, 5));
    NT_EXPECT(ViewStage::shows(image, stage->main, ViewStage::kInset, {0, 0, 0}, 3));
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(device), 0u);
    rhi::destroyTexture(device, target);
    stage->shutdown();
    renderer->shutdown();
    deleteObject(heapAllocator(), capture);
    deleteObject(heapAllocator(), stage);
    deleteObject(heapAllocator(), renderer);
    return true;
}

#endif
