#include "WaterSync.h"

namespace nt::runtime {

WaterSync::WaterSync(ecs::World& world, physics::ForceFields& fields, render::Renderer* renderer) : m_world(world), m_fields(fields), m_renderer(renderer) {
    m_all = world.query(ecs::QueryDesc().read<WaterSurface>().read<LocalTransform>());
}

WaterSync::~WaterSync() {
    if (!m_ready) return;
    m_renderer->removeFeature(&m_water);
    m_water.shutdown();
}

WaterSync::Record& WaterSync::recordOf(Entity entity, const WaterSurface& water) {
    Record& record = m_records.at(entity);
    if (!record.made || !(record.sea == water.sea)) {
        record.made = true;
        record.sea = water.sea;
        makeSea(record.waves, water.sea);
    }
    return record;
}

void WaterSync::sweep() {
    m_records.sweep<WaterSurface, LocalTransform>(m_world, m_all, [&](Record& record) {
        if (record.field != ~0u) m_fields.remove(record.field);
        if (record.drawn != ~0u) m_water.remove(record.drawn);
    });
}

void WaterSync::step() {
    m_all.each<const WaterSurface>([&](Entity entity, const WaterSurface& water) {
        Record& record = recordOf(entity, water);
        if (!water.floats) {
            if (record.field != ~0u) m_fields.remove(record.field);
            record.field = ~0u;
            return;
        }
        const f32 deep = max(water.depth, 0.01f) * 0.5f;
        physics::ForceField field;
        field.type = physics::ForceField::Type::Fluid;
        field.everywhere = false;
        field.volume = physics::Shape::makeBox({water.look.size * 0.5f, deep, water.look.size * 0.5f});
        field.pose.position = currentWorldTransform(m_world, entity).translation - Vec3{0, deep, 0};
        field.density = water.density;
        field.drag = water.drag;
        field.viscosity = water.viscosity;
        field.turningDrag = water.turningDrag;
        field.velocity = water.flow;
        for (u32 i = 0; i < kMaxWaves; ++i) field.waves[i] = record.waves[i];
        if (record.field == ~0u) record.field = m_fields.add(field);
        else m_fields.at(record.field) = field;
    });
    sweep();
}

void WaterSync::show(f32 alpha, f32 stepSeconds) {
    sweep();
    if (!m_renderer || m_failed) return;
    if (!m_ready) {
        if (m_all.count() == 0) return;
        if (!m_water.initialize(*m_renderer)) {
            m_failed = true;
            return;
        }
        m_ready = true;
        m_water.shiftOrigin(m_origin); // that the fields have seen
        m_renderer->addFeature(&m_water);
    }
    // Bodies are shown a little behind the last step, and so are the waves that carry them.
    m_water.setTime(m_fields.time - static_cast<f64>((1.0f - alpha) * stepSeconds));
    m_all.each<const WaterSurface>([&](Entity entity, const WaterSurface& water) {
        Record& record = recordOf(entity, water);
        render::WaterDesc look = water.look;
        look.center = currentWorldTransform(m_world, entity).translation;
        for (u32 i = 0; i < kMaxWaves; ++i) look.waves[i] = record.waves[i];
        if (record.drawn == ~0u) record.drawn = m_water.add(look);
        else m_water.water(record.drawn) = look;
    });
}

void WaterSync::shiftOrigin(Vec3 offset) {
    m_origin += offset;
    // (The renderer shifts its features itself, m_water too.)
}

} // namespace nt::runtime
