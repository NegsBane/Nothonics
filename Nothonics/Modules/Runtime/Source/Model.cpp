#include <Nothonics/Runtime/Assets.h>
#include <Nothonics/Runtime/Model.h>

#include <Nothonics/Animation/Import.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Jobs/Jobs.h>

namespace nt::runtime {

using namespace geometry;

namespace {

constexpr const char* kLog = "Runtime";

Mat4 worldOf(const ModelData& data, u32 node) { return data.worldMatrix(static_cast<i32>(node)); }

} // namespace

void prepareModel(const ModelData& data, ResourceLoader load, const ModelSettings& settings, ModelPreparation& out) {
    const u32 textureCount = data.textures.size(), meshCount = data.meshes.size();
    out.images.clear();
    out.images.resize(textureCount);
    out.textures.clear();
    out.textures.resize(textureCount);
    out.lods.clear();
    out.lods.resize(meshCount);
    Array<Array<u8>> files;
    files.resize(textureCount);
    for (u32 i = 0; i < textureCount; ++i) {
        const TextureInfo& texture = data.textures[i];
        if (texture.data.empty() && !texture.uri.empty() && !load(texture.uri.view(), files[i])) files[i].clear();
    }
    jobs::parallelFor(textureCount + meshCount, 1, [&](u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) {
            if (i < textureCount) {
                asset::Image image;
                const Array<u8>& file = data.textures[i].data.empty() ? files[i] : data.textures[i].data;
                if (asset::isTextureFile(file.span())) {
                    asset::Texture texture;
                    if (asset::decodeTexture(file.span(), texture)) out.textures[i] = move(texture);
                    continue;
                }
                if (!asset::decodeImage(file.span(), image)) continue;
                asset::convertImage(image, 4);
                out.images[i] = move(image);
            } else {
                const geometry::Mesh& mesh = data.meshes[i - textureCount];
                if (!settings.levelsOfDetail) continue;
                if (!data.lods.empty()) out.lods[i - textureCount] = data.lods[i - textureCount]; // cooked
                else makeModelLods(mesh, out.lods[i - textureCount]);
            }
        }
    }, jobs::Priority::Low, "prepare model");
}

bool Model::addRig(const ModelData& data, i32 skin, i32 morphNode, Array<u32>* joints) {
    Rig* rig = newObject<Rig>(heapAllocator());
    m_rigs.push(rig);
    if (!animation::importSkeleton(data, skin, rig->skeleton, joints)) return false;
    for (u32 a = 0; a < data.animations.size(); ++a) {
        for (u32 once = 0; once < 2; ++once) {
            auto* clip = newObject<animation::KeyframeClip>(heapAllocator());
            (once ? rig->onceClips : rig->clips).push(clip);
            if (!animation::importClip(data, a, skin, rig->skeleton, *clip, morphNode)) return false;
            clip->loops = once == 0;
        }
    }
    return true;
}

asset::AssetHandle<RenderMaterial> Model::materialFile(u32 index) const {
    return index < m_materialFiles.size() ? m_materialFiles[index] : asset::AssetHandle<RenderMaterial>();
}

bool Model::create(const ModelData& data, render::Scene* scene, ResourceLoader load, const ModelSettings& settings) {
    ModelPreparation prepared;
    if (scene) prepareModel(data, load, settings, prepared);
    return create(data, scene, prepared, settings);
}

bool Model::create(const ModelData& data, render::Scene* scene, const ModelPreparation& prepared, const ModelSettings& settings) {
    NT_ASSERT(!scene || (prepared.images.size() == data.textures.size() && prepared.lods.size() == data.meshes.size()), "prepareModel comes first");
    destroy();
    m_scene = scene;
    const u32 nodeCount = data.nodes.size();

    // --- Materials ---
    if (scene) {
        // The same picture can be used as color and as data.
        Array<render::TextureId> colors, values;
        for (u32 i = 0; i < data.textures.size(); ++i) colors.push(render::kNoTexture), values.push(render::kNoTexture);
        Array<bool> failed;
        failed.resize(data.textures.size());
        for (bool& f : failed) f = false;
        const auto textureOf = [&](i32 index, bool srgb) {
            if (index < 0 || static_cast<u32>(index) >= data.textures.size()) return render::kNoTexture;
            const u32 i = static_cast<u32>(index);
            render::TextureId& id = (srgb ? colors : values)[i];
            if (id != render::kNoTexture || failed[i]) return id;
            const asset::Image& image = prepared.images[i];
            const bool ready = prepared.textures[i].width > 0;
            if (image.width == 0 && !ready) {
                failed[i] = true;
                NT_LOG_WARNING(kLog, "Model texture '%s' left out: not a readable image", data.textures[i].uri.empty() ? data.textures[i].name.cStr() : data.textures[i].uri.cStr());
                return id;
            }
            if (ready && prepared.textures[i].srgb != srgb) {
                asset::Texture other = prepared.textures[i]; // the same numbers, read the other way
                other.srgb = srgb;
                id = scene->addTexture(other, data.textures[i].name.cStr());
            } else {
                id = ready ? scene->addTexture(prepared.textures[i], data.textures[i].name.cStr()) : scene->addTexture(image, srgb, data.textures[i].name.cStr());
            }
            if (id != render::kNoTexture) m_textures.push(id);
            return id;
        };
        // Occlusion belongs in the red channel of the metal/roughness texture.
        const auto surfaceOf = [&](const MaterialInfo& info) {
            if (info.occlusionTexture < 0 || info.occlusionTexture == info.metallicRoughnessTexture) return textureOf(info.metallicRoughnessTexture, false);
            const auto imageOf = [&](i32 index, asset::Image& out) {
                if (index < 0 || static_cast<u32>(index) >= data.textures.size()) return false;
                out = prepared.images[static_cast<u32>(index)];
                return out.width > 0 || asset::textureImage(prepared.textures[static_cast<u32>(index)], 0, 0, out);
            };
            asset::Image occlusion, surface;
            if (!imageOf(info.occlusionTexture, occlusion)) return textureOf(info.metallicRoughnessTexture, false);
            const bool both = imageOf(info.metallicRoughnessTexture, surface);
            if (both && (surface.width != occlusion.width || surface.height != occlusion.height)) {
                asset::Image scaled;
                asset::resizeImage(occlusion, surface.width, surface.height, false, scaled);
                occlusion = move(scaled);
            }
            for (usize p = 0; p < occlusion.pixels.size(); p += 4) {
                occlusion.pixels[static_cast<u32>(p + 1)] = both ? surface.pixels[static_cast<u32>(p + 1)] : u8{255};
                occlusion.pixels[static_cast<u32>(p + 2)] = both ? surface.pixels[static_cast<u32>(p + 2)] : u8{255};
            }
            const render::TextureId id = scene->addTexture(occlusion, false, "Occlusion, roughness, metal");
            if (id != render::kNoTexture) m_textures.push(id);
            return id;
        };
        for (const MaterialInfo& info : data.materials) {
            render::MaterialDesc desc;
            desc.baseColor = info.baseColor;
            desc.emissive = info.emissive;
            desc.emissiveIntensity = settings.emissiveIntensity;
            desc.metallic = info.metallic;
            desc.roughness = info.roughness;
            desc.normalScale = info.normalScale;
            desc.occlusionStrength = info.occlusionTexture >= 0 ? info.occlusionStrength : 0.0f;
            desc.alphaCutoff = info.alphaCutoff;
            desc.baseColorTexture = textureOf(info.baseColorTexture, true);
            desc.normalTexture = textureOf(info.normalTexture, false);
            desc.metalRoughTexture = surfaceOf(info);
            desc.emissiveTexture = textureOf(info.emissiveTexture, true);
            desc.alphaTest = info.alphaMode == AlphaMode::Mask;
            desc.transparent = info.alphaMode == AlphaMode::Blend;
            desc.doubleSided = info.doubleSided;
            m_materials.push(scene->addMaterial(desc));
        }
        if (m_materials.empty()) m_materials.push(scene->addMaterial({}));
    }

    for (const MaterialInfo& info : data.materials) m_materialNames.push(Name(info.name.view()));

    // --- Skins ---
    for (const AnimationInfo& a : data.animations) m_animations.push(a.name);
    Array<Array<u32>> jointsOfSkins;
    for (u32 s = 0; s < data.skins.size(); ++s) {
        jointsOfSkins.push(Array<u32>());
        if (!addRig(data, static_cast<i32>(s), -1, &jointsOfSkins.back())) {
            NT_LOG_ERROR(kLog, "The model's skin %u is not valid", s);
            destroy();
            return false;
        }
    }
    m_skinCount = data.skins.size();

    // --- Nodes, parents first ---
    Array<i32> order, numberOf;
    numberOf.resize(nodeCount);
    for (i32& n : numberOf) n = -1;
    for (u32 pass = 0; order.size() < nodeCount && pass <= nodeCount; ++pass) {
        const u32 before = order.size();
        for (u32 n = 0; n < nodeCount; ++n) {
            const i32 parent = data.nodes[n].parent;
            if (numberOf[n] >= 0 || parent >= static_cast<i32>(nodeCount) || (parent >= 0 && numberOf[static_cast<u32>(parent)] < 0)) continue;
            numberOf[n] = static_cast<i32>(order.size());
            order.push(static_cast<i32>(n));
        }
        if (order.size() == before) break;
    }
    if (order.size() != nodeCount) {
        NT_LOG_ERROR(kLog, "The model's nodes are not a tree");
        destroy();
        return false;
    }
    for (const i32 n : order) {
        const NodeInfo& info = data.nodes[static_cast<u32>(n)];
        m_nodes.push(Node{Name(info.name.view()), info.parent >= 0 ? numberOf[static_cast<u32>(info.parent)] : -1, Transform::fromMat4(info.local)});
    }

    // Do animations move nodes that carry rigid or morphed meshes?
    Array<bool> moved;
    moved.resize(nodeCount);
    for (bool& m : moved) m = false;
    for (const AnimationInfo& a : data.animations) {
        for (const AnimationChannel& c : a.channels) {
            if (c.path != AnimationChannel::Path::Weights && c.node >= 0 && static_cast<u32>(c.node) < nodeCount) moved[static_cast<u32>(c.node)] = true;
        }
    }
    bool movesNodes = false;
    for (u32 n = 0; n < nodeCount; ++n) {
        if (data.nodes[n].mesh < 0 || data.nodes[n].skin >= 0) continue;
        for (i32 up = static_cast<i32>(n); up >= 0; up = data.nodes[static_cast<u32>(up)].parent) movesNodes |= moved[static_cast<u32>(up)];
    }
    if (movesNodes) {
        Array<u32> jointOfNode;
        m_nodeRig = static_cast<i32>(m_rigs.size());
        if (!addRig(data, -1, -1, &jointOfNode)) {
            destroy();
            return false;
        }
        m_nodeOfJoint.resize(m_rigs.back()->skeleton.jointCount());
        for (i32& n : m_nodeOfJoint) n = -1;
        for (u32 n = 0; n < nodeCount; ++n) {
            if (jointOfNode[n] != animation::kNoJoint) m_nodeOfJoint[jointOfNode[n]] = numberOf[n];
        }
    }

    // --- Meshes ---
    Array<render::MeshId> rigid;
    for (u32 m = 0; m < data.meshes.size(); ++m) rigid.push(render::kInvalidMesh);
    for (const i32 n : order) {
        const NodeInfo& node = data.nodes[static_cast<u32>(n)];
        if (node.mesh < 0 || static_cast<u32>(node.mesh) >= data.meshes.size()) continue;
        const u32 m = static_cast<u32>(node.mesh);
        const geometry::Mesh& mesh = data.meshes[m];
        Part part;
        part.node = numberOf[static_cast<u32>(n)];
        for (const render::MaterialId id : m_materials) part.materials.push(id);
        part.skinned = node.skin >= 0 && static_cast<u32>(node.skin) < m_skinCount && !mesh.joints.empty();
        const bool morphed = m < data.morphs.size() && !data.morphs[m].shapes.empty();
        const Aabb box = mesh.bounds();
        const Mat4 placedAt = worldOf(data, static_cast<u32>(n));
        for (u32 corner = 0; corner < 8; ++corner) {
            const Vec3 p{corner & 1 ? box.max.x : box.min.x, corner & 2 ? box.max.y : box.min.y, corner & 4 ? box.max.z : box.min.z};
            const Vec3 q = placedAt.transformPoint(p);
            m_bounds.min = min(m_bounds.min, q);
            m_bounds.max = max(m_bounds.max, q);
        }
        if (part.skinned || morphed) {
            geometry::Mesh* copy = newObject<geometry::Mesh>(heapAllocator(), mesh);
            m_deformed.push(copy);
            part.deformed = copy;
            if (part.skinned) animation::remapJoints(*copy, jointsOfSkins[static_cast<u32>(node.skin)].span());
            else copy->joints.clear(), copy->weights.clear();
            part.rig = node.skin;
            if (morphed) {
                m_morphs.push(newObject<MeshMorphs>(heapAllocator(), data.morphs[m]));
                part.morphs = m_morphs.back();
                // Its own rig, because the weights are its own.
                part.rig = static_cast<i32>(m_rigs.size());
                if (!addRig(data, part.skinned ? node.skin : -1, n, nullptr)) {
                    destroy();
                    return false;
                }
            }
        } else if (scene) {
            if (rigid[m] == render::kInvalidMesh) {
                rigid[m] = scene->addMesh(mesh, prepared.name.empty() ? nullptr : prepared.name.cStr(), prepared.lods[m].span());
                if (rigid[m] != render::kInvalidMesh) m_meshes.push(rigid[m]);
            }
            part.mesh = rigid[m];
        }
        m_parts.push(move(part));
    }
    return true;
}

void Model::destroy() {
    if (m_scene) {
        for (const render::MeshId mesh : m_meshes) m_scene->meshes().remove(mesh);
        for (const render::TextureId texture : m_textures) m_scene->removeTexture(texture);
        for (const render::MaterialId material : m_materials) m_scene->removeMaterial(material);
    }
    for (Rig* rig : m_rigs) {
        for (animation::KeyframeClip* clip : rig->clips) deleteObject(heapAllocator(), clip);
        for (animation::KeyframeClip* clip : rig->onceClips) deleteObject(heapAllocator(), clip);
        deleteObject(heapAllocator(), rig);
    }
    for (geometry::Mesh* mesh : m_deformed) deleteObject(heapAllocator(), mesh);
    for (MeshMorphs* morphs : m_morphs) deleteObject(heapAllocator(), morphs);
    m_scene = nullptr;
    m_nodes.clear();
    m_parts.clear();
    m_rigs.clear();
    m_skinCount = 0;
    m_nodeRig = -1;
    m_nodeOfJoint.clear();
    m_animations.clear();
    m_deformed.clear();
    m_morphs.clear();
    m_meshes.clear();
    m_materials.clear();
    m_materialNames.clear();
    m_textures.clear();
    m_bounds = Aabb::empty();
}

u32 Model::findAnimation(StringView name) const {
    for (u32 a = 0; a < m_animations.size(); ++a) {
        if (m_animations[a].view() == name) return a;
    }
    return kNoAnimation;
}

Entity Model::spawn(ecs::World& world, const Transform& at) const {
    ModelInstance instance;
    instance.model = this;
    const Entity root = world.create(LocalTransform{at});
    for (const Node& node : m_nodes) {
        const Entity entity = world.create(LocalTransform{node.local}, EntityName{node.name});
        ecs::setParent(world, entity, node.parent < 0 ? root : instance.nodes[static_cast<u32>(node.parent)]);
        instance.nodes.push(entity);
    }
    // One entity for each rig; those of skins stand at the root, because their joints include the nodes above.
    for (u32 r = 0; r < m_rigs.size(); ++r) {
        const Entity rig = world.create(LocalTransform{}, AnimationPlayer{&m_rigs[r]->skeleton});
        ecs::setParent(world, rig, root);
        instance.rigs.push(rig);
        if (static_cast<i32>(r) != m_nodeRig) continue;
        JointEntities joints;
        for (const i32 node : m_nodeOfJoint) joints.entities.push(node < 0 ? Entity::null() : instance.nodes[static_cast<u32>(node)]);
        world.add(rig, move(joints));
    }
    for (const Part& part : m_parts) {
        const Entity node = instance.nodes[static_cast<u32>(part.node)];
        if (part.rig < 0) {
            if (part.mesh == render::kInvalidMesh) continue;
            MeshRenderer renderer;
            renderer.mesh = part.mesh;
            renderer.materials = part.materials;
            world.add(node, move(renderer));
            continue;
        }
        if (!m_scene) continue;
        SkinnedMeshRenderer renderer;
        renderer.mesh = part.deformed;
        renderer.morphs = part.morphs;
        renderer.materials = part.materials;
        const Entity rig = instance.rigs[static_cast<u32>(part.rig)];
        if (!part.skinned) ecs::setParent(world, rig, node); // stands where the node does
        renderer.animated = rig;
        world.add(node, move(renderer));
    }
    world.add(root, move(instance));
    return root;
}

void Model::forEachNode(FunctionRef<void(StringView, const Transform&)> each) const {
    Array<Transform> places;
    for (const Node& node : m_nodes) {
        places.push(node.parent < 0 ? node.local : places[static_cast<u32>(node.parent)] * node.local);
        each(node.name.view(), places.back());
    }
}

void Model::forEachSkinnedPart(FunctionRef<void(StringView, u32, const geometry::Mesh&, Span<const render::MaterialId>)> each) const {
    for (const Part& part : m_parts) {
        if (part.skinned && part.deformed) each(part.node >= 0 ? m_nodes[static_cast<u32>(part.node)].name.view() : StringView(), static_cast<u32>(part.rig), *part.deformed, part.materials.span());
    }
}

void Model::forEachRigidPart(FunctionRef<void(render::MeshId, Span<const render::MaterialId>, const Mat4&)> each) const {
    Array<Mat4> places;
    for (const Node& node : m_nodes) {
        const Mat4 local = node.local.toMat4();
        places.push(node.parent < 0 ? local : places[static_cast<u32>(node.parent)] * local);
    }
    for (const Part& part : m_parts) {
        if (part.rig >= 0 || part.mesh == render::kInvalidMesh) continue;
        Array<render::MaterialId> materials = part.materials;
        for (u32 i = 0; i < materials.size() && i < m_materialFiles.size(); ++i) {
            const RenderMaterial* const file = m_materialFiles[i].get();
            if (file && file->id != render::kInvalidId) materials[i] = file->id;
        }
        each(part.mesh, materials.span(), places[static_cast<u32>(part.node)]);
    }
}

void Model::play(ecs::World& world, Entity root, u32 animation, bool loops, f32 speed) const {
    const ModelInstance* instance = world.get<ModelInstance>(root);
    if (!instance || instance->model != this) return;
    for (u32 r = 0; r < instance->rigs.size(); ++r) {
        AnimationPlayer* player = world.getMut<AnimationPlayer>(instance->rigs[r]);
        if (!player) continue;
        const Rig& rig = *m_rigs[r];
        player->clip = animation < m_animations.size() ? (loops ? rig.clips : rig.onceClips)[animation] : nullptr;
        player->time = speed < 0.0f && player->clip ? player->clip->duration : 0.0f;
        player->speed = speed;
        player->playing = true;
    }
}

Entity findByName(const ecs::World& world, Entity root, StringView name) {
    const EntityName* own = world.get<EntityName>(root);
    if (own && own->name.view() == name) return root;
    for (const Entity child : ecs::childrenOf(world, root)) {
        const Entity found = findByName(world, child, name);
        if (!found.isNull()) return found;
    }
    return Entity::null();
}

} // namespace nt::runtime
