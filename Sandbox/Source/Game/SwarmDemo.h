#pragma once

#include <Game/WorldDemo.h>

namespace sandbox {

// How many things the engine can keep moving: entities by the hundred thousand, on all threads.
class SwarmDemo final : public WorldDemo {
public:
    SwarmDemo() : WorldDemo("Entities") {}

private:
    bool build() override;
    void frame(nt::f32 dt) override;
    void widgets(nt::ui::Context& ui) override;
    void fill(nt::u32 count);
    void add(nt::u64 number);

    nt::ecs::Query m_swarm;
    nt::Array<Entity> m_entities;
    nt::render::MeshId m_shapes[3] = {};
    nt::render::MaterialId m_colors[8] = {};
    nt::i32 m_wanted = 50000;
    nt::u64 m_made = 0;
    bool m_parallel = true, m_churn = false, m_pause = false;
    nt::f32 m_moveTime = 0.0f, m_churnTime = 0.0f, m_frameTime = 0.0f, m_fillTime = 0.0f, m_time = 0.0f;
};

} // namespace sandbox
