#include <Nothonics/Math/Transform.h>
#include <Nothonics/Render/Effects.h>
#include <Nothonics/Test/Test.h>

#if !defined(__wasm__)
#include "RenderTestUtil.h"
#include <Nothonics/Render/Water.h>
#endif

using namespace nt;
using namespace nt::render;

namespace {

EffectEmitter still() { // particles that stay where they start, for a second
    EffectEmitter e;
    e.extent = {};
    e.spread = 0.0f;
    e.speed = {0.0f};
    e.lifetime = {1.0f};
    e.scale = {1.0f};
    e.gravity = {};
    return e;
}

} // namespace

NT_TEST(RenderEffects, LifeCurves) {
    LifeCurve<f32> curve(2.0f);
    NT_EXPECT_EQ(curve.at(0.7f), 2.0f);
    curve = LifeCurve<f32>(1.0f, 3.0f);
    NT_EXPECT_EQ(curve.at(0.5f), 2.0f);
    curve.set({{0.25f, 1.0f}, {0.5f, 5.0f}, {0.75f, 5.0f}, {1.0f, 0.0f}});
    NT_EXPECT(curve.at(0.0f) == 1.0f && curve.at(0.375f) == 3.0f && curve.at(0.6f) == 5.0f && curve.at(0.875f) == 2.5f && curve.at(2.0f) == 0.0f);
}

NT_TEST(RenderEffects, EmissionAndEnd) {
    ParticleEffects effects;
    EffectDesc desc;
    EffectEmitter e = still();
    e.delay = 0.5f;
    e.duration = 1.0f;
    e.rate = 100.0f;
    e.bursts.push({0.25f, 7});
    desc.emitters.push(e);
    const EffectId id = effects.play(desc, Vec3{1, 2, 3});
    u32 most = 0;
    u32 frames = 0;
    for (; effects.alive(id) && frames < 1000; ++frames) {
        effects.update(0.01f);
        most = max(most, effects.particles(id, 0).size() > 0 ? effects.particleCount() : 0u);
        if (frames == 48) NT_EXPECT_EQ(effects.particleCount(), 0u); // the delay
        if (frames == 60) NT_EXPECT_NEAR(static_cast<f32>(effects.particleCount()), 11.0f, 1.0f);
        for (const EffectParticle& p : effects.particles(id, 0)) NT_EXPECT(p.position == (Vec3{1, 2, 3}));
    }
    NT_EXPECT_NEAR(static_cast<f32>(most), 107.0f, 2.0f);
    NT_EXPECT_NEAR(static_cast<f32>(frames), 250.0f, 3.0f); // delay, emission, and the last one's life
    NT_EXPECT(effects.effectCount() == 0 && effects.particles(id, 0).empty() && !effects.spawn(id, 0, {}, {}));
    effects.move(id, Mat4::identity()); // ignored
    // One that loops goes on until it is stopped. Ids are not confused with older ones.
    desc.loops = true;
    const EffectId looping = effects.play(desc, Vec3{});
    NT_EXPECT(looping != id && !effects.alive(id));
    for (u32 i = 0; i < 500; ++i) effects.update(0.01f);
    NT_EXPECT(effects.alive(looping) && effects.particleCount() > 0);
    effects.stop(looping);
    for (u32 i = 0; i < 110; ++i) effects.update(0.01f);
    NT_EXPECT(!effects.alive(looping));
    // The capacity is kept.
    desc.emitters[0].capacity = 5;
    const EffectId few = effects.play(desc, Vec3{});
    for (u32 i = 0; i < 100; ++i) effects.update(0.01f);
    NT_EXPECT_EQ(effects.particleCount(), 5u);
    effects.remove(few);
    NT_EXPECT_EQ(effects.effectCount(), 0u);
}

NT_TEST(RenderEffects, CollisionsAndSubEmitters) {
    ParticleEffects effects;
    EffectDesc desc;
    EffectEmitter ball = still();
    ball.bursts.push({0.0f, 1});
    ball.gravity = {0, -10, 0};
    ball.lifetime = {2.0f};
    ball.collision = EffectCollision::Ground;
    ball.bounce = 0.5f;
    ball.sub.push({SubEmitter::When::Hit, 1, 3, 0.0f});
    ball.sub.push({SubEmitter::When::Death, 2, 4, 0.0f});
    ball.sub.push({SubEmitter::When::Birth, 2, 2, 0.0f});
    desc.emitters.push(ball);
    EffectEmitter mark = still();
    mark.lifetime = {10.0f};
    desc.emitters.push(mark);
    desc.emitters.push(mark);
    const EffectId id = effects.play(desc, Vec3{0, 5, 0});
    effects.update(0.01f);
    NT_EXPECT_EQ(effects.particles(id, 2).size(), 2u); // born
    f32 lowest = 10.0f, highestAfter = 0.0f;
    u32 hits = 0;
    for (u32 i = 1; i < 199; ++i) {
        effects.update(0.01f);
        if (effects.particles(id, 0).empty()) break;
        const EffectParticle& p = effects.particles(id, 0)[0];
        lowest = min(lowest, p.position.y);
        hits = static_cast<u32>(effects.particles(id, 1).size()) / 3;
        if (hits == 1) highestAfter = max(highestAfter, p.position.y);
    }
    NT_EXPECT(lowest >= 0.0f && lowest < 0.05f);
    NT_EXPECT_EQ(hits, 1u);                    // falls for a second, then flies for one
    NT_EXPECT_NEAR(highestAfter, 1.25f, 0.1f); // half the speed: a quarter of the height
    for (const EffectParticle& p : effects.particles(id, 1)) NT_EXPECT_NEAR(p.position.y, 0.0f, 0.01f);
    for (u32 i = 0; i < 5; ++i) effects.update(0.01f);
    NT_EXPECT(effects.particles(id, 0).empty());
    NT_EXPECT_EQ(effects.particles(id, 2).size(), 6u);

    // The world: a wall at x = 1, which ends them.
    desc = EffectDesc{};
    EffectEmitter shot = still();
    shot.collision = EffectCollision::World;
    shot.dieOnHit = true;
    desc.emitters.push(shot);
    effects.setCollision([](Vec3 from, Vec3 to, EffectHit& hit) {
        if (from.x > 1.0f || to.x < 1.0f) return false;
        hit = {lerp(from, to, (1.0f - from.x) / (to.x - from.x)), {-1, 0, 0}};
        return true;
    });
    desc.loops = true;
    const EffectId gun = effects.play(desc, Vec3{});
    NT_REQUIRE(effects.spawn(gun, 0, {}, {10, 0, 0}) && effects.spawn(gun, 0, {}, {-10, 0, 0}));
    for (u32 i = 0; i < 15; ++i) effects.update(0.01f);
    NT_REQUIRE(effects.particles(gun, 0).size() == 1);
    NT_EXPECT(effects.particles(gun, 0)[0].velocity.x < 0.0f);
}

NT_TEST(RenderEffects, ShapesAttachmentAndSteering) {
    ParticleEffects effects;
    EffectDesc desc;
    EffectEmitter e = still();
    e.bursts.push({0.0f, 200});
    e.shape = EffectShape::Ring;
    e.extent = {2, 0, 0};
    e.speed = {1.0f};
    desc.emitters.push(e);
    e.shape = EffectShape::Box;
    e.extent = {1, 2, 3};
    desc.emitters.push(e);
    e = still();
    e.attached = true;
    e.bursts.push({0.0f, 1});
    e.offset = {1, 0, 0};
    desc.emitters.push(e);
    // Turned: its up is along x.
    const Mat4 turned = Transform{{10, 0, 0}, Quat::fromAxisAngle({0, 0, 1}, -kHalfPi), {1, 1, 1}}.toMat4();
    const EffectId id = effects.play(desc, turned);
    effects.update(1e-4f);
    Vec3 low{1e9f, 1e9f, 1e9f}, high = low * -1.0f;
    for (const EffectParticle& p : effects.particles(id, 0)) {
        NT_EXPECT_NEAR(p.position.x, 10.0f, 1e-3f);
        NT_EXPECT_NEAR(length(p.position - Vec3{10, 0, 0}), 2.0f, 1e-3f);
        NT_EXPECT_NEAR(dot(normalize(p.velocity), (p.position - Vec3{10, 0, 0}) / 2.0f), 1.0f, 1e-3f);
    }
    for (const EffectParticle& p : effects.particles(id, 1)) low = min(low, p.position), high = max(high, p.position);
    NT_EXPECT(high.x - low.x > 3.5f && high.x - low.x <= 4.001f && high.y - low.y > 1.8f && high.y - low.y <= 2.001f && high.z - low.z > 5.5f);
    NT_EXPECT(effects.particles(id, 1)[0].velocity.x > 0.99f);
    // Attached ones stay in the space of the effect; a game can move them.
    NT_REQUIRE(effects.particles(id, 2).size() == 1);
    effects.move(id, Mat4::identity());
    effects.particles(id, 2)[0].velocity = {0, 1, 0};
    for (u32 i = 0; i < 50; ++i) effects.update(0.01f);
    NT_EXPECT(length(effects.particles(id, 2)[0].position - Vec3{1, 0.5f, 0}) < 1e-3f);
    // The same seed gives the same effect.
    Vec3 first[2];
    for (Vec3& p : first) {
        const EffectId again = effects.play(desc, turned, 99);
        effects.update(0.05f);
        p = effects.particles(again, 1)[17].position;
    }
    NT_EXPECT(first[0] == first[1]);
}

#if !defined(__wasm__)

NT_TEST(RenderEffects, Drawing) {
    rendertest::Stage s;
    if (!s) return;
    ParticleEffects effects;
    NT_REQUIRE(effects.initialize(s.renderer, &s.t.scene));
    s.renderer.addFeature(&effects);
    const auto at = [](f32 x, f32 y) { return rendertest::Stage::kCenter + Vec3{x, y, 0}; };
    s.t.scene.addInstance(s.t.scene.addMesh(rendertest::square(1.0f)), s.t.scene.addMaterial(s.flat({0, 0, 0, 1})), rendertest::trs(at(0, 0) + Vec3{0, 0, -3}, 40.0f));
    // A picture of two halves, red then green, over the life.
    Image strip;
    strip.width = 32;
    strip.height = 16;
    strip.pixels.resize(32 * 16 * 4);
    for (u32 i = 0; i < 32 * 16; ++i) {
        const u8 texel[4] = {static_cast<u8>(i % 32 < 16 ? 255 : 0), static_cast<u8>(i % 32 < 16 ? 0 : 255), 0, 255};
        __builtin_memcpy(strip.pixels.data() + i * 4, texel, 4);
    }
    EffectDesc desc;
    desc.loops = true;
    EffectEmitter e = still();
    e.additive = false;
    e.color = LifeCurve<LinearColor>(LinearColor{0.8f, 0.8f, 0.8f, 1});
    e.size = LifeCurve<f32>(0.6f);
    e.rotation = {0.0f};
    e.texture = effects.addTexture(strip);
    e.columns = 2;
    desc.emitters.push(e);
    e.texture = kSoftDot;
    e.columns = 1;
    e.draw = EffectDraw::Streaks;
    e.stretch = 1.0f;
    e.size = LifeCurve<f32>(0.2f);
    e.color = LifeCurve<LinearColor>(LinearColor{0, 0, 0.8f, 1});
    desc.emitters.push(e);
    e.draw = EffectDraw::Trails;
    e.trailTime = 0.5f;
    e.size = LifeCurve<f32>(0.4f);
    e.color = LifeCurve<LinearColor>(LinearColor{0.8f, 0, 0, 1});
    desc.emitters.push(e);
    e.draw = EffectDraw::Meshes;
    e.mesh = s.t.scene.addMesh(rendertest::cube(1.0f));
    e.material = s.t.scene.addMaterial(s.flat({0, 0.8f, 0, 1}));
    e.size = LifeCurve<f32>(0.4f);
    desc.emitters.push(e);
    const EffectId id = effects.play(desc, Vec3{});
    const u32 instances = s.t.scene.instanceHighWater();
    NT_REQUIRE(effects.spawn(id, 0, at(-1.2f, 0), {}) && effects.spawn(id, 1, at(0, 0.6f), {0.7f, 0, 0}) && effects.spawn(id, 2, at(-0.4f, -0.6f), {2, 0, 0}) && effects.spawn(id, 3, at(1.2f, 0), {}));
    const auto step = [&](u32 count) {
        for (u32 i = 0; i < count; ++i) effects.update(0.01f);
        return s.draw({0, 0, 3}, rendertest::Stage::kCenter, 2);
    };
    NT_REQUIRE(step(40));
    rendertest::savePng(s.image, "effects");
    NT_EXPECT_GOLDEN(s.image, "effects");
    NT_EXPECT_EQ(s.channels(at(-1.2f, 0)), 1u); // the first picture
    NT_EXPECT_EQ(s.channels(at(1.2f, 0)), 2u);
    NT_EXPECT_EQ(s.t.scene.instanceHighWater(), instances + 1);
    // The streak is wide along x: 0.35 m to both sides of where it is, and half its own width.
    const f32 streak = 0.4f * 0.7f;
    NT_EXPECT(s.image.at(0, 0)[2] < 20);
    const auto blueAt = [&](f32 x, f32 y) {
        const ViewMatrices view = makeViewMatrices(s.t.camera, 320, 180, 0, false, nullptr);
        const Vec4 clip = view.viewProjection * Vec4{at(x, y), 1.0f};
        return s.image.at(static_cast<u32>((clip.x / clip.w * 0.5f + 0.5f) * 320.0f), static_cast<u32>((0.5f - clip.y / clip.w * 0.5f) * 180.0f));
    };
    NT_EXPECT(blueAt(streak, 0.6f)[2] > 100 && blueAt(streak + 0.2f, 0.6f)[2] > 60 && blueAt(streak, 0.6f + 0.2f)[2] < 20);
    // The trail follows from where it was half a second ago, thinner and fainter there.
    const f32 head = -0.4f + 0.8f;
    NT_EXPECT(blueAt(head - 0.1f, -0.6f)[0] > 60 && blueAt(head - 0.5f, -0.6f)[0] > 20 && blueAt(head + 0.3f, -0.6f)[0] < 20);
    NT_REQUIRE(step(35));
    NT_EXPECT_EQ(s.channels(at(-1.2f, 0)), 2u); // the second picture
    // Everything ends; the instance of the mesh too.
    NT_REQUIRE(step(80));
    NT_EXPECT_EQ(effects.particleCount(), 0u);
    NT_EXPECT_EQ(s.channels(at(1.2f, 0)), 7u); // black: all alike
    NT_EXPECT(!s.t.scene.instanceAlive(instances));
    effects.remove(id);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(s.gpu.device), 0u);
    s.renderer.removeFeature(&effects);
    effects.shutdown();
}

// Fire stands on its particle and points up, however the effect is turned, and leans back when it is carried.
NT_TEST(RenderEffects, FlamesPointUp) {
    rendertest::Stage s;
    if (!s) return;
    ParticleEffects effects;
    NT_REQUIRE(effects.initialize(s.renderer, &s.t.scene));
    s.renderer.addFeature(&effects);
    const Vec3 center = rendertest::Stage::kCenter;
    s.t.scene.addInstance(s.t.scene.addMesh(rendertest::square(1.0f)), s.t.scene.addMaterial(s.flat({0, 0, 0, 1})), rendertest::trs(center + Vec3{0, 0, -3}, 40.0f));
    EffectDesc fire;
    fire.loops = true;
    EffectEmitter e = still();
    e.draw = EffectDraw::Flames, e.attached = true, e.additive = false, e.softness = 0.0f;
    e.rate = 12.0f, e.size = 1.0f, e.flameWidth = 0.6f;
    e.color = LifeCurve<LinearColor>(LinearColor{1, 0.25f, 0.003f, 1});
    fire.emitters.push(e);
    // The light above, below, left and right of the foot
    struct Lit {
        u32 above = 0, below = 0, left = 0, right = 0;
    };
    const auto look = [&](Lit& lit) {
        if (!s.draw({0, 0, 3}, center, 2)) return false;
        lit = {};
        for (u32 y = 0; y < s.image.height; ++y) {
            for (u32 x = 0; x < s.image.width; ++x) {
                const u8* const p = s.image.at(x, y);
                if (p[0] < 40) continue;
                NT_EXPECT(p[0] >= p[2]); // not blue
                ++(y < s.image.height / 2 ? lit.above : lit.below);
                if (y < s.image.height / 3) ++(x < s.image.width / 2 ? lit.left : lit.right); // the tips
            }
        }
        return true;
    };
    const auto step = [&] { for (u32 i = 0; i < 60; ++i) effects.update(1.0f / 60.0f); };
    Lit lit;
    const EffectId id = effects.play(fire, center);
    step();
    NT_REQUIRE(look(lit));
    rendertest::savePng(s.image, "flames");
    NT_EXPECT(lit.above > 1200 && lit.below * 8 < lit.above);
    // Tipped over
    effects.move(id, Transform{center, Quat::fromAxisAngle({0, 0, 1}, kHalfPi)}.toMat4());
    step();
    NT_REQUIRE(look(lit));
    NT_EXPECT(lit.above > 700 && lit.below * 8 < lit.above);
    // Carried to the right, to where it was before
    for (u32 i = 0; i < 60; ++i) {
        effects.move(id, Mat4::translation(center + Vec3{static_cast<f32>(i) * 0.05f - 2.95f, 0, 0}));
        effects.update(1.0f / 60.0f);
    }
    NT_REQUIRE(look(lit));
    rendertest::savePng(s.image, "flames_carried");
    NT_EXPECT(lit.left > 4 * lit.right);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(s.gpu.device), 0u);
    s.renderer.removeFeature(&effects);
    effects.shutdown();
}

// Water replaces what is behind it, so it comes before particles even when it is added after them.
NT_TEST(RenderEffects, OverWater) {
    rendertest::Stage s;
    if (!s) return;
    const Vec3 center = rendertest::Stage::kCenter;
    s.renderer.settings.manualEv100 = 14.0f; // daylight
    ParticleEffects effects;
    NT_REQUIRE(effects.initialize(s.renderer, &s.t.scene));
    s.renderer.addFeature(&effects, &s.t.scene);
    WaterRenderer water;
    NT_REQUIRE(water.initialize(s.renderer));
    WaterDesc desc;
    desc.center = center - Vec3{0, 1.5f, 0};
    desc.size = 60.0f;
    water.add(desc);
    s.renderer.addFeature(&water);
    EffectDesc puff;
    puff.loops = true;
    EffectEmitter e = still();
    e.additive = false;
    e.color = LifeCurve<LinearColor>(LinearColor{1, 0, 0, 1});
    e.intensity = 10000.0f;
    e.size = LifeCurve<f32>(1.5f);
    puff.emitters.push(e);
    const EffectId id = effects.play(puff, Vec3{});
    NT_REQUIRE(effects.spawn(id, 0, center, {}));
    effects.update(0.01f);
    NT_REQUIRE(s.draw({0, 2.0f, 3.0f}, center, 2));
    rendertest::savePng(s.image, "effects_over_water");
    NT_EXPECT_EQ(s.channels(center), 1u);
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(s.gpu.device), 0u);
    s.renderer.removeFeature(&water);
    s.renderer.removeFeature(&effects);
    water.shutdown();
    effects.shutdown();
}

// Nothing of the water is seen inside of a hull, neither from above nor from in there.
NT_TEST(RenderEffects, WaterStaysOutOfHulls) {
    rendertest::Stage s;
    if (!s) return;
    const Vec3 center = rendertest::Stage::kCenter;
    s.renderer.settings.manualEv100 = 14.0f;
    WaterRenderer water;
    NT_REQUIRE(water.initialize(s.renderer));
    WaterDesc desc;
    desc.center = center;
    desc.size = 60.0f;
    desc.ripples = 0.0f;
    makeSea(desc.waves, SeaState{.height = 0.0f});
    water.add(desc);
    s.renderer.addFeature(&water);
    const auto picture = [&](Vec3 from, const char* name, u32 row = rendertest::Stage::kHeight / 2) {
        NT_EXPECT(s.draw(from, center, 2));
        rendertest::savePng(s.image, name);
        const u8* const p = s.image.at(rendertest::Stage::kWidth / 2, row);
        return Vec3{static_cast<f32>(p[0]), static_cast<f32>(p[1]), static_cast<f32>(p[2])};
    };
    const auto differs = [](Vec3 a, Vec3 b) { return length(a - b) > 6.0f; };
    DryPlace hull;
    hull.space.setHeights(-2.0f, 2.0f), hull.space.front = -1.0f, hull.space.back = 1.0f;
    for (auto& row : hull.space.half) {
        for (f32& half : row) half = 0.8f;
    }
    hull.position = center, hull.rotation = Quat::fromAxisAngle({0, 1, 0}, 0.4f);
    constexpr u32 kLower = 140; // from below the middle shows the sky through the water too
    const Vec3 above = Vec3{0, 3.0f, 3.0f}, below = Vec3{0, -0.6f, 0.5f};
    const auto wet = picture(above, "water_hull_none"), wetBelow = picture(below, "water_hull_none_below", kLower);
    s.renderer.removeFeature(&water);
    const auto bare = picture(above, "water_hull_bare"), bareBelow = picture(below, "water_hull_bare_below", kLower);
    s.renderer.addFeature(&water);
    water.setDry({&hull, 1});
    const auto dry = picture(above, "water_hull_dry"), dryBelow = picture(below, "water_hull_dry_below", kLower);
    NT_EXPECT(differs(wet, bare) && differs(wetBelow, bareBelow));
    NT_EXPECT(!differs(dry, bare) && !differs(dryBelow, bareBelow));
    // Rows at heights of their own, dry only from a little below the surface on
    constexpr f32 kHeights[] = {-2.0f, -1.5f, -1.0f, -0.2f, -0.1f, 2.0f};
    for (u32 row = 0; row < DrySpace::kUp; ++row) {
        hull.space.heights[row] = kHeights[row];
        for (f32& half : hull.space.half[row]) half = row < 4 ? 0.0f : 0.8f;
    }
    water.setDry({&hull, 1});
    NT_EXPECT(!differs(picture(above, "water_hull_rows"), bare));
    for (u32 row = 0; row < DrySpace::kUp; ++row) {
        for (f32& half : hull.space.half[row]) half = row < 4 ? 0.8f : 0.0f;
    }
    water.setDry({&hull, 1});
    NT_EXPECT(!differs(picture(above, "water_hull_rows_below"), wet));
    hull.level = center.y + 0.5f; // full of it
    water.setDry({&hull, 1});
    NT_EXPECT(!differs(picture(above, "water_hull_full"), wet));
    NT_EXPECT_EQ(rhi::debugValidationMessageCount(s.gpu.device), 0u);
    s.renderer.removeFeature(&water);
    water.shutdown();
}

#endif

// What an effect emits while it flies lies all along its way, not in a clump for each frame.
NT_TEST(RenderEffects, ParticlesAreBornAlongTheWay) {
    ParticleEffects effects;
    EffectDesc desc;
    EffectEmitter e = still();
    e.duration = 1.0f, e.rate = 600.0f, e.capacity = 1000;
    desc.emitters.push(e);
    const EffectId id = effects.play(desc, Vec3{});
    for (u32 frame = 1; frame <= 10; ++frame) { // 18 m/s, 30 frames a second: 0.6 m each
        effects.move(id, Mat4::translation({0.6f * static_cast<f32>(frame), 0, 0}));
        effects.update(1.0f / 30.0f);
    }
    const Span<EffectParticle> particles = effects.particles(id, 0);
    NT_REQUIRE(particles.size() > 150u);
    // In every tenth of a meter there is one
    bool filled[60] = {};
    for (const EffectParticle& p : particles) {
        NT_EXPECT(p.position.x > -0.01f && p.position.x < 6.01f);
        filled[min(static_cast<u32>(max(p.position.x, 0.0f) * 10.0f), 59u)] = true;
    }
    u32 gaps = 0;
    for (const bool one : filled) gaps += !one;
    NT_EXPECT(gaps <= 1u);
    // But one that is put somewhere else leaves nothing in between
    effects.move(id, Mat4::translation({100, 0, 0}));
    effects.update(1.0f / 30.0f);
    for (const EffectParticle& p : effects.particles(id, 0)) NT_EXPECT(p.position.x < 6.01f || p.position.x > 99.99f);
}
