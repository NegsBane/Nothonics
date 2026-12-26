#include "TerrainSync.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::runtime {

using ecs::QueryDesc;
using namespace terrain;

TerrainSync::TerrainSync(ecs::World& world, physics::World& physics, render::Renderer* renderer, const render::Scene* scene)
    : m_world(world), m_physics(physics), m_renderer(renderer), m_scene(scene) {
    m_all = world.query(QueryDesc().read<TerrainSurface>());
    m_changed = world.query(QueryDesc().changed<TerrainSurface>());
}

TerrainSync::~TerrainSync() {
    for (Record& record : m_records.records()) release(record);
}

void TerrainSync::release(Record& record) {
    if (m_physics.alive(record.body)) m_physics.destroyBody(record.body);
    if (!record.surface) return;
    m_renderer->removeFeature(record.surface);
    record.surface->shutdown();
    deleteObject(heapAllocator(), record.surface);
}

Entity TerrainSync::entityOf(physics::BodyId body) const {
    for (const Record& record : m_records.records()) {
        if (record.body == body) return record.entity;
    }
    return Entity::null();
}

void TerrainSync::setShape(Record& record, const TerrainSurface& terrain) {
    const Heightfield& field = *terrain.field;
    const physics::Shape shape =
        physics::Shape::makeHeightfield(field.heights().data(), field.columns(), field.rows(), field.spacing(), field.hasHoles() ? field.holes().data() : nullptr);
    if (m_physics.alive(record.body)) {
        m_physics.setShape(record.body, shape);
        return;
    }
    physics::BodyDesc desc;
    desc.type = physics::BodyType::Static;
    desc.shape = shape;
    desc.position = field.origin();
    desc.material = terrain.material;
    desc.filter = terrain.filter;
    desc.userData = record.entity.bits();
    record.body = m_physics.createBody(desc);
}

void TerrainSync::rebuild(Record& record, const TerrainSurface& terrain) {
    // Often only the look of the layers is new.
    const TerrainSurface& made = record.made;
    if (terrain.field && terrain.field == made.field && record.surface && record.surface->valid() && terrain.field->columns() == record.columns && terrain.field->rows() == record.rows &&
        terrain.field->spacing() == record.spacing && terrain.field->origin() == record.origin && terrain.field->dirty().empty() && terrain.splat == made.splat && terrain.lowest == made.lowest && terrain.highest == made.highest && terrain.look.lodDistance == made.look.lodDistance &&
        terrain.look.castShadows == made.look.castShadows && !terrain.collides && !made.collides) {
        record.surface->setLayers(terrain.look.layers);
        record.made = terrain;
        return;
    }
    record.made = terrain;
    record.columns = terrain.field ? terrain.field->columns() : 0;
    record.rows = terrain.field ? terrain.field->rows() : 0;
    record.spacing = terrain.field ? terrain.field->spacing() : 0.0f;
    record.origin = terrain.field ? terrain.field->origin() : Vec3{};
    record.weights = terrain.splat ? terrain.splat->version() : 0;
    if (m_physics.alive(record.body)) m_physics.destroyBody(record.body);
    record.body = {};
    if (!terrain.field || !terrain.field->valid()) return;
    Heightfield& field = *terrain.field;
    if (terrain.collides) setShape(record, terrain);
    field.clearDirty();
    if (!m_renderer) return;
    if (field.columns() != field.rows()) {
        NT_LOG_WARNING("Runtime", "Only square terrain is drawn (this one has %u x %u samples)", field.columns(), field.rows());
        return;
    }
    if (!record.surface) {
        record.surface = newObject<render::TerrainRenderer>(heapAllocator());
        if (!record.surface->initialize(*m_renderer)) {
            deleteObject(heapAllocator(), record.surface);
            record.surface = nullptr;
            return;
        }
        m_renderer->addFeature(record.surface, m_scene);
    }
    const f32 range = max(terrain.highest - terrain.lowest, 1e-3f);
    m_heights.resize(field.columns() * field.rows());
    for (u32 i = 0; i < m_heights.size(); ++i) m_heights[i] = clamp((field.heights()[i] - terrain.lowest) / range, 0.0f, 1.0f);
    Array<u8> weights, more;
    if (terrain.splat) terrain.splat->packRgba(weights);
    if (terrain.splat && terrain.splat->layers() > 4) terrain.splat->packRgba(more, 4);
    render::TerrainDesc desc = terrain.look;
    desc.resolution = field.columns();
    desc.heights = m_heights.data();
    desc.origin = field.origin() + Vec3{0.0f, terrain.lowest, 0.0f};
    desc.size = field.extent().x;
    desc.heightScale = range;
    desc.splat = terrain.splat ? weights.data() : nullptr;
    desc.moreSplat = more.empty() ? nullptr : more.data();
    desc.holes = field.hasHoles() ? field.holes().data() : nullptr;
    if (!record.surface->setTerrain(desc)) NT_LOG_WARNING("Runtime", "Terrain needs 2^n + 1 samples a side to be drawn (not %u)", field.columns());
}

// Sculpted since the last time
void TerrainSync::refresh(Record& record, const TerrainSurface& terrain) {
    if (terrain.splat && terrain.splat->version() != record.weights && record.surface && record.surface->valid()) {
        record.weights = terrain.splat->version();
        Array<u8> weights, more;
        terrain.splat->packRgba(weights);
        if (terrain.splat->layers() > 4) terrain.splat->packRgba(more, 4);
        if (weights.size() == static_cast<u64>(record.columns) * record.columns * 4) record.surface->setSplat(weights.data(), more.empty() ? nullptr : more.data());
    }
    if (!terrain.field || terrain.field->dirty().empty()) return;
    Heightfield& field = *terrain.field;
    const Rect rect = field.dirty();
    field.clearDirty();
    if (terrain.collides) setShape(record, terrain);
    if (!record.surface || !record.surface->valid()) return;
    const f32 range = max(terrain.highest - terrain.lowest, 1e-3f);
    m_heights.clear();
    for (u32 z = rect.z0; z < rect.z1; ++z) {
        for (u32 x = rect.x0; x < rect.x1; ++x) m_heights.push(clamp((field.height(x, z) - terrain.lowest) / range, 0.0f, 1.0f));
    }
    record.surface->updateHeights(rect.x0, rect.z0, rect.width(), rect.depth(), m_heights.data());
    record.surface->setHoles(field.hasHoles() ? field.holes().data() : nullptr);
}

void TerrainSync::shiftOrigin(Vec3 offset) {
    Array<Heightfield*> shifted; // more than one entity may show the same
    m_all.each<const TerrainSurface>([&](Entity, const TerrainSurface& terrain) {
        if (!terrain.field) return;
        for (const Heightfield* other : shifted) {
            if (other == terrain.field) return;
        }
        terrain.field->setOrigin(terrain.field->origin() - offset);
        shifted.push(terrain.field);
    });
    for (Record& record : m_records.records()) record.origin -= offset;
}

void TerrainSync::update() {
    m_changed.each<const TerrainSurface>([&](Entity entity, const TerrainSurface& terrain) { rebuild(m_records.at(entity), terrain); });
    m_records.sweep<TerrainSurface>(m_world, m_all, [&](Record& record) { release(record); });
    for (Record& record : m_records.records()) refresh(record, *m_world.get<TerrainSurface>(record.entity));
}

} // namespace nt::runtime
