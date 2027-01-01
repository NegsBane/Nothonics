#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/LightBaker.h>
#include <Nothonics/Render/Scene.h>

namespace nt::render {

namespace {

Atomic<u64> gSceneIds{0};

rhi::Buffer* storageBuffer(rhi::Device* device, u64 size, const char* name) {
    rhi::BufferDesc desc;
    desc.size = size;
    desc.usage = rhi::BufferUsage::Storage;
    desc.debugName = name;
    return rhi::createBuffer(device, desc);
}

rhi::Texture* textureArray(rhi::Device* device, rhi::Format format, u32 size, u32 layers, const char* name) {
    rhi::TextureDesc desc;
    desc.type = rhi::TextureType::Texture2DArray;
    desc.format = format;
    desc.width = desc.height = size;
    desc.layers = layers;
    desc.mipLevels = rhi::fullMipCount(size, size);
    desc.usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::CopyDest | rhi::TextureUsage::CopySource;
    desc.debugName = name;
    return rhi::createTexture(device, desc);
}

// Rows of the 3x4 matrix (the GPU layout of transforms).
void toRows(const Mat4& m, Vec4 rows[3]) {
    for (u32 r = 0; r < 3; ++r) rows[r] = Vec4{m(r, 0), m(r, 1), m(r, 2), m(r, 3)};
}

// Whether triangles wind the other way in the world.
bool mirrored(const Vec4 (&rows)[3]) { return dot(rows[0].xyz(), cross(rows[1].xyz(), rows[2].xyz())) < 0.0f; }

Vec4 worldSphere(const Mat4& m, const GpuMesh& mesh) {
    const Vec3 center = (m * Vec4{mesh.sphere.x, mesh.sphere.y, mesh.sphere.z, 1.0f}).xyz();
    const f32 sx = length(m.columns[0].xyz());
    const f32 sy = length(m.columns[1].xyz());
    const f32 sz = length(m.columns[2].xyz());
    return Vec4{center, mesh.sphere.w * max(sx, max(sy, sz))};
}

} // namespace

// What setBakedLight gave.
struct Scene::Baked {
    LightProbes probes;
    Array<TextureId> lightmaps;
    Array<InstanceId> instances; // with a lightmap
};

Scene::Scene() = default;
Scene::~Scene() = default;

bool Scene::initialize(rhi::Device* device, const Desc& desc) {
    m_device = device;
    m_id = gSceneIds.fetchAdd(1) + 1;
    m_desc = desc;
    if (!m_meshes.initialize(device, desc.meshes) || !m_textures.initialize(device, desc.textures)) return false;
    m_instanceBuffer = storageBuffer(device, static_cast<u64>(desc.maxInstances) * sizeof(gpu::GpuInstance), "Scene instances");
    m_materialBuffer = storageBuffer(device, static_cast<u64>(desc.maxMaterials) * sizeof(gpu::GpuMaterial), "Scene materials");
    m_decalBuffer = storageBuffer(device, static_cast<u64>(desc.maxDecals) * sizeof(gpu::GpuDecal), "Scene decals");
    m_decalTextures = textureArray(device, rhi::Format::RGBA8Srgb, desc.decalTextureSize, desc.maxDecalTextures, "Decal atlas");
    m_gpuInstances.resize(desc.maxInstances);
    m_transforms.resize(desc.maxInstances);
    m_instanceAlive.resize(desc.maxInstances);
    m_nextPart.resize(desc.maxInstances);
    m_instanceDraws.resize(desc.maxInstances);
    for (u32 i = 0; i < desc.maxInstances; ++i) {
        m_instanceAlive[i] = false;
        m_instanceDraws[i] = 0;
    }
    for (u32& draws : m_groupDraws) draws = 0;
    // Start every decal layer white, so unused ones sample sanely.
    m_decalTexturesDirty = true;
    Array<u8> clear;
    clear.resize(desc.decalTextureSize * desc.decalTextureSize * 4);
    for (u8& b : clear) b = 255;
    for (u32 layer = 0; layer < desc.maxDecalTextures; ++layer) rhi::uploadTexture(device, m_decalTextures, 0, layer, 1, clear.data());
    return m_instanceBuffer && m_materialBuffer && m_decalBuffer && m_decalTextures;
}

void Scene::shutdown() {
    if (!m_device) return;
    m_baked.reset();
    m_meshes.shutdown();
    m_textures.shutdown();
    rhi::Buffer* const buffers[] = {m_instanceBuffer, m_materialBuffer, m_decalBuffer};
    for (rhi::Buffer* b : buffers) rhi::destroyBuffer(m_device, b);
    rhi::destroyTexture(m_device, m_decalTextures);
    clearSkybox();
    m_device = nullptr;
}

void Scene::removeTexture(TextureId id) {
    m_textures.remove(id);
    m_materialsDirty = true;
}

u32 Scene::addDecalTexture(const Image& image) {
    if (m_decalTextureCount >= m_desc.maxDecalTextures) return kNoTexture;
    Image pixels = image;
    asset::convertImage(pixels, 4);
    asset::resizeImage(pixels, m_desc.decalTextureSize, m_desc.decalTextureSize, true, pixels);
    rhi::uploadTexture(m_device, m_decalTextures, 0, m_decalTextureCount, 1, pixels.pixels.data());
    m_decalTexturesDirty = true;
    return m_decalTextureCount++;
}

void Scene::uploadTextures(rhi::CommandList* commands) {
    m_textures.upload(commands);
    if (m_decalTexturesDirty) rhi::cmdGenerateMips(commands, m_decalTextures, rhi::ResourceState::ShaderRead);
    m_decalTexturesDirty = false;
}

gpu::GpuMaterial Scene::toGpu(const MaterialDesc& d) const {
    gpu::GpuMaterial m{};
    m.baseColor = Vec4{d.baseColor.r, d.baseColor.g, d.baseColor.b, d.baseColor.a};
    m.emissive = Vec3{d.emissive.r, d.emissive.g, d.emissive.b} * d.emissiveIntensity;
    m.alphaCutoff = d.alphaCutoff;
    m.metallic = d.metallic;
    m.roughness = d.roughness;
    m.normalScale = d.normalScale;
    m.occlusionStrength = d.occlusionStrength;
    m.baseColorTexture = m_textures.gpuIndex(d.baseColorTexture);
    m.normalTexture = m_textures.gpuIndex(d.normalTexture);
    m.metalRoughTexture = m_textures.gpuIndex(d.metalRoughTexture);
    m.emissiveTexture = m_textures.gpuIndex(d.emissiveTexture);
    m.flags = (d.alphaTest ? gpu::kMaterialAlphaTest : 0) | (d.transparent ? gpu::kMaterialTransparent : 0) | (d.unlit ? gpu::kMaterialUnlit : 0) |
              (d.doubleSided ? gpu::kMaterialDoubleSided : 0) | (d.leaf ? gpu::kMaterialLeaf : 0) | static_cast<u32>(d.drawn) << gpu::kMaterialDrawnShift |
              (d.plant ? gpu::kMaterialPlant : 0) | (d.ground ? gpu::kMaterialGround : 0) | (d.water ? gpu::kMaterialWater : 0);
    m.uvScale = d.uvScale;
    for (u32 i = 0; i < 2; ++i) {
        m.customTextures[i] = m_textures.gpuIndex(d.customTextures[i]);
        m.moreCustomTextures[i] = m_textures.gpuIndex(d.customTextures[2 + i]);
        m.custom[i] = d.custom[i];
        m.moreCustom[i] = d.custom[2 + i];
    }
    m.displacement = d.displacement;
    m.tuftTexture = m_textures.gpuIndex(d.tuftTexture);
    return m;
}

MaterialId Scene::addMaterial(const MaterialDesc& desc) {
    if (!m_freeMaterials.empty()) {
        const MaterialId id = m_freeMaterials.back();
        m_freeMaterials.pop();
        setMaterial(id, desc);
        return id;
    }
    if (m_materials.size() >= m_desc.maxMaterials) return kInvalidId;
    m_materials.push(desc);
    m_materialsDirty = true;
    return m_materials.size() - 1;
}

void Scene::removeMaterial(MaterialId id) {
    if (id >= m_materials.size()) return;
    setMaterial(id, {});
    m_freeMaterials.push(id);
}

void Scene::setMaterial(MaterialId id, const MaterialDesc& desc) {
    m_materials[id] = desc;
    m_materialsDirty = true;
    // Transparency is also an instance flag (culling skips transparent instances).
    for (u32 i = 0; i < m_instanceHighWater; ++i) {
        if (m_instanceAlive[i] && m_gpuInstances[i].material == id) markInstance(i);
    }
}

bool Scene::usesShader(MaterialShaderId shader) const {
    for (const MaterialDesc& d : m_materials) {
        if (d.shader == shader) return true;
    }
    return false;
}

bool Scene::hasWater() const {
    for (const MaterialDesc& d : m_materials) {
        if (d.water) return true;
    }
    return false;
}

void Scene::markInstance(InstanceId id) {
    m_dirtyMin = min(m_dirtyMin, id);
    m_dirtyMax = max(m_dirtyMax, id);
}

InstanceId Scene::addInstance(MeshId mesh, Span<const MaterialId> materials, const Mat4& transform, bool castShadows) {
    if (mesh == kInvalidMesh || materials.empty()) return kInvalidId;
    InstanceId first = kInvalidId, last = kInvalidId;
    for (MeshId part = mesh; part != kInvalidMesh; part = m_meshes.nextPart(part)) {
        InstanceId id;
        if (!m_freeInstances.empty()) {
            id = m_freeInstances.back();
            m_freeInstances.pop();
        } else if (m_instanceHighWater < m_desc.maxInstances) {
            id = m_instanceHighWater++;
        } else {
            removeInstance(first);
            return kInvalidId;
        }
        gpu::GpuInstance& g = m_gpuInstances[id];
        g = gpu::GpuInstance{};
        toRows(transform, g.world);
        toRows(transform, g.previousWorld);
        g.mesh = part;
        g.material = materials[min(m_meshes.materialSlot(part), static_cast<u32>(materials.size()) - 1)];
        g.flags = (castShadows ? gpu::kInstanceCastShadow : 0) | (1u << gpu::kInstanceLayerShift);
        g.sphere = worldSphere(transform, m_meshes.mesh(part));
        m_transforms[id] = transform;
        m_instanceAlive[id] = true;
        m_nextPart[id] = kInvalidId;
        if (first == kInvalidId) first = id;
        else m_nextPart[last] = id;
        last = id;
        lightByProbes(id);
        markInstance(id);
    }
    return first;
}

void Scene::setTransform(InstanceId id, const Mat4& transform) {
    for (; id != kInvalidId; id = m_nextPart[id]) {
        m_transforms[id] = transform;
        toRows(transform, m_gpuInstances[id].world);
        m_gpuInstances[id].sphere = worldSphere(transform, m_meshes.mesh(m_gpuInstances[id].mesh));
        lightByProbes(id);
        markInstance(id);
    }
    m_previousDirty = true;
}

void Scene::setFigure(InstanceId id) {
    for (; id != kInvalidId; id = m_nextPart[id]) {
        m_gpuInstances[id].figure |= 1;
        markInstance(id);
    }
}

void Scene::setYields(InstanceId id) {
    for (; id != kInvalidId; id = m_nextPart[id]) {
        m_gpuInstances[id].figure |= 2;
        markInstance(id);
    }
}

void Scene::setGhostly(InstanceId id, f32 clear, f32 spirit) {
    const u32 bits = static_cast<u32>(saturate(clear) * 255.0f + 0.5f) << 8 | static_cast<u32>(saturate(spirit) * 255.0f + 0.5f) << 16;
    for (; id != kInvalidId; id = m_nextPart[id]) {
        if ((m_gpuInstances[id].figure & 0xFFFF00u) == bits) continue;
        m_gpuInstances[id].figure = (m_gpuInstances[id].figure & ~0xFFFF00u) | bits;
        markInstance(id);
    }
}

void Scene::shiftOrigin(Vec3 offset) {
    if (m_baked) m_baked->probes.origin -= offset;
    for (InstanceId id = 0; id < m_instanceHighWater; ++id) {
        if (!m_instanceAlive[id]) continue;
        gpu::GpuInstance& g = m_gpuInstances[id];
        m_transforms[id].columns[3] -= Vec4{offset, 0.0f};
        for (u32 r = 0; r < 3; ++r) {
            g.world[r].w -= offset[r];
            g.previousWorld[r].w -= offset[r];
        }
        g.sphere -= Vec4{offset, 0.0f};
        markInstance(id);
    }
    for (LightDesc& light : m_lights) light.position -= offset;
    for (DecalDesc& decal : m_decals) decal.transform.columns[3] -= Vec4{offset, 0.0f};
    for (ReflectionProbeDesc& probe : reflectionProbes) {
        probe.position -= offset;
        probe.boxMin -= offset;
        probe.boxMax -= offset;
    }
    m_lightsDirty = m_decalsDirty = true;
}

void Scene::setInstanceMaterial(InstanceId id, MaterialId material) { setInstanceMaterials(id, Span<const MaterialId>(&material, 1)); }

void Scene::setInstanceMaterials(InstanceId id, Span<const MaterialId> materials) {
    if (materials.empty()) return;
    for (; id != kInvalidId; id = m_nextPart[id]) {
        m_gpuInstances[id].material = materials[min(m_meshes.materialSlot(m_gpuInstances[id].mesh), static_cast<u32>(materials.size()) - 1)];
        markInstance(id);
    }
}

void Scene::setInstanceLayers(InstanceId id, u32 layers) {
    for (; id != kInvalidId; id = m_nextPart[id]) {
        u32& flags = m_gpuInstances[id].flags;
        flags = (flags & ((1u << gpu::kInstanceLayerShift) - 1)) | (layers << gpu::kInstanceLayerShift);
        markInstance(id);
    }
}

void Scene::setInstanceOutline(InstanceId id, u32 style) {
    for (; id != kInvalidId; id = m_nextPart[id]) {
        u32& flags = m_gpuInstances[id].flags;
        if (instanceOutline(id) != 0) --m_outlined;
        flags = (flags & ~((kOutlineStyles - 1) << gpu::kInstanceOutlineShift)) | ((style % kOutlineStyles) << gpu::kInstanceOutlineShift);
        if (instanceOutline(id) != 0) ++m_outlined;
    }
}

// --- Baked light

// The light at the middle of an instance, unless it has a lightmap.
void Scene::lightByProbes(InstanceId id) {
    gpu::GpuInstance& g = m_gpuInstances[id];
    if ((g.flags & gpu::kInstanceBaked) != 0 && g.baked[2].w < 0.0f) return;
    g.flags &= ~static_cast<u32>(gpu::kInstanceBaked);
    if (m_baked && m_baked->probes.sample(g.sphere.xyz(), g.baked)) g.flags |= gpu::kInstanceBaked;
}

bool Scene::setBakedLight(const BakedLight& light, Span<const InstanceId> instances) {
    clearBakedLight();
    m_baked = makeUnique<Baked>();
    m_baked->probes = light.probes;
    for (const Lightmap& page : light.lightmaps) {
        const TextureId texture = m_textures.add(page.image, false, "Lightmap");
        if (texture == kNoTexture) {
            clearBakedLight();
            return false;
        }
        m_baked->lightmaps.push(texture);
    }
    for (u32 i = 0; i < light.instances.size() && i < instances.size(); ++i) {
        const LightmapPlace& place = light.instances[i];
        if (place.lightmap >= m_baked->lightmaps.size() || !instanceAlive(instances[i])) continue;
        for (InstanceId id = instances[i]; id != kInvalidId; id = m_nextPart[id]) {
            gpu::GpuInstance& g = m_gpuInstances[id];
            g.baked[0] = place.scaleOffset;
            g.baked[1] = Vec4{static_cast<f32>(m_textures.gpuIndex(m_baked->lightmaps[place.lightmap])), light.lightmaps[place.lightmap].range, 0, 0};
            g.baked[2] = Vec4{0, 0, 0, -1};
            g.flags |= gpu::kInstanceBaked;
        }
    }
    for (InstanceId id = 0; id < m_instanceHighWater; ++id) {
        if (!m_instanceAlive[id]) continue;
        lightByProbes(id);
        markInstance(id);
    }
    m_lightsDirty = true;
    return true;
}

void Scene::clearBakedLight() {
    if (!m_baked) return;
    for (const TextureId texture : m_baked->lightmaps) m_textures.remove(texture);
    m_baked.reset();
    for (InstanceId id = 0; id < m_instanceHighWater; ++id) {
        if ((m_gpuInstances[id].flags & gpu::kInstanceBaked) == 0) continue;
        m_gpuInstances[id].flags &= ~static_cast<u32>(gpu::kInstanceBaked);
        markInstance(id);
    }
    m_lightsDirty = true;
}

bool Scene::setSkybox(const asset::Texture& cube) {
    const rhi::Format format = gpuFormat(cube.format, cube.srgb);
    if (!cube.cube || cube.layers < 6 || !gpuReads(m_device, format)) {
        NT_LOG_ERROR("Render", "The skybox is not a cube map in a format this GPU reads");
        return false;
    }
    clearSkybox();
    rhi::TextureDesc desc;
    desc.type = rhi::TextureType::TextureCube;
    desc.format = format;
    desc.width = desc.height = cube.width;
    desc.layers = 6;
    desc.mipLevels = cube.mips;
    desc.debugName = "Skybox";
    m_skybox = rhi::createTexture(m_device, desc);
    if (!m_skybox) return false;
    Array<u8> faces;
    for (u32 mip = 0; mip < cube.mips; ++mip) {
        faces.clear();
        for (u32 face = 0; face < 6; ++face) {
            const Span<const u8> level = cube.level(face, mip);
            const u32 at = faces.size();
            faces.resize(at + static_cast<u32>(level.size()));
            __builtin_memcpy(faces.data() + at, level.data(), level.size());
        }
        rhi::uploadTexture(m_device, m_skybox, mip, 0, 6, faces.data());
    }
    ++m_skyboxVersion;
    return true;
}

f32 Scene::daylight() const {
    f32 lux = sun.illuminance;
    for (const SunDesc& light : skyLights.lights) {
        if (skyLights.own) lux = max(lux, light.illuminance * smoothstep(-0.12f, 0.14f, normalize(light.direction).y));
    }
    return lux;
}

bool Scene::setSkybox(const Image& panorama) {
    Image faces[6];
    // A face shows a quarter of the way around.
    u32 size = 64;
    while (size < 2048 && size * 4 < panorama.width) size *= 2;
    if (panorama.width == 0 || panorama.height == 0) {
        NT_LOG_ERROR("Render", "The panorama is empty");
        return false;
    }
    asset::cubeFromPanorama(panorama, size, faces);
    asset::Texture cube;
    asset::buildTexture(Span<const Image>(faces, 6), true, {.use = asset::TextureUse::Light, .mips = true, .compress = false, .quality = asset::BlockQuality::Fast}, cube);
    return setSkybox(cube);
}

void Scene::clearSkybox() {
    if (m_skybox) rhi::destroyTexture(m_device, m_skybox);
    m_skybox = nullptr;
    ++m_skyboxVersion;
}

void Scene::removeInstance(InstanceId id) {
    if (!instanceAlive(id)) return;
    setInstanceOutline(id, 0);
    while (id != kInvalidId) {
        m_instanceAlive[id] = false;
        m_gpuInstances[id].sphere = Vec4{0, 0, 0, -1}; // culled forever
        m_gpuInstances[id].flags = 0;
        m_freeInstances.push(id);
        markInstance(id);
        const InstanceId next = m_nextPart[id];
        m_nextPart[id] = kInvalidId;
        id = next;
    }
}

LightId Scene::addLight(const LightDesc& desc) {
    for (u32 i = 0; i < m_lightAlive.size(); ++i) {
        if (!m_lightAlive[i]) {
            m_lights[i] = desc;
            m_lightAlive[i] = true;
            m_lightsDirty = true;
            return i;
        }
    }
    m_lights.push(desc);
    m_lightAlive.push(true);
    m_lightsDirty = true;
    return m_lights.size() - 1;
}

void Scene::setLight(LightId id, const LightDesc& desc) {
    m_lights[id] = desc;
    m_lightsDirty = true;
}

void Scene::removeLight(LightId id) {
    m_lightAlive[id] = false;
    m_lightsDirty = true;
}

DecalId Scene::addDecal(const DecalDesc& desc) {
    for (u32 i = 0; i < m_decalAlive.size(); ++i) {
        if (!m_decalAlive[i]) {
            m_decals[i] = desc;
            m_decalAlive[i] = true;
            m_decalsDirty = true;
            return i;
        }
    }
    m_decals.push(desc);
    m_decalAlive.push(true);
    m_decalsDirty = true;
    return m_decals.size() - 1;
}

void Scene::setDecal(DecalId id, const DecalDesc& desc) {
    m_decals[id] = desc;
    m_decalsDirty = true;
}

void Scene::removeDecal(DecalId id) {
    m_decalAlive[id] = false;
    m_decalsDirty = true;
}

// Looks at some instances per frame: how large the pixels of their textures are on screen.
void Scene::streamTextures() {
    constexpr u32 kPerFrame = 16384;
    if (m_textures.streamedCount() > 0) {
        const u32 end = min(m_streamingNext + kPerFrame, m_instanceHighWater);
        for (u32 i = m_streamingNext; i < end; ++i) {
            if (!m_instanceAlive[i]) continue;
            const gpu::GpuInstance& g = m_gpuInstances[i];
            if (g.material >= m_materials.size() || g.mesh == kInvalidMesh) continue;
            const MaterialDesc& d = m_materials[g.material];
            const TextureId used[] = {d.baseColorTexture, d.normalTexture, d.metalRoughTexture, d.emissiveTexture, d.tuftTexture, d.customTextures[0], d.customTextures[1], d.customTextures[2], d.customTextures[3]};
            bool any = false;
            for (const TextureId id : used) any = any || m_textures.isStreamed(id);
            if (!any) continue;
            f32 pixels = 0.0f; // per meter, where it is nearest to a camera
            for (const StreamingView& view : m_streamingViews) {
                const f32 distance = view.perspective ? max(length(g.sphere.xyz() - view.position) - g.sphere.w, 0.1f) : 1.0f;
                pixels = max(pixels, view.pixelsPerMeter / distance);
            }
            const f32 scale = max(length(m_transforms[i].columns[0].xyz()), max(length(m_transforms[i].columns[1].xyz()), length(m_transforms[i].columns[2].xyz())));
            const f32 density = m_meshes.uvDensity(g.mesh) * abs(d.uvScale) / max(scale, 1e-6f);
            if (pixels <= 0.0f || density <= 0.0f) continue;
            for (const TextureId id : used) {
                if (m_textures.isStreamed(id)) m_textures.want(id, log2(static_cast<f32>(m_textures.fullSize(id)) * density / pixels));
            }
        }
        m_streamingNext = end;
        const bool all = end >= m_instanceHighWater;
        if (all) m_streamingNext = 0;
        if (m_textures.stream(all && !m_streamingViews.empty())) m_materialsDirty = true;
    }
    m_streamingViews.clear();
}

void Scene::upload() {
    streamTextures();
    // Instance flags that depend on materials.
    if (m_dirtyMin <= m_dirtyMax) {
        for (u32 i = m_dirtyMin; i <= m_dirtyMax && i < m_instanceHighWater; ++i) {
            m_groupDraws[m_instanceDraws[i] % 256] -= m_instanceDraws[i] / 256;
            m_instanceDraws[i] = 0;
            if (!m_instanceAlive[i]) continue;
            gpu::GpuInstance& g = m_gpuInstances[i];
            const MaterialDesc material = g.material < m_materials.size() ? m_materials[g.material] : MaterialDesc{};
            const bool twoSided = material.doubleSided;
            rhi::CullMode cull = rhi::CullMode::None;
            if (!twoSided) cull = mirrored(g.world) ? rhi::CullMode::Front : rhi::CullMode::Back;
            const u32 group = min(material.shader, kMaxMaterialShaders - 1) * 4 + static_cast<u32>(cull);
            g.flags &= ~(gpu::kInstanceTransparent | gpu::kInstanceTwoSided | ((gpu::kDrawGroups - 1) << gpu::kInstanceGroupShift));
            g.flags |= (material.transparent ? gpu::kInstanceTransparent : 0) | (twoSided ? gpu::kInstanceTwoSided : 0) |
                       (group << gpu::kInstanceGroupShift);
            if (material.transparent) continue;
            const u32 draws = m_meshes.mesh(g.mesh).nextLod == kInvalidMesh ? 1 : 2; // two while levels of detail cross-fade
            m_instanceDraws[i] = static_cast<u16>(draws * 256 + group);
            m_groupDraws[group] += draws;
        }
        rhi::uploadBuffer(m_device, m_instanceBuffer, static_cast<u64>(m_dirtyMin) * sizeof(gpu::GpuInstance), &m_gpuInstances[m_dirtyMin],
                          static_cast<u64>(m_dirtyMax - m_dirtyMin + 1) * sizeof(gpu::GpuInstance));
        m_dirtyMin = 0xFFFFFFFFu;
        m_dirtyMax = 0;
    }
    if (m_materialsDirty) {
        Array<gpu::GpuMaterial> materials;
        for (const MaterialDesc& d : m_materials) materials.push(toGpu(d));
        if (!materials.empty()) rhi::uploadBuffer(m_device, m_materialBuffer, 0, materials.data(), materials.size() * sizeof(gpu::GpuMaterial));
        m_materialsDirty = false;
    }
    if (m_lightsDirty) {
        m_gpuLights.clear();
        m_shadowLights.clear();
        for (u32 i = 0; i < m_lights.size(); ++i) {
            const LightDesc& d = m_lights[i];
            if (!m_lightAlive[i] || (d.baked && m_baked)) continue;
            gpu::GpuLight g{};
            g.position = d.position;
            g.range = d.range;
            g.direction = normalize(d.direction);
            g.type = static_cast<u32>(d.type);
            g.color = Vec3{d.color.r, d.color.g, d.color.b} * d.intensity;
            const f32 cosInner = cos(d.innerAngle);
            const f32 cosOuter = cos(d.outerAngle);
            g.spotScale = 1.0f / max(cosInner - cosOuter, 1e-4f);
            g.spotOffset = -cosOuter * g.spotScale;
            g.shadow = -1;
            g.radius = d.radius;
            g.height = d.height;
            if (d.castShadows && (d.type == gpu::LightType::Spot || d.type == gpu::LightType::Point)) m_shadowLights.push(m_gpuLights.size());
            m_gpuLights.push(g);
        }
        m_gpuLightCount = m_gpuLights.size();
        m_lightsDirty = false;
    }
    if (m_decalsDirty) {
        Array<gpu::GpuDecal> decals;
        for (u32 i = 0; i < m_decals.size(); ++i) {
            if (!m_decalAlive[i]) continue;
            const DecalDesc& d = m_decals[i];
            gpu::GpuDecal g{};
            toRows(inverse(d.transform), g.worldToDecal);
            g.color = Vec4{d.color.r, d.color.g, d.color.b, d.color.a};
            g.texture = d.texture;
            g.roughness = d.roughness;
            g.normalFade = d.normalFade;
            decals.push(g);
        }
        m_gpuDecalCount = decals.size();
        if (!decals.empty()) rhi::uploadBuffer(m_device, m_decalBuffer, 0, decals.data(), decals.size() * sizeof(gpu::GpuDecal));
        m_decalsDirty = false;
    }
}

void Scene::endFrame() {
    // Transforms set this frame become the "previous" ones of the next.
    if (!m_previousDirty) return;
    for (u32 i = 0; i < m_instanceHighWater; ++i) {
        if (!m_instanceAlive[i]) continue;
        gpu::GpuInstance& g = m_gpuInstances[i];
        bool changed = false;
        for (u32 r = 0; r < 3 && !changed; ++r) changed = !(g.previousWorld[r] == g.world[r]);
        if (changed) {
            for (u32 r = 0; r < 3; ++r) g.previousWorld[r] = g.world[r];
            markInstance(i);
        }
    }
    m_previousDirty = m_dirtyMin <= m_dirtyMax;
}

} // namespace nt::render
