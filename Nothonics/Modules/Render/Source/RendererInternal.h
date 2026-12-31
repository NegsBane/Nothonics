#pragma once

// State shared by the renderer's source files.

#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Geometry/Bvh.h>
#include <Nothonics/Render/FrameGraph.h>
#include <Nothonics/Render/Renderer.h>
#include <Nothonics/Render/ShadowVolume.h>

namespace nt::render {

// Push constants of the passes (match the shaders).
struct DrawPush {
    u32 shadowLayer;
    u32 mode;      // 1: shadow pass (meshlets)
    u32 firstDraw; // meshlets: of the draws, for the task shader
    u32 padding;
};
struct CullPush {
    u32 mode;
    u32 instanceCount;
    u32 hizMipCount;
    u32 shadowLayer;
    Vec2 hizSize;
    u32 drawOffset;
    u32 view;
};
struct HiZPush {
    i32 sourceSize[2];
    i32 destSize[2];
    u32 fromDepth;
    u32 padding[3];
};
struct ClusterPush {
    u32 itemCapacity;
    u32 padding[3];
};
struct IblPush {
    u32 size;
    f32 roughness;
    u32 sourceSize;
    u32 samples;
};
struct CapturePush {
    u32 size;
    u32 padding[3];
};
struct EffectPush {
    f32 radius;
    f32 intensity;
    u32 samples;
    u32 frame;
    Vec2 direction;
    u32 mode;
    u32 padding;
};
struct ProbePush {
    u32 counts[3];
    u32 raysPerProbe;
    i32 moved[3];
    f32 hysteresis;
    u32 frame;
    u32 turns;
};
struct RayInstance { // must match RayInstance in RayScene.slang
    Vec4 toObject[3];
    u32 root;
    u32 material;
    u32 mask;
    u32 padding;
};
struct PostPush {
    Vec4 params;
    Vec4 params2;
    u32 size[2];
    u32 mode;
    u32 padding;
};

struct alignas(16) AtmosphereParams {
    Vec4 rayleighScattering;
    Vec4 mieScattering;
    Vec4 mieAbsorption;
    Vec4 ozoneAbsorption;
    Vec4 groundAlbedo;
    Vec4 radii;
    Vec4 sun;
    Vec4 sunColor;
    Vec4 skybox;
    Vec4 skyboxTint;
    Vec4 other;
    Vec4 otherColor;
};

struct alignas(16) TonemapParams {
    u32 operatorKind;
    u32 outputSpace;
    f32 paperWhite;
    f32 maxNits;
    f32 saturation;
    f32 contrast;
    f32 vignette;
    u32 gradingLut;
    Vec4 lift;
    Vec4 gamma;
    Vec4 gain;
    f32 filmGrain;
    f32 bloomStrength;
    f32 chromaticAberration;
    u32 debugView;
};

inline constexpr u32 kCullPhase1 = 0;
inline constexpr u32 kCullPhase2 = 1;
inline constexpr u32 kCullShadow = 2;
inline constexpr u32 kCullAll = 3;
inline constexpr u32 kCascadeLayers = gpu::kMaxCascades;
inline constexpr u32 kMaxShadowLayers = kCascadeLayers + 32; // cascades, then spot (1) and point (6) lights
// ShadowMatrices of the shaders: matrices and fractions of the layers, then the planes of the cascades' shadow volumes
inline constexpr u64 kShadowMatricesSize = kMaxShadowLayers * (sizeof(Mat4) + sizeof(Vec4)) + kCascadeLayers * kShadowVolumePlanes * sizeof(Vec4);
inline constexpr u32 kEnvironmentSize = 128;
inline constexpr u32 kGiProbes[3] = {16, 8, 16};
inline constexpr u32 kGiProbesPerRow = 64;
inline constexpr u32 kGiRaysPerProbe = 64;
inline constexpr u32 kBloomLevels = 6;
inline constexpr u32 kFroxels[3] = {160, 90, 64};

struct ReflectionProbe {
    rhi::Texture* capture = nullptr;       // the scene in a cube (mips for filtering)
    rhi::Texture* filtered = nullptr;      // GGX-prefiltered
    Array<rhi::TextureView*> filteredMips; // 2D-array views per mip (storage)
    bool valid = false;
};

inline constexpr f32 kGiSpacing = 2.0f; // of the GI probes, m

// What a view keeps between frames.
struct ViewState {
    u64 scene = 0; // Scene::id of the last frame
    u64 lastFrame = 0;
    ViewMatrices matrices; // of the last frame
    bool hasPrevious = false;
    RenderStats stats;
    // At the rendered size
    u32 width = 0;
    u32 height = 0;
    rhi::Texture* hiz = nullptr;
    Array<rhi::TextureView*> hizMips;
    u32 hizMipCount = 0;
    rhi::Texture* ambientOcclusion = nullptr;
    rhi::Texture* shadowMask = nullptr;
    rhi::Texture* reflections = nullptr;
    rhi::Texture* denoised[3] = {}; // what each ray-traced effect (DenoisedEffect) averaged so far; created on first use
    bool denoisedValid[3] = {};
    rhi::Texture* denoiseGeometry = nullptr; // the surfaces of the last frame
    bool denoiseGeometryValid = false;
    Vec3 denoiseSun{}; // its direction, last frame
    // At the output size
    u32 outputWidth = 0;
    u32 outputHeight = 0;
    rhi::Texture* history[2] = {}; // temporal history
    u32 historyIndex = 0;
    bool historyValid = false;
    rhi::Buffer* visibility = nullptr; // per instance: whether it was visible last frame
    u32 visibilityCapacity = 0;
    rhi::Buffer* exposure = nullptr;  // [0] multiplier (auto exposure), [1] average luminance, [2] contrast
    rhi::Buffer* histogram = nullptr; // 256 bins
    bool exposureAuto = false;
    // Renderer::exposure(): copies of the exposure buffer on their way back, and what the last one that arrived said
    struct ExposureRead {
        rhi::Buffer* buffer = nullptr;
        u64 value = 0; // of the queue, when its frame was submitted; 0: not known yet
        f32 compensation = 0.0f;
    };
    ExposureRead exposureReads[4];
    f32 exposureSeen[4] = {1.0f, 0.0f, 0.0f, 0.0f}; // multiplier, luminance, compensation, contrast
    bool exposureAsked = false, exposureKnown = false;
    // Dynamic diffuse GI around the camera (created on first use)
    rhi::Texture* giAtlas = nullptr;   // sampled by lighting
    rhi::Texture* giScratch = nullptr; // updated, then copied over the atlas
    rhi::Buffer* giRays = nullptr;
    bool giValid = false;
    u32 giAge = 0;       // frames averaged since the light last changed abruptly
    Vec3 giSun{};        // direction times illuminance, last frame
    f32 giLamps = 0.0f;
    i32 giShift[3] = {}; // steps by which the origin was shifted since
    i32 giCell[3] = {};  // of the last update: the grid's first probe, in steps of the spacing
    // Rays without hardware (SceneRays.cpp)
    rhi::Buffer* rayTop = nullptr;
    rhi::Buffer* rayInstances = nullptr;
    u32 rayCapacity = 0;
    u32 rayRefits = 0;
    geometry::Bvh rayBvh;
    Array<RayInstance> rayLast; // what is on the GPU, before sorting
};

struct MeshBlas {
    rhi::AccelerationStructure* structure = nullptr;
    u32 deformations = 0; // of the vertices it was last built from
    u32 updates = 0;      // since the last full build
    u64 lastUsed = 0;
};

// What the renderer keeps for a scene, shared by its views.
struct SceneState {
    u64 id = 0; // Scene::id
    u64 lastUsed = 0;
    // Atmosphere tables and image-based lighting
    rhi::Texture* transmittanceLut = nullptr;
    rhi::Texture* multiScatteringLut = nullptr;
    rhi::Texture* skyViewLut = nullptr;
    bool atmosphereStatic = false; // transmittance and multiple scattering computed
    u64 atmosphereKey = 0;
    rhi::Texture* environment = nullptr; // prefiltered cube (mips = roughness)
    rhi::TextureView* environmentCube = nullptr;
    Array<rhi::TextureView*> environmentMipArrays; // per mip, 2D-array views for storage writes
    rhi::Texture* skyCapture = nullptr;            // the sky before prefiltering
    rhi::TextureView* skyCaptureCube = nullptr;
    rhi::TextureView* skyCaptureArray = nullptr;
    rhi::Buffer* irradianceSH = nullptr;
    bool environmentValid = false;
    u64 environmentKey = 0;
    Array<ReflectionProbe> probes;
    // Ray tracing: a BLAS per mesh, keyed by MeshPool::version; the TLAS rebuilt every frame
    HashMap<u64, MeshBlas> blases;
    u64 tlasBuilds = 0;
    u64 tlasFrame = 0; // the renderer's frame it was built in
    bool tlasEmpty = true;
    rhi::AccelerationStructure* tlas = nullptr;
    u32 tlasCapacity = 0;
    rhi::Buffer* tlasInstances[rhi::kMaxFramesInFlight * 2] = {}; // frames, then the captures made in them
    rhi::Buffer* tlasScratch = nullptr;
    u64 tlasScratchSize = 0;
};

struct ShadowMapSet {
    u32 size = 0;
    u32 layers = 0;
    rhi::Texture* texture = nullptr;
    u64 lastUsed = 0;
};

enum class DenoisedEffect : u8 { Shadows, Occlusion, Reflections };

// Pipelines that draw to a view's target, whatever its format.
enum class OutputPass : u8 { Tonemap, Copy, Fxaa, Outlines, Pixels };
struct OutputPipeline {
    OutputPass pass;
    rhi::Format format;
    rhi::Pipeline* pipeline;
};
struct CustomPostPass {
    PostPass pass;
    PostStage stage = PostStage::AfterTonemap;
    rhi::ShaderModule* shader = nullptr;
    rhi::Pipeline* pipeline = nullptr; // null: a free slot
    const char* name = "";
};
struct alignas(16) OutlineParams {
    Vec4 color[kOutlineStyles];
    Vec4 options[kOutlineStyles];
};

// The passes that draw mesh instances.
enum class DrawPass : u8 { DepthNormal, Forward, Transparent, GBuffer, TiledGBuffer, Shadow, Marks };
inline constexpr u32 kDrawPasses = 7;
inline constexpr u32 kMultisamples = 4;
struct alignas(16) PixelParams {
    Vec4 steps; // shades, hues, distance of the strengths, contrast
    Vec4 more;  // shift; pixels of the output that a square is wide; size of the output
    f32 colorful;
};
inline constexpr rhi::Format kMarkFormat = rhi::Format::R8Unorm; // outlines

// A material shader and its pipelines, created when first needed. Number 0 is the standard material.
struct MaterialProgram {
    rhi::ShaderModule* vertex = nullptr;
    rhi::ShaderModule* shadowVertex = nullptr;
    rhi::ShaderModule* task = nullptr;
    rhi::ShaderModule* mesh = nullptr;
    rhi::ShaderModule* fragments[kDrawPasses] = {};
    rhi::Pipeline* pipelines[kDrawPasses][3][2][2] = {}; // by cull mode; with meshlets; multisampled
    const char* name = "";
};

struct Renderer::Internal {
    rhi::Device* device = nullptr;
    rhi::Format outputFormat = rhi::Format::Undefined;
    rhi::ColorSpace outputColorSpace = rhi::ColorSpace::SrgbNonLinear;
    const rhi::Features* features = nullptr;
    bool compactDraws = true; // GPU draw counts available
    FrameGraph* graph = nullptr;

    // --- Layouts
    rhi::BindGroupLayout* frameLayout = nullptr;   // set 0 of scene passes
    rhi::BindGroupLayout* litFrameLayout = nullptr; // of deferred lighting and fog; null: the same
    rhi::BindGroupLayout* sceneLayout = nullptr;   // set 1
    // Material textures (Materials.slang): set 2 of draws, set 3 of ray tracing. Arrays, or the bindless heap.
    rhi::BindGroupLayout* textureArrayLayout = nullptr;
    rhi::BindGroupLayout* emptyLayout = nullptr;
    rhi::BindGroupLayout* cullLayout = nullptr;    // set 2 of culling
    rhi::BindGroupLayout* hizLayout = nullptr;
    rhi::BindGroupLayout* clusterFrameLayout = nullptr;
    rhi::BindGroupLayout* clusterOutLayout = nullptr;
    rhi::BindGroupLayout* skyLayout = nullptr;     // set 2 of atmosphere passes
    rhi::BindGroupLayout* iblLayout = nullptr;
    rhi::BindGroupLayout* postLayout = nullptr;
    rhi::BindGroupLayout* postComputeLayout = nullptr;
    rhi::BindGroupLayout* effectLayout = nullptr;  // set 2 of screen-space effects
    rhi::BindGroupLayout* rtLayout = nullptr;      // set 2 of ray-traced effects
    rhi::BindGroupLayout* raySceneLayout = nullptr; // set 1 of rays without hardware
    rhi::BindGroupLayout* probeLayout = nullptr;    // set 2 of GI probes
    rhi::BindGroupLayout* probeHardwareLayout = nullptr;
    rhi::PipelineLayout* probePipelineLayouts[3] = {}; // update, trace, trace with hardware
    rhi::BindGroupLayout* fogLayout = nullptr;
    rhi::BindGroupLayout* inkLayout = nullptr;     // set 2 of the lines
    rhi::BindGroupLayout* deferredLayout = nullptr;
    rhi::BindGroupLayout* tiledLayout = nullptr;
    rhi::BindGroupLayout* meshletLayout = nullptr;
    rhi::BindGroupLayout* blitLayout = nullptr;
    rhi::BindGroupLayout* resolveLayout = nullptr;
    rhi::BindGroupLayout* displayLayout = nullptr;
    rhi::BindGroup* emptyGroup = nullptr;

    rhi::PipelineLayout* drawLayout = nullptr;     // [frame, scene, material textures] + DrawPush
    rhi::PipelineLayout* cullPipelineLayout = nullptr;
    rhi::PipelineLayout* hizPipelineLayout = nullptr;
    rhi::PipelineLayout* clusterPipelineLayout = nullptr;
    rhi::PipelineLayout* skyPipelineLayout = nullptr;
    rhi::PipelineLayout* iblPipelineLayout = nullptr;
    rhi::PipelineLayout* postPipelineLayout = nullptr;
    rhi::PipelineLayout* postComputePipelineLayout = nullptr;
    rhi::PipelineLayout* effectPipelineLayout = nullptr;
    rhi::PipelineLayout* rtPipelineLayout = nullptr;
    rhi::PipelineLayout* fogPipelineLayout = nullptr;
    rhi::PipelineLayout* inkPipelineLayout = nullptr;
    rhi::PipelineLayout* deferredPipelineLayout = nullptr;
    rhi::PipelineLayout* tiledPipelineLayout = nullptr;
    rhi::PipelineLayout* meshletPipelineLayout = nullptr;
    rhi::PipelineLayout* blitPipelineLayout = nullptr;
    rhi::PipelineLayout* resolvePipelineLayout = nullptr;
    rhi::PipelineLayout* displayPipelineLayout = nullptr;

    // --- Shaders and pipelines
    Array<rhi::ShaderModule*> shaders;
    Array<rhi::Pipeline*> pipelines; // all, for shutdown
    Array<MaterialProgram> programs;
    rhi::Pipeline* tiledLightingPipeline = nullptr;
    rhi::Pipeline* deferredPipeline = nullptr;
    ScenePipeline skyPipeline;
    rhi::Pipeline* resolveGeometryPipeline = nullptr;
    rhi::Pipeline* resolveColorPipeline = nullptr;
    rhi::Pipeline* denoiseTemporalPipeline = nullptr;
    rhi::Pipeline* denoiseSpatialPipeline = nullptr;
    rhi::Pipeline* storeGeometryPipeline = nullptr;
    Array<CustomPostPass> postPasses; // by PostPassId
    Array<PostPassId> postOrder;
    rhi::Pipeline* cullPipeline = nullptr;
    rhi::Pipeline* cullMeshletPipeline = nullptr;
    rhi::Pipeline* clearCountsPipeline = nullptr;
    rhi::Pipeline* hizPipeline = nullptr;
    rhi::Pipeline* clusterPipeline = nullptr;
    rhi::Pipeline* transmittancePipeline = nullptr;
    rhi::Pipeline* multiScatteringPipeline = nullptr;
    rhi::Pipeline* skyViewPipeline = nullptr;
    rhi::Pipeline* captureSkyPipeline = nullptr;
    rhi::Pipeline* prefilterPipeline = nullptr;
    rhi::Pipeline* irradiancePipeline = nullptr;
    rhi::Pipeline* brdfPipeline = nullptr;
    Array<OutputPipeline> outputPipelines;
    rhi::ShaderModule* fullscreenVertex = nullptr;
    rhi::ShaderModule* tonemapFragment = nullptr;
    rhi::ShaderModule* displayVertex = nullptr;
    rhi::ShaderModule* displayFragments[4] = {}; // copy, FXAA, outlines, pixel art
    rhi::Pipeline* blitPipeline = nullptr; // a target into its material texture
    rhi::Pipeline* aoPipeline = nullptr;
    rhi::Pipeline* blurPipeline = nullptr;
    rhi::Pipeline* ssrPipeline = nullptr;
    rhi::Pipeline* injectFogPipeline = nullptr;
    rhi::Pipeline* integrateFogPipeline = nullptr;
    rhi::Pipeline* applyFogPipeline = nullptr;
    rhi::Pipeline* inkPipeline = nullptr;
    rhi::Pipeline* rtShadowsPipeline = nullptr;
    rhi::Pipeline* rtAoPipeline = nullptr;
    rhi::Pipeline* rtReflectionsPipeline = nullptr;
    rhi::Pipeline* traceProbesPipeline = nullptr; // with hardware
    rhi::Pipeline* traceProbesSoftwarePipeline = nullptr;
    rhi::Pipeline* updateProbesPipeline = nullptr;
    rhi::Pipeline* histogramPipeline = nullptr;
    rhi::Pipeline* exposurePipeline = nullptr;
    rhi::Pipeline* bloomDownPipeline = nullptr;
    rhi::Pipeline* bloomUpPipeline = nullptr;
    rhi::Pipeline* temporalPipeline = nullptr;
    rhi::Pipeline* dofPipeline = nullptr;
    rhi::Pipeline* motionBlurPipeline = nullptr;
    rhi::Pipeline* mirrorPipeline = nullptr; // probe faces into cube layers

    // --- Samplers
    rhi::Sampler* linearClamp = nullptr;
    rhi::Sampler* linearRepeat = nullptr;
    rhi::Sampler* pointClamp = nullptr;
    rhi::Sampler* shadowSampler = nullptr;

    // --- Persistent resources
    Array<ViewState*> views; // by ViewId; null: free
    ViewState* captureView = nullptr; // of reflection probe captures
    Array<SceneState*> scenes;
    Array<ShadowMapSet> shadowMapSets; // one per resolution in use, shared by all views
    // Light clusters per frame slot (async compute writes them while the previous frame may still read).
    rhi::Buffer* clusterGrids[rhi::kMaxFramesInFlight] = {};
    rhi::Buffer* clusterItemLists[rhi::kMaxFramesInFlight] = {};
    rhi::Buffer* clusterGrid = nullptr;  // this frame's
    rhi::Buffer* clusterItems = nullptr;
    u64 captureFrame = ~0ull; // rhi::frameNumber of the last probe capture
    rhi::Buffer* dummyGrid = nullptr;
    rhi::Buffer* dummyItems = nullptr;
    rhi::Texture* brdfLut = nullptr;
    rhi::Texture* white = nullptr;    // 1x1
    rhi::Texture* dummyCube = nullptr;
    rhi::TextureView* dummyCubeView = nullptr;
    rhi::Texture* dummyStorageArray = nullptr; // 1x1x6 rgba16f, for unused storage slots
    rhi::Texture* dummyStorage2D = nullptr;    // 1x1 rgba16f
    rhi::Texture* dummyVolume = nullptr;       // 1x1x1 rgba16f (fog slots)
    rhi::Texture* dummyLut3D = nullptr;
    rhi::Texture* dummyDepth = nullptr;        // 1x1 R32F (unfilterable slots)
    rhi::Texture* dummyShadow = nullptr;       // 1x1x1 D32 array: the frame group of shadow passes
    bool dummyShadowReady = false;
    bool brdfReady = false;
};

// Builders shared by the source files.
rhi::BindGroupLayout* makeLayout(rhi::Device* device, Span<const rhi::BindGroupLayoutEntry> entries, const char* name);
rhi::PipelineLayout* makePipelineLayout(rhi::Device* device, Span<rhi::BindGroupLayout* const> groups, u32 pushSize, const char* name);
rhi::Texture* makeTexture(rhi::Device* device, rhi::TextureType type, rhi::Format format, u32 width, u32 height, u32 layers, u32 mips,
                          rhi::TextureUsage usage, const char* name);

// --- Materials (MaterialPrograms.cpp)
bool addProgram(Renderer::Internal& r, const MaterialShaderCode& code, const char* name, u32* index = nullptr);
// The pipeline that draws a group of instances (gpu::kDrawGroups) in a pass; null when it cannot be created.
rhi::Pipeline* drawPipeline(Renderer::Internal& r, DrawPass pass, u32 group, bool meshlets, u32 samples);

// --- Views and scenes (RendererState.cpp)
struct ViewNeeds {
    u32 width, height; // rendered
    u32 outputWidth, outputHeight;
    u32 instances;
    bool history;
    bool globalIllumination;
    bool denoise[3];
};
ViewState* createViewState(Renderer::Internal& r);
void destroyViewState(Renderer::Internal& r, ViewState* view);
// Forgets what was learned about another scene.
void resetView(Renderer::Internal& r, ViewState& view);
void readExposure(Renderer::Internal& r, rhi::CommandList* commands, ViewState& view, f32 compensation); // for Renderer::exposure()
// Creates or resizes what the view needs.
void prepareView(Renderer::Internal& r, ViewState& view, const ViewNeeds& needs);
SceneState& sceneStateOf(Renderer::Internal& r, const Scene& scene);
void destroySceneState(Renderer::Internal& r, SceneState* scene);
void dropUnusedSceneStates(Renderer::Internal& r, u64 frame);

// The TLAS of the scene (null without ray tracing or with nothing to trace); the first view of a frame records
// its build.
// False: there is nothing that rays could hit.
bool updateRayScene(Renderer::Internal& r, ViewState& v, Scene& scene, Vec3 eye);
rhi::AccelerationStructure* sceneTlas(Renderer::Internal& r, SceneState& state, Scene& scene, rhi::CommandList* commands, u64 frame, bool capture);

} // namespace nt::render
