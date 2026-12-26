#pragma once

// Heightmap terrain rendering with CDLOD (continuous distance-dependent level of detail): a
// quadtree over the heightmap selects nodes by distance to the camera, each node draws one
// instanced grid patch, and vertices morph smoothly toward the coarser level near the end of
// their range (no cracks, no popping). Normals and a slope/height material blend (grass, rock,
// snow) are computed per pixel. Draws in the depth prepass, the shadow maps and the opaque pass.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Math/Geometry.h>
#include <Nothonics/Render/RenderFeature.h>
#include <Nothonics/Render/TexturePool.h>

namespace nt::render {

class Renderer;

struct TerrainMaterial {
    LinearColor color{0.3f, 0.4f, 0.2f, 1};
    f32 roughness = 0.9f;
    // For painted layers: textures of the scene, repeated every `tiling` meters. The color texture (sRGB) is multiplied
    // with the color; the normal texture is used only with bindless resources (not on the Web).
    TextureId colorTexture = kNoTexture;
    TextureId normalTexture = kNoTexture;
    f32 tiling = 4.0f;
};

inline constexpr u32 kTerrainLayers = 8;

struct TerrainDesc {
    u32 resolution = 0;           // heightmap samples per side: 2^n + 1 (257, 513, 1025, ...)
    const f32* heights = nullptr; // resolution * resolution, rows along +z, in [0, 1] (times heightScale)
    Vec3 origin{};                // the terrain's minimum corner (x, base height, z)
    f32 size = 512.0f;            // world extent along x and z
    f32 heightScale = 64.0f;
    u32 patchResolution = 32;     // grid quads per node side
    f32 lodDistance = 24.0f;      // range of the finest level (at least about 2.5 patches); each coarser level doubles it
    f32 morphStart = 0.7f;        // where in a level's range vertices start to morph
    TerrainMaterial grass{{0.18f, 0.27f, 0.08f, 1}, 0.9f};
    TerrainMaterial rock{{0.32f, 0.29f, 0.26f, 1}, 0.8f};
    TerrainMaterial snow{{0.85f, 0.87f, 0.9f, 1}, 0.5f};
    f32 snowHeight = 48.0f; // above the base height
    f32 snowBlend = 6.0f;
    f32 rockSlopeStart = 0.22f; // 1 - normal.y
    f32 rockSlopeEnd = 0.4f;
    bool castShadows = true;
    // Painted material layers (terrain::SplatMap::packRgba): resolution^2 RGBA8 weights of the first four layers below, and
    // of the others. Null: the slope/height blend of grass, rock and snow above.
    const u8* splat = nullptr;
    const u8* moreSplat = nullptr;
    TerrainMaterial layers[kTerrainLayers] = {{{0.18f, 0.27f, 0.08f, 1}, 0.9f}, {{0.32f, 0.29f, 0.26f, 1}, 0.8f}, {{0.85f, 0.87f, 0.9f, 1}, 0.5f}, {{0.4f, 0.3f, 0.2f, 1}, 0.9f}};
    // Holes: (resolution - 1)^2 cells, nonzero cells are not drawn (caves, tunnels). Null: none.
    const u8* holes = nullptr;
};

class TerrainRenderer : public RenderFeature {
public:
    bool initialize(Renderer& renderer);
    void shutdown();

    // Replaces the terrain (copies the heights). False when the resolution is not 2^n + 1.
    bool setTerrain(const TerrainDesc& desc);
    // Rewrites a rectangle of heights (sculpting): `heights` is width * depth samples.
    void updateHeights(u32 x, u32 z, u32 width, u32 depth, const f32* heights);
    // Replaces the splat weights (resolution^2 RGBA8; null returns to the automatic blend), `more` for layers from the fifth on.
    void setSplat(const u8* rgba, const u8* more = nullptr);
    // Changes how the painted layers look.
    void setLayers(const TerrainMaterial (&layers)[kTerrainLayers]);
    // Replaces the holes ((resolution - 1)^2 cells; null removes them).
    void setHoles(const u8* holes);
    // The terrain height (world units) at world x, z (bilinear), and the surface normal.
    f32 heightAt(f32 x, f32 z) const;
    Vec3 normalAt(f32 x, f32 z) const;
    bool valid() const { return m_resolution != 0; }
    const TerrainDesc& desc() const { return m_desc; }
    u32 levels() const { return m_levels; }
    u32 visibleNodes() const { return m_cameraNodes; } // last frame

    void shiftOrigin(Vec3 offset) override { m_desc.origin -= offset; }
    void prepare(FeatureContext& context) override;
    void depthNormal(FeatureContext& context) override;
    void shadow(FeatureContext& context) override;
    void opaque(FeatureContext& context) override;
    bool castsShadows() const override { return valid() && m_desc.castShadows; }

private:
    struct Node {
        f32 x, z, size, level;
    };
    void select(u32 level, u32 nx, u32 nz, Vec3 camera, const Frustum* frustum, Array<Node>& out) const;
    bool selectNode(u32 level, u32 nx, u32 nz, Vec3 camera, const Frustum* frustum, Array<Node>& out) const;
    Aabb nodeBox(u32 level, u32 nx, u32 nz) const;
    void buildMinMax(u32 x0, u32 z0, u32 x1, u32 z1);
    void draw(FeatureContext& context, rhi::Pipeline* pipeline, bool shadowNodes, u32 shadowLayer, u32 mode);
    f32 sample(i32 x, i32 z) const;

    rhi::Device* m_device = nullptr;
    rhi::BindGroupLayout* m_layout = nullptr;
    rhi::BindGroupLayout* m_arrayLayout = nullptr; // the scene's texture arrays, without bindless
    rhi::BindGroup* m_arrayGroup = nullptr;
    rhi::PipelineLayout* m_pipelineLayout = nullptr;
    rhi::ShaderModule* m_shaders[4] = {};
    ScenePipeline m_depthNormal;
    rhi::Pipeline* m_shadow = nullptr;
    ScenePipeline m_forward;
    rhi::Texture* m_heightmap = nullptr;
    rhi::Texture* m_splat = nullptr;
    rhi::Texture* m_holes = nullptr;
    bool m_hasSplat = false, m_hasMore = false;
    bool m_hasHoles = false;

    TerrainDesc m_desc;
    Array<f32> m_heights;
    u32 m_resolution = 0;
    u32 m_levels = 0;          // level 0: the finest (leaf nodes of patchResolution samples)
    Array<Array<Vec2>> m_minMax; // per level: min and max height of each node (world units)
    f32 m_ranges[8] = {};

    // This frame's selection.
    rhi::TransientAllocation m_params{};
    rhi::TransientAllocation m_nodes{};       // camera nodes, then shadow nodes
    u32 m_cameraNodes = 0;
    u32 m_shadowNodes = 0;
    rhi::BindGroup* m_cameraGroup = nullptr;
    rhi::BindGroup* m_shadowGroup = nullptr;
};

} // namespace nt::render
