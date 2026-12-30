#include <Nothonics/Packs/Basics/Effects.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::packs::basics {

using namespace render;
using Colors = LifeCurve<LinearColor>::Key;
using Sizes = LifeCurve<f32>::Key;

namespace {
constexpr Colors kBurning[] = {{0, {1, 0.62f, 0.22f, 0}}, {0.12f, {1, 0.5f, 0.12f, 0.75f}}, {0.55f, {1, 0.2f, 0.02f, 0.45f}}, {1, {0.4f, 0.03f, 0, 0}}};
constexpr Colors kBright[] = {{0, {1, 0.65f, 0.25f, 0}}, {0.15f, {1, 0.5f, 0.12f, 0.8f}}, {0.6f, {1, 0.18f, 0.02f, 0.5f}}, {1, {0.4f, 0.03f, 0, 0}}};
constexpr Colors kSmoke[] = {{0, {0.1f, 0.1f, 0.1f, 0}}, {0.2f, {0.12f, 0.12f, 0.12f, 0.35f}}, {1, {0.3f, 0.3f, 0.3f, 0}}};

// Five sheets or so that take turns, on a disk of this radius
EffectEmitter& addFlames(EffectDesc& effect, f32 wide, f32 high, f32 nits) {
    constexpr Colors kFlames[] = {{0, {1, 0.24f, 0.002f, 0}}, {0.25f, {1, 0.24f, 0.002f, 1}}, {0.6f, {1, 0.24f, 0.002f, 1}}, {1, {1, 0.24f, 0.002f, 0}}};
    EffectEmitter& flame = effect.emitters.emplace();
    flame.draw = EffectDraw::Flames, flame.additive = false, flame.attached = true;
    flame.lifetime = {0.9f, 1.7f}, flame.rate = 4.2f, flame.duration = 4.0f, flame.capacity = 12;
    flame.extent = {wide * 0.6f, 0, 0}, flame.speed = 0.0f, flame.gravity = {};
    flame.size = high, flame.scale = {0.7f, 1.1f}, flame.flameWidth = max(wide * 1.9f / high, 0.35f);
    flame.color.set(kFlames), flame.intensity = nits, flame.softness = 0.06f;
    return flame;
}
} // namespace

// --- Fire ---------------------------------------------------------------------------------------------------------------------------

EffectDesc makeFlames(const FlameLook& look) {
    EffectDesc effect;
    effect.loops = true;
    addFlames(effect, look.wide, look.high, look.nits);
    if (!look.embers) return effect;
    EffectEmitter& glow = effect.emitters.emplace(); // sparks that rise now and then
    glow.rate = 4.0f, glow.duration = 4.0f, glow.capacity = 24, glow.extent = {look.wide, 0, 0}, glow.spread = 0.4f, glow.lifetime = {0.6f, 1.6f}, glow.speed = {0.6f, 1.5f}, glow.gravity = {0, 0.6f, 0}, glow.turbulence = 3.0f, glow.size = {0.012f, 0.004f};
    glow.color = {LinearColor{1, 0.6f, 0.2f, 1}, LinearColor{1, 0.2f, 0.03f, 0}}, glow.intensity = 2500.0f;
    return effect;
}

EffectDesc makeCandle() {
    EffectDesc effect;
    effect.loops = true;
    EffectEmitter& flame = addFlames(effect, 0.0f, 0.075f, 620.0f);
    flame.flameWidth = 0.32f, flame.flameWildness = 0.0f, flame.scale = {0.9f, 1.1f}, flame.softness = 0.01f;
    return effect;
}

EffectDesc makeCampfire() {
    EffectDesc effect;
    effect.loops = true;
    addFlames(effect, 0.38f, 1.35f, 620.0f);
    EffectEmitter& smoke = effect.emitters.emplace();
    smoke.rate = 9.0f, smoke.duration = 4.0f, smoke.capacity = 64;
    smoke.offset = {0, 1.0f, 0}, smoke.extent = {0.2f, 0, 0}, smoke.spread = 0.2f, smoke.lifetime = {2.5f, 4.0f}, smoke.speed = {0.8f, 1.4f}, smoke.spin = {-0.5f, 0.5f};
    smoke.size = {0.5f, 2.2f};
    smoke.color.set(kSmoke);
    smoke.additive = false, smoke.lit = true, smoke.gravity = {0.25f, 0.4f, 0}, smoke.turbulence = 0.6f;
    EffectEmitter& sparks = effect.emitters.emplace();
    sparks.rate = 22.0f, sparks.duration = 4.0f, sparks.capacity = 96;
    sparks.extent = {0.3f, 0, 0}, sparks.spread = 0.5f, sparks.lifetime = {1.0f, 2.2f}, sparks.speed = {1.5f, 3.5f}, sparks.size = {0.022f, 0.008f};
    sparks.color = {LinearColor{1, 0.6f, 0.2f, 1}, LinearColor{1, 0.15f, 0, 0}};
    sparks.intensity = 6000.0f, sparks.gravity = {0, 0.8f, 0}, sparks.turbulence = 7.0f, sparks.turbulenceScale = 0.6f, sparks.draw = EffectDraw::Streaks, sparks.stretch = 0.03f;
    return effect;
}

EffectDesc makeBrazierFire() {
    EffectDesc effect;
    effect.loops = true;
    addFlames(effect, 0.24f, 0.95f, 9000.0f);
    return effect;
}

// --- Blows --------------------------------------------------------------------------------------------------------------------------

EffectDesc makeSparks(u32 count, f32 speed, f32 seconds, bool bounce, f32 nits) {
    EffectDesc effect;
    EffectEmitter& spark = effect.emitters.emplace();
    spark.bursts.push({0.0f, count}), spark.capacity = count, spark.shape = EffectShape::Sphere, spark.extent = {0.04f, 0, 0}, spark.speed = {speed * 0.25f, speed}, spark.lifetime = {seconds * 0.35f, seconds}, spark.size = {0.013f, 0.004f}, spark.drag = 0.8f;
    spark.draw = EffectDraw::Streaks, spark.stretch = 0.035f, spark.color = {LinearColor{1, 0.72f, 0.3f, 1}, LinearColor{1, 0.2f, 0.03f, 0}}, spark.intensity = nits;
    if (bounce) spark.collision = EffectCollision::World, spark.bounce = 0.45f, spark.friction = 0.3f;
    return effect;
}

EffectDesc makeClash() {
    EffectDesc effect;
    EffectEmitter& sparks = effect.emitters.emplace();
    sparks.bursts.push({0.0f, 34}), sparks.shape = EffectShape::Sphere, sparks.extent = {0.02f, 0, 0}, sparks.speed = {2.0f, 7.0f}, sparks.lifetime = {0.15f, 0.5f}, sparks.size = {0.014f, 0.004f}, sparks.drag = 1.5f;
    sparks.draw = EffectDraw::Streaks, sparks.stretch = 0.035f, sparks.color = {LinearColor{1, 0.75f, 0.35f, 1}, LinearColor{1, 0.25f, 0.05f, 0}}, sparks.intensity = 300000.0f;
    EffectEmitter& glint = effect.emitters.emplace();
    glint.bursts.push({0.0f, 1}), glint.capacity = 2, glint.speed = 0.0f, glint.gravity = {}, glint.lifetime = 0.09f, glint.size = {0.14f, 0.36f}, glint.color = {LinearColor{1, 0.85f, 0.6f, 0.9f}, LinearColor{1, 0.6f, 0.3f, 0}}, glint.intensity = 90000.0f;
    return effect;
}

EffectDesc makeHit() {
    EffectDesc effect;
    EffectEmitter& blow = effect.emitters.emplace();
    blow.bursts.push({0.0f, 18}), blow.shape = EffectShape::Sphere, blow.extent = {0.03f, 0, 0}, blow.speed = {0.8f, 3.2f}, blow.lifetime = {0.18f, 0.45f}, blow.size = {0.03f, 0.008f}, blow.drag = 2.0f;
    blow.draw = EffectDraw::Streaks, blow.stretch = 0.03f, blow.color = {LinearColor{1, 0.9f, 0.7f, 1}, LinearColor{0.9f, 0.4f, 0.15f, 0}}, blow.intensity = 60000.0f;
    return effect;
}

EffectDesc makeSparkBurst() {
    EffectDesc effect = makeSparks(150, 6.0f, 1.6f, true);
    EffectEmitter& flash = effect.emitters.emplace();
    flash.bursts.push({0.0f, 7}), flash.capacity = 8, flash.shape = EffectShape::Sphere, flash.extent = {0.08f, 0, 0}, flash.speed = {0.3f, 1.4f}, flash.gravity = {0, 1.2f, 0}, flash.lifetime = {0.1f, 0.28f}, flash.size = {0.3f, 0.12f}, flash.color.set(kBurning), flash.intensity = 1100.0f;
    return effect;
}

EffectDesc makeSplinters(LinearColor color, u32 count, f32 size, f32 speed, f32 nits) {
    EffectDesc effect;
    EffectEmitter& chip = effect.emitters.emplace();
    chip.bursts.push({0.0f, count}), chip.capacity = count, chip.shape = EffectShape::Sphere, chip.extent = {0.07f, 0, 0}, chip.speed = {speed * 0.2f, speed}, chip.lifetime = {0.35f, 0.9f}, chip.size = {size, size * 0.6f}, chip.scale = {0.4f, 1.4f};
    chip.draw = EffectDraw::Streaks, chip.stretch = 0.012f, chip.additive = false, chip.intensity = nits;
    chip.color = {color, LinearColor{color.r, color.g, color.b, 0}};
    chip.collision = EffectCollision::World, chip.bounce = 0.3f, chip.friction = 0.5f;
    return effect;
}

void addDust(EffectDesc& effect, LinearColor color, u32 count, f32 size, f32 wide, f32 seconds, f32 opacity, f32 nits) {
    EffectEmitter& dust = effect.emitters.emplace();
    dust.bursts.push({0.0f, count}), dust.capacity = count, dust.shape = EffectShape::Sphere, dust.extent = {wide, 0, 0}, dust.speed = {0.2f, 1.1f}, dust.lifetime = {seconds * 0.5f, seconds}, dust.size = {size * 0.4f, size}, dust.drag = 2.2f, dust.gravity = {0, 0.05f, 0}, dust.spin = {-0.8f, 0.8f};
    const Colors dusty[] = {{0, {color.r, color.g, color.b, 0}}, {0.12f, {color.r, color.g, color.b, opacity}}, {1, {color.r, color.g, color.b, 0}}};
    dust.color.set(dusty), dust.additive = false, dust.intensity = nits;
}

EffectDesc makeFootDust() {
    EffectDesc effect;
    EffectEmitter& dust = effect.emitters.emplace();
    dust.bursts.push({0.0f, 9}), dust.shape = EffectShape::Sphere, dust.extent = {0.14f, 0, 0}, dust.speed = {0.2f, 0.9f}, dust.lifetime = {0.5f, 1.0f}, dust.size = {0.12f, 0.42f}, dust.drag = 2.5f, dust.gravity = {0, 0.15f, 0}, dust.spin = {-1.0f, 1.0f};
    const Colors dusty[] = {{0, {0.5f, 0.45f, 0.38f, 0}}, {0.15f, {0.5f, 0.45f, 0.38f, 0.22f}}, {1, {0.5f, 0.45f, 0.38f, 0}}};
    dust.color.set(dusty), dust.additive = false, dust.lit = true;
    return effect;
}

EffectDesc makeExplosion(MeshId piece, MaterialId material) {
    EffectDesc effect;
    EffectEmitter& flash = effect.emitters.emplace();
    flash.bursts.push({0.0f, 1}), flash.capacity = 2, flash.speed = 0.0f, flash.lifetime = 0.12f, flash.size = {3.0f, 6.0f};
    flash.color = {LinearColor{1, 0.8f, 0.5f, 1}, LinearColor{1, 0.5f, 0.2f, 0}}, flash.intensity = 9000.0f, flash.gravity = {};
    EffectEmitter& ball = effect.emitters.emplace();
    ball.bursts.push({0.0f, 40}), ball.shape = EffectShape::Sphere, ball.extent = {0.3f, 0, 0}, ball.lifetime = {0.4f, 0.9f}, ball.speed = {1.0f, 6.0f}, ball.drag = 3.0f, ball.spin = {-2.0f, 2.0f}, ball.gravity = {0, 1.0f, 0};
    ball.size = {0.6f, 1.9f}, ball.intensity = 1500.0f;
    ball.color.set(kBright);
    EffectEmitter& cloud = effect.emitters.emplace();
    cloud.delay = 0.12f, cloud.bursts.push({0.0f, 26}), cloud.shape = EffectShape::Sphere, cloud.extent = {0.8f, 0, 0}, cloud.lifetime = {2.0f, 3.5f}, cloud.speed = {0.5f, 2.5f}, cloud.drag = 1.6f, cloud.spin = {-0.6f, 0.6f};
    cloud.size = {1.0f, 3.2f}, cloud.gravity = {0, 0.5f, 0}, cloud.additive = false, cloud.lit = true, cloud.turbulence = 0.8f;
    cloud.color.set(kSmoke);
    EffectEmitter& pieces = effect.emitters.emplace();
    pieces.bursts.push({0.0f, 26}), pieces.spread = 1.2f, pieces.lifetime = {2.0f, 3.5f}, pieces.speed = {5.0f, 12.0f}, pieces.spin = {-9.0f, 9.0f};
    pieces.size = 0.13f, pieces.draw = EffectDraw::Meshes, pieces.mesh = piece, pieces.material = material;
    pieces.collision = EffectCollision::World, pieces.bounce = 0.45f;
    pieces.sub.push({SubEmitter::When::Hit, 5, 4, 0.2f});
    EffectEmitter& trails = effect.emitters.emplace();
    trails.bursts.push({0.0f, 14}), trails.spread = 1.1f, trails.lifetime = {0.9f, 1.8f}, trails.speed = {6.0f, 13.0f}, trails.size = 0.07f, trails.draw = EffectDraw::Trails, trails.trailTime = 0.45f;
    trails.color = {LinearColor{1, 0.55f, 0.2f, 1}, LinearColor{1, 0.2f, 0.05f, 0}}, trails.intensity = 3500.0f, trails.collision = EffectCollision::World;
    EffectEmitter& hits = effect.emitters.emplace(); // 5
    hits.capacity = 512, hits.spread = 1.3f, hits.lifetime = {0.2f, 0.5f}, hits.speed = {1.0f, 3.5f}, hits.size = {0.02f, 0.005f}, hits.draw = EffectDraw::Streaks;
    hits.color = {LinearColor{1, 0.7f, 0.3f, 1}, LinearColor{1, 0.2f, 0, 0}}, hits.intensity = 6000.0f;
    return effect;
}

EffectDesc makeGunBlast(f32 size) {
    EffectDesc effect;
    EffectEmitter& flash = effect.emitters.emplace();
    flash.bursts.push({0.0f, 9}), flash.capacity = 12, flash.extent = {0.05f, 0, 0}, flash.spread = 0.16f, flash.speed = {4.0f * size, 16.0f * size}, flash.lifetime = {0.05f, 0.13f}, flash.size = {0.5f * size, 0.9f * size}, flash.gravity = {};
    flash.color = {LinearColor{1, 0.72f, 0.35f, 1}, LinearColor{1, 0.35f, 0.08f, 0}}, flash.intensity = 26000.0f;
    // Pressed out of the barrel, then it stops and grows, and the wind takes it
    EffectEmitter& jet = effect.emitters.emplace();
    jet.bursts.push({0.0f, 26}), jet.capacity = 40, jet.extent = {0.08f, 0, 0}, jet.spread = 0.2f, jet.speed = {2.0f * size, 24.0f * size}, jet.drag = 4.2f, jet.lifetime = {1.8f, 4.6f}, jet.spin = {-0.7f, 0.7f};
    const Sizes growing[] = {{0, 0.35f * size}, {0.12f, 1.3f * size}, {1, 3.6f * size}};
    jet.size.set(growing);
    constexpr Colors kPowder[] = {{0, {0.8f, 0.78f, 0.74f, 0}}, {0.03f, {0.8f, 0.78f, 0.74f, 0.62f}}, {0.3f, {0.72f, 0.72f, 0.72f, 0.34f}}, {1, {0.7f, 0.7f, 0.72f, 0}}};
    jet.color.set(kPowder);
    jet.gravity = {0, 0.25f, 0}, jet.turbulence = 1.4f, jet.turbulenceScale = 1.5f, jet.additive = false, jet.lit = true;
    EffectEmitter& sparks = effect.emitters.emplace();
    sparks.bursts.push({0.0f, 30}), sparks.spread = 0.35f, sparks.speed = {8.0f * size, 26.0f * size}, sparks.lifetime = {0.15f, 0.6f}, sparks.size = {0.03f, 0.01f}, sparks.drag = 2.5f, sparks.draw = EffectDraw::Streaks, sparks.stretch = 0.025f;
    sparks.color = {LinearColor{1, 0.7f, 0.3f, 1}, LinearColor{1, 0.25f, 0.03f, 0}}, sparks.intensity = 22000.0f;
    return effect;
}

// --- Water --------------------------------------------------------------------------------------------------------------------------

EffectDesc makeSplash(f32 size) {
    EffectDesc effect;
    constexpr Colors kFoam[] = {{0, {0.8f, 0.88f, 0.92f, 0}}, {0.06f, {0.82f, 0.9f, 0.94f, 0.75f}}, {0.6f, {0.78f, 0.86f, 0.9f, 0.4f}}, {1, {0.75f, 0.84f, 0.9f, 0}}};
    EffectEmitter& column = effect.emitters.emplace();
    column.bursts.push({0.0f, 34}), column.capacity = 40, column.extent = {0.16f * size, 0, 0}, column.spread = 0.13f, column.speed = {1.5f * size, 8.4f * sqrt(size)}, column.lifetime = {0.9f, 1.7f}, column.spin = {-0.8f, 0.8f};
    const Sizes growing[] = {{0, 0.25f * size}, {0.4f, 0.75f * size}, {1, 1.1f * size}};
    column.size.set(growing);
    column.color.set(kFoam), column.additive = false, column.lit = true, column.drag = 0.4f;
    EffectEmitter& drops = effect.emitters.emplace();
    drops.bursts.push({0.0f, 60}), drops.capacity = 60, drops.extent = {0.2f * size, 0, 0}, drops.spread = 0.5f, drops.speed = {2.0f * size, 8.5f * sqrt(size)}, drops.lifetime = {0.7f, 1.6f}, drops.size = {0.06f * size, 0.03f * size}, drops.draw = EffectDraw::Streaks, drops.stretch = 0.03f;
    drops.color = {LinearColor{0.8f, 0.9f, 0.95f, 0.8f}, LinearColor{0.8f, 0.9f, 0.95f, 0}}, drops.additive = false, drops.lit = true;
    EffectEmitter& mist = effect.emitters.emplace();
    mist.bursts.push({0.05f, 12}), mist.capacity = 12, mist.shape = EffectShape::Sphere, mist.extent = {0.5f * size, 0, 0}, mist.speed = {0.4f, 1.6f}, mist.lifetime = {1.2f, 2.4f}, mist.size = {0.7f * size, 2.0f * size}, mist.drag = 1.5f, mist.gravity = {0, -0.4f, 0};
    mist.color = {LinearColor{0.85f, 0.92f, 0.95f, 0.22f}, LinearColor{0.85f, 0.92f, 0.95f, 0}}, mist.additive = false, mist.lit = true;
    return effect;
}

EffectDesc makeSpill(f32 wide) {
    EffectDesc effect;
    // Drops that fly out. (They begin inside what breaks, so they cannot ask what is in their way)
    EffectEmitter& drops = effect.emitters.emplace();
    drops.bursts.push({0.0f, 56}), drops.capacity = 56, drops.shape = EffectShape::Sphere, drops.extent = {0.4f * wide, 0, 0}, drops.speed = {0.8f, 4.2f}, drops.lifetime = {0.45f, 0.9f}, drops.size = {0.07f, 0.03f}, drops.draw = EffectDraw::Streaks, drops.stretch = 0.05f;
    drops.color = {LinearColor{0.85f, 0.93f, 0.97f, 0.9f}, LinearColor{0.85f, 0.93f, 0.97f, 0}}, drops.additive = false, drops.lit = true;
    // The water itself, for the blink of an eye: it sags and goes apart
    EffectEmitter& gush = effect.emitters.emplace();
    gush.bursts.push({0.0f, 14}), gush.capacity = 14, gush.shape = EffectShape::Sphere, gush.extent = {0.3f * wide, 0, 0}, gush.speed = {0.3f, 1.8f}, gush.lifetime = {0.25f, 0.5f}, gush.spin = {-1.0f, 1.0f}, gush.gravity = {0, -6.0f, 0};
    const Sizes growing[] = {{0, 0.45f * wide}, {1, 1.2f * wide}};
    gush.size.set(growing);
    const Colors wet[] = {{0, {0.66f, 0.8f, 0.85f, 0.8f}}, {0.5f, {0.78f, 0.88f, 0.92f, 0.45f}}, {1, {0.8f, 0.9f, 0.95f, 0}}};
    gush.color.set(wet), gush.additive = false, gush.lit = true;
    EffectEmitter& mist = effect.emitters.emplace();
    mist.bursts.push({0.04f, 5}), mist.capacity = 5, mist.shape = EffectShape::Sphere, mist.extent = {0.5f * wide, 0, 0}, mist.speed = {0.2f, 0.9f}, mist.lifetime = {0.6f, 1.1f}, mist.size = {0.6f * wide, 1.6f * wide}, mist.drag = 1.5f, mist.gravity = {0, -0.5f, 0};
    mist.color = {LinearColor{0.85f, 0.92f, 0.95f, 0.16f}, LinearColor{0.85f, 0.92f, 0.95f, 0}}, mist.additive = false, mist.lit = true;
    return effect;
}

EffectDesc makeSpray() {
    EffectDesc effect;
    EffectEmitter& spray = effect.emitters.emplace();
    spray.bursts.push({0.0f, 16}), spray.capacity = 16, spray.shape = EffectShape::Box, spray.extent = {0.5f, 0.1f, 0.5f}, spray.speed = {1.0f, 3.6f}, spray.lifetime = {0.6f, 1.2f}, spray.size = {0.25f, 0.95f}, spray.spin = {-1.0f, 1.0f};
    spray.color = {LinearColor{0.85f, 0.92f, 0.95f, 0.38f}, LinearColor{0.85f, 0.92f, 0.95f, 0}}, spray.additive = false, spray.lit = true;
    return effect;
}

// --- Magic and prizes ---------------------------------------------------------------------------------------------------------------

EffectDesc makeGlitter() {
    EffectDesc effect;
    EffectEmitter& glitter = effect.emitters.emplace();
    glitter.bursts.push({0.0f, 60}), glitter.capacity = 60, glitter.extent = {0.2f, 0, 0}, glitter.spread = 0.8f, glitter.speed = {1.0f, 3.6f}, glitter.lifetime = {0.4f, 1.1f}, glitter.size = {0.02f, 0.006f}, glitter.color = {LinearColor{1, 0.8f, 0.3f, 1}, LinearColor{1, 0.6f, 0.1f, 0}}, glitter.intensity = 1500.0f;
    return effect;
}

EffectDesc makeSparkle() {
    EffectDesc effect;
    EffectEmitter& sparkle = effect.emitters.emplace();
    sparkle.bursts.push({0.0f, 36}), sparkle.shape = EffectShape::Sphere, sparkle.extent = {0.15f, 0, 0}, sparkle.speed = {1.5f, 4.0f}, sparkle.lifetime = {0.4f, 0.9f}, sparkle.size = {0.05f, 0.01f}, sparkle.drag = 2.0f, sparkle.gravity = {0, -2.0f, 0};
    sparkle.color = {LinearColor{0.35f, 0.9f, 1, 1}, LinearColor{0.8f, 0.4f, 1, 0}}, sparkle.intensity = 60000.0f, sparkle.draw = EffectDraw::Streaks, sparkle.stretch = 0.05f;
    return effect;
}

EffectDesc makeRedBurst() {
    EffectDesc effect;
    EffectEmitter& burst = effect.emitters.emplace();
    burst.bursts.push({0.0f, 46}), burst.shape = EffectShape::Sphere, burst.extent = {0.3f, 0, 0}, burst.speed = {1.0f, 5.0f}, burst.lifetime = {0.4f, 1.0f}, burst.size = {0.09f, 0.02f}, burst.drag = 1.5f;
    burst.color = {LinearColor{1, 0.3f, 0.1f, 1}, LinearColor{0.6f, 0.02f, 0.02f, 0}}, burst.intensity = 40000.0f;
    return effect;
}

EffectDesc makeFogBank(f32 wide, bool parting) {
    constexpr LinearColor kFog{0.6f, 0.61f, 0.6f, 0};
    const auto thick = [&](f32 alpha) { return LinearColor{kFog.r, kFog.g, kFog.b, alpha}; };
    const Colors stands[] = {{0, thick(0)}, {0.25f, thick(0.62f)}, {0.75f, thick(0.62f)}, {1, thick(0)}}, lifts[] = {{0, thick(0.7f)}, {0.25f, thick(0.5f)}, {1, thick(0)}};
    EffectDesc effect;
    effect.loops = !parting;
    EffectEmitter& fog = effect.emitters.emplace();
    if (parting) fog.bursts.push({0.0f, 5}), fog.lifetime = {2.2f, 4.0f}, fog.color.set(lifts), fog.gravity = {0, 0.12f, 0};
    else fog.rate = 0.5f, fog.duration = 10.0f, fog.lifetime = {8.0f, 12.0f}, fog.color.set(stands), fog.gravity = {};
    fog.capacity = 9, fog.shape = EffectShape::Box, fog.offset = {0, 1.8f, 0}, fog.extent = {wide * 0.42f, 1.5f, wide * 0.42f}, fog.spread = kPi, fog.speed = {0.02f, 0.12f};
    fog.size = {wide * 1.5f, wide * 1.9f}, fog.spin = {-0.04f, 0.04f}, fog.turbulence = 0.03f, fog.turbulenceScale = 4.0f;
    fog.additive = false, fog.lit = true, fog.softness = 1.6f;
    if (parting) fog.bursts[0].count = 9, fog.offset.y = 3.4f, fog.extent.y = 3.2f; // up into the trees: what changes there does so behind it
    return effect;
}

EffectDesc makeSwirl() {
    EffectDesc effect;
    effect.loops = true;
    EffectEmitter& swirl = effect.emitters.emplace();
    swirl.rate = 60.0f, swirl.duration = 3.0f, swirl.shape = EffectShape::Sphere, swirl.extent = {1.0f, 0, 0}, swirl.speed = {-0.8f, -0.2f}, swirl.lifetime = {0.6f, 1.2f}, swirl.size = {0.06f, 0.0f}, swirl.gravity = {}, swirl.turbulence = 5.0f;
    swirl.color = {LinearColor{0.4f, 0.8f, 1, 0.9f}, LinearColor{0.7f, 0.3f, 1, 0}}, swirl.intensity = 50000.0f;
    return effect;
}

EffectDesc makeMagicRing() {
    EffectDesc effect;
    effect.loops = true;
    EffectEmitter& ring = effect.emitters.emplace();
    ring.rate = 130.0f, ring.duration = 3.0f, ring.shape = EffectShape::Ring, ring.extent = {1.1f, 0, 0}, ring.speed = {-0.6f, 0.05f}, ring.lifetime = {0.8f, 1.6f}, ring.size = {0.07f, 0.0f}, ring.gravity = {0, 1.6f, 0}, ring.attached = true, ring.capacity = 300;
    ring.color = {LinearColor{0.25f, 0.6f, 1, 1}, LinearColor{0.7f, 0.2f, 1, 0}}, ring.intensity = 2500.0f, ring.turbulence = 1.0f;
    EffectEmitter& wisps = effect.emitters.emplace();
    wisps.rate = 5.0f, wisps.duration = 3.0f, wisps.shape = EffectShape::Sphere, wisps.extent = {0.6f, 0, 0}, wisps.speed = {0.5f, 1.5f}, wisps.lifetime = {1.5f, 2.5f}, wisps.size = {0.09f, 0.02f}, wisps.gravity = {}, wisps.turbulence = 9.0f;
    wisps.turbulenceScale = 0.8f, wisps.draw = EffectDraw::Trails, wisps.trailTime = 0.7f, wisps.color = {LinearColor{0.4f, 1, 0.8f, 1}, LinearColor{0.1f, 0.4f, 1, 0}}, wisps.intensity = 2500.0f, wisps.drag = 0.6f;
    return effect;
}

EffectDesc makeFireworks() {
    EffectDesc effect;
    EffectEmitter& rocket = effect.emitters.emplace();
    rocket.bursts.push({0.0f, 1}), rocket.capacity = 1, rocket.spread = 0.12f, rocket.speed = {15.0f, 18.0f}, rocket.lifetime = {1.1f, 1.4f}, rocket.size = 0.08f, rocket.draw = EffectDraw::Trails, rocket.trailTime = 0.5f;
    rocket.color = LinearColor{1, 0.7f, 0.4f, 1}, rocket.intensity = 4000.0f;
    rocket.sub.push({SubEmitter::When::Death, 1, 90, 0.1f});
    rocket.sub.push({SubEmitter::When::Death, 2, 50, 0.1f});
    for (u32 i = 0; i < 2; ++i) {
        EffectEmitter& star = effect.emitters.emplace();
        star.capacity = 128, star.shape = EffectShape::Sphere, star.speed = i ? EffectRange{2.0f, 4.0f} : EffectRange{6.0f, 7.0f}, star.lifetime = {1.1f, 1.9f}, star.size = {0.09f, 0.02f}, star.drag = 1.1f, star.gravity = {0, -3.0f, 0};
        star.draw = EffectDraw::Trails, star.trailTime = 0.35f, star.intensity = 4500.0f;
        star.color = i ? LifeCurve<LinearColor>{LinearColor{1, 0.8f, 0.3f, 1}, LinearColor{1, 0.4f, 0.1f, 0}} : LifeCurve<LinearColor>{LinearColor{0.2f, 0.6f, 1, 1}, LinearColor{0.9f, 0.1f, 0.8f, 0}};
    }
    return effect;
}

} // namespace nt::packs::basics
