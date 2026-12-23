#include <Game/ParticleDemo.h>

#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Scalar.h>

namespace sandbox {

using namespace nt;
using namespace nt::runtime;
using namespace nt::render;

namespace {
constexpr Vec3 kFire{-4.5f, 0.15f, 0}, kRing{4.5f, 1.4f, 0}, kFountain{0, 1.1f, -5.0f};
using Curve = LifeCurve<f32>::Key;
using Colors = LifeCurve<LinearColor>::Key;
} // namespace

void ParticleDemo::describeEffects() {
    // --- A fire: flames, smoke that the sky lights, and sparks that swirl
    m_fire.loops = true;
    EffectEmitter& flames = m_fire.emitters.emplace();
    flames.rate = 45.0f, flames.duration = 4.0f, flames.capacity = 128;
    flames.extent = {0.35f, 0, 0}, flames.spread = 0.25f, flames.lifetime = {0.5f, 1.0f}, flames.speed = {1.0f, 2.2f}, flames.spin = {-1.5f, 1.5f};
    const Curve flameSize[] = {{0, 0.25f}, {0.3f, 0.65f}, {1, 0.15f}};
    flames.size.set(flameSize);
    const Colors flameColor[] = {{0, {1, 0.65f, 0.25f, 0}}, {0.15f, {1, 0.5f, 0.12f, 0.8f}}, {0.6f, {1, 0.18f, 0.02f, 0.5f}}, {1, {0.4f, 0.03f, 0, 0}}};
    flames.color.set(flameColor);
    flames.intensity = 900.0f, flames.gravity = {0, 1.5f, 0}, flames.turbulence = 2.5f;
    EffectEmitter& smoke = m_fire.emitters.emplace();
    smoke.rate = 9.0f, smoke.duration = 4.0f, smoke.capacity = 64;
    smoke.offset = {0, 1.0f, 0}, smoke.extent = {0.2f, 0, 0}, smoke.spread = 0.2f, smoke.lifetime = {2.5f, 4.0f}, smoke.speed = {0.8f, 1.4f}, smoke.spin = {-0.5f, 0.5f};
    smoke.size = {0.5f, 2.2f};
    const Colors smokeColor[] = {{0, {0.1f, 0.1f, 0.1f, 0}}, {0.2f, {0.12f, 0.12f, 0.12f, 0.35f}}, {1, {0.3f, 0.3f, 0.3f, 0}}};
    smoke.color.set(smokeColor);
    smoke.additive = false, smoke.lit = true, smoke.gravity = {0.25f, 0.4f, 0}, smoke.turbulence = 0.6f;
    EffectEmitter& sparks = m_fire.emitters.emplace();
    sparks.rate = 22.0f, sparks.duration = 4.0f, sparks.capacity = 96;
    sparks.extent = {0.3f, 0, 0}, sparks.spread = 0.5f, sparks.lifetime = {1.0f, 2.2f}, sparks.speed = {1.5f, 3.5f}, sparks.size = {0.022f, 0.008f};
    sparks.color = {LinearColor{1, 0.6f, 0.2f, 1}, LinearColor{1, 0.15f, 0, 0}};
    sparks.intensity = 6000.0f, sparks.gravity = {0, 0.8f, 0}, sparks.turbulence = 7.0f, sparks.turbulenceScale = 0.6f, sparks.draw = EffectDraw::Streaks, sparks.stretch = 0.03f;

    // --- An explosion: a flash, fire, pieces that bounce and leave smoke, sparks where they hit
    EffectEmitter& flash = m_explosion.emitters.emplace();
    flash.bursts.push({0.0f, 1}), flash.capacity = 2, flash.speed = 0.0f, flash.lifetime = 0.12f, flash.size = {3.0f, 6.0f};
    flash.color = {LinearColor{1, 0.8f, 0.5f, 1}, LinearColor{1, 0.5f, 0.2f, 0}}, flash.intensity = 9000.0f, flash.gravity = {};
    EffectEmitter& ball = m_explosion.emitters.emplace();
    ball.bursts.push({0.0f, 40}), ball.shape = EffectShape::Sphere, ball.extent = {0.3f, 0, 0}, ball.lifetime = {0.4f, 0.9f}, ball.speed = {1.0f, 6.0f}, ball.drag = 3.0f, ball.spin = {-2.0f, 2.0f}, ball.gravity = {0, 1.0f, 0};
    ball.size = {0.6f, 1.9f}, ball.intensity = 1500.0f;
    ball.color.set(flameColor);
    EffectEmitter& cloud = m_explosion.emitters.emplace();
    cloud.delay = 0.12f, cloud.bursts.push({0.0f, 26}), cloud.shape = EffectShape::Sphere, cloud.extent = {0.8f, 0, 0}, cloud.lifetime = {2.0f, 3.5f}, cloud.speed = {0.5f, 2.5f}, cloud.drag = 1.6f, cloud.spin = {-0.6f, 0.6f};
    cloud.size = {1.0f, 3.2f}, cloud.gravity = {0, 0.5f, 0}, cloud.additive = false, cloud.lit = true, cloud.turbulence = 0.8f;
    cloud.color.set(smokeColor);
    EffectEmitter& pieces = m_explosion.emitters.emplace();
    pieces.bursts.push({0.0f, 26}), pieces.spread = 1.2f, pieces.lifetime = {2.0f, 3.5f}, pieces.speed = {5.0f, 12.0f}, pieces.spin = {-9.0f, 9.0f};
    pieces.size = 0.13f, pieces.draw = EffectDraw::Meshes, pieces.mesh = cube(Vec3{1.0f}), pieces.material = paint(0x3A3F47, 0.8f);
    pieces.collision = EffectCollision::World, pieces.bounce = 0.45f;
    pieces.sub.push({SubEmitter::When::Hit, 5, 4, 0.2f});
    EffectEmitter& trails = m_explosion.emitters.emplace();
    trails.bursts.push({0.0f, 14}), trails.spread = 1.1f, trails.lifetime = {0.9f, 1.8f}, trails.speed = {6.0f, 13.0f}, trails.size = 0.07f, trails.draw = EffectDraw::Trails, trails.trailTime = 0.45f;
    trails.color = {LinearColor{1, 0.55f, 0.2f, 1}, LinearColor{1, 0.2f, 0.05f, 0}}, trails.intensity = 3500.0f, trails.collision = EffectCollision::World;
    EffectEmitter& hits = m_explosion.emitters.emplace(); // 5
    hits.capacity = 512, hits.spread = 1.3f, hits.lifetime = {0.2f, 0.5f}, hits.speed = {1.0f, 3.5f}, hits.size = {0.02f, 0.005f}, hits.draw = EffectDraw::Streaks;
    hits.color = {LinearColor{1, 0.7f, 0.3f, 1}, LinearColor{1, 0.2f, 0, 0}}, hits.intensity = 6000.0f;

    // --- Magic: a ring that rises, and wisps with trails
    m_magic.loops = true;
    EffectEmitter& ring = m_magic.emitters.emplace();
    ring.rate = 130.0f, ring.duration = 3.0f, ring.shape = EffectShape::Ring, ring.extent = {1.1f, 0, 0}, ring.speed = {-0.6f, 0.05f}, ring.lifetime = {0.8f, 1.6f}, ring.size = {0.07f, 0.0f}, ring.gravity = {0, 1.6f, 0}, ring.attached = true, ring.capacity = 300;
    ring.color = {LinearColor{0.25f, 0.6f, 1, 1}, LinearColor{0.7f, 0.2f, 1, 0}}, ring.intensity = 2500.0f, ring.turbulence = 1.0f;
    EffectEmitter& wisps = m_magic.emitters.emplace();
    wisps.rate = 5.0f, wisps.duration = 3.0f, wisps.shape = EffectShape::Sphere, wisps.extent = {0.6f, 0, 0}, wisps.speed = {0.5f, 1.5f}, wisps.lifetime = {1.5f, 2.5f}, wisps.size = {0.09f, 0.02f}, wisps.gravity = {}, wisps.turbulence = 9.0f;
    wisps.turbulenceScale = 0.8f, wisps.draw = EffectDraw::Trails, wisps.trailTime = 0.7f, wisps.color = {LinearColor{0.4f, 1, 0.8f, 1}, LinearColor{0.1f, 0.4f, 1, 0}}, wisps.intensity = 2500.0f, wisps.drag = 0.6f;

    // --- Fireworks: a rocket that bursts when it dies
    EffectEmitter& rocket = m_fireworks.emitters.emplace();
    rocket.bursts.push({0.0f, 1}), rocket.capacity = 1, rocket.spread = 0.12f, rocket.speed = {15.0f, 18.0f}, rocket.lifetime = {1.1f, 1.4f}, rocket.size = 0.08f, rocket.draw = EffectDraw::Trails, rocket.trailTime = 0.5f;
    rocket.color = LinearColor{1, 0.7f, 0.4f, 1}, rocket.intensity = 4000.0f;
    rocket.sub.push({SubEmitter::When::Death, 1, 90, 0.1f});
    rocket.sub.push({SubEmitter::When::Death, 2, 50, 0.1f});
    for (u32 i = 0; i < 2; ++i) {
        EffectEmitter& star = m_fireworks.emitters.emplace();
        star.capacity = 128, star.shape = EffectShape::Sphere, star.speed = i ? EffectRange{2.0f, 4.0f} : EffectRange{6.0f, 7.0f}, star.lifetime = {1.1f, 1.9f}, star.size = {0.09f, 0.02f}, star.drag = 1.1f, star.gravity = {0, -3.0f, 0};
        star.draw = EffectDraw::Trails, star.trailTime = 0.35f, star.intensity = 4500.0f;
        star.color = i ? LifeCurve<LinearColor>{LinearColor{1, 0.8f, 0.3f, 1}, LinearColor{1, 0.4f, 0.1f, 0}} : LifeCurve<LinearColor>{LinearColor{0.2f, 0.6f, 1, 1}, LinearColor{0.9f, 0.1f, 0.8f, 0}};
    }
}

bool ParticleDemo::build() {
    camera.place({0.0f, 3.4f, 9.5f}, {0.0f, 1.6f, 0.0f});
    m_blast = button("blast", platform::Key::Space, platform::GamepadButton::A);
    m_rocket = button("rocket", platform::Key::F, platform::GamepadButton::X);
    takes = true;
    ground(60.0f);
    describeEffects();
    const render::MaterialId stone = paint(0x767C85, 0.85f), wood = paint(0x5A3B22, 0.9f), gold = paint(0xD9A441, 0.3f, 1.0f);
    // Logs, a basin and a pedestal
    for (u32 i = 0; i < 5; ++i) decor(kFire + Vec3{0, 0.05f, 0}, cylinder(0.09f, 1.3f), wood, Quat::fromAxisAngle({0, 1, 0}, 1.25f * static_cast<f32>(i)) * Quat::fromAxisAngle({0, 0, 1}, 1.35f));
    for (u32 i = 0; i < 12; ++i) block({kFire.x + 0.95f * cos(0.5236f * static_cast<f32>(i)), 0.13f, 0.95f * sin(0.5236f * static_cast<f32>(i))}, {0.36f, 0.26f, 0.3f}, stone, 0.0f, Quat::fromAxisAngle({0, 1, 0}, 0.7f * static_cast<f32>(i)));
    thing({kFountain.x, 0.5f, kFountain.z}, physics::Shape::makeBox({0.35f, 0.5f, 0.35f}), cylinder(0.35f, 1.0f), stone, 0.0f);
    decor({kFountain.x, 0.2f, kFountain.z}, cylinder(2.2f, 0.4f), stone);
    thing({kRing.x, 0.35f, 0}, physics::Shape::makeBox({0.6f, 0.35f, 0.6f}), cylinder(0.7f, 0.7f), stone, 0.0f);
    decor({kRing.x, 0.72f, 0}, cylinder(0.6f, 0.05f), gold);
    for (u32 i = 0; i < 14; ++i) block({-1.8f + 0.62f * static_cast<f32>(i % 7), 0.3f + 0.6f * static_cast<f32>(i / 7), 1.0f}, Vec3{0.58f}, paint(0x9C6B3C, 0.8f), 14.0f);

    m_flame = world().create(LocalTransform{Transform::fromTranslation(kFire)}, EffectPlayer{&m_fire});
    m_ring = world().create(LocalTransform{Transform::fromTranslation(kRing)}, EffectPlayer{&m_magic});
    LightSource light;
    light.light.color = {1, 0.45f, 0.15f, 1}, light.light.intensity = 900.0f, light.light.range = 12.0f;
    m_glow = world().create(LocalTransform{Transform::fromTranslation(kFire + Vec3{0, 0.9f, 0})}, light);
    light.light.color = {0.3f, 0.5f, 1, 1}, light.light.intensity = 350.0f, light.light.range = 8.0f;
    world().create(LocalTransform{Transform::fromTranslation(kRing + Vec3{0, 0.3f, 0})}, light);
    light.light.color = {1, 0.7f, 0.4f, 1}, light.light.intensity = 0.0f, light.light.range = 30.0f;
    m_flash = world().create(LocalTransform{}, light);

    ParticleEmitter fountain;
    fountain.emitter = {.radius = 0.06f, .spread = 0.16f, .speedMin = 6.0f, .speedMax = 7.5f, .drag = 0.08f, .rate = m_rate, .lifetimeMin = 1.4f, .lifetimeMax = 2.2f, .sizeStart = 0.025f, .sizeEnd = 0.04f,
                        .colorStart = {0.6f, 0.8f, 1.0f, 0.55f}, .colorEnd = {0.5f, 0.75f, 1.0f, 0.1f}, .intensity = 60.0f, .groundHeight = 0.02f, .softness = 0.1f, .capacity = 65536};
    m_fountain = world().create(LocalTransform{Transform::fromTranslation(kFountain)}, move(fountain));
    ParticleEmitter snow;
    snow.emitter = {.radius = 14.0f, .direction = {0, -1, 0}, .spread = 0.4f, .speedMin = 0.4f, .speedMax = 0.9f, .drag = 0.3f, .rate = 2500.0f, .lifetimeMin = 8.0f, .lifetimeMax = 12.0f, .sizeStart = 0.035f, .sizeEnd = 0.03f,
                    .colorStart = {1, 1, 1, 0.9f}, .colorEnd = {1, 1, 1, 0.0f}, .intensity = 1.0f, .gravity = {0.02f, -0.15f, 0}, .groundHeight = 0.02f, .softness = 0.05f, .additive = false, .lit = true, .capacity = 32768};
    m_snow = world().create(LocalTransform{Transform::fromTranslation({0, 9.0f, 0})}, move(snow));
    return true;
}

void ParticleDemo::explode(Vec3 at) {
    ++m_explosions;
    engine().effects().play(m_explosion, at + Vec3{0, 0.1f, 0});
    blast(at, 4.5f, 9.0f);
    world().getMut<LocalTransform>(m_flash)->value.translation = at + Vec3{0, 1.0f, 0};
    m_flashLeft = 0.35f;
}

void ParticleDemo::frame(f32 dt) {
    if (m_night != m_wasNight) {
        m_wasNight = m_night;
        if (m_night) setSun(0.12f, 2.4f, 400.0f, 0x9FB4FF);
        else setSun(0.9f, 0.6f);
        engine().renderer().settings.exposureCompensation = m_night ? -1.2f : 0.5f;
    }
    if (m_blast->pressed()) explode(points ? pointed.position : Vec3{0, 0, 2.5f});
    if (m_rocket->pressed() || (m_night && frames() % 240 == 30)) engine().effects().play(m_fireworks, Vec3{8.0f * sin(static_cast<f32>(frames())), 0.2f, -14.0f});
    if (unattended() && frames() % 90 == 40) explode({1.0f, 0, 2.5f});
    m_flashLeft = max(m_flashLeft - dt, 0.0f);
    world().getMut<LightSource>(m_flash)->light.intensity = 60000.0f * m_flashLeft * m_flashLeft;
    world().getMut<LightSource>(m_glow)->light.intensity = 900.0f + 200.0f * sin(seconds() * 11.0f) * sin(seconds() * 7.3f + 1.0f);
    world().getMut<ParticleEmitter>(m_fountain)->emitter.rate = m_rate;
    world().getMut<ParticleEmitter>(m_snow)->emitter.enabled = m_snows;
    // The magic goes around
    world().getMut<LocalTransform>(m_ring)->value.translation = kRing + Vec3{0, 0.25f * sin(seconds() * 1.3f), 0};
}

void ParticleDemo::widgets(ui::Context& ui) {
    ui.labelFormat("%u effects with %u particles on the CPU", engine().effects().effectCount(), engine().effects().particleCount());
    ui.labelFormat("About %.0f particles on the GPU", m_rate * 1.8f + (m_snows ? 25000.0f : 0.0f));
    ui.slider("Fountain", m_rate, 0.0f, 30000.0f, "%.0f /s");
    ui.checkbox("Night", m_night);
    ui.sameLine(16);
    ui.checkbox("Snow", m_snows);
    if (ui.primaryButton("Explosion")) explode({0, 0, 2.5f});
    ui.sameLine();
    if (ui.button("Fireworks")) engine().effects().play(m_fireworks, Vec3{0, 0.2f, -14.0f});
    ui.paragraph("Space: an explosion under the mouse. F: fireworks. The left mouse button takes boxes. WASD, Q, E and the right mouse button: fly.");
}

} // namespace sandbox
