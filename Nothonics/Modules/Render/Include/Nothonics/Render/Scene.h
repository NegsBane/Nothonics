#pragma once

// What the renderer draws: mesh instances with materials, lights, decals, the sun and sky, fog,
// reflection probes and the material textures. CPU-side state is mirrored to GPU buffers
// incrementally (only what changed is uploaded).

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Math/Matrix.h>
#include <Nothonics/Render/GpuTypes.h>
#include <Nothonics/Render/Image.h>
#include <Nothonics/Render/MaterialShader.h>
#include <Nothonics/Render/Mesh.h>
#include <Nothonics/Render/TexturePool.h>

namespace nt::render {

using MaterialId = u32;
using InstanceId = u32;
using LightId = u32;
using DecalId = u32;
inline constexpr u32 kInvalidId = 0xFFFFFFFFu;

// What a material is to somebody who draws it (ArtStyle.h). The realistic style makes no difference between them.
enum class Drawn : u8 {
    Shapes, // its picture, as a few flat shapes
    Plain,  // one color: cloth, polished metal. With a picture of tufts: the folds in it
    Skin,   // one color, one light tone and one of shadow. With a picture of tufts: the lines of a face
    Eye,    // white, iris and pupil around the middle of the picture (the engine's eyes have it there); lit from both sides
    Hair,   // tufts, with a band of light around the head
};

struct MaterialDesc {
    LinearColor baseColor{1, 1, 1, 1};
    LinearColor emissive{0, 0, 0, 1};
    f32 emissiveIntensity = 1.0f; // nits-like scale of `emissive`
    f32 metallic = 0.0f;
    f32 roughness = 0.5f;
    f32 normalScale = 1.0f;
    f32 occlusionStrength = 1.0f;
    f32 alphaCutoff = 0.5f;
    f32 uvScale = 1.0f;
    TextureId baseColorTexture = kNoTexture;  // sRGB; alpha is opacity
    TextureId normalTexture = kNoTexture;     // data, OpenGL style (green up)
    TextureId metalRoughTexture = kNoTexture; // data: occlusion r, roughness g, metallic b
    TextureId emissiveTexture = kNoTexture;   // sRGB
    // Data, for hair and fur in drawn styles (ArtStyle.h), laid out as the base color: tufts that lie as the hairs do. r: how
    // dark or light a tuft is, g: chance, the same all over a tuft, b: the line along its point. With an alpha of 0.5 the whole
    // coat is painted (marks, scales, feathers): r is how bright it is drawn, 2^(8 r - 7.5). 0.25: and it is bare skin, with one
    // border between light and shadow; 0.125: a face, whose shadow is only where it is turned away. For Drawn::Hair with holes
    // cut out (alphaTest), its alpha is the shape of the locks. For Drawn::Skin: r: distance to lines, g: to the lips, b: blush
    // and beard
    TextureId tuftTexture = kNoTexture;
    bool alphaTest = false;
    bool transparent = false;
    bool unlit = false;
    bool doubleSided = false; // draws the back of its triangles too
    bool leaf = false;        // and lights the back like the front: for leaves and hair, whose normals say where the whole bush looks
    bool plant = false;       // leaves, needles, grass, flowers: drawn styles (ArtStyle.h) make a few big shapes of them, without lines inside
    bool ground = false;      // grass seen from above, earth, sand, snow: drawn styles make them broad and calm
    bool water = false;       // a river, a pond, what stands in a basin: made by waterSheet() (Water.h), and transparent. The WaterRenderer draws it
    Drawn drawn = Drawn::Shapes;
    // A shader of its own (Renderer::addMaterialShader) and what it reads (GpuMaterial in Common.slang).
    MaterialShaderId shader = kStandardShader;
    Vec4 custom[4]{};
    TextureId customTextures[4] = {kNoTexture, kNoTexture, kNoTexture, kNoTexture}; // skin without a shader of its own: the first is a normal map for drawn styles
    f32 displacement = 0.0f; // how far the shader moves vertices at most (meters), for culling
};

struct LightDesc {
    gpu::LightType type = gpu::LightType::Point;
    Vec3 position{};
    Vec3 direction{0, -1, 0};
    LinearColor color{1, 1, 1, 1};
    f32 intensity = 100.0f;  // candela (point, spot, area) or lux (directional)
    f32 range = 10.0f;       // influence radius
    f32 innerAngle = 0.4f;   // spot: radians from the axis where falloff starts
    f32 outerAngle = 0.6f;   // spot: where it reaches zero
    f32 radius = 0.0f;       // sphere area light radius, rect light half width
    f32 height = 0.0f;       // rect light half height
    bool castShadows = false;
    // Its light on things that do not move is computed before, with that of the bounces. As soon as the scene has baked
    // light it costs nothing anymore, but things that move get it from light probes, without shadows of their own.
    bool baked = false;
};

struct BakedLight; // LightBaker.h

struct DecalDesc {
    Mat4 transform;         // unit box [-0.5, 0.5]^3 to world; the decal projects along its -Y
    LinearColor color{1, 1, 1, 1}; // tint, alpha = opacity
    u32 texture = 0;        // layer of the decal atlas
    f32 roughness = -1.0f;  // < 0 keeps the surface's
    f32 normalFade = 0.5f;
};

struct SunDesc {
    Vec3 direction = normalize(Vec3{0.3f, 0.8f, 0.4f}); // towards the sun
    LinearColor color{1, 0.98f, 0.95f, 1};
    f32 illuminance = 100000.0f; // lux at noon
    f32 angularRadius = 0.0047f; // radians
};

// What lights the sky, where that is not the `sun` that lights the ground. At dusk a sun that has set still does, and the
// moon does already; which of the two shines on the ground changes while neither of them does. Not for a skybox.
struct SkyLights {
    bool own = false;  // false: the scene's sun, alone
    SunDesc lights[2]; // both may be below the horizon. The first is the brighter one by day
};

struct AtmosphereDesc {
    Vec3 rayleighScattering{5.802e-3f, 13.558e-3f, 33.1e-3f}; // per km
    f32 rayleighScaleHeight = 8.0f;
    Vec3 mieScattering{3.996e-3f, 3.996e-3f, 3.996e-3f};
    f32 mieScaleHeight = 1.2f;
    Vec3 mieAbsorption{4.4e-3f, 4.4e-3f, 4.4e-3f};
    f32 mieAnisotropy = 0.8f;
    Vec3 ozoneAbsorption{0.650e-3f, 1.881e-3f, 0.085e-3f};
    f32 ozoneCenter = 25.0f;
    f32 ozoneWidth = 30.0f;
    LinearColor groundAlbedo{0.3f, 0.3f, 0.3f, 1};
    f32 bottomRadius = 6360.0f;
    f32 topRadius = 6460.0f;
    f32 sunDiscIntensity = 1.0f;
    // Whether the picture shows the planet's bare ground where nothing covers it below the horizon. Off, it shows the haze of
    // the horizon there: right where the game's own ground or sea ends before the eye does. The light stays the same.
    bool groundVisible = true;
};

struct FogDesc {
    bool enabled = false;
    f32 density = 0.02f;
    f32 heightFalloff = 0.2f;
    f32 baseHeight = 0.0f;
    f32 maxOpacity = 1.0f;
    LinearColor color{0.5f, 0.6f, 0.7f, 1}; // radiance (nits) of thick fog without the sun, which adds its own light: some 1000 by day
    f32 anisotropy = 0.6f;
    bool volumetric = false; // froxel volumetric fog with light shafts
};

// A picture of the surroundings instead of the computed sky (Scene::setSkybox). It lights the scene like the sky does, except
// for the sun: point `sun` at the one in the picture, or set its illuminance to 0.
struct SkyboxDesc {
    f32 intensity = 1.0f; // radiance (nits) for 1 in the picture
    f32 rotation = 0.0f;  // radians around the vertical axis
    LinearColor tint{1, 1, 1, 1};
};

// How instances with an outline look (Scene::setInstanceOutline). Drawn over the finished picture.
struct OutlineStyle {
    LinearColor color{1.0f, 0.6f, 0.1f, 1}; // alpha: opacity
    f32 width = 2.0f;  // pixels, up to 5
    f32 hidden = 0.3f; // opacity where something else is in front, 0 to 1
    f32 fill = 0.0f;   // opacity over the instance itself
};
inline constexpr u32 kOutlineStyles = 8; // number 0: no outline

// A box-projected reflection probe, captured from the scene on request.
struct ReflectionProbeDesc {
    Vec3 position{};
    Vec3 boxMin{-5, -5, -5}; // influence box (world)
    Vec3 boxMax{5, 5, 5};
    f32 intensity = 1.0f;
};

class Scene {
public:
    struct Desc {
        u32 maxInstances = 65536;
        u32 maxMaterials = 4096;
        u32 maxDecals = 256;
        u32 decalTextureSize = 256;
        u32 maxDecalTextures = 16;
        MeshPool::Desc meshes;
        TexturePool::Desc textures;
    };

    Scene();
    ~Scene();
    bool initialize(rhi::Device* device, const Desc& desc);
    void shutdown();

    // --- Content -------------------------------------------------------------------------------
    MeshPool& meshes() { return m_meshes; }
    MeshId addMesh(const geometry::Mesh& mesh, const char* name = nullptr, Span<const geometry::MeshLod> lods = {}) { return m_meshes.add(mesh, name, lods); }

    // `srgb` for colors (base color, emissive), not for data (normals, roughness). See TexturePool for
    // other formats.
    TexturePool& textures() { return m_textures; }
    // Somebody one can see through, by leaving out pixels, so that depth and shadows stay right: `clear` evenly (0 to 1); `spirit`:
    // most in the middle and towards the ground, pale, with a shine at the edges. 0, 0: solid again
    void setGhostly(InstanceId id, f32 clear, f32 spirit);
    TextureId addTexture(const Image& image, bool srgb, const char* name = nullptr) { return m_textures.add(image, srgb, name); }
    TextureId addTexture(const asset::Texture& texture, const char* name = nullptr) { return m_textures.add(texture, name); }
    // Materials that still use the texture continue without it.
    void removeTexture(TextureId id);
    u32 addDecalTexture(const Image& image);

    MaterialId addMaterial(const MaterialDesc& desc);
    void setMaterial(MaterialId id, const MaterialDesc& desc);
    void removeMaterial(MaterialId id); // no instance may use it anymore
    const MaterialDesc& material(MaterialId id) const { return m_materials[id]; }
    bool usesShader(MaterialShaderId shader) const; // a material of this scene does
    bool hasWater() const;                          // a material of this scene is water

    // An instance of a mesh with several parts takes one slot per part, linked by nextPart(). Its id is that
    // of the first; every function here takes that id and affects all parts.
    InstanceId addInstance(MeshId mesh, MaterialId material, const Mat4& transform, bool castShadows = true) {
        return addInstance(mesh, Span<const MaterialId>(&material, 1), transform, castShadows);
    }
    // materials[Submesh::material] for each part; the last one for parts beyond the list.
    InstanceId addInstance(MeshId mesh, Span<const MaterialId> materials, const Mat4& transform, bool castShadows = true);
    InstanceId nextPart(InstanceId id) const { return m_nextPart[id]; } // kInvalidId after the last
    void setTransform(InstanceId id, const Mat4& transform);
    // Somebody's body or clothes, people and creatures: pixel art keeps them readable however small they are (Mesh.slang).
    // SkinningSystem says it of everything that bones move.
    void setFigure(InstanceId id);
    // A thing that would hide the one whom the camera follows is seen through where it does: RenderSettings::yieldTo. For what
    // stands about and is thin, as tents, arches and posts. A camera that sees through it may also pass it: Engine::yieldingLayers
    void setYields(InstanceId id);
    void setInstanceMaterial(InstanceId id, MaterialId material);
    void setInstanceMaterials(InstanceId id, Span<const MaterialId> materials);
    // Which layers (bits) the instance is in; views draw those of RenderView::layers. New instances are in
    // layer 0. Instances outside a view's layers still cast shadows in it.
    void setInstanceLayers(InstanceId id, u32 layers);
    u32 instanceLayers(InstanceId id) const { return m_gpuInstances[id].flags >> gpu::kInstanceLayerShift; }
    // Outlines the instance in one of `outlines` (1 to 7; 0 for none): selections, things to interact with.
    void setInstanceOutline(InstanceId id, u32 style);
    u32 instanceOutline(InstanceId id) const { return (m_gpuInstances[id].flags >> gpu::kInstanceOutlineShift) % kOutlineStyles; }
    u32 outlinedInstances() const { return m_outlined; }
    void removeInstance(InstanceId id);
    void shiftOrigin(Vec3 offset); // see Renderer::shiftOrigin
    const Mat4& transform(InstanceId id) const { return m_transforms[id]; }
    u32 instanceCapacity() const { return m_desc.maxInstances; }
    u32 instanceHighWater() const { return m_instanceHighWater; } // instance slots in use are below this
    bool instanceAlive(InstanceId id) const { return id < m_instanceHighWater && m_instanceAlive[id]; }
    bool instanceCastsShadows(InstanceId id) const { return (m_gpuInstances[id].flags & gpu::kInstanceCastShadow) != 0; }
    MeshId instanceMesh(InstanceId id) const { return m_gpuInstances[id].mesh; }
    MaterialId instanceMaterial(InstanceId id) const { return m_gpuInstances[id].material; }
    Vec4 instanceSphere(InstanceId id) const { return m_gpuInstances[id].sphere; } // world space bounds

    // Light that LightBaker computed: lightmaps for the instances it was made for, in the same order (kInvalidId for those
    // that are gone), and light probes for all others, also those that move or come later. Replaces the last one.
    bool setBakedLight(const BakedLight& light, Span<const InstanceId> instances);
    void clearBakedLight();
    bool hasBakedLight() const { return static_cast<bool>(m_baked); }

    LightId addLight(const LightDesc& desc);
    void setLight(LightId id, const LightDesc& desc);
    void removeLight(LightId id);
    const LightDesc& light(LightId id) const { return m_lights[id]; }
    u32 lightCount() const { return m_lights.size(); }
    bool lightAlive(LightId id) const { return id < m_lightAlive.size() && m_lightAlive[id]; }

    DecalId addDecal(const DecalDesc& desc);
    void setDecal(DecalId id, const DecalDesc& desc);
    void removeDecal(DecalId id);

    SunDesc sun;
    SkyLights skyLights;
    // How much light there is under the open sky, as the lux of a sun high up: for what glows and has to be seen beside it.
    // The sun alone says little while it changes with the moon
    f32 daylight() const;
    AtmosphereDesc atmosphere;
    FogDesc fog;
    LinearColor ambient{0.03f, 0.035f, 0.04f, 1}; // without image-based lighting
    f32 environmentIntensity = 1.0f;
    Array<ReflectionProbeDesc> reflectionProbes;
    OutlineStyle outlines[kOutlineStyles];
    SkyboxDesc skybox;
    // A cube map with mips (asset::buildTexture with TextureUse::Light, or .dds and .ktx2 files), or a panorama of the whole
    // sphere (.hdr: longitude to the right, up at the top). False when the GPU cannot use it (logged).
    bool setSkybox(const asset::Texture& cube);
    bool setSkybox(const Image& panorama);
    void clearSkybox();
    rhi::Texture* skyboxTexture() const { return m_skybox; }
    u32 skyboxVersion() const { return m_skyboxVersion; }

    // --- GPU mirror (the renderer's side) ---------------------------------------------------------
    // A camera that sees the scene this frame, for streaming: pixels per meter at a distance of one meter, or at any.
    void addStreamingView(Vec3 position, f32 pixelsPerMeter, bool perspective) { m_streamingViews.push(StreamingView{position, pixelsPerMeter, perspective}); }
    // Uploads changed instances, materials, lights and decals.
    void upload();
    rhi::Buffer* instanceBuffer() const { return m_instanceBuffer; }
    rhi::Buffer* materialBuffer() const { return m_materialBuffer; }
    rhi::Buffer* decalBuffer() const { return m_decalBuffer; }
    rhi::Texture* decalTextures() const { return m_decalTextures; }
    u32 gpuLightCount() const { return m_gpuLightCount; }
    u32 gpuDecalCount() const { return m_gpuDecalCount; }
    // Opaque instances by draw group (gpu::kDrawGroups): the most draws a view can need for each. After upload().
    Span<const u32> groupDraws() const { return Span<const u32>(m_groupDraws, gpu::kDrawGroups); }
    u32 instanceGroup(InstanceId id) const { return (m_gpuInstances[id].flags >> gpu::kInstanceGroupShift) % gpu::kDrawGroups; }
    // How many draws a view can need for the instance: 2 while levels of detail cross-fade, 0 for transparent ones and
    // those that are gone. After upload().
    u32 instanceDraws(InstanceId id) const { return m_instanceDraws[id] / 256u; }
    // Lights that cast shadows (after upload), in GPU light order.
    const Array<u32>& shadowLights() const { return m_shadowLights; }
    const gpu::GpuLight& gpuLight(u32 index) const { return m_gpuLights[index]; }
    // Ends the frame: this frame's transforms become next frame's "previous" (motion vectors).
    void endFrame();
    // Records the copies of new textures; the renderer calls this.
    void uploadTextures(rhi::CommandList* commands);

    u64 id() const { return m_id; } // never used again by another scene

private:
    rhi::Device* m_device = nullptr;
    u64 m_id = 0;
    Desc m_desc;
    MeshPool m_meshes;
    TexturePool m_textures;
    rhi::Buffer* m_instanceBuffer = nullptr;
    rhi::Buffer* m_materialBuffer = nullptr;
    rhi::Buffer* m_decalBuffer = nullptr;
    rhi::Texture* m_decalTextures = nullptr;
    rhi::Texture* m_skybox = nullptr;
    u32 m_skyboxVersion = 0;
    u32 m_outlined = 0;
    u32 m_decalTextureCount = 0;
    bool m_decalTexturesDirty = false;

    Array<gpu::GpuInstance> m_gpuInstances;
    Array<Mat4> m_transforms;
    Array<InstanceId> m_nextPart;
    Array<bool> m_instanceAlive;
    Array<u16> m_instanceDraws; // its part of m_groupDraws: draws * 256 + group
    u32 m_groupDraws[gpu::kDrawGroups] = {};
    Array<u32> m_freeInstances;
    u32 m_instanceHighWater = 0;
    u32 m_dirtyMin = 0xFFFFFFFFu;
    u32 m_dirtyMax = 0;
    bool m_previousDirty = false; // previous transforms need one more upload

    Array<MaterialDesc> m_materials;
    Array<MaterialId> m_freeMaterials;
    bool m_materialsDirty = false;

    Array<LightDesc> m_lights;
    Array<bool> m_lightAlive;
    Array<gpu::GpuLight> m_gpuLights;
    Array<u32> m_shadowLights;
    u32 m_gpuLightCount = 0;
    bool m_lightsDirty = true;

    Array<DecalDesc> m_decals;
    Array<bool> m_decalAlive;
    u32 m_gpuDecalCount = 0;
    bool m_decalsDirty = true;

    struct StreamingView {
        Vec3 position;
        f32 pixelsPerMeter;
        bool perspective;
    };
    Array<StreamingView> m_streamingViews;
    u32 m_streamingNext = 0; // the instance to continue with

    struct Baked;
    UniquePtr<Baked> m_baked;
    void lightByProbes(InstanceId id);
    void streamTextures();
    void markInstance(InstanceId id);
    gpu::GpuMaterial toGpu(const MaterialDesc& desc) const;
};

} // namespace nt::render
