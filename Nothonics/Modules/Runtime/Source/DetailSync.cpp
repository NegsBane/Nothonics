#include "DetailSync.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Profiler.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/Renderer.h>

#include "Editing.h"

namespace nt::runtime {

using ecs::QueryDesc;
using terrain::ScatterInstance;
using terrain::TerrainPath;
using terrain::TerrainPlant;

namespace {
constexpr u32 kMostColliders = 32768; // for each terrain
u64 keyOf(physics::BodyId id) { return static_cast<u64>(id.generation) << 32 | id.index; }
constexpr u32 kMostBlades = 1u << 20; // of one kind of grass

// Between a point and a square, seen from above
f32 distanceTo(Vec3 from, i32 x, i32 z, f32 size) {
    const Vec2 lo{static_cast<f32>(x) * size, static_cast<f32>(z) * size};
    const Vec2 d{max(max(lo.x - from.x, from.x - lo.x - size), 0.0f), max(max(lo.y - from.z, from.z - lo.y - size), 0.0f)};
    return length(d);
}
} // namespace

DetailSync::DetailSync(ecs::World& world, physics::World& physics, render::Renderer* renderer, render::Scene* scene)
    : m_world(world), m_physics(physics), m_renderer(renderer), m_scene(scene) {
    m_all = world.query(QueryDesc().read<TerrainDetails>());
    m_changed = world.query(QueryDesc().changed<TerrainDetails>());
    m_cameras = world.query(QueryDesc().read<CameraView>().read<WorldTransform>());
}

DetailSync::~DetailSync() {
    for (Record& record : m_records.records()) release(record);
    if (m_water != render::kInvalidId) m_scene->removeMaterial(m_water);
}

Entity DetailSync::entityOf(physics::BodyId body) const {
    const Entity* const entity = m_bodies.find(keyOf(body));
    return entity ? *entity : Entity::null();
}

void DetailSync::removeTile(Tile& tile) {
    for (const render::InstanceId id : tile.instances) m_scene->removeInstance(id);
    tile.instances.clear();
}

void DetailSync::clearTiles(Plant& plant) {
    for (Tile& tile : plant.tiles) removeTile(tile);
    plant.tiles.clear();
    plant.seenFrom.clear();
    plant.started = false;
    if (plant.grass) plant.grass->setInstances({});
}

void DetailSync::release(Record& record) {
    for (const physics::BodyId body : record.bodies) {
        m_bodies.remove(keyOf(body));
        if (m_physics.alive(body)) m_physics.destroyBody(body);
    }
    record.bodies.clear();
    for (Plant& plant : record.plants) {
        clearTiles(plant);
        if (!plant.grass) continue;
        m_renderer->removeFeature(plant.grass.get());
        plant.grass->shutdown();
    }
    record.plants.clear();
    for (const Path& path : record.paths) {
        if (path.instance != render::kInvalidId) m_scene->removeInstance(path.instance);
        if (path.mesh != render::kInvalidMesh) m_scene->meshes().remove(path.mesh);
    }
    record.paths.clear();
    record.ground = nullptr;
}

render::MaterialId DetailSync::materialOf(const GroundAsset& ground, u32 path) {
    const RenderMaterial* const material = path < ground.paths.size() ? ground.paths[path].get() : nullptr;
    if (material && material->id != render::kInvalidId) return material->id;
    if (ground.land.paths[path].kind != TerrainPath::Kind::River) return render::kInvalidId;
    if (m_water == render::kInvalidId) {
        render::MaterialDesc water;
        water.baseColor = {0.02f, 0.09f, 0.1f, 0.8f};
        water.roughness = 0.06f;
        water.transparent = true;
        m_water = m_scene->addMaterial(water);
    }
    return m_water;
}

void DetailSync::rebuild(Record& record, const TerrainDetails& details) {
    NT_PROFILE_FUNCTION();
    // Grass keeps its place on the GPU if the new has room there: the ground changes many times while it is edited.
    Array<UniquePtr<render::FoliageRenderer>> grass;
    for (Plant& plant : record.plants) {
        if (plant.grass) grass.push(move(plant.grass));
    }
    release(record);
    fill(record, details, grass);
    for (UniquePtr<render::FoliageRenderer>& unused : grass) {
        m_renderer->removeFeature(unused.get());
        unused->shutdown();
    }
}

void DetailSync::fill(Record& record, const TerrainDetails& details, Array<UniquePtr<render::FoliageRenderer>>& grass) {
    record.ground = details.ground;
    if (!details.ground || !details.ground->land.field.valid()) return;
    const GroundAsset& ground = *details.ground;
    const terrain::TerrainData& land = ground.land;
    const Vec3 origin = land.field.origin();

    Array<ScatterInstance> grown;
    for (u32 p = 0; p < land.plants.size() && details.collides; ++p) {
        const physics::ShapeData* const shape = p < ground.plants.size() ? ground.plants[p].collider.get() : nullptr;
        if (!shape) continue;
        grown.clear();
        terrain::growPlants(land, p, {0, 0}, land.field.extent(), grown);
        if (record.bodies.size() + grown.size() > kMostColliders) {
            NT_LOG_WARNING("Runtime", "Too many plants with colliders (%u of '%s'): some have none", grown.size(), land.plants[p].name.cStr());
        }
        for (const ScatterInstance& at : grown) {
            if (record.bodies.size() >= kMostColliders) break;
            physics::BodyDesc desc;
            desc.type = physics::BodyType::Static;
            desc.shape = shape->shape();
            desc.position = origin + at.position;
            desc.rotation = at.rotation;
            desc.material = details.material;
            desc.filter = details.filter;
            desc.userData = record.entity.bits();
            record.bodies.push(m_physics.createBody(desc));
            m_bodies.set(keyOf(record.bodies.back()), record.entity);
        }
    }
    if (!m_renderer) return;
    for (const TerrainPlant& plant : land.plants) {
        Plant& p = record.plants.emplace();
        const f32 distance = plant.viewDistance();
        p.tile = clamp(distance * 0.25f, 8.0f, 128.0f);
        if (!plant.model.empty()) continue;
        const f32 across = 2.0f * (distance + p.tile);
        const Vec2 extent = land.field.extent();
        const f32 most = min(across, extent.x) * min(across, extent.y) * min(plant.rule.density, 64.0f) * 1.2f;
        const u32 blades = static_cast<u32>(clamp(most, 256.0f, static_cast<f32>(kMostBlades)));
        for (u32 i = 0; i < grass.size() && !p.grass; ++i) {
            if (grass[i]->capacity() < blades || grass[i]->capacity() / 4 > blades) continue;
            p.grass = move(grass[i]);
            p.grass->setInstances({});
            grass.removeAt(i);
        }
        if (!p.grass) {
            p.grass = makeUnique<render::FoliageRenderer>();
            if (!p.grass->initialize(*m_renderer, blades)) {
                p.grass.reset();
                continue;
            }
            m_renderer->addFeature(p.grass.get(), m_scene);
        }
        render::FoliageDesc& look = p.grass->desc;
        look.bladeHeight = plant.grass.height;
        look.bladeWidth = plant.grass.width;
        look.bend = plant.grass.bend;
        look.baseColor = plant.grass.baseColor;
        look.tipColor = plant.grass.tipColor;
        look.windStrength = plant.grass.wind;
        look.maxDistance = distance;
        look.thinningStart = distance * 0.35f;
    }
    for (u32 i = 0; i < land.paths.size(); ++i) {
        Path& path = record.paths.emplace();
        path.material = materialOf(ground, i);
        if (path.material == render::kInvalidId) continue;
        const geometry::Mesh mesh = terrain::pathMesh(land, i);
        if (mesh.indices.empty()) continue;
        const bool river = land.paths[i].kind == TerrainPath::Kind::River;
        path.mesh = m_scene->addMesh(mesh, river ? "River" : "Road");
        if (path.mesh != render::kInvalidMesh) path.instance = m_scene->addInstance(path.mesh, path.material, Mat4::translation(origin), false);
    }
}

void DetailSync::growTile(const Record& record, u32 index, Tile& tile) {
    const terrain::TerrainData& land = record.ground->land;
    const TerrainPlant& kind = land.plants[index];
    const Plant& plant = record.plants[index];
    const Vec2 lo{static_cast<f32>(tile.x) * plant.tile, static_cast<f32>(tile.z) * plant.tile};
    Array<ScatterInstance> grown;
    terrain::growPlants(land, index, lo, lo + Vec2{plant.tile, plant.tile}, grown);
    if (plant.grass) {
        tile.blades.reserve(grown.size());
        for (const ScatterInstance& at : grown) {
            const Vec3 ahead = at.rotation.rotate(Vec3{0, 0, 1});
            const f32 yaw = atan2(ahead.x, ahead.z);
            tile.blades.push({at.position, yaw, at.scale, yaw * 0.159155f + 0.5f, {}});
        }
        return;
    }
    if (!plant.model) return;
    const Vec3 origin = land.field.origin();
    for (const ScatterInstance& at : grown) {
        const Mat4 place = Transform{origin + at.position, at.rotation, Vec3{at.scale, at.scale, at.scale}}.toMat4();
        plant.model->forEachRigidPart([&](render::MeshId mesh, Span<const render::MaterialId> materials, const Mat4& node) {
            const render::InstanceId id = m_scene->addInstance(mesh, materials, place * node, kind.castShadows);
            if (id != render::kInvalidId) tile.instances.push(id);
        });
    }
}

void DetailSync::showGrass(const Record& record, u32 index) {
    const Plant& plant = record.plants[index];
    const Vec3 origin = record.ground->land.field.origin();
    Array<render::FoliageInstance> all;
    u32 count = 0;
    for (const Tile& tile : plant.tiles) count += tile.blades.size();
    all.reserve(count);
    for (const Tile& tile : plant.tiles) {
        for (render::FoliageInstance blade : tile.blades) {
            blade.position += origin;
            all.push(blade);
        }
    }
    plant.grass->setInstances(all.span());
}

void DetailSync::forget(const Model& model) {
    for (Record& record : m_records.records()) {
        for (Plant& plant : record.plants) {
            if (plant.model != &model) continue;
            clearTiles(plant);
            plant.model = nullptr;
        }
    }
}

void DetailSync::update() {
    m_changed.each<const TerrainDetails>([&](Entity entity, const TerrainDetails& details) { rebuild(m_records.at(entity), details); });
    m_records.sweep<TerrainDetails>(m_world, m_all, [&](Record& record) { release(record); });
}

void DetailSync::follow() {
    if (!m_renderer || m_records.records().empty()) return;
    NT_PROFILE_FUNCTION();
    Array<Vec3> eyes;
    m_cameras.each<const CameraView, const WorldTransform>([&](Entity entity, const CameraView& camera, const WorldTransform& at) {
        if (camera.active && draws(m_world, entity)) eyes.push(at.matrix.translation());
    });
    for (Record& record : m_records.records()) {
        if (!record.ground) continue;
        const terrain::TerrainData& land = record.ground->land;
        const Vec3 origin = land.field.origin();
        const Vec2 extent = land.field.extent();
        for (u32 i = 0; i < record.paths.size(); ++i) { // materials may have been loaded again
            Path& path = record.paths[i];
            const render::MaterialId now = path.instance == render::kInvalidId ? path.material : materialOf(*record.ground, i);
            if (now == path.material || now == render::kInvalidId) continue;
            path.material = now;
            m_scene->setInstanceMaterial(path.instance, now);
        }
        for (u32 p = 0; p < record.plants.size(); ++p) {
            Plant& plant = record.plants[p];
            if (!plant.grass) {
                const asset::AssetHandle<Model> handle = p < record.ground->plants.size() ? record.ground->plants[p].model : asset::AssetHandle<Model>();
                const Model* const model = handle.get();
                if (plant.model != model || plant.version != handle.version()) clearTiles(plant);
                plant.model = model;
                plant.version = handle.version();
                if (!model) continue;
            }
            // Tiles change when a camera has moved by a part of one.
            bool moved = !plant.started || plant.seenFrom.size() != eyes.size();
            for (u32 e = 0; e < eyes.size() && !moved; ++e) moved = length(eyes[e] - origin - plant.seenFrom[e]) > plant.tile * 0.25f;
            if (!moved) continue;
            plant.started = true;
            plant.seenFrom.clear();
            for (const Vec3 eye : eyes) plant.seenFrom.push(eye - origin);

            const f32 reach = land.plants[p].viewDistance() + plant.tile * 0.25f;
            bool changed = false;
            for (u32 t = 0; t < plant.tiles.size();) {
                f32 nearest = 1e30f;
                for (const Vec3 eye : plant.seenFrom) nearest = min(nearest, distanceTo(eye, plant.tiles[t].x, plant.tiles[t].z, plant.tile));
                if (nearest <= reach + plant.tile * 0.5f) {
                    ++t;
                    continue;
                }
                removeTile(plant.tiles[t]);
                plant.tiles.removeAtSwap(t);
                changed = true;
            }
            HashSet<u64> there;
            const auto key = [](i32 x, i32 z) { return static_cast<u64>(static_cast<u32>(x)) << 32 | static_cast<u32>(z); };
            for (const Tile& tile : plant.tiles) there.insert(key(tile.x, tile.z));
            const i32 lastX = static_cast<i32>(extent.x / plant.tile), lastZ = static_cast<i32>(extent.y / plant.tile);
            for (const Vec3 eye : plant.seenFrom) {
                if (abs(eye.x) > 1e8f || abs(eye.z) > 1e8f) continue;
                const i32 x0 = max(static_cast<i32>(floor((eye.x - reach) / plant.tile)), 0), x1 = min(static_cast<i32>(floor((eye.x + reach) / plant.tile)), lastX);
                const i32 z0 = max(static_cast<i32>(floor((eye.z - reach) / plant.tile)), 0), z1 = min(static_cast<i32>(floor((eye.z + reach) / plant.tile)), lastZ);
                for (i32 z = z0; z <= z1; ++z) {
                    for (i32 x = x0; x <= x1; ++x) {
                        if (distanceTo(eye, x, z, plant.tile) > reach || !there.insert(key(x, z))) continue;
                        Tile& tile = plant.tiles.emplace();
                        tile.x = x;
                        tile.z = z;
                        growTile(record, p, tile);
                        changed = true;
                    }
                }
            }
            if (changed && plant.grass) showGrass(record, p);
        }
    }
}

} // namespace nt::runtime
