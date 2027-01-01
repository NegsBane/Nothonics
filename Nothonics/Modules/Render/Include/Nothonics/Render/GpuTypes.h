#pragma once

// Data the renderer shares with its shaders. Each struct must match its twin in
// Nothonics/Shaders/Render/Common.slang (sizes are checked here).

#include <Nothonics/Math/Matrix.h>
#include <Nothonics/Math/Vector.h>

namespace nt::render::gpu {

inline constexpr u32 kMaxCascades = 4;
inline constexpr u32 kClusterX = 16;
inline constexpr u32 kClusterY = 9;
inline constexpr u32 kClusterZ = 24;
inline constexpr u32 kClusterCount = kClusterX * kClusterY * kClusterZ;
inline constexpr u32 kMaxItemsPerCluster = 128;
inline constexpr u32 kNoTexture = 0xFFFFFFFFu;

// Bits of FrameConstants::flags.
enum FrameFlags : u32 {
    kFrameShadows = 1u << 0,
    kFrameIbl = 1u << 1,
    kFrameAo = 1u << 2,
    kFrameFog = 1u << 3,
    kFrameRayTracedShadows = 1u << 4,
    kFrameGi = 1u << 5,
    kFrameDecals = 1u << 6,
    kFrameSsr = 1u << 7,
    kFrameProbe = 1u << 8, // the environment is a box-projected reflection probe
    kFrameTemporal = 1u << 9, // frames are blended over time: noise may change every frame
    kFrameAnime = 1u << 10,   // drawn styles: ArtStyle::Anime, and PixelArt with the next one
    kFramePixelArt = 1u << 11,
};

struct alignas(16) FrameConstants {
    Mat4 view;
    Mat4 projection;             // jittered
    Mat4 viewProjection;         // jittered
    Mat4 inverseViewProjection;  // of the jittered matrix
    Mat4 unjitteredViewProjection;
    Mat4 previousViewProjection; // unjittered
    Mat4 inverseProjection;
    Mat4 cascades[kMaxCascades]; // world -> shadow clip space
    Vec4 cameraPosition;         // xyz, time in seconds
    Vec4 viewport;               // width, height, 1/width, 1/height
    Vec4 jitter;                 // this frame's jitter in pixels (xy), last frame's (zw)
    Vec4 cluster;                // log-slice scale, log-slice bias, near, far
    Vec4 sunDirection;           // towards the sun (xyz), illuminance in lux (w)
    Vec4 sunColor;               // rgb, angular radius (w)
    Vec4 ambient;                // fallback ambient rgb, IBL intensity
    Vec4 fog;                    // density, height falloff, base height, max opacity
    Vec4 fogColor;               // rgb, sun scattering anisotropy (w)
    Vec4 exposure;               // exposure multiplier, EV100, last frame's multiplier, frame time
    Vec4 shadow;                 // cascade count, filter radius in texels, light size (PCSS), normal bias
    Vec4 cascadeSplits;          // view depth where each cascade ends
    Vec4 gi;                     // probe grid: spacing (xyz), intensity
    Vec4 giOrigin;               // probe grid origin (xyz), probes per row in the atlas
    Vec4 probeBoxMin;            // reflection probe influence box (xyz)
    Vec4 probeBoxMax;
    Vec4 probePosition;          // capture position (xyz), intensity (w)
    Vec4 lod;                    // allowed errors per unit at distance 1 (0: full detail), 1 for perspective cameras
    u32 lightCount;
    u32 decalCount;
    u32 instanceCount;
    u32 flags;
    u32 frameIndex;
    u32 shadowMapSize;
    u32 envMipCount;
    u32 giProbeCounts; // 10:10:10 bits x, y, z
    u32 layerMask;     // instances in any of these layers are drawn
    u32 giWrap;        // atlas place of the grid's first probe, as giProbeCounts
    f32 clearing;      // RenderSettings::plantClearing
    f32 aisle;         // RenderSettings::plantAisle
    Vec4 anime[5];     // AnimeLook: shadow, middle and deep tone, softness; shadow saturation, highlight, simplify, brush;
                       // bumps, saturation, line width in pixels, part of it inside; darkness, cosine of the crease, line distance;
                       // clouds, glitter of water, layers of haze, 1 where the sky is painted
    Vec4 focus;        // RenderSettings::yieldTo and yieldAround
};
static_assert(sizeof(FrameConstants) % 16 == 0, "Uniform buffers need 16-byte multiples");

enum class LightType : u32 { Directional, Point, Spot, SphereArea, RectArea };

struct alignas(16) GpuLight {
    Vec3 position;
    f32 range;
    Vec3 direction; // the way the light points
    u32 type;
    Vec3 color;     // linear rgb times intensity (candela for punctual lights, lux for directional)
    f32 spotScale;  // 1 / (cos(inner) - cos(outer))
    f32 spotOffset; // -cos(outer) * spotScale
    i32 shadow;     // first shadow layer, -1 for none
    f32 radius;     // sphere area lights; rect lights: half width
    f32 height;     // rect lights: half height
};
static_assert(sizeof(GpuLight) == 64, "Must match GpuLight in Common.slang");

// Instance flags.
enum InstanceFlags : u32 {
    kInstanceCastShadow = 1u << 0,
    kInstanceVisibleLastFrame = 1u << 1, // maintained by GPU culling
    kInstanceTransparent = 1u << 2,
    kInstanceBaked = 1u << 3, // GpuInstance::baked holds light
    kInstanceTwoSided = 1u << 4, // set by Scene::upload, like the draw group
};
inline constexpr u32 kInstanceOutlineShift = 5; // bits 5 to 7: the outline style
// Bits 8 to 15: the draw group. Instances of a group are drawn with the same pipeline: group / 4 is the
// material shader, group % 4 which faces are skipped (rhi::CullMode).
inline constexpr u32 kInstanceGroupShift = 8;
inline constexpr u32 kDrawGroups = 256;
inline constexpr u32 kInstanceLayerShift = 16; // the upper half: the layers the instance is in
// A draw's firstInstance: the instance below, and above what it shows of a cross-fade (Common.slang).
inline constexpr u32 kInstanceMask = 0xFFFFFF;

struct alignas(16) GpuInstance {
    Vec4 world[3];         // rows of the 3x4 object-to-world matrix
    Vec4 previousWorld[3]; // last frame's (motion vectors)
    u32 mesh;
    u32 material;
    u32 flags;
    u32 figure; // bits: 1 of people and creatures (Scene::setFigure), 2 gives way before the camera (Scene::setYields), 8 to 15 how far it is see-through, 16 to 23 how much a spirit (setGhostly)
    Vec4 sphere;        // world-space bounds
    Vec4 baked[3];      // light that was computed before: see Common.slang
};
static_assert(sizeof(GpuInstance) == 176, "Must match GpuInstance in Common.slang");

// Material flags.
enum MaterialFlags : u32 {
    kMaterialAlphaTest = 1u << 0,
    kMaterialTransparent = 1u << 1,
    kMaterialUnlit = 1u << 2,
    kMaterialDoubleSided = 1u << 3,
    kMaterialLeaf = 1u << 4,
    kMaterialPlant = 1u << 8,
    kMaterialGround = 1u << 9,
    kMaterialWater = 1u << 10,
};
inline constexpr u32 kMaterialDrawnShift = 5; // bits 5 to 7: Drawn (Scene.h)

struct alignas(16) GpuMaterial {
    Vec4 baseColor;  // linear rgb, alpha
    Vec3 emissive;   // linear rgb, already times intensity
    f32 alphaCutoff;
    f32 metallic;
    f32 roughness;
    f32 normalScale;
    f32 occlusionStrength;
    u32 baseColorTexture;     // TexturePool::gpuIndex, kNoTexture for none
    u32 normalTexture;
    u32 metalRoughTexture;    // occlusion r, roughness g, metallic b (glTF layout)
    u32 emissiveTexture;
    u32 flags;
    f32 uvScale;
    u32 customTextures[2]; // for material shaders
    Vec4 custom[2];
    f32 displacement;
    u32 tuftTexture;
    u32 moreCustomTextures[2]; // the third and the fourth
    Vec4 moreCustom[2];
};
static_assert(sizeof(GpuMaterial) == 160, "Must match GpuMaterial in Common.slang");

struct alignas(16) GpuDecal {
    Vec4 worldToDecal[3]; // rows: world -> decal box space in [-0.5, 0.5]^3
    Vec4 color;           // tint (rgb), opacity
    u32 texture;          // layer in the decal atlas
    f32 roughness;        // < 0 keeps the surface's
    f32 normalFade;       // how strongly surfaces facing away fade the decal
    u32 padding;
};
static_assert(sizeof(GpuDecal) == 80, "Must match GpuDecal in Common.slang");

// Indirect draw written by culling: the draw arguments and the instance they draw.
struct DrawCommand {
    u32 indexCount;
    u32 instanceCount;
    u32 firstIndex;
    i32 vertexOffset;
    u32 firstInstance;
};

} // namespace nt::render::gpu
