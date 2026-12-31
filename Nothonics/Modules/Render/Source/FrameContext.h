#pragma once

// One view of one frame: what its passes need, and the functions that add them to the frame graph.
//
//   RendererFrame.cpp      the frame and its views: settings, constants, bind groups, order of the passes
//   RendererState.cpp      what views and scenes keep between frames
//   FrameSky.cpp           atmosphere tables, the environment for image-based lighting
//   FrameShadows.cpp       cascades and local lights: matrices, culling, shadow maps
//   FrameGeometry.cpp      culling, depth prepass, light clusters, opaque paths, sky, transparency
//   FrameStyle.cpp         what an art style adds: the lines of Anime
//   FrameEffects.cpp       ambient occlusion, ray tracing, reflections, dynamic GI, volumetric fog
//   FramePost.cpp          temporal resolve, exposure, depth of field, motion blur, bloom, tonemapping
//   ReflectionProbes.cpp   probe captures

#include "FeatureCommon.h"
#include "RendererInternal.h"

namespace nt::render {

using namespace rhi;
using feature::bufferEntry;
using feature::samplerEntry;
using feature::textureEntry;

// The frame graph's handles of one view.
struct Handles {
    FgBuffer args, counts, visibility, grid, items, exposure, histogram;
    FgTexture hiz, shadowMaps, output, ao, mask, reflections, gi; // shadowMaps and gi: only when in use
    FgTexture depth, normals, hdr, motion;
    FgTexture albedo, gnormal, material, emissive, linearDepth; // G-buffer
    FgTexture historyPrevious, historyCurrent;
    FgTexture depthSamples, normalSamples, hdrSamples, motionSamples; // multisampled, if in use
};

// Opaque instances drawn with one pipeline: where their draws are in each view's range, and how many there can be.
struct DrawGroup {
    u32 group;
    u32 first;
    u32 count;
};

struct TransparentDraw {
    u32 instance;
    f32 distance;
};

// Captured by pointer in pass callbacks (their captures are limited to the frame graph's delegate size).
struct FrameContext {
    Handles h;
    Renderer::Internal* r = nullptr;
    ViewState* viewState = nullptr;
    SceneState* sceneState = nullptr;
    Scene* scene = nullptr;
    Array<RenderFeature*> features; // of this scene
    RenderSettings settings;        // with what the device lacks turned off
    ViewMatrices view;
    gpu::FrameConstants constants{};
    Array<TransparentDraw> transparents; // back to front
    Array<DrawGroup> drawGroups;
    u32 drawCapacity = 0;             // of all groups: the draws of a view
    // Without counts from the GPU: the most draws that culling can leave, for each view (two of the camera, then the
    // shadow views) and each of drawGroups. Empty: not known, all of a group's range is drawn.
    Array<u32> drawBounds;
    u32 drawsIssued = 0, drawsSaved = 0; // indirect draws recorded, and those that drawBounds made needless: for the statistics
    TransientAllocation groupOffsets; // DrawGroup::first by group
    TransientAllocation frameBuffer;     // FrameConstants (uniform)
    TransientAllocation lights;          // GpuLight, with this view's shadow layers
    u64 lightBytes = 0;
    TransientAllocation shadowMatrices; // Mat4 per shadow layer (storage)
    Array<Mat4> shadowViews;            // matrices of the views to render this frame
    Array<u32> shadowLayers;            // their layers
    Array<f32> shadowFractions;         // how much of the layer's width and height they fill, from the upper left corner
    Array<i32> lightShadowLayers;       // per GPU light: its first layer, -1 for none
    ShadowVolume cascadeVolumes[gpu::kMaxCascades]; // who can throw a shadow into each cascade
    rhi::Texture* shadowMaps = nullptr; // null when nothing casts
    BindGroup* frameGroup = nullptr;
    BindGroup* litFrameGroup = nullptr; // for deferred lighting and fog
    BindGroup* shadowFrameGroup = nullptr; // the frame group without the shadow maps (shadow passes write them)
    BindGroup* sceneGroup = nullptr;
    BindGroup* materialGroup = nullptr; // material textures
    BindGroup* clusterFrameGroup = nullptr;
    BindGroup* skyGroup = nullptr;
    Array<BindGroup*> transientGroups; // destroyed at the end of the frame
    TextureView* environmentView = nullptr; // of the active reflection probe
    AccelerationStructure* tlas = nullptr;
    i32 giCell[3] = {};         // of the GI probe grid: the first probe, in steps of the spacing
    i32 giMoved[3] = {};        // since the last update
    bool softwareScene = false; // rays without hardware have something to hit
    rhi::Texture* target = nullptr;
    ViewRect rect; // of the target
    u32 instanceCount = 0;
    u32 samples = 1;
    u32 width = 0; // rendered size
    u32 height = 0;
    u32 outputWidth = 0; // size of `rect`
    u32 outputHeight = 0;
    f32 scale = 1.0f; // rendered size / output size
    u32 square = 1;   // ArtStyle::PixelArt: how many pixels of the output a rendered one is wide
    RenderPath path = RenderPath::Forward;
    bool meshlets = false;
    bool compact = true;
    bool occlusion = false;
    bool volumetric = false;
    bool denoised = false; // any ray-traced effect
    bool asyncClusters = false;
    bool capture = false; // a reflection probe capture: raw HDR, no temporal effects
    f64 deltaSeconds = 0.0;
    f64 time = 0.0;
    u64 frame = 0;
};

inline u32 roundUp(u32 value, u32 alignment) { return (value + alignment - 1) / alignment * alignment; }

// A bind group that lives until the end of the frame.
BindGroup* transientGroup(FrameContext& f, BindGroupLayout* layout, Span<const BindGroupEntry> entries, const char* name);
// Set 0 of the scene passes. Shadow passes get the dummy shadow array: they render into the maps.
FeatureContext featureContext(FrameContext& f, CommandList* commands);

// --- Pass helpers
FgTexture screenTexture(FrameContext& f, Format format, const char* name, u32 samples = 1);
// Lighting passes sample everything the frame group exposes.
void readFrameInputs(FrameContext& f, FrameGraph::Builder& b);
void bindCull(FrameContext& f, FrameGraph::Context& ctx, Pipeline* pipeline);
void cullDispatch(FrameContext& f, CommandList* cmd, u32 mode, u32 slot, u32 layer);
Pipeline* cullPipelineOf(const FrameContext& f);
// Draws the culled instances of `viewCount` views from `firstView` (0 and 1: the camera's two phases, then the shadow
// views) in a pass. Rendering must have begun.
void drawInstances(FrameContext& f, FrameGraph::Context& ctx, DrawPass pass, u32 firstView, u32 viewCount, u32 shadowLayer = 0);
void drawCamera(FrameContext& f, FrameGraph::Context& ctx, DrawPass pass); // both phases
void boundDraws(FrameContext& f);
void addCopy(FrameGraph& graph, const char* name, FgTexture from, FgTexture to);
void addClear(FrameGraph& graph, const char* name, FgTexture texture, LinearColor value);
PostPush postPush(u32 width, u32 height, Vec4 params = {}, u32 mode = 0);

// --- Before the graph
void updateAtmosphere(FrameContext& f, CommandList* cmd);
void setupShadows(FrameContext& f, const Camera& camera);

// --- Passes, in order
void addCullingAndPrepass(FrameContext& f);
void addLightClusters(FrameContext& f);
void addShadowMaps(FrameContext& f);
void addScreenEffects(FrameContext& f);
void addGlobalIllumination(FrameContext& f);
void addOpaque(FrameContext& f);
void addInk(FrameContext& f); // lines of drawn styles
inline bool isDrawn(ArtStyle style) { return style != ArtStyle::Realistic; }
// For noise that is another one in each frame. Pixel art stands still: nothing averages it there, and it would flicker.
inline u32 noiseFrame(const FrameContext& f) { return f.settings.style == ArtStyle::PixelArt ? 0u : static_cast<u32>(f.frame); }
void addVolumetricFog(FrameContext& f);
void addTransparency(FrameContext& f);
void addPostProcessing(FrameContext& f);

} // namespace nt::render
