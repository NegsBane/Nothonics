#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/ECS/ECS.h>

namespace nt::runtime {

// What a subsystem keeps for the entities that have a component. Record needs an `entity` member.
template <typename Record>
class EntityTable {
public:
    Record* find(ecs::Entity entity) {
        const u32* index = m_index.find(entity.bits());
        return index ? &m_records[*index] : nullptr;
    }
    const Record* find(ecs::Entity entity) const { return const_cast<EntityTable*>(this)->find(entity); }
    // The entity's record, new if it had none.
    Record& at(ecs::Entity entity) {
        if (Record* found = find(entity)) return *found;
        m_index.set(entity.bits(), m_records.size());
        m_records.push(Record{});
        m_records.back().entity = entity;
        return m_records.back();
    }
    // Drops the records of entities that no longer have all of Ts, when there are any: every entity in `query`
    // (those with Ts) has a record by now, so others exist exactly when there are more records than entities.
    template <typename... Ts, typename Release>
    void sweep(const ecs::World& world, ecs::Query& query, Release&& release) {
        if (m_records.size() == query.count()) return;
        removeIf([&](const Record& record) { return !(world.has<Ts>(record.entity) && ...) || world.has<ecs::Prefab>(record.entity); }, release);
    }
    template <typename Condition, typename Release>
    void removeIf(Condition&& gone, Release&& release) {
        for (u32 i = 0; i < m_records.size();) {
            if (!gone(m_records[i])) {
                ++i;
                continue;
            }
            release(m_records[i]);
            m_index.remove(m_records[i].entity.bits());
            if (i + 1 < m_records.size()) {
                m_records[i] = move(m_records.back());
                m_index.set(m_records[i].entity.bits(), i);
            }
            m_records.pop();
        }
    }
    void clear() {
        m_records.clear();
        m_index.clear();
    }
    Array<Record>& records() { return m_records; }
    const Array<Record>& records() const { return m_records; }

private:
    Array<Record> m_records;
    HashMap<u64, u32> m_index;
};

// Where an entity is right now, from the LocalTransforms (WorldTransform is that of the last frame).
inline Transform currentWorldTransform(const ecs::World& world, ecs::Entity entity) {
    Transform result;
    for (; !entity.isNull(); entity = ecs::parentOf(world, entity)) {
        if (const ecs::LocalTransform* local = world.get<ecs::LocalTransform>(entity)) result = local->value * result;
    }
    return result;
}

} // namespace nt::runtime
