#pragma once

#include <Nothonics/Characters/Archer.h>

// Bows, arrows and what to shoot at.
namespace nt::packs::medieval {

// A bow of dark wood that vines with small blue flowers grow around, and its arrows with leaves for feathers.
class RangerBow {
public:
    void make(runtime::Engine& engine);
    characters::ArcherGear gear;

    // The meshes alone, without a GPU. Materials of the bow: 0 wood, 1 leather, 2 string, 3 vines, 4 petals, 5 middles of the
    // flowers. Of the arrow: 0 wood, 1 bronze, 2 leaves, 3 its end, which shines.
    static void model(animation::Skeleton& skeleton, geometry::Mesh& bow);
    static geometry::Mesh makeArrow(f32 length);
    static geometry::Mesh makeQuiverful(f32 length, u32 count = 12);

private:
    audio::Sound m_take, m_creak, m_loose, m_hits[3], m_breaks;
};

// A round of coiled straw with painted rings, on three legs of wood. It faces +z, and its middle is `middle` above the ground.
struct StrawTarget {
    static constexpr f32 kRadius = 0.62f, kDepth = 0.16f, kMiddle = 1.25f;
    static constexpr u32 kRings = 5;
    render::MeshId round = render::kInvalidMesh, stand = render::kInvalidMesh;
    Array<render::MaterialId> roundMaterials, standMaterials;

    void make(runtime::Engine& engine);
    // hangs: only the round, to be hung from something; it can swing then. Otherwise it stands on the ground at `at`.
    ecs::Entity place(runtime::Engine& engine, Vec3 at, f32 yaw, bool hangs = false) const;
    // 5 for the middle, 1 for the outermost ring, 0 beside it or from behind.
    static u32 score(const Transform& round, Vec3 hit);
};

} // namespace nt::packs::medieval
