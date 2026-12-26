#include "VesselSync.h"

#include <Nothonics/Core/Profiler.h>

namespace nt::runtime {

VesselSync::VesselSync(ecs::World& world, physics::World& physics, PhysicsSync& bodies, BreakableSync& breakables) : m_world(world), m_physics(physics), m_bodies(bodies), m_breakables(breakables) {
    m_all = world.query(ecs::QueryDesc().read<SailingVessel>().read<LocalTransform>());
}

physics::Vessel* VesselSync::find(Entity entity) {
    Record* const record = m_records.find(entity);
    return record ? record->vessel.get() : nullptr;
}

void VesselSync::step(f32 dt) {
    NT_PROFILE_ZONE("vessels");
    m_all.each<const SailingVessel, const LocalTransform>([&](Entity entity, const SailingVessel& ship, const LocalTransform&) {
        Record& record = m_records.at(entity);
        const physics::Destructible* const parts = m_breakables.find(entity);
        const physics::BodyId body = parts ? (parts->groupCount() > 0 ? parts->group(0).body : physics::BodyId{}) : m_bodies.bodyOf(entity);
        if (!ship.desc || !body.valid() || !m_physics.alive(body)) {
            record.vessel.reset();
            return;
        }
        if (!record.vessel || !(record.body == body) || record.desc != ship.desc) {
            record.vessel = makeUnique<physics::Vessel>(m_physics, body, *ship.desc);
            record.body = body;
            record.desc = ship.desc;
            record.version = 0;
            record.lost.clear();
            record.lost.resize(parts ? static_cast<u32>(parts->data().pieces().size()) : 0u);
            for (bool& lost : record.lost) lost = false;
        }
        record.vessel->step(m_bodies.fields(), dt);
    });
    m_records.sweep<SailingVessel, LocalTransform>(m_world, m_all, [](Record&) {});
    m_bodies.fields().setDry(dry());
}

Span<const DryPlace> VesselSync::dry() {
    m_dry.clear();
    for (const Record& record : m_records.records()) {
        const SailingVessel* const ship = record.vessel && m_world.alive(record.entity) ? m_world.get<SailingVessel>(record.entity) : nullptr;
        if (!ship || !ship->dry || record.vessel->sunk()) continue;
        const Transform at = currentWorldTransform(m_world, record.entity);
        m_dry.push({*ship->dry, at.translation, at.rotation, record.vessel->level()});
    }
    return m_dry.span();
}

void VesselSync::afterStep() {
    for (Record& record : m_records.records()) {
        const SailingVessel* const ship = m_world.alive(record.entity) ? m_world.get<SailingVessel>(record.entity) : nullptr;
        const physics::Destructible* const parts = m_breakables.find(record.entity);
        if (!ship || !ship->skin || !record.vessel || !parts || parts->version() == record.version) continue;
        record.version = parts->version();
        const Span<const physics::DestructibleData::Piece> pieces = parts->data().pieces();
        for (u32 i = 0; i < pieces.size() && i < record.lost.size(); ++i) {
            const bool lost = parts->groupOf(i) != 0;
            if (record.lost[i] == lost) continue;
            record.lost[i] = lost;
            const f32 thick = pieces[i].part < ship->skin->size() ? (*ship->skin)[pieces[i].part] : 0.0f;
            if (thick <= 0.0f) continue;
            if (lost) record.vessel->addHole(pieces[i].center, pieces[i].volume / thick);
            else record.vessel->closeHole(pieces[i].center, pieces[i].volume / thick);
        }
    }
}

} // namespace nt::runtime
