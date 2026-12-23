#include <Game/ParticleDemo.h>

#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Basics/Effects.h>

namespace sandbox {

using namespace nt;
using namespace nt::runtime;
using namespace nt::render;

namespace {
constexpr Vec3 kFire{-4.5f, 0.15f, 0}, kRing{4.5f, 1.4f, 0}, kFountain{0, 1.1f, -5.0f};
} // namespace

bool ParticleDemo::build() {
    camera.place({0.0f, 3.4f, 9.5f}, {0.0f, 1.6f, 0.0f});
    m_blast = button("blast", platform::Key::Space, platform::GamepadButton::A);
    m_rocket = button("rocket", platform::Key::F, platform::GamepadButton::X);
    takes = true;
    ground(60.0f);
    m_fire = packs::basics::makeCampfire();
    m_explosion = packs::basics::makeExplosion(cube(Vec3{1.0f}), paint(0x3A3F47, 0.8f));
    m_magic = packs::basics::makeMagicRing();
    m_fireworks = packs::basics::makeFireworks();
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
