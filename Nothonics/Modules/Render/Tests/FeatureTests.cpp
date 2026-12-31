#if !defined(__wasm__)

#include <Nothonics/Core/Log.h>
#include <Nothonics/Render/DebugDraw.h>
#include <Nothonics/Render/Effects.h>
#include <Nothonics/Render/Foliage.h>
#include <Nothonics/Render/Particles.h>
#include <Nothonics/Render/Skinning.h>
#include <Nothonics/Render/SpriteBatch.h>
#include <Nothonics/Render/TerrainRenderer.h>
#include <Nothonics/Render/Water.h>

#include "RenderTestUtil.h"

using namespace rendertest;

namespace {

// A valley: a smooth bowl with hills and a ridge (heights in [0, 1]).
Array<f32> valleyHeights(u32 resolution) {
    Array<f32> heights;
    heights.resize(resolution * resolution);
    for (u32 z = 0; z < resolution; ++z) {
        for (u32 x = 0; x < resolution; ++x) {
            const f32 u = static_cast<f32>(x) / static_cast<f32>(resolution - 1) * 2.0f - 1.0f;
            const f32 v = static_cast<f32>(z) / static_cast<f32>(resolution - 1) * 2.0f - 1.0f;
            const f32 bowl = (u * u + v * v) * 0.35f;
            const f32 hills = (sin(u * 9.0f) * cos(v * 7.0f) + 1.0f) * 0.06f;
            const f32 ridge = max(0.0f, 1.0f - abs(v + 0.7f) * 4.0f) * 0.4f * (0.6f + 0.4f * sin(u * 5.0f));
            heights[z * resolution + x] = clamp(bowl + hills + ridge, 0.0f, 1.0f);
        }
    }
    return heights;
}

// A bent bar: two joints, vertices weighted by height.
void makeSkinnedBar(geometry::Mesh& mesh, geometry::MorphShape& morph) {
    mesh = geometry::makeCylinder(0.15f, 2.0f, 16).toMesh(0.6f);
    for (const Vec3& p : mesh.positions) {
        const f32 t = clamp((p.y + 1.0f) * 0.5f, 0.0f, 1.0f); // the cylinder spans y in [-1, 1]
        mesh.joints.push(geometry::JointIndices{{0, 1, 0, 0}});
        mesh.weights.push(Vec4{1.0f - t, t, 0.0f, 0.0f});
        // The morph bulges the middle.
        morph.positions.push(Vec3{p.x, 0.0f, p.z} * max(0.0f, 1.0f - abs(p.y) * 1.5f));
    }
}

} // namespace

NT_TEST(RenderFeatures, OutdoorScene) {
    Gpu gpu;
    if (!gpu) return;
    TestScene t;
    NT_REQUIRE(t.build(gpu.device, 0));
    t.scene.removeInstance(0); // the ground plane: the terrain replaces it
    Renderer renderer;
    NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
    renderer.settings.autoExposure = false;
    renderer.settings.manualEv100 = 14.0f;

    TerrainRenderer terrain;
    NT_REQUIRE(terrain.initialize(renderer));
    const u32 resolution = 257;
    Array<f32> heights = valleyHeights(resolution);
    TerrainDesc td;
    td.resolution = resolution;
    td.heights = heights.data();
    td.origin = {-128.0f, -6.0f, -128.0f};
    td.size = 256.0f;
    td.heightScale = 40.0f;
    NT_REQUIRE(terrain.setTerrain(td));
    NT_EXPECT(terrain.levels() >= 3);
    NT_EXPECT(abs(terrain.heightAt(0.0f, 0.0f) - (-6.0f + heights[128 * resolution + 128] * 40.0f)) < 0.05f);

    FoliageRenderer foliage;
    NT_REQUIRE(foliage.initialize(renderer, 1u << 18));
    foliage.scatter({-25.0f, -10.0f}, {25.0f, 25.0f}, 60.0f, [&](f32 x, f32 z) { return terrain.heightAt(x, z); });
    NT_EXPECT(foliage.instanceCount() > 10000);

    WaterRenderer water;
    NT_REQUIRE(water.initialize(renderer));
    WaterDesc wd;
    wd.center = {0.0f, -3.5f, 0.0f};
    wd.size = 120.0f;
    water.add(wd);

    ParticleSystem particles;
    NT_REQUIRE(particles.initialize(renderer, 1u << 16));
    ParticleEmitterDesc sparks;
    sparks.position = {2.0f, terrain.heightAt(2.0f, 0.0f) + 0.5f, 0.0f};
    sparks.rate = 400.0f;
    sparks.capacity = 2048;
    sparks.groundHeight = terrain.heightAt(2.0f, 0.0f);
    const EmitterId sparkEmitter = particles.addEmitter(sparks);
    NT_EXPECT(sparkEmitter != kInvalidEmitter);
    ParticleEmitterDesc smoke = sparks;
    smoke.position.x = -2.0f;
    smoke.additive = false;
    smoke.lit = true;
    smoke.gravity = {0.0f, 0.5f, 0.0f};
    smoke.colorStart = {0.6f, 0.6f, 0.6f, 0.6f};
    smoke.colorEnd = {0.4f, 0.4f, 0.4f, 0.0f};
    smoke.sizeStart = 0.3f;
    smoke.sizeEnd = 1.2f;
    smoke.rate = 60.0f;
    particles.addEmitter(smoke);
    particles.burst(sparkEmitter, 200);

    SkinningSystem skinning;
    NT_REQUIRE(skinning.initialize(renderer, t.scene));
    geometry::Mesh bar;
    geometry::MorphShape bulge;
    makeSkinnedBar(bar, bulge);
    MaterialDesc barMaterial;
    barMaterial.baseColor = {0.8f, 0.3f, 0.6f, 1};
    const MaterialId barMaterialId = t.scene.addMaterial(barMaterial);
    const f32 groundY = terrain.heightAt(0.0f, 2.0f);
    const DeformableId skinned =
        skinning.add(bar, Span<const geometry::MorphShape>(&bulge, 1), barMaterialId, trs({0.0f, groundY + 1.0f, 2.0f}));
    NT_REQUIRE(skinned != kInvalidDeformable);
    const Mat4 bend[] = {Mat4::identity(), Quat::fromAxisAngle({0, 0, 1}, 0.6f).toMat4()};
    skinning.setJointMatrices(skinned, bend);
    const f32 morphWeights[] = {1.0f};
    skinning.setMorphWeights(skinned, morphWeights);

    DebugDraw debug;
    NT_REQUIRE(debug.initialize(renderer));

    renderer.addFeature(&skinning);
    renderer.addFeature(&terrain);
    renderer.addFeature(&foliage);
    renderer.addFeature(&water);
    renderer.addFeature(&particles);
    renderer.addFeature(&debug);

    t.camera.position = {0.0f, groundY + 3.0f, 9.0f};
    t.camera.lookAt({0.0f, groundY + 0.5f, 0.0f});
    rhi::Texture* target = makeTarget(gpu.device, 960, 540);
    for (u32 frame = 0; frame < 8; ++frame) {
        debug.grid({0.0f, groundY + 0.05f, 0.0f}, 4.0f, 8, {0.2f, 0.9f, 1.0f, 1});
        debug.axes(trs({0.0f, groundY + 0.1f, 0.0f}), 1.0f);
        debug.sphere({2.0f, groundY + 1.0f, 0.0f}, 0.5f, {1, 1, 0, 1});
        debug.text({0.0f, groundY + 2.5f, 2.0f}, "Skinned + morphed", {1, 1, 1, 1}, 2.0f);
        debug.screenText({8.0f, 8.0f}, "Nothonics debug text", {1, 0.8f, 0.2f, 1}, 2.0f);
        renderFrames(gpu.device, renderer, t.scene, t.camera, target, 1);
    }
    Image image;
    NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image));
    savePng(image, "features_outdoor");
    NT_EXPECT_GOLDEN(image, "outdoor");
    NT_LOG_INFO("RenderTests", "outdoor: %u terrain nodes (%u levels), %u foliage instances, graph %u passes", terrain.visibleNodes(),
                terrain.levels(), foliage.instanceCount(), renderer.stats().graph.passes);
    NT_EXPECT(terrain.visibleNodes() > 0);
    NT_EXPECT(brightness(image, 480, 10) > 0.15f); // sky
    NT_EXPECT(brightness(image, 480, 500) > 0.02f); // ground
    // The screen text's first glyph pixels are drawn in the top-left corner.
    bool textFound = false;
    for (u32 y = 8; y < 24 && !textFound; ++y) {
        for (u32 x = 8; x < 40 && !textFound; ++x) textFound = image.at(x, y)[0] > 150 && image.at(x, y)[0] > image.at(x, y)[2] + 40;
    }
    NT_EXPECT(textFound);

    rhi::destroyTexture(gpu.device, target);
    debug.shutdown();
    skinning.shutdown();
    particles.shutdown();
    water.shutdown();
    foliage.shutdown();
    terrain.shutdown();
    renderer.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

// The same few frames twice, once with a jump of the origin in the middle: nothing of it may be seen.
NT_TEST(RenderFeatures, ShiftedOriginIsNotSeen) {
    Gpu gpu;
    if (!gpu) return;
    const Vec3 offset{1024.0f, -64.0f, 1472.0f};
    Image images[3];
    for (u32 run = 0; run < 3; ++run) { // 0: no shift; 1: shifted; 2: shifted, but the renderer is not told (as a check of the test)
        TestScene t;
        NT_REQUIRE(t.build(gpu.device, 5));
        Renderer renderer;
        NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
        renderer.settings.autoExposure = false;
        renderer.settings.manualEv100 = 14.0f;
        renderer.settings.globalIllumination = true;
        TerrainRenderer terrain;
        NT_REQUIRE(terrain.initialize(renderer));
        const u32 resolution = 129;
        const Array<f32> heights = valleyHeights(resolution);
        TerrainDesc td;
        td.resolution = resolution;
        td.heights = heights.data();
        td.origin = {-64.0f, -4.0f, -100.0f};
        td.size = 128.0f;
        td.heightScale = 20.0f;
        NT_REQUIRE(terrain.setTerrain(td));
        FoliageRenderer foliage;
        NT_REQUIRE(foliage.initialize(renderer, 1u << 14));
        foliage.scatter({-8.0f, -8.0f}, {8.0f, -3.0f}, 60.0f, [](f32, f32) { return 0.0f; });
        WaterRenderer water;
        NT_REQUIRE(water.initialize(renderer));
        WaterDesc wd;
        wd.center = {0.0f, 0.15f, 24.0f};
        wd.size = 40.0f;
        water.add(wd);
        ParticleSystem particles;
        NT_REQUIRE(particles.initialize(renderer, 1u << 12));
        ParticleEmitterDesc sparks;
        sparks.position = {1.0f, 0.5f, 2.0f};
        sparks.rate = 600.0f;
        sparks.capacity = 1024;
        sparks.groundHeight = 0.0f;
        const EmitterId emitter = particles.addEmitter(sparks);
        NT_REQUIRE(emitter != kInvalidEmitter);
        ParticleEffects effects;
        NT_REQUIRE(effects.initialize(renderer, &t.scene));
        EffectDesc smoke;
        smoke.loops = true;
        EffectEmitter puffs;
        puffs.rate = 80.0f;
        puffs.turbulence = 3.0f;
        puffs.collision = EffectCollision::Ground;
        smoke.emitters.push(puffs);
        const EffectId effect = effects.play(smoke, trs({-2.0f, 0.5f, 2.0f}));
        DecalDesc decal;
        decal.transform = trs({0.0f, 0.0f, 3.0f}, 1.5f);
        decal.color = {1, 0, 0, 1};
        t.scene.addDecal(decal);
        RenderFeature* features[] = {&terrain, &foliage, &water, &particles, &effects};
        for (RenderFeature* feature : features) renderer.addFeature(feature, &t.scene);
        const InstanceId ball = 2;
        const Mat4 home = t.scene.transform(ball);

        rhi::Texture* target = makeTarget(gpu.device, 640, 360);
        Vec3 origin{};
        for (u32 frame = 0; frame < 24; ++frame) {
            if (frame == 22 && run > 0) {
                origin = offset;
                if (run == 1) {
                    renderer.shiftOrigin(t.scene, offset);
                } else {
                    t.scene.shiftOrigin(offset);
                    for (RenderFeature* feature : features) feature->shiftOrigin(offset);
                }
                t.camera.position -= offset;
            }
            effects.update(1.0f / 60.0f);
            // A moving ball and camera, for the motion vectors
            Mat4 at = home;
            at.columns[3] += Vec4{Vec3{0.0f, static_cast<f32>(frame) * 0.03125f, 0.0f} - origin, 0.0f};
            t.scene.setTransform(ball, at);
            t.camera.position.x += 0.015625f;
            renderFrames(gpu.device, renderer, t.scene, t.camera, target, 1);
        }
        NT_EXPECT(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, images[run]));
        const char* names[] = {"origin_still", "origin_shifted", "origin_forgotten"};
        savePng(images[run], names[run]);
        NT_EXPECT_NEAR(water.heightAt(0, 3.0f - origin.x, 20.0f - origin.z) + origin.y, 0.15f, 0.5f);
        static f32 level = 0.0f;
        if (run == 0) level = water.heightAt(0, 3.0f, 20.0f);
        else NT_EXPECT_NEAR(water.heightAt(0, 3.0f - origin.x, 20.0f - origin.z) + origin.y, level, 1e-3f);
        effects.remove(effect);
        rhi::destroyTexture(gpu.device, target);
        effects.shutdown();
        particles.shutdown();
        water.shutdown();
        foliage.shutdown();
        terrain.shutdown();
        renderer.shutdown();
    }
    f64 difference[2] = {};
    u32 visible[2] = {};
    for (u32 k = 0; k < 2; ++k) {
        for (u32 i = 0; i < images[0].pixels.size(); ++i) {
            const i32 d = static_cast<i32>(images[k + 1].pixels[i]) - static_cast<i32>(images[0].pixels[i]);
            difference[k] += static_cast<f64>(d * d);
            if (d * d > 16 * 16) ++visible[k];
        }
        difference[k] /= static_cast<f64>(images[0].pixels.size());
    }
    NT_LOG_INFO("RenderTests", "Origin shift: mean square difference %.3f with %u visible of %u; without the history %.3f with %u", difference[0], visible[0],
                images[0].pixels.size(), difference[1], visible[1]);
    NT_EXPECT(difference[0] < 1.5);
    NT_EXPECT(difference[1] > 4.0 * difference[0]);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

NT_TEST(RenderFeatures, SkinningDeformsVertices) {
    Gpu gpu;
    if (!gpu) return;
    TestScene t;
    NT_REQUIRE(t.build(gpu.device, 0));
    Renderer renderer;
    NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
    renderer.settings.autoExposure = false;
    renderer.settings.manualEv100 = 14.0f;
    SkinningSystem skinning;
    NT_REQUIRE(skinning.initialize(renderer, t.scene));
    renderer.addFeature(&skinning);
    geometry::Mesh bar;
    geometry::MorphShape bulge;
    makeSkinnedBar(bar, bulge);
    MaterialDesc white;
    const DeformableId id = skinning.add(bar, {}, t.scene.addMaterial(white), trs({0.0f, 1.0f, 0.0f}));
    NT_REQUIRE(id != kInvalidDeformable);
    // Joint 1 moves 1.5 m along +x: the top of the bar follows, the bottom stays.
    Mat4 moved = Mat4::identity();
    moved.columns[3] = Vec4{1.5f, 0.0f, 0.0f, 1.0f};
    const Mat4 joints[] = {Mat4::identity(), moved};
    skinning.setJointMatrices(id, joints);
    t.camera.position = {0.0f, 1.0f, 6.0f};
    t.camera.lookAt({0.0f, 1.0f, 0.0f});
    rhi::Texture* target = makeTarget(gpu.device, 320, 180);
    renderFrames(gpu.device, renderer, t.scene, t.camera, target, 2);
    Image image;
    NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image));
    savePng(image, "features_skinning");
    NT_EXPECT_GOLDEN(image, "skinning");
    // Upper part shifted right: brighter (bar) pixels right of center near the top of the bar.
    f32 left = 0.0f, right = 0.0f;
    for (u32 x = 0; x < 160; ++x) left += brightness(image, x, 60);
    for (u32 x = 160; x < 320; ++x) right += brightness(image, x, 60);
    NT_EXPECT(right > left);
    rhi::destroyTexture(gpu.device, target);
    skinning.shutdown();
    renderer.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

// A crowd of the same shape has its rest pose and weights once, until the last of them is gone.
NT_TEST(RenderFeatures, BodiesOfOneShapeShareTheirRestPose) {
    Gpu gpu;
    if (!gpu) return;
    TestScene t;
    NT_REQUIRE(t.build(gpu.device, 0));
    Renderer renderer;
    NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
    SkinningSystem skinning;
    NT_REQUIRE(skinning.initialize(renderer, t.scene));
    renderer.addFeature(&skinning);
    geometry::Mesh bar, other;
    geometry::MorphShape bulge;
    makeSkinnedBar(bar, bulge), other = bar;
    for (Vec3& p : other.positions) p = p * 1.1f;
    const auto poses = [&] {
        u32 count = 0;
        for (const MeshPool::Share& share : t.scene.meshes().census()) count += share.name == Name("Deformable rest pose") ? share.meshes : 0;
        return count;
    };
    const MaterialId white = t.scene.addMaterial(MaterialDesc{});
    const auto add = [&](const geometry::Mesh& mesh) { return skinning.add(mesh, {}, white, trs({0.0f, 1.0f, 0.0f})); };
    const DeformableId first = add(bar), second = add(bar);
    NT_REQUIRE(first != kInvalidDeformable && second != kInvalidDeformable);
    NT_EXPECT_EQ(poses(), 1u);
    const DeformableId third = add(other);
    NT_EXPECT_EQ(poses(), 2u);
    skinning.remove(first);
    NT_EXPECT_EQ(poses(), 2u);
    skinning.remove(second);
    NT_EXPECT_EQ(poses(), 1u);
    const DeformableId again = add(bar);
    NT_EXPECT_EQ(poses(), 2u);
    skinning.remove(third), skinning.remove(again);
    NT_EXPECT_EQ(poses(), 0u);
    skinning.shutdown();
    renderer.shutdown();
}

// Cloth: what the program says each frame looks like a mesh that was made so.
NT_TEST(RenderFeatures, ShapedMeshesFollowTheirShape) {
    Gpu gpu;
    if (!gpu) return;
    const geometry::Mesh ball = geometry::makeUvSphere(0.5f, 32, 16).toMesh();
    geometry::Mesh egg = ball;
    for (Vec3& p : egg.positions) p = p * Vec3{1.0f, 1.8f, 1.0f} + Vec3{1.2f, 1.0f, 0.0f};
    for (Vec3& n : egg.normals) n = normalize(n * Vec3{1.0f, 1.0f / 1.8f, 1.0f});
    Image images[2];
    for (u32 way = 0; way < 2; ++way) {
        TestScene t;
        NT_REQUIRE(t.build(gpu.device, 0));
        Renderer renderer;
        NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
        renderer.settings.autoExposure = false;
        renderer.settings.manualEv100 = 14.0f;
        renderer.settings.taa = false;
        SkinningSystem skinning;
        NT_REQUIRE(skinning.initialize(renderer, t.scene));
        renderer.addFeature(&skinning);
        const MaterialId material = t.scene.addMaterial(MaterialDesc{});
        t.camera.position = {0.0f, 1.0f, 6.0f};
        t.camera.lookAt({0.0f, 1.0f, 0.0f});
        rhi::Texture* target = makeTarget(gpu.device, 320, 180);
        if (way == 0) {
            t.scene.addInstance(t.scene.addMesh(egg), material, Mat4::identity());
        } else {
            const DeformableId id = skinning.addShaped(ball, {&material, 1});
            NT_REQUIRE(id != kInvalidDeformable);
            geometry::Mesh other = egg;
            for (Vec3& p : other.positions) p.x -= 9.0f; // out of the picture, then into it
            skinning.setShape(id, other.positions, other.normals);
            renderFrames(gpu.device, renderer, t.scene, t.camera, target, 1);
            skinning.setShape(id, egg.positions, egg.normals);
        }
        renderFrames(gpu.device, renderer, t.scene, t.camera, target, 3);
        NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, images[way]));
        rhi::destroyTexture(gpu.device, target);
        skinning.shutdown();
        renderer.shutdown();
    }
    f64 difference = 0.0;
    for (u32 y = 0; y < 180; ++y) {
        for (u32 x = 0; x < 320; ++x) difference += static_cast<f64>(abs(brightness(images[0], x, y) - brightness(images[1], x, y)));
    }
    NT_EXPECT(difference / (320.0 * 180.0) < 0.004);
    NT_EXPECT(brightness(images[1], 224, 90) > 0.2f);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

NT_TEST(RenderFeatures, DualQuaternionSkinningKeepsVolume) {
    Gpu gpu;
    if (!gpu) return;
    TestScene t;
    NT_REQUIRE(t.build(gpu.device, 0));
    Renderer renderer;
    NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
    renderer.settings.autoExposure = false;
    renderer.settings.manualEv100 = 14.0f;
    SkinningSystem skinning;
    NT_REQUIRE(skinning.initialize(renderer, t.scene));
    renderer.addFeature(&skinning);
    geometry::Mesh bar;
    makeRoundBar(bar);
    const DeformableId id = skinning.add(bar, {}, t.scene.addMaterial(MaterialDesc{}), trs({0.0f, 1.0f, 0.0f}));
    NT_REQUIRE(id != kInvalidDeformable);
    t.camera.position = {0.0f, 1.0f, 5.0f};
    t.camera.lookAt({0.0f, 1.0f, 0.0f});
    rhi::Texture* target = makeTarget(gpu.device, 320, 180);
    auto draw = [&](bool dual, const DualQuat& top, const char* name, Image& image) {
        const DualQuat joints[] = {DualQuat{}, top};
        const Mat4 matrices[] = {Mat4::identity(), top.toMat4()};
        if (dual) skinning.setJointDualQuats(id, joints);
        else skinning.setJointMatrices(id, matrices);
        renderFrames(gpu.device, renderer, t.scene, t.camera, target, 8);
        const bool ok = captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image);
        if (ok) savePng(image, name);
        return ok;
    };
    auto difference = [](const Image& a, const Image& b) {
        f32 sum = 0.0f;
        for (u32 y = 0; y < a.height; ++y) {
            for (u32 x = 0; x < a.width; ++x) sum += abs(brightness(a, x, y) - brightness(b, x, y));
        }
        return sum / static_cast<f32>(a.width * a.height);
    };
    const DualQuat twist = DualQuat::fromRotationTranslation(Quat::fromAxisAngle({0, 1, 0}, 3.0f), {});
    const DualQuat shift = DualQuat::fromTranslation({0.8f, 0.0f, 0.0f});
    Image rest, twistedLinear, twistedDual, shiftedLinear, shiftedDual;
    NT_REQUIRE(draw(false, DualQuat{}, "features_dualquat_rest", rest));
    NT_REQUIRE(draw(false, twist, "features_dualquat_twist_linear", twistedLinear));
    NT_REQUIRE(draw(true, twist, "features_dualquat_twist_dual", twistedDual));
    NT_REQUIRE(draw(false, shift, "features_dualquat_shift_linear", shiftedLinear));
    NT_REQUIRE(draw(true, shift, "features_dualquat_shift_dual", shiftedDual));
    // A twisted round bar looks like the bar at rest; linear blending pinches its middle.
    const f32 pinched = difference(rest, twistedLinear), kept = difference(rest, twistedDual);
    NT_EXPECT(kept * 5.0f < pinched);
    // Where nothing turns, both ways agree.
    NT_EXPECT(difference(shiftedLinear, shiftedDual) * 5.0f < pinched);
    NT_EXPECT(difference(rest, shiftedDual) > pinched * 0.5f);
    NT_LOG_INFO("RenderTests", "difference from rest: linear %.5f, dual quaternion %.5f; shifted %.5f", static_cast<f64>(pinched), static_cast<f64>(kept),
                static_cast<f64>(difference(shiftedLinear, shiftedDual)));
    rhi::destroyTexture(gpu.device, target);
    skinning.shutdown();
    renderer.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

NT_TEST(RenderFeatures, SpriteBatching) {
    Gpu gpu;
    if (!gpu) return;
    SpriteBatch sprites;
    NT_REQUIRE(static_cast<bool>(sprites.initialize(gpu.device, 1024, rhi::Format::RGBA8Srgb)));
    Image red, green;
    red.width = red.height = green.width = green.height = 4;
    red.pixels.resize(64);
    green.pixels.resize(64);
    for (u32 i = 0; i < 16; ++i) {
        red.pixels[i * 4 + 0] = 255;
        red.pixels[i * 4 + 1] = 0;
        red.pixels[i * 4 + 2] = 0;
        red.pixels[i * 4 + 3] = 255;
        green.pixels[i * 4 + 0] = 0;
        green.pixels[i * 4 + 1] = 255;
        green.pixels[i * 4 + 2] = 0;
        green.pixels[i * 4 + 3] = 255;
    }
    const SpriteTexture r = sprites.addTexture(red, true);
    const SpriteTexture g = sprites.addTexture(green, true);
    rhi::Texture* target = makeTarget(gpu.device, 128, 128);
    rhi::CommandList* cmd = rhi::beginFrame(gpu.device);
    rhi::cmdBarrier(cmd, rhi::TextureBarrier{target, rhi::ResourceState::Undefined, rhi::ResourceState::ColorAttachment});
    const rhi::ColorAttachment color{rhi::textureView(target), rhi::LoadOp::Clear, rhi::StoreOp::Store, {0, 0, 0, 1}};
    rhi::RenderingDesc pass;
    pass.colors = {&color, 1};
    rhi::cmdBeginRendering(cmd, pass);
    sprites.beginFrame();
    sprites.beginScreen({128, 128});
    // Interleaved textures and layers: the green sprite on layer 1 covers the red one in the middle.
    Sprite s;
    s.size = {64, 64};
    s.origin = {0, 0};
    s.position = {0, 0};
    sprites.draw(r, s);
    s.position = {32, 32};
    s.layer = 1.0f;
    sprites.draw(g, s);
    s.position = {64, 64};
    s.layer = 0.0f;
    sprites.draw(r, s);
    sprites.render(cmd);
    rhi::cmdEndRendering(cmd);
    rhi::endFrame(gpu.device);
    rhi::waitIdle(gpu.device);
    NT_EXPECT_EQ(sprites.lastDrawCalls(), 2u); // red (layer 0, both), then green (layer 1)
    Image image;
    NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image));
    savePng(image, "features_sprites");
    NT_EXPECT_GOLDEN(image, "sprites");
    NT_EXPECT(image.at(10, 10)[0] > 200);  // red
    NT_EXPECT(image.at(64, 64)[1] > 200);  // green over red
    NT_EXPECT(image.at(64, 64)[0] < 50);
    NT_EXPECT(image.at(120, 120)[0] > 200); // red
    NT_EXPECT(image.at(120, 10)[0] < 20);   // background
    rhi::destroyTexture(gpu.device, target);
    sprites.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

NT_TEST(RenderFeatures, DebugDrawLifetimes) {
    Gpu gpu;
    if (!gpu) return;
    TestScene t;
    NT_REQUIRE(t.build(gpu.device, 1));
    Renderer renderer;
    NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
    DebugDraw debug;
    NT_REQUIRE(debug.initialize(renderer));
    renderer.addFeature(&debug);
    debug.line({0, 0, 0}, {1, 1, 1}, {1, 0, 0, 1});                 // one frame
    debug.line({0, 0, 0}, {1, 0, 0}, {0, 1, 0, 1}, 1.0f / 30.0f);   // two frames at 60 Hz
    debug.box(Aabb{{-1, 0, -1}, {1, 2, 1}}, {1, 1, 1, 1}, 10.0f);  // 12 lines, ten seconds
    debug.triangle({0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1, 0.5f});
    debug.text({0, 1, 0}, "hello", {1, 1, 1, 1});
    rhi::Texture* target = makeTarget(gpu.device, 160, 90);
    renderFrames(gpu.device, renderer, t.scene, t.camera, target, 1);
    NT_EXPECT_EQ(debug.lineCount(), 14u);
    renderFrames(gpu.device, renderer, t.scene, t.camera, target, 1);
    NT_EXPECT_EQ(debug.lineCount(), 13u); // the one-frame line is gone
    NT_EXPECT_EQ(debug.triangleCount(), 0u);
    NT_EXPECT_EQ(debug.textCount(), 0u);
    renderFrames(gpu.device, renderer, t.scene, t.camera, target, 2);
    NT_EXPECT_EQ(debug.lineCount(), 12u); // the box remains
    rhi::destroyTexture(gpu.device, target);
    debug.shutdown();
    renderer.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}


NT_TEST(RenderFeatures, TerrainSplatLayersAndHoles) {
    Gpu gpu;
    if (!gpu) return;
    TestScene t;
    NT_REQUIRE(t.build(gpu.device, 0));
    for (u32 i = 0; i < t.scene.instanceHighWater(); ++i) t.scene.removeInstance(i);
    Renderer renderer;
    NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
    renderer.settings = qualitySettings(QualityPreset::Low, rhi::deviceInfo(gpu.device));
    renderer.settings.autoExposure = false;
    renderer.settings.manualEv100 = 13.0f;
    renderer.settings.renderScale = 1.0f;
    renderer.settings.taa = false;
    renderer.settings.shadows = ShadowMode::Off;
    TerrainRenderer terrain;
    NT_REQUIRE(terrain.initialize(renderer));
    const u32 n = 65;
    Array<f32> heights;
    heights.resize(n * n);
    for (f32& h : heights) h = 0.0f;
    // Quadrants: layer 0 red, 1 green, 2 blue, 3 white.
    Array<u8> splat;
    splat.resize(n * n * 4);
    for (u32 z = 0; z < n; ++z) {
        for (u32 x = 0; x < n; ++x) {
            const u32 layer = (x < n / 2 ? 0u : 1u) + (z < n / 2 ? 0u : 2u);
            for (u32 c = 0; c < 4; ++c) splat[(z * n + x) * 4 + c] = c == layer ? 255 : 0;
        }
    }
    // A square hole in the middle.
    Array<u8> holes;
    holes.resize((n - 1) * (n - 1));
    for (u32 z = 0; z < n - 1; ++z) {
        for (u32 x = 0; x < n - 1; ++x) holes[z * (n - 1) + x] = (x >= 28 && x < 36 && z >= 28 && z < 36) ? 1 : 0;
    }
    TerrainDesc td;
    td.resolution = n;
    td.heights = heights.data();
    td.origin = {-32, 0, -32};
    td.size = 64.0f;
    td.heightScale = 1.0f;
    td.patchResolution = 16;
    td.splat = splat.data();
    td.holes = holes.data();
    td.layers[0].color = {0.8f, 0.05f, 0.05f, 1};
    td.layers[1].color = {0.05f, 0.8f, 0.05f, 1};
    td.layers[2].color = {0.05f, 0.05f, 0.8f, 1};
    td.layers[3].color = {0.8f, 0.8f, 0.8f, 1};
    NT_REQUIRE(terrain.setTerrain(td));
    renderer.addFeature(&terrain);
    t.camera.position = {0.0f, 60.0f, 0.01f};
    t.camera.lookAt({0.0f, 0.0f, 0.0f}, {0, 0, -1});
    rhi::Texture* target = makeTarget(gpu.device, 256, 256);
    renderFrames(gpu.device, renderer, t.scene, t.camera, target, 2);
    Image image;
    NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image));
    savePng(image, "features_terrain_splat");
    NT_EXPECT_GOLDEN(image, "terrain_layers");
    // Looking down with -z up the screen: x grows to the right, z downward.
    const u8* topLeft = image.at(64, 64);      // x < 0, z < 0: red
    const u8* topRight = image.at(192, 64);    // x > 0, z < 0: green
    const u8* bottomLeft = image.at(64, 192);  // x < 0, z > 0: blue
    const u8* bottomRight = image.at(192, 192); // white
    NT_EXPECT(topLeft[0] > topLeft[1] + 40 && topLeft[0] > topLeft[2] + 40);
    NT_EXPECT(topRight[1] > topRight[0] + 40 && topRight[1] > topRight[2] + 40);
    NT_EXPECT(bottomLeft[2] > bottomLeft[0] + 40 && bottomLeft[2] > bottomLeft[1] + 40);
    NT_EXPECT(bottomRight[0] > 100 && bottomRight[1] > 100 && bottomRight[2] > 100);
    // The hole shows what is below the terrain (the sky), not a layer color.
    const u8* hole = image.at(128, 128);
    const u8* beside = image.at(128, 100);
    NT_EXPECT(abs(static_cast<i32>(hole[0]) - beside[0]) + abs(static_cast<i32>(hole[1]) - beside[1]) + abs(static_cast<i32>(hole[2]) - beside[2]) > 60);
    // The same picture from the other four layers
    Array<u8> none;
    none.resize(splat.size());
    for (u32 i = 0; i < 4; ++i) td.layers[4 + i] = td.layers[i], td.layers[i].color = {0, 0, 0, 1};
    terrain.setLayers(td.layers);
    terrain.setSplat(none.data(), splat.data());
    renderFrames(gpu.device, renderer, t.scene, t.camera, target, 2);
    Image others;
    NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, others));
    NT_EXPECT(asset::compareImages(image, others).changed < 0.01f);
    rhi::destroyTexture(gpu.device, target);
    terrain.shutdown();
    renderer.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

// Painted layers with textures: in tiles on flat ground, from the side on a cliff, with bumps from normal maps.
NT_TEST(RenderFeatures, TerrainLayerTextures) {
    Gpu gpu;
    if (!gpu) return;
    TestScene t;
    NT_REQUIRE(t.build(gpu.device, 0));
    for (u32 i = 0; i < t.scene.instanceHighWater(); ++i) t.scene.removeInstance(i);
    Renderer renderer;
    NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
    renderer.settings = qualitySettings(QualityPreset::Low, rhi::deviceInfo(gpu.device));
    renderer.settings.autoExposure = false;
    renderer.settings.manualEv100 = 14.0f;
    renderer.settings.renderScale = 1.0f;
    renderer.settings.taa = false;
    renderer.settings.shadows = ShadowMode::Off;
    // A checkerboard in white and dark red, and round bumps
    asset::Image checks, bumps;
    checks.width = checks.height = bumps.width = bumps.height = 256;
    checks.pixels.resize(256 * 256 * 4);
    bumps.pixels.resize(256 * 256 * 4);
    for (u32 y = 0; y < 256; ++y) {
        for (u32 x = 0; x < 256; ++x) {
            const bool light = (x / 128 + y / 128) % 2 == 0;
            const u8 color[] = {255, static_cast<u8>(light ? 255 : 40), static_cast<u8>(light ? 255 : 40), 255};
            __builtin_memcpy(&checks.pixels[(y * 256 + x) * 4], color, 4);
            const f32 u = static_cast<f32>(x) / 127.5f - 1.0f, v = 1.0f - static_cast<f32>(y) / 127.5f, d = sqrt(u * u + v * v);
            const Vec3 n = d < 0.8f ? normalize(Vec3{u, v, 0.8f}) : Vec3{0, 0, 1};
            const u8 normal[] = {static_cast<u8>(n.x * 127.0f + 128.0f), static_cast<u8>(n.y * 127.0f + 128.0f), static_cast<u8>(n.z * 127.0f + 128.0f), 255};
            __builtin_memcpy(&bumps.pixels[(y * 256 + x) * 4], normal, 4);
        }
    }
    const TextureId color = t.scene.textures().add(checks, true, "Checks"), normal = t.scene.textures().add(bumps, false, "Bumps");
    TerrainRenderer terrain;
    NT_REQUIRE(terrain.initialize(renderer));
    const u32 n = 65;
    Array<f32> heights;
    Array<u8> splat;
    for (u32 z = 0; z < n; ++z) {
        for (u32 x = 0; x < n; ++x) {
            heights.push(z < 20 ? 1.0f : z > 23 ? 0.0f : static_cast<f32>(23 - z) / 3.0f); // a cliff at the back
            const bool left = x < n / 2;
            splat.pushAll(static_cast<u8>(left ? 255 : 0), static_cast<u8>(left ? 0 : 255), static_cast<u8>(0), static_cast<u8>(0));
        }
    }
    TerrainDesc td;
    td.resolution = n;
    td.heights = heights.data();
    td.origin = {-16, 0, -16};
    td.size = 32.0f;
    td.heightScale = 8.0f;
    td.patchResolution = 16;
    td.splat = splat.data();
    td.layers[0] = {{0.8f, 0.8f, 0.8f, 1}, 0.9f, color, kNoTexture, 4.0f};
    td.layers[1] = {{0.5f, 0.5f, 0.5f, 1}, 0.9f, kNoTexture, normal, 2.0f};
    NT_REQUIRE(terrain.setTerrain(td));
    renderer.addFeature(&terrain);
    t.camera.position = {0.0f, 9.0f, 14.0f};
    t.camera.lookAt({0.0f, 1.0f, -4.0f}, {0, 1, 0});
    rhi::Texture* target = makeTarget(gpu.device, 512, 320);
    renderFrames(gpu.device, renderer, t.scene, t.camera, target, 3);
    Image image;
    NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image));
    savePng(image, "features_terrain_textures");
    NT_EXPECT_GOLDEN(image, "terrain_textures");
    u32 red = 0, white = 0;
    for (u32 y = 100; y < 320; ++y) {
        for (u32 x = 0; x < 240; ++x) {
            const u8* p = image.at(x, y);
            red += p[0] > p[1] + 60;
            white += p[1] > 120 && p[0] < p[1] + 40;
        }
    }
    NT_EXPECT(red > 15000 && white > 15000);
    rhi::destroyTexture(gpu.device, target);
    terrain.shutdown();
    renderer.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

NT_TEST(RenderFeatures, GlobalIlluminationFollowsTheLight) {
    // From noon to dusk at once: a few frames later it must look as if it had always been dusk.
    Gpu gpu;
    if (!gpu) return;
    f32 average[4] = {};
    for (u32 run = 0; run < 4; ++run) { // the last two without ray tracing hardware
        TestScene t;
        NT_REQUIRE(t.build(gpu.device));
        Renderer renderer;
        NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
        renderer.settings.globalIllumination = true;
        renderer.settings.softwareRays = run >= 2;
        renderer.settings.autoExposure = renderer.settings.taa = renderer.settings.bloom = false;
        renderer.settings.manualEv100 = 5.0f;
        rhi::Texture* target = makeTarget(gpu.device, 320, 180);
        t.scene.sun.illuminance = run % 2 == 0 ? 100000.0f : 100.0f;
        renderFrames(gpu.device, renderer, t.scene, t.camera, target, 30);
        t.scene.sun.illuminance = 100.0f;
        renderFrames(gpu.device, renderer, t.scene, t.camera, target, run < 2 ? 8 : 16);
        Image image;
        NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image));
        savePng(image, String::format("gi_dusk_%u", run).cStr());
        for (u32 y = 90; y < 180; ++y) {
            for (u32 x = 0; x < 320; ++x) average[run] += brightness(image, x, y) / (90.0f * 320.0f);
        }
        rhi::destroyTexture(gpu.device, target);
        renderer.shutdown();
    }
    NT_LOG_INFO("RenderTests", "Dusk after noon %.3f, always dusk %.3f; without hardware %.3f, %.3f", average[0], average[1], average[2], average[3]);
    NT_EXPECT_NEAR(average[2], average[3], 0.03f);
    NT_EXPECT_NEAR(average[1], average[3], 0.03f);
    NT_EXPECT(average[1] > 0.02f && average[1] < 0.8f);
    NT_EXPECT_NEAR(average[0], average[1], 0.03f);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

NT_TEST(RenderFeatures, GlobalIlluminationWithoutHardware) {
    // A white room with a red wall and a green one, lit by a lamp that shines on the floor: the walls color what is
    // near them, and the ceiling has only light that the floor passes on. Compared with ray tracing hardware.
    Gpu gpu;
    if (!gpu) return;
    const bool hardware = rhi::deviceInfo(gpu.device).features.rayQuery;
    Scene::Desc desc;
    desc.maxInstances = 256;
    desc.meshes.maxRayTriangles = 65536;
    Scene scene;
    NT_REQUIRE(scene.initialize(gpu.device, desc));
    const MeshId box = scene.addMesh(cube(1.0f));
    // More triangles than a copy for rays may have.
    const MeshId ball = scene.addMesh(geometry::makeUvSphere(0.5f, 256, 128).toMesh());
    const auto wall = [&](Vec3 at, Vec3 size, LinearColor color) {
        MaterialDesc m;
        m.baseColor = color;
        m.roughness = 1.0f;
        Transform t;
        t.translation = at;
        t.scale = size;
        scene.addInstance(box, scene.addMaterial(m), t.toMat4());
    };
    const LinearColor white{0.8f, 0.8f, 0.8f, 1};
    wall({0, -0.25f, 0}, {12, 0.5f, 12}, white);
    wall({0, 6.25f, 0}, {12, 0.5f, 12}, white);
    wall({0, 3, -6.25f}, {12, 7, 0.5f}, white);
    wall({0, 3, 6.25f}, {12, 7, 0.5f}, white);
    wall({-6.25f, 3, 0}, {0.5f, 7, 12}, {0.8f, 0.05f, 0.05f, 1});
    wall({6.25f, 3, 0}, {0.5f, 7, 12}, {0.05f, 0.8f, 0.05f, 1});
    MaterialDesc plain;
    plain.baseColor = white;
    plain.roughness = 1.0f;
    const InstanceId moving = scene.addInstance(ball, scene.addMaterial(plain), trs({0, 1, -2}, 2.0f));
    scene.sun.illuminance = 0.0f;
    LightDesc lamp;
    lamp.type = gpu::LightType::Spot;
    lamp.position = {0, 5.5f, 0};
    lamp.direction = {0, -1, 0};
    lamp.outerAngle = 1.2f;
    lamp.innerAngle = 0.8f;
    lamp.intensity = 3000.0f;
    lamp.range = 20.0f;
    lamp.castShadows = true;
    scene.addLight(lamp);
    Image pictures[4];
    f64 milliseconds[4] = {};
    for (u32 run = 0; run < 4; ++run) { // none, software, hardware, software after the camera has moved here
        if (run == 2 && !hardware) continue;
        Renderer renderer;
        NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
        RenderSettings& s = renderer.settings;
        s.globalIllumination = run > 0;
        s.softwareRays = run != 2;
        s.autoExposure = s.taa = s.bloom = s.ibl = false;
        s.ambientOcclusion = AmbientOcclusionMode::Off;
        s.reflections = ReflectionMode::Off;
        s.manualEv100 = 5.5f;
        scene.ambient = {0, 0, 0, 1};
        Camera camera;
        camera.position = {0, 3, 5.5f};
        camera.fovY = 1.5f;
        camera.lookAt({0, 3, 0});
        rhi::Texture* target = makeTarget(gpu.device, 320, 180);
        if (run == 3) {
            // Three probes to the side, then back: most of them stay where they are, and must stay right.
            scene.setTransform(moving, trs({3, 1, -2}, 2.0f));
            camera.position.x = 6.5f;
            renderFrames(gpu.device, renderer, scene, camera, target, 120);
            scene.setTransform(moving, trs({0, 1, -2}, 2.0f));
            camera.position.x = 0.0f;
        }
        renderFrames(gpu.device, renderer, scene, camera, target, run == 3 ? 6 : 160);
        NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, pictures[run]));
        savePng(pictures[run], String::format("gi_room_%u", run).cStr());
        for (const GpuProfiler::Zone& z : renderer.profiler().zones()) {
            if (StringView(z.name) == "Scene") milliseconds[run] = z.milliseconds;
        }
        rhi::destroyTexture(gpu.device, target);
        renderer.shutdown();
    }
    const auto linear = [&](u32 run, u32 x, u32 y) {
        Vec3 sum{};
        for (u32 v = y - 3; v <= y + 3; ++v) {
            for (u32 u = x - 3; u <= x + 3; ++u) {
                const u8* p = pictures[run].at(u, v);
                sum += Vec3{srgbToLinear(static_cast<f32>(p[0]) / 255.0f), srgbToLinear(static_cast<f32>(p[1]) / 255.0f), srgbToLinear(static_cast<f32>(p[2]) / 255.0f)} / 49.0f;
            }
        }
        return sum;
    };
    const auto difference = [&](u32 a, u32 b) {
        f32 sum = 0.0f;
        for (u32 y = 0; y < 180; ++y) {
            for (u32 x = 0; x < 320; ++x) sum += abs(brightness(pictures[a], x, y) - brightness(pictures[b], x, y)) / (320.0f * 180.0f);
        }
        return sum;
    };
    const Vec3 none = linear(0, 160, 25), ceiling = linear(1, 160, 25), nearRed = linear(1, 95, 60), nearGreen = linear(1, 225, 60);
    NT_LOG_INFO("RenderTests", "Ceiling %.3f without, %.3f with GI; near the red wall %.3f %.3f, near the green one %.3f %.3f", none.x, ceiling.x, nearRed.x,
                nearRed.y, nearGreen.x, nearGreen.y);
    NT_LOG_INFO("RenderTests", "Frame without GI %.2f ms, with software rays %.2f ms, hardware %.2f ms; difference %.4f, of GI %.4f, after moving %.4f", milliseconds[0], milliseconds[1], milliseconds[2],
                hardware ? difference(1, 2) : 0.0f, difference(0, 1), difference(1, 3));
    NT_EXPECT(none.x < 0.002f && ceiling.x > 0.02f);
    NT_EXPECT(nearRed.x > nearRed.y * 1.15f && nearGreen.y > nearGreen.x * 1.15f);
    NT_EXPECT(difference(1, 3) < 0.02f);
    // Even along the ceiling, although probes lie in it.
    f32 darkest = 1.0f, lightest = 0.0f;
    for (u32 x = 130; x < 190; x += 2) {
        darkest = min(darkest, linear(1, x, 25).x);
        lightest = max(lightest, linear(1, x, 25).x);
    }
    NT_LOG_INFO("RenderTests", "Ceiling from %.3f to %.3f", darkest, lightest);
    NT_EXPECT(lightest < darkest * 1.12f);
    if (hardware) NT_EXPECT(difference(1, 2) < 0.02f);
    scene.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

NT_TEST(RenderFeatures, RayTracedShadowsFollowMeshes) {
    // Ray traced shadows of a skinned mesh, then of a mesh that reuses a removed mesh's id.
    Gpu gpu;
    if (!gpu) return;
    if (!rhi::deviceInfo(gpu.device).features.rayQuery) return;
    TestScene t;
    NT_REQUIRE(t.build(gpu.device, 0));
    Renderer renderer;
    NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
    renderer.settings.autoExposure = false;
    renderer.settings.manualEv100 = 14.0f;
    renderer.settings.taa = false;
    renderer.settings.shadows = ShadowMode::RayTraced;
    t.scene.sun.direction = Vec3{0, 1, 0};
    SkinningSystem skinning;
    NT_REQUIRE(skinning.initialize(renderer, t.scene));
    renderer.addFeature(&skinning);
    geometry::Mesh bar;
    geometry::MorphShape bulge;
    makeSkinnedBar(bar, bulge);
    const MaterialId white = t.scene.addMaterial(MaterialDesc{});
    const DeformableId id = skinning.add(bar, {}, white, trs({0.0f, 3.0f, 0.0f}));
    NT_REQUIRE(id != kInvalidDeformable);
    // Looking down from below the casters: only their shadows on the ground are visible.
    t.camera.position = {0.0f, 1.2f, 3.0f};
    t.camera.lookAt({0.0f, 0.0f, 0.0f});
    rhi::Texture* target = makeTarget(gpu.device, 320, 180);
    auto groundAt = [&](f32 x) { // brightness of the ground at (x, 0, 0)
        renderFrames(gpu.device, renderer, t.scene, t.camera, target, 3);
        Image image;
        if (!captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image)) return -1.0f;
        const ViewMatrices view = makeViewMatrices(t.camera, 320, 180, 0, false, nullptr);
        const Vec4 clip = view.viewProjection * Vec4{x, 0.0f, 0.0f, 1.0f};
        return brightness(image, static_cast<u32>((clip.x / clip.w * 0.5f + 0.5f) * 320.0f), static_cast<u32>((0.5f - clip.y / clip.w * 0.5f) * 180.0f));
    };
    const f32 shadowed = groundAt(0.0f);
    const f32 lit = groundAt(1.0f);
    NT_EXPECT(lit > shadowed * 1.5f);
    // The whole bar moves by its joints: the shadow must go with it.
    Mat4 moved = Mat4::identity();
    moved.columns[3] = Vec4{1.0f, 0.0f, 0.0f, 1.0f};
    const Mat4 joints[] = {moved, moved};
    skinning.setJointMatrices(id, joints);
    NT_EXPECT_NEAR(groundAt(1.0f), shadowed, 0.05f);
    NT_EXPECT_NEAR(groundAt(0.0f), lit, 0.05f);
    skinning.remove(id);

    // A small cube, replaced by a wide one: ids are reused after the frames in flight.
    MeshId mesh = t.scene.addMesh(rendertest::cube(0.3f), "Small");
    InstanceId instance = t.scene.addInstance(mesh, white, trs({0.0f, 3.0f, 0.0f}));
    NT_EXPECT_NEAR(groundAt(1.0f), lit, 0.05f);
    const MeshId first = mesh;
    bool reused = false;
    for (u32 i = 0; i < 8 && !reused; ++i) {
        t.scene.removeInstance(instance);
        t.scene.meshes().remove(mesh);
        renderFrames(gpu.device, renderer, t.scene, t.camera, target, 3);
        mesh = t.scene.addMesh(rendertest::cube(3.0f), "Wide");
        instance = t.scene.addInstance(mesh, white, trs({0.0f, 4.0f, 0.0f}));
        reused = mesh == first;
    }
    NT_EXPECT(reused);
    NT_EXPECT_NEAR(groundAt(1.0f), shadowed, 0.05f);
    rhi::destroyTexture(gpu.device, target);
    skinning.shutdown();
    renderer.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

// An instance's transform must light a mesh as if its vertices had been transformed: turned,
// stretched and mirrored, with one-sided and double-sided materials.
NT_TEST(RenderFeatures, TransformedInstancesAreLitLikeTransformedMeshes) {
    Gpu gpu;
    if (!gpu) return;
    const Quat turn = Quat::fromAxisAngle(normalize(Vec3{1.0f, 0.4f, 0.3f}), 0.7f);
    const auto matrix = [&](Vec3 scale) {
        Mat4 m = trs({}, 1.0f, turn);
        m.columns[0] = m.columns[0] * scale.x;
        m.columns[1] = m.columns[1] * scale.y;
        m.columns[2] = m.columns[2] * scale.z;
        return m;
    };
    const Mat4 transforms[] = {matrix({1.0f, 1.0f, 1.0f}), matrix({1.6f, 0.5f, 1.0f}), matrix({-1.0f, 1.0f, 1.0f})};
    rhi::Texture* target = makeTarget(gpu.device, 200, 200);
    for (const Mat4& transform : transforms) {
        for (u32 sides = 0; sides < 2; ++sides) {
            Image images[2];
            for (u32 baked = 0; baked < 2; ++baked) {
                Scene scene;
                NT_REQUIRE(scene.initialize(gpu.device, Scene::Desc{}));
                MaterialDesc material;
                material.baseColor = {0.8f, 0.6f, 0.4f, 1.0f};
                material.roughness = 0.4f;
                material.doubleSided = sides == 1;
                geometry::Mesh mesh = rendertest::cube(1.6f);
                if (baked == 1) mesh.transform(transform);
                scene.addInstance(scene.addMesh(mesh), scene.addMaterial(material), baked == 1 ? Mat4::identity() : transform);
                Camera camera;
                camera.position = {0.0f, 0.5f, 4.5f};
                camera.lookAt({});
                Renderer renderer;
                NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
                renderer.settings.shadows = ShadowMode::Off;
                renderFrames(gpu.device, renderer, scene, camera, target, 8);
                NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, images[baked]));
                renderer.shutdown();
                scene.shutdown();
            }
            f32 worst = 0.0f;
            for (u32 y = 60; y < 140; y += 4)
                for (u32 x = 60; x < 140; x += 4) worst = max(worst, abs(brightness(images[0], x, y) - brightness(images[1], x, y)));
            if (worst >= 0.03f) NT_LOG_INFO("RenderTests", "Transform %u, sides %u: %.3f", static_cast<u32>(&transform - transforms), sides, static_cast<f64>(worst));
            NT_EXPECT(worst < 0.03f);
        }
    }
    rhi::destroyTexture(gpu.device, target);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

// The maps of a lamp are as large as the picture needs them, and tiny on the sides that nothing in it is lit from.
NT_TEST(RenderFeatures, LampShadowsAreAsLargeAsNeeded) {
    Gpu gpu;
    if (!gpu) return;
    Scene scene;
    NT_REQUIRE(scene.initialize(gpu.device, Scene::Desc{}));
    scene.sun.illuminance = 0.0f;
    scene.ambient = {0, 0, 0, 1};
    MaterialDesc plaster;
    plaster.baseColor = {0.8f, 0.8f, 0.8f, 1.0f};
    plaster.roughness = 1.0f;
    const MaterialId white = scene.addMaterial(plaster);
    scene.addInstance(scene.addMesh(plane(20.0f, 1)), white, Mat4::identity());
    scene.addInstance(scene.addMesh(rendertest::cube(1.0f)), white, trs({1.5f, 1.0f, 0.0f}));
    LightDesc lamp;
    lamp.position = {0.0f, 2.5f, 0.0f};
    lamp.intensity = 400.0f;
    lamp.range = 12.0f;
    lamp.castShadows = true;
    scene.addLight(lamp);
    Renderer renderer;
    NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
    RenderSettings& s = renderer.settings;
    s.shadows = ShadowMode::Off; // no cascades
    s.autoExposure = s.taa = s.bloom = s.ibl = s.globalIllumination = false;
    s.ambientOcclusion = AmbientOcclusionMode::Off;
    s.reflections = ReflectionMode::Off;
    s.manualEv100 = 5.0f;
    rhi::Texture* target = makeTarget(gpu.device, 320, 180);
    Camera camera;
    camera.position = {3.0f, 6.0f, 5.0f};
    camera.lookAt({3.0f, 0, 0});
    renderFrames(gpu.device, renderer, scene, camera, target, 3);
    Image image;
    NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image));
    savePng(image, "lamp_shadow");
    const ViewMatrices view = makeViewMatrices(camera, 320, 180, 0, false, nullptr);
    const auto at = [&](Vec3 p) {
        const Vec4 clip = view.viewProjection * Vec4{p, 1.0f};
        return brightness(image, static_cast<u32>((clip.x / clip.w * 0.5f + 0.5f) * 320.0f), static_cast<u32>((0.5f - clip.y / clip.w * 0.5f) * 180.0f));
    };
    NT_EXPECT(at({3.0f, 0, 0}) < 0.05f); // behind the cube
    NT_EXPECT(at({3.0f, 0, 2.5f}) > 0.15f && at({3.0f, 0, -2.5f}) > 0.15f);
    const u64 whole = static_cast<u64>(s.shadowMapSize) * s.shadowMapSize;
    NT_EXPECT_EQ(renderer.stats().shadowViews, 6u);
    NT_EXPECT(renderer.stats().shadowTexels < whole);
    // Larger in a larger picture
    const u64 small = renderer.stats().shadowTexels;
    rhi::Texture* large = makeTarget(gpu.device, 1280, 720);
    renderFrames(gpu.device, renderer, scene, camera, large, 1);
    NT_EXPECT(renderer.stats().shadowTexels > small && renderer.stats().shadowTexels < 6 * whole);
    // The lamp is behind the camera, and lights nothing that is seen
    camera.position = {30.0f, 3.0f, 0.0f};
    camera.lookAt({40.0f, 0, 0});
    renderFrames(gpu.device, renderer, scene, camera, large, 1);
    NT_EXPECT_EQ(renderer.stats().shadowTexels, 6 * whole / 64);
    rhi::destroyTexture(gpu.device, target);
    rhi::destroyTexture(gpu.device, large);
    renderer.shutdown();
    scene.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

// What a mirror shows is as bright as the thing itself, by lamplight too; a lamp's own bulb, set not
// to cast shadows, doesn't darken it.
NT_TEST(RenderFeatures, TracedReflectionsShowLampLight) {
    Gpu gpu;
    if (!gpu || !rhi::deviceInfo(gpu.device).features.rayQuery) return;
    Scene scene;
    NT_REQUIRE(scene.initialize(gpu.device, Scene::Desc{}));
    scene.sun.illuminance = 0.0f;
    MaterialDesc mirror;
    mirror.baseColor = {0.95f, 0.95f, 0.95f, 1.0f};
    mirror.metallic = 1.0f;
    mirror.roughness = 0.03f;
    scene.addInstance(scene.addMesh(plane(12.0f, 1)), scene.addMaterial(mirror), Mat4::identity());
    MaterialDesc plaster;
    plaster.baseColor = {0.8f, 0.8f, 0.8f, 1.0f};
    plaster.roughness = 0.9f;
    const MaterialId white = scene.addMaterial(plaster);
    scene.addInstance(scene.addMesh(rendertest::cube(6.0f)), white, trs({0.0f, 3.01f, -5.5f}));
    LightDesc lamp;
    lamp.position = {0.0f, 2.0f, 0.0f};
    lamp.intensity = 2.0f;
    lamp.range = 15.0f;
    lamp.castShadows = true;
    scene.addLight(lamp);
    scene.addInstance(scene.addMesh(rendertest::cube(0.2f)), white, trs(lamp.position), false);
    Camera camera;
    camera.position = {0.0f, 1.5f, 5.0f};
    camera.lookAt({});
    Renderer renderer;
    NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
    renderer.settings.reflections = ReflectionMode::RayTraced;
    renderer.settings.ambientOcclusion = AmbientOcclusionMode::Off;
    renderer.settings.autoExposure = true;
    renderer.settings.bloom = false;
    rhi::Texture* target = makeTarget(gpu.device, 320, 180);
    renderFrames(gpu.device, renderer, scene, camera, target, 60);
    Image image;
    NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, image));
    savePng(image, "lamp_reflection");
    NT_EXPECT_GOLDEN(image, "lamp_reflection");
    const ViewMatrices view = makeViewMatrices(camera, 320, 180, 0, false, nullptr);
    const auto at = [&](f32 y) {
        const Vec4 clip = view.viewProjection * Vec4{0.6f, y, -2.5f, 1.0f};
        return brightness(image, static_cast<u32>((clip.x / clip.w * 0.5f + 0.5f) * 320.0f), static_cast<u32>((0.5f - clip.y / clip.w * 0.5f) * 180.0f));
    };
    const f32 wall = at(1.2f), reflected = at(-1.2f);
    NT_LOG_INFO("RenderTests", "Wall by lamplight %.3f, in the mirror %.3f", static_cast<f64>(wall), static_cast<f64>(reflected));
    NT_EXPECT(wall > 0.2f && wall < 0.9f);
    NT_EXPECT_NEAR(reflected, wall, 0.12f);
    rhi::destroyTexture(gpu.device, target);
    renderer.shutdown();
    scene.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

// A lone sphere has nothing but the sky to reflect: screen-space rays must not find the sphere itself.
NT_TEST(RenderFeatures, ScreenSpaceReflectionsSkipTheirOwnSurface) {
    Gpu gpu;
    if (!gpu) return;
    Scene scene;
    NT_REQUIRE(scene.initialize(gpu.device, Scene::Desc{}));
    MaterialDesc gold;
    gold.baseColor = {1.0f, 0.77f, 0.34f, 1.0f};
    gold.metallic = 1.0f;
    gold.roughness = 0.1f;
    scene.addInstance(scene.addMesh(geometry::makeUvSphere(1.0f, 64, 32).toMesh()), scene.addMaterial(gold), Mat4::identity());
    Camera camera;
    camera.position = {0.0f, 0.5f, 4.0f};
    camera.lookAt({});
    rhi::Texture* target = makeTarget(gpu.device, 200, 200);
    Image images[2];
    for (u32 i = 0; i < 2; ++i) {
        Renderer renderer;
        NT_REQUIRE(static_cast<bool>(renderer.initialize(gpu.device, {rhi::Format::RGBA8Srgb})));
        renderer.settings.reflections = i == 0 ? ReflectionMode::Off : ReflectionMode::ScreenSpace;
        renderFrames(gpu.device, renderer, scene, camera, target, 30);
        NT_REQUIRE(captureTexture(gpu.device, target, rhi::ResourceState::ColorAttachment, images[i]));
        renderer.shutdown();
    }
    u32 different = 0;
    for (u32 y = 0; y < 200; ++y)
        for (u32 x = 0; x < 200; ++x) different += abs(brightness(images[0], x, y) - brightness(images[1], x, y)) > 0.06f ? 1u : 0u;
    NT_LOG_INFO("RenderTests", "Sphere reflecting itself: %u pixels", different);
    NT_EXPECT(different < 60);
    rhi::destroyTexture(gpu.device, target);
    scene.shutdown();
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(gpu.device), 0u);
}

#endif
