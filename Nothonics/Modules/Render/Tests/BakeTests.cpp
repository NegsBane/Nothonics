#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Geometry/Uv.h>
#include <Nothonics/Math/Transform.h>
#include <Nothonics/Platform/Time.h>
#include <Nothonics/Render/LightBaker.h>
#include <Nothonics/Test/Test.h>

#if !defined(__wasm__)
#include "RenderTestUtil.h"
#endif

using namespace nt;
using namespace nt::render;

namespace {

// The light in a lightmap, over pi.
Vec3 lightAt(const Lightmap& map, u32 x, u32 y) {
    const u8* p = map.image.at(x, y);
    const Vec3 root = Vec3{static_cast<f32>(p[0]), static_cast<f32>(p[1]), static_cast<f32>(p[2])} * (static_cast<f32>(p[3]) / (255.0f * 255.0f));
    return root * root * map.range;
}
Vec3 lightAt(const BakedLight& light, u32 instance, Vec2 uv) {
    const LightmapPlace& place = light.instances[instance];
    const Lightmap& map = light.lightmaps[place.lightmap];
    const f32 size = static_cast<f32>(map.image.width);
    return lightAt(map, static_cast<u32>((uv.x * place.scaleOffset.x + place.scaleOffset.z) * size), static_cast<u32>((uv.y * place.scaleOffset.y + place.scaleOffset.w) * size));
}

} // namespace

NT_TEST(LightBaker, OpenSky) {
    // Under an even sky of radiance 3, the light over pi is 3 on open ground, and nearly half of that at a high wall.
    geometry::Mesh ground = geometry::makePlane({20, 20}).toMesh();
    NT_REQUIRE(geometry::generateLightmapUvs(ground));
    const BakeMaterial black = [] {
        BakeMaterial m;
        m.color = {0, 0, 0, 1};
        return m;
    }();
    const geometry::Mesh wall = geometry::makeCube(Vec3{1.0f}).toMesh();
    Transform at;
    at.translation = {10, 2, 0};
    at.scale = {1, 4, 20};
    BakeInstance instances[2];
    instances[0] = {&ground, Mat4::identity(), {&black, 1}, 1.0f};
    instances[1] = {&wall, at.toMat4(), {&black, 1}, 0.0f};
    const auto sky = [](Vec3) { return Vec3{3, 3, 1.5f}; };
    BakeScene scene{{instances, 2}, {}, {}, sky};
    scene.sun.illuminance = 0.0f;
    BakeSettings settings;
    settings.texelsPerMeter = 2.0f;
    settings.lightmapSize = 256;
    settings.denoise = false; // (it blurs what is near the wall)
    settings.probesMin = {-9, 1, -5};
    settings.probesMax = {9, 5, 5};
    BakedLight light;
    NT_REQUIRE(bakeLight(scene, settings, light));
    NT_REQUIRE(light.lightmaps.size() == 1 && light.instances.size() == 2);
    NT_EXPECT_EQ(light.instances[1].lightmap, kInvalidId);
    // Where a point of the ground is in the lightmap.
    const auto groundAt = [&](f32 x, f32 z) {
        for (u32 t = 0; t < ground.indices.size(); t += 3) {
            const u32 a = ground.indices[t], b = ground.indices[t + 1], c = ground.indices[t + 2];
            const Vec2 p{ground.positions[a].x, ground.positions[a].z}, u = Vec2{ground.positions[b].x, ground.positions[b].z} - p, v = Vec2{ground.positions[c].x, ground.positions[c].z} - p, q = Vec2{x, z} - p;
            const f32 area = u.x * v.y - u.y * v.x, i = (q.x * v.y - q.y * v.x) / area, j = (u.x * q.y - u.y * q.x) / area;
            if (i >= 0.0f && j >= 0.0f && i + j <= 1.0f) return lightAt(light, 0, ground.uvs2[a] * (1.0f - i - j) + ground.uvs2[b] * i + ground.uvs2[c] * j);
        }
        return Vec3{};
    };
    const Vec3 open = groundAt(-8, 0), near = groundAt(9.1f, 0);
    NT_LOG_INFO("RenderTests", "Open ground %.3f %.3f %.3f, at the wall %.3f", open.x, open.y, open.z, near.x);
    NT_EXPECT_NEAR(open.x, 3.0f, 0.12f);
    NT_EXPECT_NEAR(open.z, 1.5f, 0.06f);
    NT_EXPECT_NEAR(near.x, 1.7f, 0.2f); // (the texels are half a meter wide)
    // Light probes: from above everything, from below nothing (the ground is black).
    Vec4 sh[3];
    NT_REQUIRE(light.probes.sample({0, 2, 0}, sh));
    NT_EXPECT(dot(sh[0], Vec4{0, 1, 0, 1}) > 2.6f && dot(sh[0], Vec4{0, -1, 0, 1}) < 0.6f);
    NT_EXPECT_NEAR(dot(sh[0], Vec4{0, 0, 1, 1}), 1.7f, 0.2f);
    NT_EXPECT_NEAR(sh[2].w * 2.0f, sh[0].w, 0.01f);
    NT_EXPECT(!light.probes.sample({-9, 20, 0}, sh));
    // Files.
    Array<u8> file;
    saveBakedLight(light, file);
    BakedLight loaded;
    NT_REQUIRE(loadBakedLight(file.span(), loaded));
    NT_EXPECT(loaded.lightmaps.size() == 1 && loaded.instances.size() == 2 && loaded.probes.values.size() == light.probes.values.size());
    NT_EXPECT(__builtin_memcmp(loaded.lightmaps[0].image.pixels.data(), light.lightmaps[0].image.pixels.data(), light.lightmaps[0].image.pixels.size()) == 0);
    NT_EXPECT(loaded.lightmaps[0].range == light.lightmaps[0].range && loaded.instances[0].scaleOffset == light.instances[0].scaleOffset);
    for (u32 cut = 0; cut < file.size(); cut += 997) NT_EXPECT(!loadBakedLight(Span<const u8>(file.data(), cut), loaded));
}

NT_TEST(LightBaker, EvenLightInAClosedBox) {
    // Walls that glow with 1 and reflect half: after all bounces, 2 from everywhere.
    geometry::Mesh box = geometry::makeCube(Vec3{4.0f}).toMesh();
    for (u32 i = 0; i < box.indices.size(); i += 3) swap(box.indices[i], box.indices[i + 1]); // seen from inside
    for (Vec3& n : box.normals) n = -n;
    NT_REQUIRE(geometry::generateLightmapUvs(box));
    BakeMaterial glowing;
    glowing.color = {0.5f, 0.5f, 0.5f, 1};
    glowing.emissive = {1, 1, 1, 1};
    const BakeInstance instance{&box, Mat4::identity(), {&glowing, 1}, 1.0f};
    const auto sky = [](Vec3) { return Vec3{1000, 1000, 1000}; };
    BakeScene scene{{&instance, 1}, {}, {}, sky};
    BakeSettings settings;
    settings.texelsPerMeter = 4.0f;
    settings.lightmapSize = 256;
    settings.bounces = 12;
    settings.samples = 128;
    settings.probesMin = {-3, -3, -3}; // some of them outside of the box
    settings.probesMax = {1, 1, 1};
    BakedLight light;
    NT_REQUIRE(bakeLight(scene, settings, light));
    u32 checked = 0;
    f32 lowest = 1e9f, highest = 0.0f;
    for (u32 v = 0; v < box.vertexCount(); ++v) {
        const Vec3 l = lightAt(light, 0, box.uvs2[v]);
        lowest = min(lowest, l.x);
        highest = max(highest, l.x);
        ++checked;
    }
    NT_LOG_INFO("RenderTests", "%u corners of the box: %.3f to %.3f", checked, lowest, highest);
    NT_EXPECT(lowest > 1.85f && highest < 2.15f);
    const Vec3 places[] = {{0, 0, 0}, {-1, -1, 1}, {0.5f, -1, 0}};
    for (const Vec3 at : places) {
        Vec4 sh[3];
        NT_REQUIRE(light.probes.sample(at, sh));
        NT_EXPECT_NEAR(sh[0].w, 2.0f, 0.1f);
        NT_EXPECT(length(sh[0].xyz()) < 0.15f);
    }
}

#if !defined(__wasm__)

using namespace rendertest;

NT_TEST(LightBaker, LooksLikeTheRenderer) {
    // The same place under the computed sky, in the evening: with the renderer's own sky light, and baked. The lamp's
    // light is baked in the second picture too, with its shadow.
    Gpu gpu;
    if (!gpu) return;
    Scene::Desc desc;
    desc.maxInstances = 256;
    Scene scene;
    NT_REQUIRE(scene.initialize(gpu.device, desc));
    geometry::Mesh ground = geometry::makePlane({24, 24}).toMesh(), block = geometry::makeCube(Vec3{1.0f}).toMesh();
    NT_REQUIRE(geometry::generateLightmapUvs(ground) && geometry::generateLightmapUvs(block));
    const MeshId groundMesh = scene.addMesh(ground), blockMesh = scene.addMesh(block), ballMesh = scene.addMesh(geometry::makeUvSphere(0.5f, 32, 16).toMesh());
    MaterialDesc gray, red;
    gray.baseColor = {0.5f, 0.5f, 0.5f, 1};
    red.baseColor = {0.7f, 0.1f, 0.1f, 1};
    gray.roughness = red.roughness = 1.0f;
    const MaterialId grayId = scene.addMaterial(gray), redId = scene.addMaterial(red);
    Transform wall;
    wall.translation = {-1, 1.5f, -1};
    wall.scale = {0.5f, 3, 4};
    const InstanceId instances[] = {scene.addInstance(groundMesh, grayId, Mat4::identity()), scene.addInstance(blockMesh, redId, wall.toMat4())};
    const InstanceId ball = scene.addInstance(ballMesh, grayId, trs({4, 0.6f, 2}));
    scene.sun.direction = normalize(Vec3{-1, 0.35f, 0.2f});
    scene.sun.illuminance = 400.0f;
    LightDesc lamp;
    lamp.type = gpu::LightType::Point;
    lamp.position = {2.5f, 2.5f, -1};
    lamp.intensity = 250.0f;
    lamp.range = 12.0f;
    lamp.castShadows = true;
    lamp.baked = true;
    scene.addLight(lamp);

    const f64 start = platform::secondsNow();
    const SkyModel sky(scene.atmosphere, scene.sun);
    const f64 skyDone = platform::secondsNow();
    const BakeMaterial materials[] = {BakeMaterial(gray), BakeMaterial(red)};
    const BakeInstance bake[] = {{&ground, Mat4::identity(), {&materials[0], 1}, 1.0f}, {&block, wall.toMat4(), {&materials[1], 1}, 1.0f}};
    BakeSettings settings;
    settings.probesMin = {-6, 0.3f, -6};
    settings.probesMax = {6, 4, 6};
    settings.samples = settings.probeSamples = 96;
    BakedLight light;
    NT_REQUIRE(bakeLight({bake, scene.sun, {&lamp, 1}, sky}, settings, light));
    NT_LOG_INFO("RenderTests", "Sky %.0f ms, baking %.0f ms (%u lightmaps, %u probes)", (skyDone - start) * 1000.0, (platform::secondsNow() - skyDone) * 1000.0, light.lightmaps.size(),
                light.probes.values.size() / 3);
    writePng("RenderTestOutput/lightmap.png", light.lightmaps[0].image);

    Camera camera;
    camera.position = {5, 6, 9};
    camera.lookAt({1, 0.5f, 0});
    camera.fovY = 0.9f;
    Image pictures[4];
    f32 behindWall[4] = {}, open[4] = {};
    const RenderPath paths[] = {RenderPath::Forward, RenderPath::Forward, RenderPath::Deferred, RenderPath::Forward};
    for (u32 run = 0; run < 4; ++run) { // computed now; baked; baked, deferred; removed again
        if (run == 1) NT_REQUIRE(scene.setBakedLight(light, instances));
        if (run == 3) scene.clearBakedLight();
        Renderer renderer;
        NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
        RenderSettings& s = renderer.settings;
        s.path = paths[run];
        s.autoExposure = s.taa = s.bloom = s.globalIllumination = false;
        s.ambientOcclusion = AmbientOcclusionMode::Off;
        s.reflections = ReflectionMode::Off;
        s.tonemapper = Tonemapper::None;
        s.manualEv100 = 6.5f;
        rhi::Texture* target = makeTarget(gpu.device, 480, 270);
        renderFrames(gpu.device, renderer, scene, camera, target, 4);
        NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, pictures[run]));
        savePng(pictures[run], String::format("baked_%u", run).cStr());
        const auto see = [&](Vec3 at) {
            const Vec4 clip = makeViewMatrices(camera, 480, 270, 0, false, nullptr).viewProjection * Vec4{at, 1};
            const u32 x = static_cast<u32>((clip.x / clip.w * 0.5f + 0.5f) * 480.0f), y = static_cast<u32>((0.5f - clip.y / clip.w * 0.5f) * 270.0f);
            f32 sum = 0.0f;
            for (u32 v = y - 1; v <= y + 1; ++v) {
                for (u32 u = x - 1; u <= x + 1; ++u) sum += srgbToLinear(static_cast<f32>(pictures[run].at(u, v)[1]) / 255.0f) / 9.0f;
            }
            return sum;
        };
        behindWall[run] = see({2.2f, 0, 3.5f});
        open[run] = see({5, 0, 0});
        rhi::destroyTexture(gpu.device, target);
        renderer.shutdown();
        NT_LOG_INFO("RenderTests", "Picture %u: %.3f under the lamp, %.3f in the open", run, behindWall[run], open[run]);
    }
    NT_EXPECT_NEAR(behindWall[1], behindWall[0], behindWall[0] * 0.15f);
    NT_EXPECT_NEAR(open[1], open[0], open[0] * 0.12f);
    NT_EXPECT_NEAR(open[2], open[1], open[1] * 0.04f);
    NT_EXPECT_NEAR(open[3], open[0], 0.004f);
    // A thing that moves is lit by the probes where it is.
    NT_REQUIRE(scene.setBakedLight(light, instances));
    scene.setTransform(ball, trs({50, 0.6f, 0})); // away from all probes: as without them
    scene.setTransform(ball, trs({4, 0.6f, 2}));
    scene.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

#endif
