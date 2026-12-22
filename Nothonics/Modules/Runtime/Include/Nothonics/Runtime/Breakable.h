#pragma once

// Entities that break into pieces when they are hit hard enough: see Physics/Destructible.h.
//
//   BreakableModel wall;                                 // must outlive the entities
//   wall.build(&engine.scene(), wallMesh, {.pieces = 60, ...}, materials);
//   world.create(LocalTransform{...}, Breakable{&wall, desc});

#include <Nothonics/Geometry/Fracture.h>
#include <Nothonics/Physics/Destructible.h>
#include <Nothonics/Runtime/Components.h>

namespace nt::runtime {

class BreakableModel {
public:
    // The mesh must be closed. Materials by Submesh::material; settings.insideMaterial is that of the cracks. Without a
    // scene nothing is drawn.
    bool build(render::Scene* scene, const geometry::Mesh& mesh, const geometry::FractureSettings& settings, Span<const render::MaterialId> materials);
    void release(render::Scene& scene); // after the last entity

    const physics::DestructibleData& data() const { return m_data; }
    render::MeshId whole() const { return m_whole; }
    render::MeshId piece(u32 index) const { return index < m_pieces.size() ? m_pieces[index] : render::kInvalidMesh; }
    const Array<render::MaterialId>& materials() const { return m_materials; }

private:
    physics::DestructibleData m_data;
    render::MeshId m_whole = render::kInvalidMesh;
    Array<render::MeshId> m_pieces;
    Array<render::MaterialId> m_materials;
};

// The entity follows its largest part. See Engine::destructibleOf to damage it by other means than collisions.
struct Breakable {
    const BreakableModel* model = nullptr;
    physics::DestructibleDesc desc; // pose is the entity's
};

// Every piece of a broken thing is an entity with a transform and a mesh. They go when the Breakable goes.
struct BreakablePiece {
    Entity whole;
    u32 index = 0;
};

// Sent in each fixed step in which bonds broke.
struct BreakEvent {
    Entity entity;
    u32 parts = 0; // that move on their own now
    bool first = false;
};

} // namespace nt::runtime
