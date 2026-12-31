#include "ModelSync.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/ModelFile.h>

#include "LoadHelpers.h"

namespace nt::runtime {

using namespace asset;
using ecs::QueryDesc;

ModelSync::ModelSync(ecs::World& world, render::Scene* scene) : m_world(&world), m_scene(scene) {
    m_assets = world.query(QueryDesc().read<ModelAsset>());
    m_instances = world.query(QueryDesc().read<ModelInstance>());
}

void ModelSync::stop() { // the queries belong to the world
    m_assets = ecs::Query();
    m_instances = ecs::Query();
    m_records.clear();
    m_world = nullptr;
}

Entity ModelSync::rootOf(Entity entity) const {
    const Record* record = m_records.find(entity);
    return record ? record->root : Entity::null();
}

void ModelSync::removeRoot(Record& record) {
    if (!record.root.isNull() && m_world->alive(record.root)) m_world->destroyRecursive(record.root);
    record.root = Entity::null();
    record.model = nullptr;
}

void ModelSync::forget(const Model& model) {
    if (forgotten) forgotten(model);
    if (!m_world) return;
    Array<Entity> roots;
    m_instances.each<const ModelInstance>([&](Entity entity, const ModelInstance& instance) {
        if (instance.model == &model) roots.push(entity);
    });
    for (const Entity root : roots) {
        if (m_world->alive(root)) m_world->destroyRecursive(root);
    }
    for (Record& record : m_records.records()) {
        if (record.model == &model) removeRoot(record);
    }
}

// Puts the materials of the component in the place of the model's own, or those back.
void ModelSync::applyMaterials(Record& record, const ModelAsset& asset, bool spawned) {
    Array<render::MaterialId> wanted;
    const auto idOf = [](const AssetHandle<RenderMaterial>& handle) { return handle.get() ? handle.get()->id : render::kInvalidId; };
    for (const AssetHandle<RenderMaterial>& handle : asset.materials) wanted.push(idOf(handle));
    for (u32 i = 0; i < record.model->materialCount(); ++i) {
        const AssetHandle<RenderMaterial> file = record.model->materialFile(i);
        if (!file || (i < wanted.size() && wanted[i] != render::kInvalidId)) continue;
        while (wanted.size() <= i) wanted.push(render::kInvalidId);
        wanted[i] = idOf(file);
    }
    for (u32 i = 0; i < asset.looks.size(); ++i) {
        if (asset.looks[i] == render::kInvalidId) continue;
        while (wanted.size() <= i) wanted.push(render::kInvalidId);
        wanted[i] = asset.looks[i];
    }
    bool same = !spawned && wanted.size() == record.materials.size();
    for (u32 i = 0; same && i < wanted.size(); ++i) same = wanted[i] == record.materials[i];
    if (same || (spawned && wanted.empty())) return;
    const ModelInstance* const instance = m_world->get<ModelInstance>(record.root);
    if (!instance) return;
    const auto apply = [&](Array<render::MaterialId>& materials) {
        for (u32 i = 0; i < materials.size() && i < record.model->materialCount(); ++i) {
            materials[i] = i < wanted.size() && wanted[i] != render::kInvalidId ? wanted[i] : record.model->material(i);
        }
    };
    const Array<Entity> nodes = instance->nodes;
    for (const Entity node : nodes) {
        if (!m_world->alive(node)) continue;
        if (m_world->has<MeshRenderer>(node)) apply(m_world->getMut<MeshRenderer>(node)->materials);
        if (m_world->has<SkinnedMeshRenderer>(node)) apply(m_world->getMut<SkinnedMeshRenderer>(node)->materials);
    }
    record.materials = move(wanted);
}

void ModelSync::update() {
    Array<Entity> entities; // spawning changes the world
    m_assets.each<const ModelAsset>([&](Entity entity, const ModelAsset&) { entities.push(entity); });
    for (const Entity entity : entities) {
        const ModelAsset asset = *m_world->get<ModelAsset>(entity); // (a copy: spawning moves components)
        Record& record = m_records.at(entity);
        const Model* const model = asset.model.get();
        const bool there = !record.root.isNull() && m_world->alive(record.root);
        const bool spawns = model && (record.model != model || !there);
        if (record.model != model || !there) removeRoot(record);
        if (!model) continue;
        if (spawns) {
            record.model = model;
            record.root = model->spawn(*m_world);
            ecs::setParent(*m_world, record.root, entity);
            if (!asset.castShadows || asset.yields) {
                const Array<Entity> nodes = m_world->get<ModelInstance>(record.root)->nodes;
                for (const Entity node : nodes) {
                    if (m_world->has<MeshRenderer>(node)) m_world->getMut<MeshRenderer>(node)->castShadows = asset.castShadows, m_world->getMut<MeshRenderer>(node)->yields = asset.yields;
                    if (m_world->has<SkinnedMeshRenderer>(node)) m_world->getMut<SkinnedMeshRenderer>(node)->castShadows = asset.castShadows;
                }
            }
        }
        applyMaterials(record, asset, spawns);
        if (!spawns && record.animation == asset.animation && record.loops == asset.loops && record.speed == asset.speed) continue;
        record.animation = asset.animation;
        record.loops = asset.loops;
        record.speed = asset.speed;
        const u32 animation = asset.animation.isEmpty() ? Model::kNoAnimation : model->findAnimation(asset.animation.view());
        if (animation == Model::kNoAnimation && !asset.animation.isEmpty()) {
            NT_LOG_WARNING("Runtime", "Model '%s' has no animation '%s'", String(asset.model.path()).cStr(), asset.animation.cStr());
        }
        if (animation != Model::kNoAnimation || !spawns) model->play(*m_world, record.root, animation, asset.loops, asset.speed);
    }
    m_records.sweep<ModelAsset>(*m_world, m_assets, [&](Record& record) { removeRoot(record); });
}

// --- Loaders ----------------------------------------------------------------------------------------------------

struct ModelLoader {
    static bool load(Model& model, LoadContext& context) {
        const bool drawn = static_cast<const ModelSync*>(context.user())->scene() != nullptr;
        model.m_import = makeUnique<Model::Import>();
        geometry::ModelData& data = model.m_import->data;
        const LoadFiles file{context};
        String error;
        const bool read = geometry::readModel(context.path(), context.data(), file, data, &error);
        if (context.waiting()) return false;
        if (!read) return context.fail("%s", error.cStr());
        if (!drawn) return true;
        model.m_materialFiles.clear();
        for (const geometry::MaterialInfo& material : data.materials) {
            AssetHandle<RenderMaterial>& handle = model.m_materialFiles.emplace();
            if (!material.file.empty()) handle = context.require<RenderMaterial>(material.file.view());
        }
        // Ask for all textures before decoding any.
        for (const geometry::TextureInfo& texture : data.textures) {
            Span<const u8> unused;
            if (texture.data.empty() && !texture.uri.empty()) (void)context.file(texture.uri.view(), unused);
        }
        if (context.waiting()) return false;
        prepareModel(data, file, {}, model.m_import->prepared);
        model.m_import->prepared.name = String(context.path());
        for (u32 i = 0; i < data.textures.size(); ++i) {
            if (!data.textures[i].uri.empty()) model.m_import->prepared.textures[i].levelPath = context.besides(data.textures[i].uri.view());
        }
        return true;
    }
    static bool finish(Model& model, void* user) {
        const UniquePtr<Model::Import> import = move(model.m_import);
        return model.create(import->data, static_cast<ModelSync*>(user)->scene(), import->prepared);
    }
    static void unload(Model& model, void* user) { static_cast<ModelSync*>(user)->forget(model); }
};

namespace {

bool loadTexture(TextureAsset& texture, bool srgb, LoadContext& context) {
    String error;
    if (isTextureFile(context.data())) {
        if (!decodeTexture(context.data(), texture.texture, &error)) return context.fail("%s", error.cStr());
        texture.texture.srgb = srgb; // the use decides: old files do not say
        texture.texture.levelPath = String(context.path());
        texture.width = texture.texture.width;
        texture.height = texture.texture.height;
        return true;
    }
    if (!decodeImage(context.data(), texture.image, &error)) return context.fail("%s", error.cStr());
    convertImage(texture.image, 4);
    texture.width = texture.image.width;
    texture.height = texture.image.height;
    return true;
}

bool finishTexture(TextureAsset& texture, bool srgb, void* user) {
    const Image image = move(texture.image);
    const Texture ready = move(texture.texture);
    texture.image = Image{};
    texture.texture = Texture{};
    render::Scene* const scene = static_cast<ModelSync*>(user)->scene();
    if (!scene) return true;
    texture.id = ready.width > 0 ? scene->addTexture(ready) : scene->addTexture(image, srgb);
    return texture.id != render::kNoTexture;
}

void unloadTexture(TextureAsset& texture, void* user) {
    render::Scene* const scene = static_cast<ModelSync*>(user)->scene();
    if (scene && texture.id != render::kNoTexture) scene->removeTexture(texture.id);
}

template <typename Texture, bool Srgb>
void registerTexture(AssetManager& assets, ModelSync& models) {
    AssetLoader<Texture> loader;
    loader.load = [](Texture& texture, LoadContext& context) { return loadTexture(texture, Srgb, context); };
    loader.finish = [](Texture& texture, void* user) { return finishTexture(texture, Srgb, user); };
    loader.unload = [](Texture& texture, void* user) { unloadTexture(texture, user); };
    loader.memoryUse = [](const Texture& texture) -> u64 { return static_cast<u64>(texture.width) * texture.height * 16 / 3; }; // with mips
    loader.user = &models;
    assets.registerLoader<Texture>(loader);
}

} // namespace

void registerLoaders(AssetManager& assets, ModelSync& models) {
    AssetLoader<Model> model;
    model.load = &ModelLoader::load;
    model.finish = &ModelLoader::finish;
    model.unload = &ModelLoader::unload;
    model.user = &models;
    assets.registerLoader<Model>(model);
    registerTexture<ColorTexture, true>(assets, models);
    registerTexture<DataTexture, false>(assets, models);
}

} // namespace nt::runtime
