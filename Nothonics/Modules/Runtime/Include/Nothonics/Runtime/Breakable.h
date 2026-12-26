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
    // Of parts that come off as such: see geometry::assembleFracture.
    bool build(render::Scene* scene, Span<const geometry::FracturePart> parts, const geometry::FractureSettings& settings, f32 gap, Span<const render::MaterialId> materials);
    // The same in two steps: the slow one needs neither the GPU nor the main thread, a loader's job for example.
    bool prepare(geometry::Fracture&& broken, geometry::Mesh&& whole);
    void show(render::Scene* scene, Span<const render::MaterialId> materials);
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
    // Between the two steps
    geometry::Mesh m_wholeShape;
    Array<geometry::Mesh> m_pieceShapes;
};

// The entity follows its largest part. Engine::destructibleOf is for damage by other means than collisions: a sword's
// strike(), or release() for what hangs from something.
struct Breakable {
    const BreakableModel* model = nullptr;
    physics::DestructibleDesc desc; // pose is the entity's
    Array<render::MaterialId> materials{}; // instead of the model's: the same thing in other colors
};

// Every piece of a broken thing is an entity with a transform and a mesh. They go when the Breakable goes.
struct BreakablePiece {
    Entity whole;
    u32 index = 0;
};

// Sent in each fixed step in which bonds broke, or after which the game has broken some.
struct BreakEvent {
    Entity entity;
    u32 parts = 0; // that move on their own now
    bool first = false;
};

} // namespace nt::runtime
