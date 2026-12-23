#pragma once

#include "EntityTable.h"

#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Render/Foliage.h>
#include <Nothonics/Runtime/Assets.h>

namespace nt::runtime {

// What stands and lies on terrain (TerrainDetails): plants around the cameras, colliders of all of them, the surfaces of
// roads and the water of rivers.
class DetailSync {
public:
    // Without a renderer: only colliders.
    DetailSync(ecs::World& world, physics::World& physics, render::Renderer* renderer, render::Scene* scene);
    ~DetailSync();

    // Takes over what changed. Before a step of the physics, and before follow().
    void update();
    // Grows plants where the cameras look, and takes away those that are far.
    void follow();
    // The model is about to go: so do the plants that show it.
    void forget(const Model& model);
    Entity entityOf(physics::BodyId body) const;

private:
    struct Tile {
        i32 x = 0, z = 0;
        Array<render::InstanceId> instances;    // of a model
        Array<render::FoliageInstance> blades;  // of grass; relative to the first sample
    };
    struct Plant {
        const Model* model = nullptr; // what the tiles show
        u32 version = 0;
        f32 tile = 16.0f; // meters
        Array<Tile> tiles;
        Array<Vec3> seenFrom; // cameras, relative to the first sample, when the tiles were chosen
        UniquePtr<render::FoliageRenderer> grass;
        bool started = false;
    };
    struct Path {
        render::MeshId mesh = render::kInvalidMesh;
        render::InstanceId instance = render::kInvalidId;
        render::MaterialId material = render::kInvalidId;
    };
    struct Record {
        Entity entity;
        const GroundAsset* ground = nullptr;
        Array<Plant> plants;
        Array<Path> paths;
        Array<physics::BodyId> bodies;
    };
    void rebuild(Record& record, const TerrainDetails& details);
    void fill(Record& record, const TerrainDetails& details, Array<UniquePtr<render::FoliageRenderer>>& grass);
    void release(Record& record);
    void clearTiles(Plant& plant);
    void removeTile(Tile& tile);
    void growTile(const Record& record, u32 plant, Tile& tile);
    void showGrass(const Record& record, u32 plant);
    render::MaterialId materialOf(const GroundAsset& ground, u32 path);

    ecs::World& m_world;
    physics::World& m_physics;
    render::Renderer* m_renderer;
    render::Scene* m_scene;
    EntityTable<Record> m_records;
    HashMap<u64, Entity> m_bodies;
    ecs::Query m_all, m_changed, m_cameras;
    render::MaterialId m_water = render::kInvalidId; // of rivers without a material
};

} // namespace nt::runtime
