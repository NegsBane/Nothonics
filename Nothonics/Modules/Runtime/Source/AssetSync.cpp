#include "AssetSync.h"

#include <Nothonics/Animation/AnimationFile.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Navigation/NavMeshFile.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Runtime/MaterialFile.h>
#include <Nothonics/UI/FontFile.h>

#include "LoadHelpers.h"

namespace nt::runtime {

using namespace asset;
using ecs::QueryDesc;

AssetSync::AssetSync(ecs::World& world, render::Renderer* renderer, render::Scene* scene, render::SpriteBatch* sprites, render::ParticleEffects* effects, ui::UiRenderer* ui, rhi::Device* device)
    : m_world(&world), m_renderer(renderer), m_scene(scene), m_sprites(sprites), m_effectSystem(effects), m_ui(ui), m_device(device) {
    m_primitives.query = world.query(QueryDesc().read<Primitive>());
    m_spriteAssets.query = world.query(QueryDesc().read<SpriteAsset>());
    m_colliders.query = world.query(QueryDesc().read<ColliderAsset>());
    m_animations.query = world.query(QueryDesc().read<AnimationAsset>());
    m_terrains.query = world.query(QueryDesc().read<TerrainAsset>());
    m_effects.query = world.query(QueryDesc().read<EffectAsset>());
    m_navMeshes.query = world.query(QueryDesc().read<NavMeshAsset>());
    m_layouts.query = world.query(QueryDesc().read<UiLayoutAsset>());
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
    m_effects = {};
    m_navMeshes = {};
    m_layouts = {};
    for (Retired& r : m_retired) r.terrain.reset(); // it holds assets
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

void AssetSync::retireShader(render::MaterialShaderId id) {
    if (m_renderer && m_scene && id != render::kStandardShader) m_retiredShaders.push(id);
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

geometry::Mesh primitiveMesh(PrimitiveShape shape, Vec3 size) {
    geometry::Mesh mesh;
    Vec3 stretch{1, 1, 1};
    switch (shape) {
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
    return mesh;
}

render::MeshId AssetSync::meshOf(const Primitive& primitive) {
    for (const SharedMesh& known : m_meshes) {
        if (known.shape == primitive.shape && known.size.x == primitive.size.x && known.size.y == primitive.size.y && known.size.z == primitive.size.z) return known.mesh;
    }
    m_meshes.push({primitive.shape, primitive.size, m_scene->addMesh(primitiveMesh(primitive.shape, primitive.size), "Primitive")});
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
    m_retiredShaders.removeIf([&](render::MaterialShaderId id) {
        if (m_scene->usesShader(id)) return false;
        m_renderer->removeMaterialShader(id);
        return true;
    });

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
    sync(m_effects, [](const EffectAsset& e, Record& now) {
             now.asset = e.effect.get();
             now.version = e.effect.version();
             return now.asset != nullptr;
         },
         [&](Entity entity, const EffectAsset& e, Record&) {
             const EffectPlayer* before = m_world->get<EffectPlayer>(entity);
             m_world->add(entity, EffectPlayer{&e.effect.get()->desc, e.playing, before ? before->id : render::kInvalidEffect});
         },
         [&](const Record& record) {
             if (m_world->alive(record.entity)) m_world->remove<EffectPlayer>(record.entity);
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
             record.terrain = makeUnique<GroundAsset>(*t.terrain.get());
             terrain::TerrainData& data = record.terrain->land;
             const Vec3 origin = data.field.origin();
             TerrainSurface surface;
             surface.field = &data.field;
             surface.lowest = data.lowest;
             surface.highest = data.highest;
             if (!data.splat.data().empty()) {
                 surface.splat = &data.splat;
                 groundLayers(*record.terrain, surface.look.layers);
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
             if (!data.plants.empty() || !data.paths.empty()) m_world->add(entity, TerrainDetails{record.terrain.get(), t.collides, t.material, t.filter});
             else m_world->remove<TerrainDetails>(entity);
         },
         [&](Record& record) {
             retireTerrain(record);
             if (!m_world->alive(record.entity)) return;
             m_world->remove<TerrainSurface>(record.entity);
             m_world->remove<TerrainDetails>(record.entity);
         });
    sync(m_navMeshes, [](const NavMeshAsset& n, Record& now) {
             now.asset = n.mesh.get();
             now.version = n.mesh.version();
             return now.asset != nullptr;
         },
         [&](Entity entity, const NavMeshAsset& n, Record&) { m_world->add(entity, NavSurface{n.mesh.get()}); },
         [&](const Record& record) {
             if (m_world->alive(record.entity)) m_world->remove<NavSurface>(record.entity);
         });
    sync(m_layouts, [](const UiLayoutAsset& l, Record& now) {
             now.asset = l.layout.get();
             now.version = l.layout.version();
             return now.asset != nullptr;
         },
         [&](Entity entity, const UiLayoutAsset& l, Record& record) {
             const UiLayout& layout = *l.layout.get();
             // Changes of the component alone leave what the game has made of the view.
             if (!record.view) record.view = makeUnique<ui::View>();
             if (record.shownAsset != record.asset || record.shownVersion != record.version) {
                 record.shownAsset = record.asset;
                 record.shownVersion = record.version;
                 for (const UiLayout::Picture& p : layout.pictures) {
                     const UiImage* image = p.pixels ? static_cast<const UiImage*>(p.pixels.get()) : p.image.get();
                     if (image) record.view->nameImage(p.name.view(), image->id, {static_cast<f32>(image->width), static_cast<f32>(image->height)});
                 }
                 String error;
                 if (!record.view->load(layout.text.view(), &error)) NT_LOG_ERROR("Runtime", "'%s': %s", String(l.layout.path()).cStr(), error.cStr());
             }
             if (UiPanel* panel = m_world->getMut<UiPanel>(entity)) panel->view = record.view.get();
             else m_world->add(entity, UiScreen{record.view.get(), l.order, l.scale, l.visible, l.takesInput});
         },
         [&](const Record& record) {
             if (!m_world->alive(record.entity)) return;
             if (UiPanel* panel = m_world->getMut<UiPanel>(record.entity); panel && panel->view == record.view.get()) panel->view = nullptr;
             if (const UiScreen* screen = m_world->get<UiScreen>(record.entity); screen && screen->view == record.view.get()) m_world->remove<UiScreen>(record.entity);
         });
}

ui::View* AssetSync::layoutOf(Entity entity) {
    Record* record = m_layouts.records.find(entity);
    return record ? record->view.get() : nullptr;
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

// Pixels as RGBA, from an image or a texture file.
template <typename Picture>
bool loadPicture(Picture& picture, LoadContext& context) {
    String error;
    if (isTextureFile(context.data())) {
        Texture texture;
        if (!decodeTexture(context.data(), texture, &error) || !textureImage(texture, 0, 0, picture.image)) return context.fail("%s", error.empty() ? "no picture" : error.cStr());
    } else if (!decodeImage(context.data(), picture.image, &error)) {
        return context.fail("%s", error.cStr());
    }
    convertImage(picture.image, 4);
    picture.width = picture.image.width;
    picture.height = picture.image.height;
    return true;
}

template <typename Image, bool PixelArt>
void registerSprite(AssetManager& assets, AssetSync& sync) {
    AssetLoader<Image> loader;
    loader.load = [](Image& sprite, LoadContext& context) { return loadPicture(sprite, context); };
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

template <typename Image, bool PixelArt>
void registerUiImage(AssetManager& assets, AssetSync& sync) {
    AssetLoader<Image> loader;
    loader.load = [](Image& picture, LoadContext& context) { return loadPicture(picture, context); };
    loader.finish = [](Image& picture, void* user) {
        const asset::Image image = move(picture.image);
        picture.image = asset::Image{};
        const AssetSync& s = syncOf(user);
        if (!s.ui()) return true;
        rhi::TextureDesc desc;
        desc.format = rhi::Format::RGBA8Srgb;
        desc.width = image.width;
        desc.height = image.height;
        desc.usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::CopyDest;
        desc.debugName = "UI image";
        picture.texture = rhi::createTexture(s.device(), desc);
        if (!picture.texture) return false;
        rhi::uploadTexture(s.device(), picture.texture, 0, 0, 1, image.pixels.data());
        picture.id = s.ui()->addImage(rhi::textureView(picture.texture), PixelArt);
        return true;
    };
    loader.unload = [](Image& picture, void* user) {
        const AssetSync& s = syncOf(user);
        if (!picture.texture) return;
        if (picture.id != 0) s.ui()->removeImage(picture.id);
        rhi::destroyTexture(s.device(), picture.texture);
    };
    loader.memoryUse = [](const Image& picture) -> u64 { return static_cast<u64>(picture.width) * picture.height * 4; };
    loader.user = &sync;
    assets.registerLoader<Image>(loader);
}

bool loadLayout(UiLayout& layout, LoadContext& context) {
    JsonDocument document;
    String error;
    if (!parseAssetText(context.data(), document, &error)) return context.fail("%s", error.cStr());
    layout.text = String(StringView(reinterpret_cast<const char*>(context.data().data()), context.data().size()));
    // What is wrong with it should be known before it is shown.
    ui::View trial;
    for (const JsonMember& member : document.root()["images"].members()) {
        UiLayout::Picture& picture = layout.pictures.emplace();
        picture.name = String(member.key);
        const bool pixels = member.value["pixelArt"].asBool();
        const StringView file = member.value.isString() ? member.value.asString() : member.value["image"].asString();
        if (file.empty()) return context.fail("the image \"%s\" needs the path of a file", picture.name.cStr());
        if (pixels) picture.pixels = context.require<UiPixelImage>(context.besides(file).view());
        else picture.image = context.require<UiImage>(context.besides(file).view());
        trial.nameImage(member.key, 1, {1, 1});
    }
    if (!trial.load(layout.text.view(), &error)) return context.fail("%s", error.cStr());
    return true;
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
    MaterialFile file;
    String error;
    if (!readMaterialFile(context.data(), file, &error)) return context.fail("%s", error.cStr());
    for (const MaterialFile::Other& other : file.others) {
        if (!other.key.view().startsWith("_")) NT_LOG_WARNING("Runtime", "'%s': materials have no '%s'", String(context.path()).cStr(), other.key.cStr());
    }
    const auto take = [&]<typename T>(AssetHandle<T>& handle, const String& path) {
        if (!path.empty()) handle = context.require<T>(context.besides(path.view()).view());
    };
    material.desc = file.desc;
    take(material.baseColor, file.baseColor);
    take(material.emissive, file.emissive);
    take(material.normal, file.normal);
    take(material.metalRough, file.metalRough);
    take(material.tufts, file.tufts);
    take(material.shader, file.shader);
    for (u32 i = 0; i < 2; ++i) {
        if (file.custom[i].data) take(material.customData[i], file.custom[i].texture);
        else take(material.customColors[i], file.custom[i].texture);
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
    d.tuftTexture = id(material.tufts);
    for (u32 i = 0; i < 2; ++i) d.customTextures[i] = material.customData[i] ? id(material.customData[i]) : id(material.customColors[i]);
    if (material.shader.get()) d.shader = material.shader.get()->material;
    material.id = scene->addMaterial(d);
    return material.id != render::kInvalidId;
}

bool loadEffect(EffectData& effect, LoadContext& context) {
    String error;
    if (!render::readEffectFile(context.data(), effect.file, &error)) return context.fail("%s", error.cStr());
    const bool drawn = syncOf(context.user()).scene() != nullptr;
    const auto take = [&]<typename T>(AssetHandle<T>& handle, const String& path) {
        if (drawn && !path.empty()) handle = context.require<T>(context.besides(path.view()).view());
    };
    for (const render::EffectFile::Emitter& e : effect.file.emitters) {
        EffectData::Emitter& own = effect.emitters.emplace();
        take(own.texture, e.texture);
        take(own.mesh, e.mesh);
        take(own.material, e.material);
    }
    return true;
}

bool loadGround(GroundAsset& ground, LoadContext& context) {
    if (!loadWith<terrain::TerrainData, &terrain::loadTerrain>(ground.land, context)) return false;
    const bool drawn = syncOf(context.user()).scene() != nullptr;
    for (const terrain::MaterialLayer& layer : ground.land.layers) {
        GroundAsset::Layer& l = ground.layers.emplace();
        if (drawn && !layer.colorTexture.empty()) l.color = context.require<ColorTexture>(context.besides(layer.colorTexture.view()).view());
        if (drawn && !layer.normalTexture.empty()) l.normal = context.require<DataTexture>(context.besides(layer.normalTexture.view()).view());
    }
    for (const terrain::TerrainPlant& plant : ground.land.plants) {
        GroundAsset::Plant& p = ground.plants.emplace();
        if (drawn && !plant.model.empty()) p.model = context.require<Model>(context.besides(plant.model.view()).view());
        if (!plant.collider.empty()) p.collider = context.require<physics::ShapeData>(context.besides(plant.collider.view()).view());
    }
    for (const terrain::TerrainPath& path : ground.land.paths) {
        AssetHandle<RenderMaterial>& material = ground.paths.emplace();
        if (drawn && !path.material.empty()) material = context.require<RenderMaterial>(context.besides(path.material.view()).view());
    }
    return true;
}

} // namespace

void completeEffect(EffectData& effect) {
    effect.desc.loops = effect.file.loops;
    effect.desc.emitters.clear();
    for (u32 i = 0; i < effect.file.emitters.size(); ++i) {
        render::EffectEmitter& e = effect.desc.emitters.push(effect.file.emitters[i].values);
        if (i >= effect.emitters.size()) continue;
        const EffectData::Emitter& own = effect.emitters[i];
        if (const EffectImage* picture = own.texture.get()) e.texture = picture->id;
        const Model* const model = own.mesh.get();
        if (model) {
            model->forEachRigidPart([&](render::MeshId mesh, Span<const render::MaterialId> materials, const Mat4&) {
                if (e.mesh != render::kInvalidMesh) return;
                e.mesh = mesh;
                if (!materials.empty()) e.material = materials[0];
            });
        }
        if (const RenderMaterial* material = own.material.get(); material && material->id != render::kInvalidId) e.material = material->id;
    }
}

void groundLayers(const GroundAsset& ground, render::TerrainMaterial (&layers)[render::kTerrainLayers]) {
    for (u32 l = 0; l < render::kTerrainLayers && l < ground.land.layers.size(); ++l) {
        const terrain::MaterialLayer& from = ground.land.layers[l];
        render::TerrainMaterial& to = layers[l];
        to = {from.color, from.roughness};
        to.tiling = from.tiling;
        if (l >= ground.layers.size()) continue;
        if (const ColorTexture* color = ground.layers[l].color.get()) to.colorTexture = color->id;
        if (const DataTexture* normal = ground.layers[l].normal.get()) to.normalTexture = normal->id;
    }
}

void registerLoaders(AssetManager& assets, AssetSync& sync) {
    registerSprite<SpriteImage, false>(assets, sync);
    registerSprite<PixelImage, true>(assets, sync);
    registerUiImage<UiImage, false>(assets, sync);
    registerUiImage<UiPixelImage, true>(assets, sync);

    AssetLoader<EffectImage> effectImage;
    effectImage.load = [](EffectImage& picture, LoadContext& context) {
        SpriteImage read;
        if (!loadPicture(read, context)) return false;
        picture.image = move(read.image);
        return true;
    };
    effectImage.finish = [](EffectImage& picture, void* user) {
        if (render::ParticleEffects* const effects = syncOf(user).effects()) picture.id = effects->addTexture(picture.image);
        picture.image = asset::Image{};
        return true;
    };
    effectImage.unload = [](EffectImage& picture, void* user) {
        if (render::ParticleEffects* const effects = syncOf(user).effects()) effects->removeTexture(picture.id);
    };
    effectImage.user = &sync;
    assets.registerLoader<EffectImage>(effectImage);

    AssetLoader<EffectData> effect;
    effect.load = &loadEffect;
    effect.finish = [](EffectData& e, void*) { return completeEffect(e), true; };
    effect.user = &sync;
    assets.registerLoader<EffectData>(effect);

    AssetLoader<UiLayout> layout;
    layout.load = &loadLayout;
    assets.registerLoader<UiLayout>(layout);

    AssetLoader<ShaderAsset> shader;
    shader.load = &loadShader;
    shader.finish = &finishShader;
    shader.unload = [](ShaderAsset& s, void* user) { syncOf(user).retireShader(s.material); };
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

    AssetLoader<GroundAsset> land;
    land.load = &loadGround;
    land.memoryUse = [](const GroundAsset& g) -> u64 {
        u64 bytes = static_cast<u64>(g.land.field.columns()) * g.land.field.rows() * 4 + g.land.splat.data().size() + g.land.bare.size();
        for (const terrain::TerrainPlant& plant : g.land.plants) bytes += plant.growth.size();
        return bytes;
    };
    land.user = &sync;
    assets.registerLoader<GroundAsset>(land);

    AssetLoader<navigation::NavMesh> paths;
    paths.load = &loadWith<navigation::NavMesh, &navigation::loadNavMesh>;
    paths.memoryUse = [](const navigation::NavMesh& m) { return m.sizeInBytes(); };
    assets.registerLoader<navigation::NavMesh>(paths);

    AssetLoader<ui::Font> font;
    font.load = &loadWith<ui::Font, &ui::loadFont>;
    assets.registerLoader<ui::Font>(font);
}

} // namespace nt::runtime
