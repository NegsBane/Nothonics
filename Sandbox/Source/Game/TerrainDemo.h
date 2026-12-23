#pragma once

#include <Game/WorldDemo.h>

#include <Nothonics/Render/Foliage.h>
#include <Nothonics/Render/Water.h>
#include <Nothonics/Terrain/Heightfield.h>
#include <Nothonics/Terrain/Materials.h>

namespace sandbox {

// An island made of noise and worn by rain, with grass, trees and the sea around it. The mouse shapes it.
nt::geometry::Mesh makeTree(bool pine); // trunk and leaves

class TerrainDemo final : public WorldDemo {
public:
    TerrainDemo() : WorldDemo("Terrain") {}

private:
    bool build() override;
    void frame(nt::f32 dt) override;
    void widgets(nt::ui::Context& ui) override;
    void clear() override;

    void grow();       // the shape of the land
    void dress();      // what covers it: materials
    void plant();      // grass and trees
    void sculpt(nt::f32 dt);

    static constexpr nt::u32 kSide = 513;
    static constexpr nt::f32 kSea = 0.0f;
    nt::terrain::Heightfield m_field;
    nt::terrain::SplatMap m_splat;
    nt::Array<nt::terrain::MaterialLayer> m_layers;
    nt::render::FoliageRenderer m_grass;
    nt::render::WaterRenderer m_water;
    Entity m_land;
    nt::Array<Entity> m_trees, m_crates;
    nt::Array<nt::render::MaterialId> m_treeMaterials;
    nt::render::MeshId m_pine = nt::render::kInvalidMesh, m_oak = nt::render::kInvalidMesh;
    nt::input::Action *m_shape = nullptr, *m_less = nullptr;
    nt::u32 m_seed = 3, m_tool = 0, m_treeCount = 0;
    nt::f32 m_radius = 14.0f, m_strength = 12.0f, m_flatHeight = 0.0f;
    bool m_rain = true, m_wind = true, m_touched = false;
    nt::f64 m_growSeconds = 0.0;
};

} // namespace sandbox
