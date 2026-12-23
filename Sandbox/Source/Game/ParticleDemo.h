#pragma once

#include <Game/WorldDemo.h>

#include <Nothonics/Render/Effects.h>

namespace sandbox {

// Fire, smoke, magic and explosions made of several emitters, and fountains and snow of very many particles on the GPU.
class ParticleDemo final : public WorldDemo {
public:
    ParticleDemo() : WorldDemo("Particles") {}

private:
    bool build() override;
    void frame(nt::f32 dt) override;
    void widgets(nt::ui::Context& ui) override;
    void describeEffects();
    void explode(nt::Vec3 at);

    nt::render::EffectDesc m_fire, m_explosion, m_magic, m_fireworks, m_leaves;
    Entity m_fountain, m_snow, m_flame, m_ring, m_glow, m_flash;
    nt::input::Action *m_blast = nullptr, *m_rocket = nullptr;
    nt::f32 m_flashLeft = 0.0f, m_rate = 20000.0f;
    bool m_snows = true, m_night = true, m_wasNight = false;
    nt::u32 m_explosions = 0;
};

} // namespace sandbox
