#include "AssetSync.h"

#include <Nothonics/Animation/AnimationFile.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Navigation/NavMeshFile.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/UI/FontFile.h>

#include "LoadHelpers.h"

namespace nt::runtime {

using namespace asset;
using ecs::QueryDesc;

AssetSync::AssetSync(ecs::World& world, render::Renderer* renderer, render::Scene* scene, render::SpriteBatch* sprites)
    : m_world(&world), m_renderer(renderer), m_scene(scene), m_sprites(sprites) {
    m_primitives.query = world.query(QueryDesc().read<Primitive>());
    m_spriteAssets.query = world.query(QueryDesc().read<SpriteAsset>());
    m_colliders.query = world.query(QueryDesc().read<ColliderAsset>());
    m_animations.query = world.query(QueryDesc().read<AnimationAsset>());
    m_terrains.query = world.query(QueryDesc().read<TerrainAsset>());
}

AssetSync::~AssetSync() {
    if (!m_scene) return;
    for (const Retired& r : m_retired) {
        if (r.material != render::kInvalidId) m_scene->removeMaterial(r.material);
    }
    for (const SharedMesh& mesh : m_meshes) m_scene->meshes().remove(mesh.mesh);
    if (m_gray != render::kInvalidId) m_scene->removeMaterial(m_gray);
}

void AssetSync::stop() {
    m_primitives = {};
    m_spriteAssets = {};
    m_colliders = {};
    m_animations = {};
    m_terrains = {};
    m_world = nullptr;
}

void AssetSync::retire(physics::ShapeData&& shape) {
    Retired& r = m_retired.emplace();
    r.shape = makeUnique<physics::ShapeData>(move(shape));
    r.fixedSteps = m_fixedSteps;
}

void AssetSync::retireMaterial(render::MaterialId id) {
    if (!m_scene || id == render::kInvalidId) return;
    Retired& r = m_retired.emplace();
    r.material = id;
    r.fixedSteps = m_fixedSteps;
}

template <typename Component, typename Find, typename Make, typename Release>
void AssetSync::sync(Table<Component>& table, Find&& find, Make&& make, Release&& release) {
    if (table.query.count() == 0 && table.records.records().empty()) return;
    Array<Entity> entities; // making things changes the world
    table.query.template each<const Component>([&](Entity entity, const Component&) { entities.push(entity); });
    for (const Entity entity : entities) {
        const Component component = *m_world->get<Component>(entity);
        Record now;
        if (!find(component, now)) continue; // not there yet, or gone wrong: what there was stays
        now.tick = m_world->changedTick(entity, ecs::componentId<Component>());
        Record& record = table.records.at(entity);
        if (record.asset == now.asset && record.second == now.second && record.version == now.version && record.tick == now.tick) continue;
        record.asset = now.asset;
        record.second = now.second;
        record.version = now.version;
        record.tick = now.tick;
        make(entity, component, record);
    }
    table.records.removeIf([&](const Record& record) { return !m_world->has<Component>(record.entity); }, release);
}

render::MeshId AssetSync::meshOf(const Primitive& primitive) {
    for (const SharedMesh& known : m_meshes) {
        if (known.shape == primitive.shape && known.size.x == primitive.size.x && known.size.y == primitive.size.y && known.size.z == primitive.size.z) return known.mesh;
    }
    const Vec3 size = primitive.size;
    geometry::Mesh mesh;
    Vec3 stretch{1, 1, 1};
    switch (primitive.shape) {
    case PrimitiveShape::Box: mesh = geometry::makeCube(size).toMesh(); break;
    case PrimitiveShape::Plane: mesh = geometry::makePlane({size.x, size.z}).toMesh(); break;
    case PrimitiveShape::Sphere: mesh = geometry::makeUvSphere(0.5f, 48, 24).toMesh(), stretch = size; break;
    case PrimitiveShape::Cylinder: mesh = geometry::makeCylinder(0.5f, size.y, 48).toMesh(), stretch = {size.x, 1, size.z}; break;
    case PrimitiveShape::Cone: mesh = geometry::makeCone(0.5f, size.y, 48).toMesh(), stretch = {size.x, 1, size.z}; break;
    case PrimitiveShape::Capsule: {
        const f32 radius = min(size.x, size.y) * 0.5f;
        mesh = geometry::makeCapsule(radius, size.y).toMesh(), stretch = {1, 1, size.x > 0.0f ? size.z / size.x : 1.0f};
        break;
    }
    case PrimitiveShape::Torus: {
        const f32 tube = size.y * 0.5f;
        mesh = geometry::makeTorus(max(size.x * 0.5f - tube, 0.001f), tube).toMesh(), stretch = {1, 1, size.x > 0.0f ? size.z / size.x : 1.0f};
        break;
    }
    }
    if (stretch.x != 1.0f || stretch.y != 1.0f || stretch.z != 1.0f) {
        for (Vec3& p : mesh.positions) p = p * stretch;
        for (Vec3& n : mesh.normals) n = normalize(Vec3{n.x * stretch.y * stretch.z, n.y * stretch.x * stretch.z, n.z * stretch.x * stretch.y});
    }
    m_meshes.push({primitive.shape, size, m_scene->addMesh(mesh, "Primitive")});
    return m_meshes.back().mesh;
}

void AssetSync::update(u64 fixedSteps) {
    m_fixedSteps = fixedSteps;
    for (u32 i = 0; i < m_retired.size();) {
        Retired& r = m_retired[i];
        // Rendering takes changes over with the next update, physics with the next step.
        if (++r.updates > 2 && (r.fixedSteps + 1 < fixedSteps || r.material != render::kInvalidId)) {
            if (r.material != render::kInvalidId) m_scene->removeMaterial(r.material);
            m_retired.removeAt(i);
        } else {
            ++i;
        }
    }

    if (m_scene) {
        const auto materialOf = [](const AssetHandle<RenderMaterial>& handle, Record& now) {
            now.asset = handle.get();
            now.version = handle.version();
            return !handle || now.asset != nullptr || handle.state() == AssetState::Failed;
        };
        sync(m_primitives, [&](const Primitive& p, Record& now) { return materialOf(p.material, now); },
             [&](Entity entity, const Primitive& p, Record&) {
                 render::MaterialId material = p.material.get() ? p.material.get()->id : render::kInvalidId;
                 if (material == render::kInvalidId) {
                     if (m_gray == render::kInvalidId) m_gray = m_scene->addMaterial({.baseColor = {0.5f, 0.5f, 0.5f, 1}});
                     material = m_gray;
                 }
                 MeshRenderer renderer(meshOf(p), material);
                 renderer.layers = p.layers;
                 renderer.castShadows = p.castShadows;
                 renderer.visible = p.visible;
                 m_world->add(entity, move(renderer));
             },
             [&](const Record& record) {
                 if (m_world->alive(record.entity)) m_world->remove<MeshRenderer>(record.entity);
             });
    }
    sync(m_spriteAssets, [](const SpriteAsset& s, Record& now) {
             now.asset = s.pixels ? static_cast<const SpriteImage*>(s.pixels.get()) : s.image.get();
             now.version = s.pixels ? s.pixels.version() : s.image.version();
             return now.asset != nullptr;
         },
         [&](Entity entity, const SpriteAsset& s, Record& record) {
             const u32 texture = static_cast<const SpriteImage*>(record.asset)->id;
             m_world->add(entity, SpriteRenderer{texture, s.sprite, s.visible, s.unlit});
         },
         [&](const Record& record) {
             if (m_world->alive(record.entity)) m_world->remove<SpriteRenderer>(record.entity);
         });
    sync(m_colliders, [](const ColliderAsset& c, Record& now) {
             now.asset = c.collider.get();
             now.version = c.collider.version();
             return now.asset != nullptr;
         },
         [&](Entity entity, const ColliderAsset& c, Record&) { m_world->add(entity, Collider{c.collider.get()->shape(), c.material, c.filter, c.trigger}); },
         [&](const Record& record) {
             if (m_world->alive(record.entity)) m_world->remove<Collider>(record.entity);
         });
    sync(m_animations, [](const AnimationAsset& a, Record& now) {
             now.asset = a.skeleton.get();
             now.second = a.clip.get();
             now.version = a.skeleton.version() * 65536 + a.clip.version();
             return now.asset != nullptr && (now.second != nullptr || !a.clip);
         },
         [&](Entity entity, const AnimationAsset& a, Record&) {
             const AnimationPlayer* before = m_world->get<AnimationPlayer>(entity);
             m_world->add(entity, AnimationPlayer{a.skeleton.get(), a.clip.get(), before ? before->time : 0.0f, a.speed, a.playing});
         },
         [&](const Record& record) {
             if (m_world->alive(record.entity)) m_world->remove<AnimationPlayer>(record.entity);
         });
    const auto retireTerrain = [&](Record& record) {
        if (!record.terrain) return;
        Retired& r = m_retired.emplace();
        r.terrain = move(record.terrain);
        r.fixedSteps = fixedSteps;
    };
    sync(m_terrains, [](const TerrainAsset& t, Record& now) {
             now.asset = t.terrain.get();
             now.version = t.terrain.version();
             return now.asset != nullptr;
         },
         [&](Entity entity, const TerrainAsset& t, Record& record) {
             retireTerrain(record);
             record.terrain = makeUnique<terrain::TerrainData>(*t.terrain.get());
             terrain::TerrainData& data = *record.terrain;
             const Vec3 origin = data.field.origin();
             TerrainSurface surface;
             surface.field = &data.field;
             surface.lowest = data.lowest;
             surface.highest = data.highest;
             if (!data.splat.data().empty()) {
                 surface.splat = &data.splat;
                 for (u32 l = 0; l < 4 && l < data.layers.size(); ++l) surface.look.layers[l] = {data.layers[l].color, data.layers[l].roughness};
             }
             surface.look.lodDistance = t.lodDistance;
             surface.look.castShadows = t.castShadows;
             surface.collides = t.collides;
             surface.material = t.material;
             surface.filter = t.filter;
             // It stands where the entity does, but cannot turn.
             data.field.setOrigin(origin + currentWorldTransform(*m_world, entity).translation);
             data.field.clearDirty();
             m_world->add(entity, move(surface));
         },
         [&](Record& record) {
             retireTerrain(record);
             if (m_world->alive(record.entity)) m_world->remove<TerrainSurface>(record.entity);
         });
}

// --- Loaders ----------------------------------------------------------------------------------------------------------

namespace {

AssetSync& syncOf(void* user) { return *static_cast<AssetSync*>(user); }

template <typename T, bool (*Read)(Span<const u8>, FileLoader, T&, String*)>
bool loadWith(T& asset, LoadContext& context) {
    String error;
    if (Read(context.data(), LoadFiles{context}, asset, &error)) return true;
    return context.waiting() ? false : context.fail("%s", error.cStr());
}

template <typename Image, bool PixelArt>
void registerSprite(AssetManager& assets, AssetSync& sync) {
    AssetLoader<Image> loader;
    loader.load = [](Image& sprite, LoadContext& context) {
        String error;
        if (isTextureFile(context.data())) {
            Texture texture;
            if (!decodeTexture(context.data(), texture, &error) || !textureImage(texture, 0, 0, sprite.image)) return context.fail("%s", error.empty() ? "no picture" : error.cStr());
        } else if (!decodeImage(context.data(), sprite.image, &error)) {
            return context.fail("%s", error.cStr());
        }
        convertImage(sprite.image, 4);
        sprite.width = sprite.image.width;
        sprite.height = sprite.image.height;
        return true;
    };
    loader.finish = [](Image& sprite, void* user) {
        const asset::Image image = move(sprite.image);
        sprite.image = asset::Image{};
        render::SpriteBatch* const sprites = syncOf(user).sprites();
        if (!sprites) return true;
        sprite.id = sprites->addTexture(image, PixelArt);
        return sprite.id != render::kInvalidSpriteTexture;
    };
    loader.unload = [](Image& sprite, void* user) {
        if (syncOf(user).sprites() && sprite.id != render::kInvalidSpriteTexture) syncOf(user).sprites()->removeTexture(sprite.id);
    };
    loader.memoryUse = [](const Image& sprite) -> u64 { return static_cast<u64>(sprite.width) * sprite.height * 4; };
    loader.user = &sync;
    assets.registerLoader<Image>(loader);
}

bool loadShader(ShaderAsset& shader, LoadContext& context) {
    String error;
    if (isAssetText(context.data())) {
#if NT_BUILD_SHIPPING
        return context.fail("shaders must be cooked for this build");
#else
        JsonDocument text;
        if (!parseAssetText(context.data(), text, &error)) return context.fail("%s", error.cStr());
        shader.isMaterial = text.root()["material"].asBool();
        rhi::ShaderCompilerSettings settings;
        settings.folder = context.folderOnDisk();
        settings.targets = rhi::ShaderTargets::SpirV;
        if (!rhi::compileShaders(context.data(), settings, shader.shaders, &error)) return context.fail("%s", error.cStr());
        return true;
#endif
    }
    if (!rhi::loadShaders(context.data(), shader.shaders, &error)) return context.fail("%s", error.cStr());
    shader.isMaterial = shader.shaders.find("meshVertex") && shader.shaders.find("forwardFragment");
    return true;
}

bool finishShader(ShaderAsset& shader, void* user) {
    render::Renderer* const renderer = syncOf(user).renderer();
    if (!renderer || !shader.isMaterial) return true;
    const rhi::ShaderLibrary& s = shader.shaders;
    render::MaterialShaderCode code;
    code.vertex = s.code("meshVertex");
    code.shadowVertex = s.code("shadowVertex");
    code.task = s.code("meshletTask");
    code.mesh = s.code("meshletMesh");
    render::MaterialShaderCode::Fragments* const fragments[] = {&code.arrays, &code.bindless};
    for (u32 i = 0; i < 2; ++i) {
        const String prefix(i ? "Bindless." : "");
        const auto of = [&](const char* name) { return s.code((prefix + name).view()); };
        *fragments[i] = {of("depthFragment"), of("depthNormalFragment"), of("forwardFragment"), of("gbufferFragment"), of("tiledGbufferFragment"), of("markFragment")};
    }
    shader.material = renderer->addMaterialShader(code, "Material shader asset");
    return shader.material != render::kStandardShader;
}

// --- Materials ---

bool loadMaterial(RenderMaterial& material, LoadContext& context) {
    JsonDocument document;
    String error;
    if (!parseAssetText(context.data(), document, &error)) return context.fail("%s", error.cStr());
    render::MaterialDesc& d = material.desc;
    for (const JsonMember& member : document.root().members()) {
        const JsonValue& v = member.value;
        const StringView path = v.asString();
        const auto number = [&](f32& to) { return v.isNumber() && ((to = static_cast<f32>(v.asNumber())), true); };
        const auto flag = [&](bool& to) { return v.isBool() && ((to = v.asBool()), true); };
        const auto color = [&](LinearColor& to) {
            f32* const parts[] = {&to.r, &to.g, &to.b, &to.a};
            if (!v.isArray() || v.size() < 3 || v.size() > 4) return false;
            for (u32 i = 0; i < v.size(); ++i) *parts[i] = static_cast<f32>(v[i].asNumber());
            return true;
        };
        const auto custom = [&](u32 slot, const JsonValue& entry) {
            const bool data = entry["data"].asBool();
            const StringView file = entry.isString() ? entry.asString() : entry["texture"].asString();
            if (slot >= 2 || file.empty()) return false;
            if (data) material.customData[slot] = context.require<DataTexture>(context.besides(file).view());
            else material.customColors[slot] = context.require<ColorTexture>(context.besides(file).view());
            return true;
        };
        bool ok = true;
        const StringView key = member.key;
        if (key == "baseColor") ok = color(d.baseColor);
        else if (key == "emissive") ok = color(d.emissive);
        else if (key == "emissiveIntensity") ok = number(d.emissiveIntensity);
        else if (key == "metallic") ok = number(d.metallic);
        else if (key == "roughness") ok = number(d.roughness);
        else if (key == "normalScale") ok = number(d.normalScale);
        else if (key == "occlusionStrength") ok = number(d.occlusionStrength);
        else if (key == "alphaCutoff") ok = number(d.alphaCutoff);
        else if (key == "uvScale") ok = number(d.uvScale);
        else if (key == "displacement") ok = number(d.displacement);
        else if (key == "alphaTest") ok = flag(d.alphaTest);
        else if (key == "transparent") ok = flag(d.transparent);
        else if (key == "unlit") ok = flag(d.unlit);
        else if (key == "doubleSided") ok = flag(d.doubleSided);
        else if (key == "baseColorTexture") ok = !path.empty(), material.baseColor = context.require<ColorTexture>(context.besides(path).view());
        else if (key == "emissiveTexture") ok = !path.empty(), material.emissive = context.require<ColorTexture>(context.besides(path).view());
        else if (key == "normalTexture") ok = !path.empty(), material.normal = context.require<DataTexture>(context.besides(path).view());
        else if (key == "metalRoughTexture") ok = !path.empty(), material.metalRough = context.require<DataTexture>(context.besides(path).view());
        else if (key == "shader") ok = !path.empty(), material.shader = context.require<ShaderAsset>(context.besides(path).view());
        else if (key == "custom") {
            ok = v.isArray() && v.size() <= 2;
            for (u32 i = 0; ok && i < v.size(); ++i) {
                ok = v[i].isArray() && v[i].size() <= 4;
                for (u32 k = 0; ok && k < v[i].size(); ++k) d.custom[i][k] = static_cast<f32>(v[i][k].asNumber());
            }
        } else if (key == "customTextures") {
            ok = v.isArray();
            for (u32 i = 0; ok && i < v.size(); ++i) ok = v[i].isNull() || custom(i, v[i]);
        } else if (!key.startsWith("_") && key != "version") {
            NT_LOG_WARNING("Runtime", "'%s': materials have no '%.*s'", String(context.path()).cStr(), static_cast<int>(key.size()), key.data());
        }
        if (!ok) return context.fail("\"%.*s\" has a value of the wrong kind", static_cast<int>(key.size()), key.data());
    }
    return true;
}

bool finishMaterial(RenderMaterial& material, void* user) {
    render::Scene* const scene = syncOf(user).scene();
    if (!scene) return true;
    // What could not be loaded is left out, and in the log.
    const auto id = [](const auto& texture) { return texture.get() ? texture.get()->id : render::kNoTexture; };
    render::MaterialDesc& d = material.desc;
    d.baseColorTexture = id(material.baseColor);
    d.emissiveTexture = id(material.emissive);
    d.normalTexture = id(material.normal);
    d.metalRoughTexture = id(material.metalRough);
    for (u32 i = 0; i < 2; ++i) d.customTextures[i] = material.customData[i] ? id(material.customData[i]) : id(material.customColors[i]);
    if (material.shader.get()) d.shader = material.shader.get()->material;
    material.id = scene->addMaterial(d);
    return material.id != render::kInvalidId;
}

} // namespace

void registerLoaders(AssetManager& assets, AssetSync& sync) {
    registerSprite<SpriteImage, false>(assets, sync);
    registerSprite<PixelImage, true>(assets, sync);

    AssetLoader<ShaderAsset> shader;
    shader.load = &loadShader;
    shader.finish = &finishShader;
    shader.memoryUse = [](const ShaderAsset& s) { return s.shaders.sizeInBytes(); };
    shader.user = &sync;
    assets.registerLoader<ShaderAsset>(shader);

    AssetLoader<RenderMaterial> material;
    material.load = &loadMaterial;
    material.finish = &finishMaterial;
    material.unload = [](RenderMaterial& m, void* user) { syncOf(user).retireMaterial(m.id); };
    material.user = &sync;
    assets.registerLoader<RenderMaterial>(material);

    AssetLoader<physics::ShapeData> shape;
    shape.load = &loadWith<physics::ShapeData, &physics::loadShape>;
    shape.unload = [](physics::ShapeData& s, void* user) { syncOf(user).retire(move(s)); };
    shape.memoryUse = [](const physics::ShapeData& s) { return s.sizeInBytes(); };
    shape.user = &sync;
    assets.registerLoader<physics::ShapeData>(shape);

    AssetLoader<animation::Skeleton> skeleton;
    skeleton.load = &loadWith<animation::Skeleton, &animation::loadSkeleton>;
    assets.registerLoader<animation::Skeleton>(skeleton);
    AssetLoader<animation::CompressedClip> clip;
    clip.load = &loadWith<animation::CompressedClip, &animation::loadClip>;
    clip.memoryUse = [](const animation::CompressedClip& c) -> u64 { return c.sizeInBytes(); };
    assets.registerLoader<animation::CompressedClip>(clip);

    AssetLoader<terrain::TerrainData> land;
    land.load = &loadWith<terrain::TerrainData, &terrain::loadTerrain>;
    land.memoryUse = [](const terrain::TerrainData& t) -> u64 { return static_cast<u64>(t.field.columns()) * t.field.rows() * 4 + t.splat.data().size(); };
    assets.registerLoader<terrain::TerrainData>(land);

    AssetLoader<navigation::NavMesh> paths;
    paths.load = &loadWith<navigation::NavMesh, &navigation::loadNavMesh>;
    paths.memoryUse = [](const navigation::NavMesh& m) { return m.sizeInBytes(); };
    assets.registerLoader<navigation::NavMesh>(paths);

    AssetLoader<ui::Font> font;
    font.load = &loadWith<ui::Font, &ui::loadFont>;
    assets.registerLoader<ui::Font>(font);
}

} // namespace nt::runtime
