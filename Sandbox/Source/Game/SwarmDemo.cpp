#include <Game/SwarmDemo.h>

#include <Nothonics/Core/Random.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Math/Scalar.h>

namespace sandbox {

using namespace nt;
using namespace nt::runtime;

namespace {
struct Orbit {
    f32 radius, angle, speed, height, wave, tilt;
};
constexpr u32 kChurn = 2000; // entities that go and come in every frame
void smooth(f32& value, f64 milliseconds) { value += (static_cast<f32>(milliseconds) - value) * 0.1f; }
} // namespace

bool SwarmDemo::build() {
    camera.place({0.0f, 55.0f, 130.0f}, {0.0f, 0.0f, 0.0f});
    camera.speed = 30.0f;
    m_shapes[0] = cube(Vec3{0.5f});
    m_shapes[1] = cube({0.25f, 0.25f, 1.1f});
    m_shapes[2] = cube({0.7f, 0.18f, 0.7f});
    constexpr u32 colors[] = {0xE4572E, 0x17BEBB, 0xFFC914, 0x2E86AB, 0x76B041, 0xA23B72, 0xF2F2F2, 0x5D5FEF};
    for (u32 i = 0; i < 8; ++i) m_colors[i] = paint(colors[i], 0.4f);
    m_swarm = world().query(ecs::QueryDesc().write<LocalTransform>().read<Orbit>());
    if (unattended()) m_wanted = 20000;
    engine().physics(); // stands still: nothing here collides
    return true;
}

void SwarmDemo::add(u64 number) {
    Pcg32 random(number * 2654435761u + 17);
    // Two arms of a galaxy
    const f32 r = 6.0f + 95.0f * sqrt(random.nextFloat());
    Orbit orbit;
    orbit.radius = r;
    orbit.angle = (random.nextFloat() < 0.5f ? 0.0f : kPi) + r * 0.055f + (random.nextFloat() + random.nextFloat() - 1.0f) * 0.75f;
    orbit.speed = 1.7f / sqrt(r);
    orbit.height = (random.nextFloat() + random.nextFloat() - 1.0f) * 16.0f / (1.0f + r * 0.03f);
    orbit.wave = random.nextFloat() * kTwoPi;
    orbit.tilt = random.nextFloat() * 3.0f;
    MeshRenderer look(m_shapes[random.nextU32() % 3], m_colors[random.nextU32() % 8]);
    look.castShadows = false;
    m_entities.push(world().create(LocalTransform{}, move(orbit), move(look)));
}

void SwarmDemo::fill(u32 count) {
    const Stopwatch watch;
    while (m_entities.size() > count) world().destroy(m_entities.back()), m_entities.pop();
    while (m_entities.size() < count) add(m_made++);
    m_fillTime = static_cast<f32>(watch.elapsed().seconds() * 1000.0);
}

void SwarmDemo::frame(f32 dt) {
    if (m_entities.size() != static_cast<u32>(m_wanted)) fill(static_cast<u32>(m_wanted));
    smooth(m_frameTime, static_cast<f64>(dt) * 1000.0);
    if (m_churn && m_entities.size() > kChurn) {
        const Stopwatch watch;
        for (u32 i = 0; i < kChurn; ++i) {
            const u32 which = static_cast<u32>((m_made * 7919) % m_entities.size());
            world().destroy(m_entities[which]);
            m_entities.removeAtSwap(which);
            add(m_made++);
        }
        smooth(m_churnTime, watch.elapsed().seconds() * 1000.0);
    }
    if (m_pause) return;
    m_time += dt;
    const f32 time = m_time;
    const auto turn = [time](LocalTransform& at, const Orbit& orbit) {
        const f32 a = orbit.angle + orbit.speed * time;
        at.value.translation = {cos(a) * orbit.radius, orbit.height + sin(time * 0.8f + orbit.wave) * 0.8f, sin(a) * orbit.radius};
        at.value.rotation = Quat::fromAxisAngle({0, 1, 0}, -a) * Quat::fromAxisAngle({1, 0, 0}, orbit.tilt + time * 0.7f);
    };
    const Stopwatch watch;
    if (m_parallel) m_swarm.parallelEach<LocalTransform, const Orbit>(turn);
    else m_swarm.each<LocalTransform, const Orbit>(turn);
    smooth(m_moveTime, watch.elapsed().seconds() * 1000.0);
}

void SwarmDemo::widgets(ui::Context& ui) {
    ui.labelFormat("%u entities, %.0f frames a second", world().entityCount(), m_frameTime > 0.0f ? 1000.0f / m_frameTime : 0.0f);
    ui.labelFormat("Moving them all: %.2f ms", m_moveTime);
    if (m_churn) ui.labelFormat("Replacing %u: %.2f ms", kChurn, m_churnTime);
    else ui.labelFormat("Making them took %.0f ms", m_fillTime);
    ui.slider("Entities", m_wanted, 1000, 300000);
    ui.checkbox("On all threads", m_parallel);
    ui.checkbox("Some die and are born in every frame", m_churn);
    ui.checkbox("Stand still", m_pause);
    ui.paragraph("WASD, Q, E and the right mouse button: fly. Shift: faster.");
}

} // namespace sandbox
