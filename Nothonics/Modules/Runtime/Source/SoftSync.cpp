#include "SoftSync.h"

#include <Nothonics/Core/Profiler.h>
#include <Nothonics/Physics/Deformable.h>

namespace nt::runtime {

SoftSync::SoftSync(ecs::World& world, physics::World& physics, render::Scene* scene, render::SkinningSystem* skinning)
    : m_world(world), m_physics(physics), m_scene(scene), m_skinning(skinning) {
    m_all = world.query(ecs::QueryDesc().read<SoftBody>());
}
SoftSync::~SoftSync() {
    for (Record& record : m_records.records()) release(record);
}

void SoftSync::release(Record& record) {
    if (m_skinning && record.drawn != render::kInvalidDeformable) m_skinning->remove(record.drawn);
    record.drawn = render::kInvalidDeformable;
}

void SoftSync::step(f32 dt) {
    NT_PROFILE_ZONE("soft bodies");
    m_all.each<const SoftBody>([&](Entity entity, const SoftBody& soft) {
        Record& record = m_records.at(entity);
        if (!soft.body) return;
        record.previous.clear();
        for (const Vec3 p : soft.body->positions()) record.previous.push(p);
        if (soft.before) soft.before(dt, soft.user);
        soft.body->step(m_physics, dt);
    });
    m_records.sweep<SoftBody>(m_world, m_all, [&](Record& record) { release(record); });
}

void SoftSync::show(f32 alpha) {
    m_records.sweep<SoftBody>(m_world, m_all, [&](Record& record) { release(record); });
    if (!m_skinning) return;
    m_all.each<const SoftBody>([&](Entity entity, const SoftBody& soft) {
        Record& record = m_records.at(entity);
        const bool shown = soft.body && soft.visible && !soft.materials.empty();
        if (!shown || record.body != soft.body || record.mesh != soft.mesh || record.version != soft.body->version() || record.castShadows != soft.castShadows) release(record);
        if (!shown) return;
        const Span<const Vec3> now = soft.body->positions();
        const bool between = record.body == soft.body && record.previous.size() == now.size();
        m_particles.resize(static_cast<u32>(now.size()));
        for (u32 i = 0; i < now.size(); ++i) m_particles[i] = between ? lerp(record.previous[i], now[i], alpha) : now[i];
        if (soft.shown) soft.shown(m_particles.span(), soft.user);

        // Its own surface, or a mesh that is bound to it
        const geometry::Mesh* mesh = soft.mesh;
        if (!mesh) {
            if (record.drawn == render::kInvalidDeformable) {
                record.own.clear();
                for (const Vec3 p : m_particles) record.own.positions.push(p);
                for (const u32 index : soft.body->triangles()) record.own.indices.push(index);
                record.own.uvs = soft.uvs;
                if (record.own.uvs.size() != record.own.positions.size()) record.own.uvs.clear();
            }
            mesh = &record.own;
        }
        const u32 count = mesh->vertexCount();
        const bool bound = soft.mesh && soft.binding && soft.binding->size() == count;
        if (!bound && count != m_particles.size()) return; // the mesh is of something else
        m_positions.resize(count);
        if (bound) {
            for (u32 i = 0; i < count; ++i) {
                const physics::SoftBinding& b = (*soft.binding)[i];
                Vec3 p{};
                for (u32 k = 0; k < 4; ++k) p += m_particles[b.particles[k]] * b.weights[k];
                m_positions[i] = p;
            }
        } else {
            for (u32 i = 0; i < count; ++i) m_positions[i] = m_particles[i];
        }
        // By the angles of its triangles, so that they are right for what is shown
        m_normals.resize(count);
        for (Vec3& n : m_normals) n = {};
        for (u32 i = 0; i + 2 < mesh->indices.size(); i += 3) {
            const u32 a = mesh->indices[i], b = mesh->indices[i + 1], c = mesh->indices[i + 2];
            const Vec3 n = cross(m_positions[b] - m_positions[a], m_positions[c] - m_positions[a]);
            m_normals[a] += n;
            m_normals[b] += n;
            m_normals[c] += n;
        }
        for (Vec3& n : m_normals) n = lengthSquared(n) > 1e-20f ? normalize(n) : Vec3{0, 1, 0};

        if (record.drawn == render::kInvalidDeformable) {
            if (mesh->indices.empty()) return;
            if (!soft.mesh) record.own.normals = m_normals;
            record.drawn = m_skinning->addShaped(*mesh, soft.materials.span(), soft.castShadows);
            if (record.drawn == render::kInvalidDeformable) return;
        }
        record.body = soft.body;
        record.mesh = soft.mesh;
        record.version = soft.body->version();
        record.castShadows = soft.castShadows;
        m_skinning->setShape(record.drawn, m_positions, m_normals);
        const render::InstanceId instance = m_skinning->instance(record.drawn);
        m_scene->setInstanceMaterials(instance, soft.materials.span());
        m_scene->setInstanceLayers(instance, soft.layers);
    });
}

void SoftSync::shiftOrigin(Vec3 offset) {
    m_all.each<const SoftBody>([&](Entity entity, const SoftBody& soft) {
        if (soft.body) soft.body->translate(-offset);
        if (Record* record = m_records.find(entity)) {
            for (Vec3& p : record->previous) p -= offset;
        }
    });
}

} // namespace nt::runtime
