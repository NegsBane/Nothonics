#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/Renderer.h>
#include <Nothonics/Render/TerrainRenderer.h>

#include "FeatureCommon.h"
#include "Terrain.terrainDepthNormalFragment.h"
#include "Terrain.terrainForwardFragment.h"
#include "Terrain.terrainShadowFragment.h"
#include "Terrain.terrainVertex.h"
#include "TerrainBindless.terrainDepthNormalFragment.h"
#include "TerrainBindless.terrainForwardFragment.h"

namespace nt::render {

using namespace rhi;
using namespace feature;

namespace {
constexpr u32 kMaxLevels = 8;

struct alignas(16) TerrainParams { // must match Terrain.slang
    Vec4 origin;
    Vec4 heightmap;
    Vec4 lod;
    Vec4 ranges[2];
    Vec4 grass;
    Vec4 rock;
    Vec4 snow;
    Vec4 material;
    Vec4 layers[kTerrainLayers];
    u32 layerTextures[kTerrainLayers][4];
};

struct TerrainPush {
    u32 shadowLayer;
    u32 mode;
    u32 padding[2];
};

bool boxInFrustum(const Frustum& frustum, const Aabb& box) {
    for (const Plane& plane : frustum.planes) {
        const Vec3 positive{plane.normal.x >= 0.0f ? box.max.x : box.min.x, plane.normal.y >= 0.0f ? box.max.y : box.min.y,
                            plane.normal.z >= 0.0f ? box.max.z : box.min.z};
        if (plane.signedDistance(positive) < 0.0f) return false;
    }
    return true;
}

bool boxTouchesSphere(const Aabb& box, Vec3 center, f32 radius) {
    const Vec3 closest{clamp(center.x, box.min.x, box.max.x), clamp(center.y, box.min.y, box.max.y), clamp(center.z, box.min.z, box.max.z)};
    return lengthSquared(closest - center) <= radius * radius;
}

bool isPowerOfTwo(u32 v) { return v != 0 && (v & (v - 1)) == 0; }
} // namespace

bool TerrainRenderer::initialize(Renderer& renderer) {
    m_device = renderer.device();
    const BindGroupLayoutEntry entries[] = {bufferBinding(0, BindingType::UniformBuffer), textureBinding(1, TextureSampleType::UnfilterableFloat),
                                            bufferBinding(2, BindingType::ReadOnlyStorageBuffer), textureBinding(3), textureBinding(4)};
    m_layout = createBindGroupLayout(m_device, {entries, "Terrain"});
    // Without bindless, only the color textures: with the normal maps there would be more textures than a stage may have.
    BindGroupLayout* textures = bindlessLayout(m_device);
    const bool bindless = textures != nullptr;
    if (!bindless) {
        BindGroupLayoutEntry arrays[TexturePool::kSizes];
        for (u32 i = 0; i < TexturePool::kSizes; ++i) arrays[i] = textureBinding(i, TextureSampleType::Float, TextureType::Texture2DArray);
        textures = m_arrayLayout = createBindGroupLayout(m_device, {arrays, "Terrain textures"});
    }
    BindGroupLayout* groups[] = {renderer.frameLayout(), renderer.sceneLayout(), m_layout, textures};
    m_pipelineLayout = createPipelineLayout(m_device, {groups, sizeof(TerrainPush), "Terrain"});
    m_shaders[0] = createShaderModule(m_device, kTerrain_terrainVertex, "terrainVertex");
    m_shaders[1] = createShaderModule(m_device, bindless ? kTerrainBindless_terrainDepthNormalFragment : kTerrain_terrainDepthNormalFragment, "terrainDepthNormalFragment");
    m_shaders[2] = createShaderModule(m_device, kTerrain_terrainShadowFragment, "terrainShadowFragment");
    m_shaders[3] = createShaderModule(m_device, bindless ? kTerrainBindless_terrainForwardFragment : kTerrain_terrainForwardFragment, "terrainForwardFragment");

    GraphicsPipelineDesc desc;
    desc.layout = m_pipelineLayout;
    desc.vertex = m_shaders[0];
    desc.fragment = m_shaders[1];
    desc.colorTargets = {&kNormalTarget, 1};
    desc.depth = depthTest(kDepthFormat, true);
    desc.debugName = "Terrain (depth + normals)";
    const bool depthReady = m_depthNormal.create(m_device, desc);
    desc.fragment = m_shaders[2];
    desc.colorTargets = {};
    desc.depth = shadowDepth(m_device);
    desc.debugName = "Terrain (shadow)";
    m_shadow = createGraphicsPipeline(m_device, desc);
    desc.fragment = m_shaders[3];
    desc.colorTargets = kSceneTargets;
    desc.depth = depthTest(kDepthFormat, false);
    desc.debugName = "Terrain";
    const bool forwardReady = m_forward.create(m_device, desc);
    if (!depthReady || !m_shadow || !forwardReady) {
        NT_LOG_ERROR("Render", "Terrain: pipelines could not be created");
        shutdown();
        return false;
    }
    return true;
}

void TerrainRenderer::shutdown() {
    if (!m_device) return;
    if (m_cameraGroup) destroyBindGroup(m_device, m_cameraGroup);
    if (m_shadowGroup) destroyBindGroup(m_device, m_shadowGroup);
    if (m_arrayGroup) destroyBindGroup(m_device, m_arrayGroup);
    Pipeline* pipelines[] = {m_shadow};
    m_depthNormal.destroy(m_device);
    m_forward.destroy(m_device);
    for (Pipeline* p : pipelines) {
        if (p) destroyPipeline(m_device, p);
    }
    for (ShaderModule*& s : m_shaders) {
        if (s) destroyShaderModule(m_device, s);
        s = nullptr;
    }
    if (m_pipelineLayout) destroyPipelineLayout(m_device, m_pipelineLayout);
    if (m_layout) destroyBindGroupLayout(m_device, m_layout);
    if (m_arrayLayout) destroyBindGroupLayout(m_device, m_arrayLayout);
    if (m_heightmap) destroyTexture(m_device, m_heightmap);
    if (m_splat) destroyTexture(m_device, m_splat);
    if (m_holes) destroyTexture(m_device, m_holes);
    m_splat = m_holes = nullptr;
    m_cameraGroup = m_shadowGroup = nullptr;
    m_shadow = nullptr;
    m_pipelineLayout = nullptr;
    m_layout = nullptr;
    m_heightmap = nullptr;
    m_heights.clear();
    m_minMax.clear();
    m_resolution = 0;
    m_device = nullptr;
}

bool TerrainRenderer::setTerrain(const TerrainDesc& desc) {
    const u32 res = desc.resolution;
    if (res < 3 || !isPowerOfTwo(res - 1) || !desc.heights) {
        NT_LOG_ERROR("Render", "Terrain: the heightmap must be 2^n + 1 samples per side (got %u)", res);
        return false;
    }
    m_desc = desc;
    m_desc.heights = nullptr;
    m_desc.patchResolution = clamp(desc.patchResolution, 2u, 128u);
    if (!isPowerOfTwo(m_desc.patchResolution)) m_desc.patchResolution = 32;
    m_resolution = res;
    m_heights.resize(res * res);
    for (u32 i = 0; i < res * res; ++i) m_heights[i] = desc.heights[i];

    // Leaves cover at least patchResolution samples; at most kMaxLevels levels.
    u32 leafSamples = min(m_desc.patchResolution, res - 1);
    while ((res - 1) / leafSamples > (1u << (kMaxLevels - 1))) leafSamples *= 2;
    const u32 leaves = (res - 1) / leafSamples;
    m_levels = 1;
    while ((1u << (m_levels - 1)) < leaves) ++m_levels;
    // Levels meet without cracks only where a node lies between the end of its level and the place where the next one begins to
    // morph, with its diagonal and some height.
    const f32 leaf = m_desc.size / static_cast<f32>(1u << (m_levels - 1)), least = leaf * 1.8f / clamp(m_desc.morphStart, 0.3f, 0.95f);
    for (u32 l = 0; l < kMaxLevels; ++l) m_ranges[l] = max(m_desc.lodDistance, least) * static_cast<f32>(1u << l);
    m_ranges[m_levels - 1] = 1e9f; // the root is always in range

    if (m_heightmap) destroyTexture(m_device, m_heightmap);
    TextureDesc t;
    t.format = Format::R32Float;
    t.width = t.height = res;
    t.usage = TextureUsage::Sampled | TextureUsage::CopyDest;
    t.debugName = "Terrain heightmap";
    m_heightmap = createTexture(m_device, t);
    if (!m_heightmap) return false;
    uploadTexture(m_device, m_heightmap, 0, 0, 1, m_heights.data());
    setSplat(desc.splat, desc.moreSplat);
    setHoles(desc.holes);
    m_minMax.clear();
    m_minMax.resize(m_levels);
    buildMinMax(0, 0, res - 1, res - 1);
    return true;
}

void TerrainRenderer::updateHeights(u32 x, u32 z, u32 width, u32 depth, const f32* heights) {
    if (!valid()) return;
    for (u32 row = 0; row < depth && z + row < m_resolution; ++row) {
        for (u32 col = 0; col < width && x + col < m_resolution; ++col) m_heights[(z + row) * m_resolution + x + col] = heights[row * width + col];
    }
    uploadTexture(m_device, m_heightmap, 0, 0, 1, m_heights.data());
    buildMinMax(x, z, min(x + width, m_resolution - 1), min(z + depth, m_resolution - 1));
}

// The second four weights are to the right of the first: a texture of their own would be one more to bind.
void TerrainRenderer::setSplat(const u8* rgba, const u8* more) {
    if (!m_device || m_resolution == 0) return;
    const u32 size = rgba ? m_resolution : 1, across = rgba && more ? 2 * size : size;
    Array<u8> both;
    if (across > size) {
        both.resize(across * size * 4);
        for (u32 z = 0; z < size; ++z) {
            __builtin_memcpy(both.data() + z * across * 4, rgba + z * size * 4, size * 4);
            __builtin_memcpy(both.data() + (z * across + size) * 4, more + z * size * 4, size * 4);
        }
        rgba = both.data();
    }
    const TextureDesc* current = m_splat ? &textureDesc(m_splat) : nullptr;
    if (!current || current->width != across || current->height != size) {
        if (m_splat) destroyTexture(m_device, m_splat);
        TextureDesc t;
        t.format = Format::RGBA8Unorm;
        t.width = across, t.height = size;
        t.usage = TextureUsage::Sampled | TextureUsage::CopyDest;
        t.debugName = "Terrain splat";
        m_splat = createTexture(m_device, t);
    }
    const u8 none[4] = {255, 0, 0, 0};
    uploadTexture(m_device, m_splat, 0, 0, 1, rgba ? rgba : none);
    m_hasSplat = rgba != nullptr, m_hasMore = across > size;
}

void TerrainRenderer::setLayers(const TerrainMaterial (&layers)[kTerrainLayers]) {
    for (u32 i = 0; i < kTerrainLayers; ++i) m_desc.layers[i] = layers[i];
}

void TerrainRenderer::setHoles(const u8* holes) {
    if (!m_device || m_resolution == 0) return;
    const u32 size = holes ? m_resolution - 1 : 1;
    const TextureDesc* current = m_holes ? &textureDesc(m_holes) : nullptr;
    if (!current || current->width != size) {
        if (m_holes) destroyTexture(m_device, m_holes);
        TextureDesc t;
        t.format = Format::R8Unorm;
        t.width = t.height = size;
        t.usage = TextureUsage::Sampled | TextureUsage::CopyDest;
        t.debugName = "Terrain holes";
        m_holes = createTexture(m_device, t);
    }
    Array<u8> cells;
    cells.resize(size * size);
    for (u32 i = 0; i < cells.size(); ++i) cells[i] = holes && holes[i] ? 255 : 0;
    uploadTexture(m_device, m_holes, 0, 0, 1, cells.data());
    m_hasHoles = holes != nullptr;
}

// Min and max heights per node, bottom-up; only nodes overlapping [x0, x1] x [z0, z1] (samples) change.
void TerrainRenderer::buildMinMax(u32 x0, u32 z0, u32 x1, u32 z1) {
    const u32 leaves = 1u << (m_levels - 1);
    const u32 leafSamples = (m_resolution - 1) / leaves;
    for (u32 level = 0; level < m_levels; ++level) {
        const u32 nodes = leaves >> level;
        Array<Vec2>& mm = m_minMax[level];
        if (mm.size() != nodes * nodes) {
            mm.resize(nodes * nodes);
            x0 = z0 = 0;
            x1 = z1 = m_resolution - 1;
        }
        const u32 samples = leafSamples << level;
        const u32 nx0 = min(x0 / samples, nodes - 1), nz0 = min(z0 / samples, nodes - 1);
        const u32 nx1 = min(x1 / samples, nodes - 1), nz1 = min(z1 / samples, nodes - 1);
        for (u32 nz = nz0; nz <= nz1; ++nz) {
            for (u32 nx = nx0; nx <= nx1; ++nx) {
                Vec2 range{kMaxF32, -kMaxF32};
                if (level == 0) {
                    for (u32 z = nz * samples; z <= (nz + 1) * samples; ++z) {
                        for (u32 x = nx * samples; x <= (nx + 1) * samples; ++x) {
                            const f32 h = m_heights[z * m_resolution + x];
                            range.x = min(range.x, h);
                            range.y = max(range.y, h);
                        }
                    }
                } else {
                    const Array<Vec2>& below = m_minMax[level - 1];
                    const u32 childNodes = nodes * 2;
                    for (u32 c = 0; c < 4; ++c) {
                        const Vec2 child = below[(nz * 2 + c / 2) * childNodes + nx * 2 + c % 2];
                        range.x = min(range.x, child.x);
                        range.y = max(range.y, child.y);
                    }
                }
                mm[nz * nodes + nx] = range;
            }
        }
    }
}

f32 TerrainRenderer::sample(i32 x, i32 z) const {
    const i32 last = static_cast<i32>(m_resolution) - 1;
    x = clamp(x, 0, last);
    z = clamp(z, 0, last);
    return m_heights[static_cast<u32>(z) * m_resolution + static_cast<u32>(x)];
}

f32 TerrainRenderer::heightAt(f32 x, f32 z) const {
    if (!valid()) return 0.0f;
    const f32 scale = static_cast<f32>(m_resolution - 1) / m_desc.size;
    const f32 gx = (x - m_desc.origin.x) * scale;
    const f32 gz = (z - m_desc.origin.z) * scale;
    const i32 ix = static_cast<i32>(floor(gx));
    const i32 iz = static_cast<i32>(floor(gz));
    const f32 fx = gx - static_cast<f32>(ix);
    const f32 fz = gz - static_cast<f32>(iz);
    const f32 a = lerp(sample(ix, iz), sample(ix + 1, iz), fx);
    const f32 b = lerp(sample(ix, iz + 1), sample(ix + 1, iz + 1), fx);
    return m_desc.origin.y + lerp(a, b, fz) * m_desc.heightScale;
}

Vec3 TerrainRenderer::normalAt(f32 x, f32 z) const {
    const f32 texel = m_desc.size / static_cast<f32>(max(m_resolution, 2u) - 1);
    const f32 l = heightAt(x - texel, z), r = heightAt(x + texel, z);
    const f32 d = heightAt(x, z - texel), u = heightAt(x, z + texel);
    return normalize(Vec3{l - r, 2.0f * texel, d - u});
}

Aabb TerrainRenderer::nodeBox(u32 level, u32 nx, u32 nz) const {
    const u32 nodes = (1u << (m_levels - 1)) >> level;
    const f32 size = m_desc.size / static_cast<f32>(nodes);
    const Vec2 mm = m_minMax[level][nz * nodes + nx];
    return Aabb{Vec3{m_desc.origin.x + nx * size, m_desc.origin.y + mm.x * m_desc.heightScale, m_desc.origin.z + nz * size},
                Vec3{m_desc.origin.x + (nx + 1) * size, m_desc.origin.y + mm.y * m_desc.heightScale, m_desc.origin.z + (nz + 1) * size}};
}

// CDLOD selection: true when the node's area is handled (drawn by it or its children, or culled).
bool TerrainRenderer::selectNode(u32 level, u32 nx, u32 nz, Vec3 camera, const Frustum* frustum, Array<Node>& out) const {
    const Aabb box = nodeBox(level, nx, nz);
    if (!boxTouchesSphere(box, camera, m_ranges[level])) return false;
    if (frustum && !boxInFrustum(*frustum, box)) return true;
    const f32 size = box.max.x - box.min.x;
    if (level == 0 || !boxTouchesSphere(box, camera, m_ranges[level - 1])) {
        out.push(Node{box.min.x, box.min.z, size, static_cast<f32>(level)});
        return true;
    }
    for (u32 c = 0; c < 4; ++c) {
        const u32 cx = nx * 2 + c % 2, cz = nz * 2 + c / 2;
        if (!selectNode(level - 1, cx, cz, camera, frustum, out)) {
            // Beyond the finer level's range: the child's area at this level's detail.
            const Aabb child = nodeBox(level - 1, cx, cz);
            out.push(Node{child.min.x, child.min.z, size * 0.5f, static_cast<f32>(level)});
        }
    }
    return true;
}

void TerrainRenderer::select(u32 level, u32 nx, u32 nz, Vec3 camera, const Frustum* frustum, Array<Node>& out) const {
    if (!selectNode(level, nx, nz, camera, frustum, out)) {
        const Aabb box = nodeBox(level, nx, nz);
        out.push(Node{box.min.x, box.min.z, box.max.x - box.min.x, static_cast<f32>(level)});
    }
}

void TerrainRenderer::prepare(FeatureContext& context) {
    if (!valid()) return;
    const Vec3 camera = context.view->position;
    Array<Node> cameraNodes, shadowNodes;
    select(m_levels - 1, 0, 0, camera, &context.view->frustum, cameraNodes);
    if (m_desc.castShadows) select(m_levels - 1, 0, 0, camera, nullptr, shadowNodes);
    m_cameraNodes = cameraNodes.size();
    m_shadowNodes = shadowNodes.size();

    TerrainParams p{};
    p.origin = Vec4{m_desc.origin.x, m_desc.origin.y, m_desc.origin.z, m_desc.size};
    p.heightmap = Vec4{static_cast<f32>(m_resolution), m_desc.heightScale, 0, 0};
    p.lod = Vec4{static_cast<f32>(m_desc.patchResolution), clamp(m_desc.morphStart, 0.0f, 0.95f), static_cast<f32>(m_levels), 0};
    p.ranges[0] = Vec4{m_ranges[0], m_ranges[1], m_ranges[2], m_ranges[3]};
    p.ranges[1] = Vec4{m_ranges[4], m_ranges[5], m_ranges[6], m_ranges[7]};
    auto material = [](const TerrainMaterial& m) { return Vec4{m.color.r, m.color.g, m.color.b, m.roughness}; };
    p.grass = material(m_desc.grass);
    p.rock = material(m_desc.rock);
    p.snow = material(m_desc.snow);
    p.material = Vec4{m_desc.snowHeight, m_desc.snowBlend, m_desc.rockSlopeStart, m_desc.rockSlopeEnd};
    p.heightmap.z = m_hasSplat ? m_hasMore ? 2.0f : 1.0f : 0.0f;
    p.heightmap.w = m_hasHoles ? 1.0f : 0.0f;
    // Textures are as fine as the ground below the camera needs them.
    TexturePool& pool = context.scene->textures();
    const f32 above = max(camera.y - heightAt(camera.x, camera.z), 1.5f);
    const f32 pixelsPerMeter = static_cast<f32>(context.height) * 0.5f * abs(context.view->projection.columns[1].y) / above;
    for (u32 i = 0; i < kTerrainLayers; ++i) {
        const TerrainMaterial& layer = m_desc.layers[i];
        const f32 tiling = max(layer.tiling, 0.01f);
        p.layers[i] = material(layer);
        p.layerTextures[i][0] = pool.gpuIndex(layer.colorTexture);
        p.layerTextures[i][1] = pool.gpuIndex(layer.normalTexture);
        p.layerTextures[i][2] = __builtin_bit_cast(u32, tiling);
        const TextureId used[] = {layer.colorTexture, layer.normalTexture};
        for (const TextureId id : used) {
            if (m_hasSplat && pool.isStreamed(id)) pool.want(id, log2(static_cast<f32>(pool.fullSize(id)) / (tiling * max(pixelsPerMeter, 1e-3f))));
        }
    }
    m_params = allocateTransient(m_device, sizeof(p), 256);
    if (!m_params.cpu) return;
    __builtin_memcpy(m_params.cpu, &p, sizeof(p));

    auto upload = [&](const Array<Node>& nodes, BindGroup*& group, const char* name) {
        if (group) destroyBindGroup(m_device, group);
        group = nullptr;
        const u32 count = max(nodes.size(), 1u);
        const TransientAllocation data = allocateTransient(m_device, count * sizeof(Node), 256);
        if (!data.cpu) return;
        if (!nodes.empty()) __builtin_memcpy(data.cpu, nodes.data(), nodes.size() * sizeof(Node));
        const BindGroupEntry entries[] = {bufferEntry(0, m_params.buffer, m_params.offset, sizeof(TerrainParams)), textureEntry(1, textureView(m_heightmap)),
                                          bufferEntry(2, data.buffer, data.offset, count * sizeof(Node)), textureEntry(3, textureView(m_splat)),
                                          textureEntry(4, textureView(m_holes))};
        group = createBindGroup(m_device, {m_layout, entries, name});
    };
    if (m_arrayLayout) {
        if (m_arrayGroup) destroyBindGroup(m_device, m_arrayGroup);
        BindGroupEntry arrays[TexturePool::kSizes];
        for (u32 i = 0; i < TexturePool::kSizes; ++i) arrays[i] = textureEntry(i, pool.arrayView(true, i));
        m_arrayGroup = createBindGroup(m_device, {m_arrayLayout, arrays, "Terrain textures"});
    }
    upload(cameraNodes, m_cameraGroup, "Terrain nodes");
    if (m_desc.castShadows) upload(shadowNodes, m_shadowGroup, "Terrain nodes (shadows)");
}

void TerrainRenderer::draw(FeatureContext& context, Pipeline* pipeline, bool shadowNodes, u32 shadowLayer, u32 mode) {
    BindGroup* group = shadowNodes ? m_shadowGroup : m_cameraGroup;
    const u32 count = shadowNodes ? m_shadowNodes : m_cameraNodes;
    if (!valid() || !group || count == 0) return;
    CommandList* cmd = context.commands;
    cmdBindPipeline(cmd, pipeline);
    cmdBindGroup(cmd, 0, context.frameGroup);
    cmdBindGroup(cmd, 1, context.sceneGroup);
    cmdBindGroup(cmd, 2, group);
    cmdBindGroup(cmd, 3, m_arrayLayout ? m_arrayGroup : bindlessGroup(m_device));
    cmdPushConstants(cmd, TerrainPush{shadowLayer, mode, {}});
    const u32 n = m_desc.patchResolution;
    cmdDraw(cmd, n * n * 6, count);
}

void TerrainRenderer::depthNormal(FeatureContext& context) { draw(context, m_depthNormal.get(m_device, context.samples), false, 0, 0); }
void TerrainRenderer::shadow(FeatureContext& context) { draw(context, m_shadow, true, context.shadowLayer, 1); }
void TerrainRenderer::opaque(FeatureContext& context) { draw(context, m_forward.get(m_device, context.samples), false, 0, 0); }

} // namespace nt::render
