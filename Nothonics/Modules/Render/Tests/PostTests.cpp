#if !defined(__wasm__)

#include "RenderTestUtil.h"
#include "TestPost.scaleRadiance.h"
#include "TestPost.swapChannels.h"

using namespace rendertest;

namespace {

// How far two pictures are apart, over all pixels.
f32 differenceTo(const Image& a, const Image& b) {
    f64 sum = 0.0;
    for (u32 y = 0; y < a.height; ++y) {
        for (u32 x = 0; x < a.width; ++x) sum += static_cast<f64>(abs(brightness(a, x, y) - brightness(b, x, y)));
    }
    return static_cast<f32>(sum);
}

} // namespace

// Edges with multisampling and with FXAA are closer to what a picture of 16 times the size gives when it is shrunk.
NT_TEST(RenderPost, AntiAliasingWithoutHistory) {
    Stage s;
    if (!s) return;
    // White bars in front of a black wall: many edges, no sky.
    const MeshId mesh = s.t.scene.addMesh(square(1.0f));
    const MaterialId white = s.t.scene.addMaterial(s.flat({0.8f, 0.8f, 0.8f, 1})), black = s.t.scene.addMaterial(s.flat({0, 0, 0, 1}));
    s.t.scene.addInstance(mesh, black, trs(Stage::kCenter + Vec3{0, 0, -2}, 40.0f));
    for (u32 i = 0; i < 7; ++i) {
        const f32 at = static_cast<f32>(i) - 3.0f;
        Mat4 bar = trs(Stage::kCenter + Vec3{at * 0.6f, 0, 0}, 1.0f, Quat::fromAxisAngle({0, 0, 1}, at * 0.09f + 0.05f));
        for (u32 r = 0; r < 3; ++r) bar(r, 0) *= 0.12f;
        s.t.scene.addInstance(mesh, white, bar);
    }
    NT_REQUIRE(s.draw({0, 0, 1.5f}));
    const Image jagged = s.image;
    rhi::Texture* large = makeTarget(s.gpu.device, Stage::kWidth * 4, Stage::kHeight * 4);
    renderFrames(s.gpu.device, s.renderer, s.t.scene, s.t.camera, large, 3);
    Image big, reference = jagged;
    NT_REQUIRE(captureTexture(s.gpu.device, large, rhi::ResourceState::ColorAttachment, big));
    rhi::destroyTexture(s.gpu.device, large);
    for (u32 y = 0; y < reference.height; ++y) {
        for (u32 x = 0; x < reference.width; ++x) {
            for (u32 c = 0; c < 3; ++c) {
                f32 sum = 0.0f;
                for (u32 k = 0; k < 16; ++k) sum += srgbToLinear(static_cast<f32>(big.at(x * 4 + k % 4, y * 4 + k / 4)[c]) / 255.0f);
                reference.at(x, y)[c] = static_cast<u8>(linearToSrgb(sum / 16.0f) * 255.0f + 0.5f);
            }
        }
    }
    const f32 without = differenceTo(jagged, reference);
    savePng(jagged, "aa_none");
    savePng(reference, "aa_reference");
    s.renderer.settings.fxaa = true;
    NT_REQUIRE(s.draw({0, 0, 1.5f}));
    const f32 fxaa = differenceTo(s.image, reference);
    savePng(s.image, "aa_fxaa");
    s.renderer.settings.fxaa = false;
    s.renderer.settings.msaa = true;
    for (u32 variant = 0; variant < 3; ++variant) {
        // With and without the second phase of culling; the deferred path does without samples.
        s.renderer.settings.occlusionCulling = variant == 1;
        s.renderer.settings.path = variant == 2 ? RenderPath::Deferred : RenderPath::Forward;
        NT_REQUIRE(s.draw({0, 0, 1.5f}));
        const f32 msaa = differenceTo(s.image, reference);
        if (variant == 0) savePng(s.image, "aa_msaa");
        if (variant == 0) NT_EXPECT_GOLDEN(s.image, "aa_msaa");
        NT_LOG_INFO("RenderTests", "Edges: %.1f off, FXAA %.1f, MSAA %.1f", static_cast<f64>(without), static_cast<f64>(fxaa), static_cast<f64>(msaa));
        if (variant < 2) NT_EXPECT(msaa < without * 0.5f);
        else NT_EXPECT_NEAR(msaa, without, without * 0.02f);
    }
    NT_EXPECT(fxaa < without * 0.7f);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(s.gpu.device), 0u);
}

NT_TEST(RenderPost, CustomPasses) {
    Stage s;
    if (!s) return;
    s.t.scene.addInstance(s.t.scene.addMesh(square(1.0f)), s.t.scene.addMaterial(s.flat({0.5f, 0, 0, 1})), trs(Stage::kCenter, 4.0f));
    const PostPassId swap = s.renderer.addPostPass({kTestPost_swapChannels, PostStage::AfterTonemap, "Swap channels"});
    const PostPassId scale = s.renderer.addPostPass({kTestPost_scaleRadiance, PostStage::BeforeTonemap, "Scale radiance"});
    NT_REQUIRE(swap != kInvalidId && scale != kInvalidId);
    s.renderer.postPass(swap).params[0] = {0.5f, 0, 0, 0};
    s.renderer.postPass(scale).enabled = false;
    const Vec3 left{-0.5f, 0, 0}, right{0.5f, 0, 0};
    NT_REQUIRE(s.draw({0, 0, 2}));
    NT_EXPECT_EQ(s.channels(Stage::kCenter + left), 2u);
    NT_EXPECT_EQ(s.channels(Stage::kCenter + right), 1u);
    const u8 bright = s.image.at(300, 90)[0];
    // Radiance of what is near; farther, nothing changes. FXAA after both, on a part of the target.
    s.renderer.settings.fxaa = true;
    s.renderer.postPass(scale).enabled = true;
    s.renderer.postPass(scale).params[0] = {0.1f, 3.0f, 0, 0};
    NT_REQUIRE(s.draw({0, 0, 2}));
    NT_EXPECT(s.image.at(300, 90)[0] < bright - 50);
    s.renderer.postPass(scale).params[0] = {0.1f, 1.5f, 0, 0};
    NT_REQUIRE(s.draw({0, 0, 2}));
    NT_EXPECT_NEAR(static_cast<f32>(s.image.at(300, 90)[0]), static_cast<f32>(bright), 2.0f);
    // Of another scene, and removed: neither runs.
    Scene other;
    s.renderer.postPass(swap).scene = &other;
    s.renderer.removePostPass(scale);
    NT_REQUIRE(s.draw({0, 0, 2}));
    NT_EXPECT_EQ(s.channels(Stage::kCenter + left), 1u);
    NT_EXPECT_EQ(s.renderer.addPostPass({kTestPost_scaleRadiance, PostStage::BeforeTonemap, "Again"}), scale);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(s.gpu.device), 0u);
}

NT_TEST(RenderPost, Outlines) {
    Stage s;
    if (!s) return;
    const MaterialId red = s.t.scene.addMaterial(s.flat({0.8f, 0, 0, 1})), black = s.t.scene.addMaterial(s.flat({0, 0, 0, 1}));
    const MeshId mesh = s.t.scene.addMesh(square(1.0f));
    s.t.scene.addInstance(mesh, black, trs(Stage::kCenter + Vec3{0, 0, -1}, 20.0f));
    const InstanceId marked = s.t.scene.addInstance(mesh, red, trs(Stage::kCenter));
    // Covers the right part of it.
    s.t.scene.addInstance(mesh, black, trs(Stage::kCenter + Vec3{0.75f, 0, 0.5f}));
    s.t.scene.outlines[3] = {{0, 1, 0, 1}, 4.0f, 0.0f, 0.0f};
    s.t.scene.outlines[4] = {{0, 1, 0, 1}, 4.0f, 1.0f, 1.0f};
    const Vec3 from{0, 0, 3};
    const Vec3 outside = Stage::kCenter + Vec3{-0.52f, 0, 0}, inside = Stage::kCenter + Vec3{-0.4f, 0, 0}, covered = Stage::kCenter + Vec3{0.45f, 0, 0};
    auto greenAt = [&](Vec3 p) { return s.channels(p) == 2; };
    NT_REQUIRE(s.draw(from));
    NT_EXPECT(!greenAt(outside));
    for (u32 variant = 0; variant < 3; ++variant) {
        s.renderer.settings.taa = variant == 1; // jittered depth, steady outlines
        s.renderer.settings.renderScale = variant == 1 ? 0.67f : 1.0f;
        s.renderer.settings.fxaa = variant == 2;
        s.t.scene.setInstanceOutline(marked, 3);
        NT_REQUIRE(s.draw(from, Stage::kCenter, 6));
        savePng(s.image, "outline");
        if (variant == 0) NT_EXPECT_GOLDEN(s.image, "outline");
        NT_EXPECT(greenAt(outside));
        NT_EXPECT_EQ(s.channels(inside), 1u);
        NT_EXPECT(!greenAt(covered));
        s.t.scene.setInstanceOutline(marked, 4); // filled, and seen through what covers it
        NT_REQUIRE(s.draw(from, Stage::kCenter, 6));
        NT_EXPECT(greenAt(outside) && greenAt(inside) && greenAt(covered));
        s.t.scene.setInstanceOutline(marked, 0);
        NT_EXPECT_EQ(s.t.scene.outlinedInstances(), 0u);
    }
    s.t.scene.setInstanceOutline(marked, 4);
    s.t.scene.removeInstance(marked);
    NT_EXPECT_EQ(s.t.scene.outlinedInstances(), 0u);
    NT_REQUIRE(s.draw(from));
    NT_EXPECT(!greenAt(outside));
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(s.gpu.device), 0u);
}

// A panorama with a color in each direction, seen in that direction, and lighting a white ball from there.
NT_TEST(RenderPost, Skybox) {
    Stage s;
    if (!s) return;
    Image panorama;
    panorama.width = 256;
    panorama.height = 128;
    panorama.channels = 3;
    panorama.type = asset::SampleType::F32;
    panorama.pixels.resize(256 * 128 * 12);
    auto colorOf = [](Vec3 d) { return d.x > 0.5f ? Vec3{0.5f, 0, 0} : d.x < -0.5f ? Vec3{0, 0.5f, 0} : Vec3{0, 0, 0.5f}; };
    for (u32 y = 0; y < 128; ++y) {
        for (u32 x = 0; x < 256; ++x) {
            const f32 longitude = ((static_cast<f32>(x) + 0.5f) / 256.0f - 0.5f) * kTwoPi, polar = (static_cast<f32>(y) + 0.5f) / 128.0f * kPi;
            const Vec3 c = colorOf({sin(longitude) * sin(polar), cos(polar), -cos(longitude) * sin(polar)});
            __builtin_memcpy(panorama.at(x, y), &c, 12);
        }
    }
    s.t.scene.sun.illuminance = 0.0f;
    MaterialDesc white;
    white.roughness = 1.0f;
    s.t.scene.addInstance(s.t.sphere, s.t.scene.addMaterial(white), trs(Stage::kCenter));
    NT_REQUIRE(s.t.scene.setSkybox(panorama));
    const Vec3 right{1, 0, 0}, left{-1, 0, 0}, ahead{0, 0, -1};
    auto skyAt = [&](Vec3 d) {
        NT_EXPECT(s.draw(d * -2.0f, Stage::kCenter + d * 4.0f)); // looks away from the ball
        // The strongest channel in the middle: 1 red, 2 green, 4 blue; 0 without a clear one.
        const u8* p = s.image.at(Stage::kWidth / 2, Stage::kHeight / 2);
        for (u32 c = 0; c < 3; ++c) {
            if (p[c] > max(p[(c + 1) % 3], p[(c + 2) % 3]) + 40) return 1u << c;
        }
        NT_LOG_INFO("RenderTests", "Sky of %u,%u,%u", p[0], p[1], p[2]);
        return 0u;
    };
    NT_EXPECT_EQ(skyAt(right), 1u);
    NT_EXPECT_EQ(skyAt(left), 2u);
    NT_EXPECT_EQ(skyAt(ahead), 4u);
    // The ball's sides take the color of the sky they face.
    NT_REQUIRE(s.draw({0, 0, 1.5f}));
    savePng(s.image, "skybox_ball");
    NT_EXPECT_GOLDEN(s.image, "skybox_ball");
    auto side = [&](f32 x) {
        const ViewMatrices view = makeViewMatrices(s.t.camera, Stage::kWidth, Stage::kHeight, 0, false, nullptr);
        const Vec4 clip = view.viewProjection * Vec4{Stage::kCenter + Vec3{x, 0, 0.25f}, 1.0f};
        return s.image.at(static_cast<u32>((clip.x / clip.w * 0.5f + 0.5f) * Stage::kWidth), Stage::kHeight / 2);
    };
    NT_EXPECT(side(0.42f)[0] > side(-0.42f)[0] + 40);
    NT_EXPECT(side(-0.42f)[1] > side(0.42f)[1] + 40);
    // Half a turn around: right and left change places.
    s.t.scene.skybox.rotation = kPi;
    NT_EXPECT_EQ(skyAt(right), 2u);
    NT_EXPECT_EQ(skyAt(left), 1u);
    s.t.scene.clearSkybox();
    s.t.scene.sun.illuminance = 100000.0f;
    s.renderer.settings.manualEv100 = 14.0f;
    skyAt(right);
    NT_EXPECT(s.image.at(160, 5)[2] >= s.image.at(160, 5)[1]); // the computed sky
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(s.gpu.device), 0u);
}

// Ray-traced effects with one or a few rays per pixel: denoised pictures are nearer to the average of many frames, from
// the first frame on, while the camera moves, and after the light changed.
NT_TEST(RenderPost, Denoiser) {
    Gpu gpu;
    if (!gpu || !rhi::deviceFeatures(gpu.device).rayQuery) return;
    TestScene t;
    NT_REQUIRE(t.build(gpu.device));
    t.scene.sun.angularRadius = 0.05f; // wide penumbras
    Renderer renderer;
    NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
    RenderSettings& settings = renderer.settings;
    settings.autoExposure = settings.taa = settings.bloom = settings.volumetricFog = settings.globalIllumination = false;
    settings.manualEv100 = 14.0f;
    constexpr u32 kWidth = 480, kHeight = 270;
    rhi::Texture* target = makeTarget(gpu.device, kWidth, kHeight);
    auto draw = [&](u32 frames, Image& image) {
        renderFrames(gpu.device, renderer, t.scene, t.camera, target, frames);
        return captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image);
    };
    auto average = [&](Array<f32>& sum) {
        settings.denoise = false;
        sum.resize(kWidth * kHeight);
        for (f32& v : sum) v = 0.0f;
        for (u32 i = 0; i < 48; ++i) {
            Image image;
            if (!draw(1, image)) return false;
            for (u32 k = 0; k < kWidth * kHeight; ++k) sum[k] += brightness(image, k % kWidth, k / kWidth) / 48.0f;
        }
        return true;
    };
    auto error = [&](const Image& image, const Array<f32>& reference) {
        f64 sum = 0.0;
        for (u32 k = 0; k < kWidth * kHeight; ++k) {
            const f64 d = static_cast<f64>(brightness(image, k % kWidth, k / kWidth) - reference[k]);
            sum += d * d;
        }
        return static_cast<f32>(sqrt(sum / (kWidth * kHeight)));
    };
    const Camera still = t.camera;
    const Vec3 sun = t.scene.sun.direction;
    const char* const names[] = {"shadows", "occlusion", "reflections"};
    for (u32 effect = 0; effect < 3; ++effect) {
        settings.shadows = effect == 0 ? ShadowMode::RayTraced : ShadowMode::Off;
        settings.ambientOcclusion = effect == 1 ? AmbientOcclusionMode::RayTraced : AmbientOcclusionMode::Off;
        settings.reflections = effect == 2 ? ReflectionMode::RayTraced : ReflectionMode::Off;
        t.scene.sun.direction = sun;
        Array<f32> reference;
        NT_REQUIRE(average(reference));
        Image noisy, first, later, moving;
        NT_REQUIRE(draw(1, noisy));
        settings.denoise = true;
        NT_REQUIRE(draw(1, first));
        NT_REQUIRE(draw(24, later));
        // Arrives at the same view from the side.
        for (u32 i = 0; i < 24; ++i) {
            t.camera.position = still.position + Vec3{static_cast<f32>(24 - i) * 0.03f, 0, 0};
            NT_REQUIRE(draw(1, moving));
        }
        t.camera = still;
        NT_REQUIRE(draw(1, moving));
        savePng(noisy, String::format("denoise_%s_off", names[effect]).cStr());
        savePng(first, String::format("denoise_%s_first", names[effect]).cStr());
        savePng(later, String::format("denoise_%s_later", names[effect]).cStr());
        savePng(moving, String::format("denoise_%s_moving", names[effect]).cStr());
        const f32 before = error(noisy, reference);
        NT_LOG_INFO("RenderTests", "Off the average, %s: %.4f, denoised %.4f at first, %.4f later, %.4f moving", names[effect],
                    static_cast<f64>(before), static_cast<f64>(error(first, reference)), static_cast<f64>(error(later, reference)),
                    static_cast<f64>(error(moving, reference)));
        if (effect == 0) {
            NT_EXPECT(error(first, reference) < before * 0.9f);
            NT_EXPECT(error(later, reference) < before * 0.65f);
            NT_EXPECT(error(moving, reference) < before * 0.75f);
        } else if (effect == 1) {
            // Without the denoiser, a wide blur hides nearly all noise of this effect, and its detail.
            NT_EXPECT(error(later, reference) < 0.004f && error(moving, reference) < 0.004f);
            continue;
        } else {
            NT_EXPECT(error(first, reference) < before * 0.6f && error(later, reference) < before * 0.6f);
            NT_EXPECT(error(moving, reference) < before * 0.7f);
            continue;
        }
        // The sun jumps: the old shadows are gone after a few frames.
        t.scene.sun.direction = normalize(Vec3{0.6f, 0.6f, 0.3f});
        Image after, settled, raw;
        NT_REQUIRE(draw(8, after));
        NT_REQUIRE(draw(40, settled));
        savePng(after, "denoise_jump");
        Array<f32> second;
        NT_REQUIRE(average(second));
        NT_REQUIRE(draw(1, raw));
        savePng(settled, "denoise_jump_settled");
        savePng(raw, "denoise_jump_raw");
        NT_LOG_INFO("RenderTests", "8 frames after the sun jumped: %.4f, later %.4f, raw %.4f", static_cast<f64>(error(after, second)),
                    static_cast<f64>(error(settled, second)), static_cast<f64>(error(raw, second)));
        NT_EXPECT(error(after, second) < error(raw, second));
    }
    rhi::destroyTexture(gpu.device, target);
    renderer.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

// Auto exposure follows the picture as an eye does: out of a dark room into the day it is right within half a second, back
// into the room it is dark for a moment, but not black for long, and right after seconds. A game can keep it from
// opening all the way
NT_TEST(RenderPost, ExposureFollowsLikeAnEye) {
    Gpu gpu;
    if (!gpu) return;
    TestScene t;
    NT_REQUIRE(t.build(gpu.device));
    Renderer renderer;
    NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
    RenderSettings& settings = renderer.settings;
    settings.autoExposure = true;
    settings.exposureHighlights = 0.0f; // first only the average
    settings.bloom = settings.volumetricFog = settings.globalIllumination = false;
    rhi::Texture* target = makeTarget(gpu.device, 320, 180);
    const auto light = [&](bool day) { t.scene.sun.illuminance = day ? 100000.0f : 30.0f, t.scene.environmentIntensity = day ? 1.0f : 0.002f; };
    Renderer::Exposure seen;
    // What it is after so many frames, 60 of them a second. The answer is a frame or two old
    const auto after = [&](u32 frames) {
        renderFrames(gpu.device, renderer, t.scene, t.camera, target, frames + 2);
        return renderer.exposure(seen);
    };
    const auto mean = [&]() {
        Image image;
        if (!captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image)) return -1.0f;
        f32 sum = 0.0f;
        for (u32 y = 0; y < 180; y += 4) {
            for (u32 x = 0; x < 320; x += 4) sum += brightness(image, x, y);
        }
        return sum / (45.0f * 80.0f);
    };
    light(false);
    after(4); // the first call asks, and the first measurement is taken as it is
    NT_REQUIRE(after(40));
    const f32 room = seen.ev100;
    NT_EXPECT(abs(seen.over) < 0.3f);
    const f32 roomPicture = mean();

    // Into the day: far too bright at first, and right after half a second
    light(true);
    NT_REQUIRE(after(1));
    const f32 glare = seen.over;
    NT_REQUIRE(after(30));
    const f32 soon = seen.over, soonPicture = mean();
    NT_REQUIRE(after(180));
    const f32 day = seen.ev100, dayPicture = mean();
    NT_LOG_INFO("RenderTests", "Exposure: a room at EV %.1f, the day at EV %.1f. Stepping out: %.1f stops too bright, %.2f after half a second (the picture %.3f, later %.3f)", static_cast<f64>(room), static_cast<f64>(day), static_cast<f64>(glare), static_cast<f64>(soon), static_cast<f64>(soonPicture), static_cast<f64>(dayPicture));
    NT_EXPECT(day - room > 5.0f);
    NT_EXPECT(glare > 1.5f);
    NT_EXPECT(abs(soon) < 0.5f);
    NT_EXPECT(abs(soonPicture - dayPicture) < 0.05f);
    NT_EXPECT(abs(seen.over) < 0.3f);

    // Back into the room, ten stops darker: most of that is made up in a quarter of a second, it is still dim after half
    // a second, as eyes are, and right after six
    light(false);
    NT_REQUIRE(after(13));
    const f32 black = seen.over;
    NT_REQUIRE(after(15));
    const f32 dim = seen.over, dimPicture = mean();
    NT_REQUIRE(after(330));
    NT_LOG_INFO("RenderTests", "Stepping in: %.1f stops too dark after half a second (the picture %.3f), %.2f after six (%.3f, before %.3f)", static_cast<f64>(-dim), static_cast<f64>(dimPicture), static_cast<f64>(-seen.over), static_cast<f64>(mean()), static_cast<f64>(roomPicture));
    NT_EXPECT(black > -4.5f && black < -2.5f);
    NT_EXPECT(dim > -3.0f && dim < -1.0f);
    NT_EXPECT(dimPicture < roomPicture * 0.7f);
    NT_EXPECT(abs(seen.over) < 0.5f);
    NT_EXPECT_NEAR(seen.ev100, room, 0.5f);

    // A game that knows the day outside does not let it open all the way: the room stays dim, and the way out is short
    settings.exposureLowest = room + 3.0f;
    NT_REQUIRE(after(60));
    NT_EXPECT_NEAR(seen.ev100, room + 3.0f, 0.2f);
    NT_EXPECT_NEAR(seen.over, -3.0f, 0.4f);
    settings.exposureLowest = -6.0f, settings.exposureHighest = room - 2.0f; // and the other way, slowly
    NT_REQUIRE(after(400));
    NT_EXPECT_NEAR(seen.ev100, room - 2.0f, 0.2f);

    // The day seen through a door, a small part of the picture: the average hardly knows of it, but with highlights that
    // count for more the room gets darker before anybody steps out
    settings.exposureHighest = 18.0f;
    MaterialDesc daylight;
    daylight.baseColor = {0, 0, 0, 1}, daylight.emissive = {1, 1, 1, 1}, daylight.emissiveIntensity = 4000.0f;
    t.scene.addInstance(t.cube, t.scene.addMaterial(daylight), trs({0.0f, 1.2f, 3.0f}, 1.6f));
    NT_REQUIRE(after(120));
    const f32 plain = seen.ev100, contrast = seen.contrast;
    settings.exposureHighlights = 0.5f;
    NT_REQUIRE(after(120));
    NT_LOG_INFO("RenderTests", "A door to the day: the average alone EV %.2f (the room was %.2f), the bright part stands out by %.1f stops, with it EV %.2f", static_cast<f64>(plain), static_cast<f64>(room), static_cast<f64>(contrast), static_cast<f64>(seen.ev100));
    NT_EXPECT(contrast > 2.0f);
    NT_EXPECT(seen.ev100 > plain + 0.5f && seen.ev100 < plain + 1.6f);

    // Told to rest, it does not follow a small change at all, and a large one to its end
    t.scene.sun.illuminance = 10000.0f, t.scene.environmentIntensity = 0.1f;
    settings.exposureHighlights = 0.0f, settings.exposureRest = 0.3f;
    NT_REQUIRE(after(240));
    const f32 rests = seen.ev100;
    t.scene.sun.illuminance *= 1.1f, t.scene.environmentIntensity *= 1.1f;
    NT_REQUIRE(after(60));
    NT_EXPECT_EQ(seen.ev100, rests);
    t.scene.sun.illuminance *= 2.0f, t.scene.environmentIntensity *= 2.0f;
    NT_REQUIRE(after(240));
    NT_LOG_INFO("RenderTests", "Rested at EV %.2f, then went to EV %.2f", static_cast<f64>(rests), static_cast<f64>(seen.ev100));
    NT_EXPECT(seen.ev100 > rests + 0.5f);
    NT_EXPECT_NEAR(seen.over, 0.0f, 0.1f);

    rhi::destroyTexture(gpu.device, target);
    renderer.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

#endif
