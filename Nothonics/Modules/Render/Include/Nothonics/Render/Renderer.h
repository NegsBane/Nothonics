#pragma once

// The scene renderer: draws scenes from cameras into targets through a frame graph.
//
//   GPU-driven: culling on the GPU (frustum + two-phase Hi-Z occlusion) writes indirect draws;
//   clustered forward (desktop, web) or deferred (desktop option) or tile-based deferred with
//   local read (mobile) lighting; cascaded and local shadows; physically based sky; image-based
//   lighting; screen-space or ray-traced effects; post-processing to the output color space.
//
// The path and features follow the device tier and RenderSettings (see QualityPreset).

#include <Nothonics/Render/ArtStyle.h>
#include <Nothonics/Render/Camera.h>
#include <Nothonics/Render/FrameGraph.h>
#include <Nothonics/Render/GpuProfiler.h>
#include <Nothonics/Render/RenderFeature.h>
#include <Nothonics/Render/Scene.h>

namespace nt::render {

enum class RenderPath : u8 {
    Auto,     // the tier's best: Desktop -> Forward (clustered), Mobile -> TiledDeferred, Web -> Forward
    Forward,  // clustered forward+
    Deferred, // G-buffer + compute lighting
    TiledDeferred, // G-buffer and lighting in one render pass through tile memory (local read)
};

enum class QualityPreset : u8 { Low, Medium, High, Ultra };
// Flat keeps colors as they are, and only what is too bright for the display is brought back, in its own hue: for drawn styles.
enum class Tonemapper : u8 { Aces, AgX, PbrNeutral, None, Flat };
enum class AmbientOcclusionMode : u8 { Off, ScreenSpace, RayTraced };
enum class ReflectionMode : u8 { Off, ScreenSpace, RayTraced };
enum class ShadowMode : u8 { Off, Maps, RayTraced }; // sun shadows (local lights always use maps)

struct RenderSettings {
    // How everything is drawn (ArtStyle.h). Anime draws without reflections, motion blur, film grain and chromatic aberration,
    // and with tone mapping that leaves flat colors alone, whatever is set for those here.
    ArtStyle style = ArtStyle::Realistic;
    AnimeLook anime;
    PixelLook pixel; // PixelArt also draws without what blurs squares: anti-aliasing, renderScale and depth of field

    RenderPath path = RenderPath::Auto;
    f32 renderScale = 1.0f; // < 1: render smaller and upscale temporally (TAAU)
    bool gpuCulling = true;
    bool occlusionCulling = true;
    bool meshShaders = false; // meshlet path where supported
    f32 lodPixelError = 1.0f; // levels of detail: how many pixels a surface may be off (0: full detail)
    bool lodCrossFade = true; // dissolve one level into the next instead of switching
    f32 plantClearing = 0.0f; // m: leaves and grass this near to the camera dissolve, for a camera that follows somebody
                              // through a wood (MaterialDesc::plant). 0: they stay
    f32 plantAisle = 0.0f;    // m: and those between the camera and whom it looks at, so far along the middle of the picture
    Vec3 yieldTo{};           // whom the camera follows, and how many meters around the way to them it sees through things that
    f32 yieldAround = 0.0f;   // give way (Scene::setYields): the cloth of a tent, an arch, a post. 0: through none

    ShadowMode shadows = ShadowMode::Maps;
    u32 shadowMapSize = 2048; // of a cascade, and the most for a lamp: it gets what its place in the picture needs
    u32 cascades = 4;
    f32 cascadeDistance = 150.0f;
    f32 shadowFilterRadius = 1.5f; // texels
    f32 shadowSoftness = 0.0f;     // > 0: contact-hardening soft shadows (PCSS), light size
    f32 shadowNormalBias = 2.0f;
    u32 maxShadowedLights = 8;

    bool ibl = true;
    AmbientOcclusionMode ambientOcclusion = AmbientOcclusionMode::ScreenSpace;
    f32 aoRadius = 0.5f;
    f32 aoIntensity = 1.0f;
    ReflectionMode reflections = ReflectionMode::ScreenSpace;
    bool denoise = true; // ray-traced effects: average over time and neighbors
    // Light that surfaces pass on to others: probes around the camera, renewed all the time by rays. Without ray tracing
    // hardware the scene needs MeshPool::Desc::maxRayTriangles, and rays see simplified meshes, deformed ones at rest.
    bool globalIllumination = false;
    u32 giFrames = 0;           // each probe is renewed every so many frames. 0: 1 with hardware, 4 without
    bool softwareRays = false;  // for global illumination: leaves the hardware unused, for comparisons and tests
    bool volumetricFog = false;
    bool decals = true;

    // Savings that leave the picture as it is. Off only to see what they are worth, and for tests.
    bool shadowVolumes = true; // a cascade leaves out who cannot throw a shadow where it is used (ShadowVolume.h)
    bool drawBounds = true;    // where the GPU cannot count the draws that culling leaves, the CPU says how many at most
    bool gpuDrawCounts = true; // false: draws as a device does that cannot count them (WebGPU), one by one: for tests

    // Edges: temporal anti-aliasing (best, and needed for renderScale), or without history: multisampling of geometry
    // (forward path) and FXAA, a filter on the finished picture.
    bool taa = true;
    bool msaa = false; // 4 samples
    bool fxaa = false;
    bool bloom = true;
    f32 bloomStrength = 0.04f;
    // Auto exposure follows the picture as an eye does: quickly when it gets brighter, slowly when it gets darker, and
    // only so far. Stepping out of a dark room, the day is too bright for a moment and no longer.
    bool autoExposure = true;
    f32 exposureCompensation = 0.0f; // EV
    f32 exposureBrighter = 0.3f;     // seconds for most of the way to a brighter picture
    f32 exposureDarker = 2.5f;       // and to a darker one. Both for the last stop of it: what is further off comes faster
    f32 exposureRest = 0.0f;         // stops that a picture may be off before the exposure follows. 0: it always does
    // What it may choose, as EV100: a sunny day is about 15, a room by day 8, one by a fire 4, a night under the moon -2.
    // A game that knows the day outside raises the lowest in its rooms, so that they stay dim and the door is no shock.
    f32 exposureLowest = -6.0f, exposureHighest = 18.0f;
    // A part of the picture that is far brighter than the rest, like the day seen through a door, counts for more than
    // its share: the exposure goes this much of the way to it (0.5 is a good measure), up to a stop and a half, so that
    // the room is darker before one steps out. 0: only the average counts. Flames and sparks are too small to matter.
    f32 exposureHighlights = 0.0f;
    f32 manualEv100 = 12.0f;
    bool depthOfField = false;
    f32 focusDistance = 10.0f;
    f32 aperture = 2.8f; // f-stops
    bool motionBlur = false;
    f32 motionBlurStrength = 0.5f;
    Tonemapper tonemapper = Tonemapper::AgX;
    f32 saturation = 1.0f;
    f32 contrast = 1.0f;
    LinearColor lift{0, 0, 0, 1};
    LinearColor gamma{1, 1, 1, 1};
    LinearColor gain{1, 1, 1, 1};
    f32 vignette = 0.0f;
    f32 filmGrain = 0.0f;
    f32 chromaticAberration = 0.0f;
    f32 hdrPaperWhite = 200.0f; // nits
    f32 hdrMaxNits = 1000.0f;
};

// Settings for a preset on a device (features the device lacks are turned off).
RenderSettings qualitySettings(QualityPreset preset, const rhi::DeviceInfo& device);

struct RendererDesc {
    rhi::Format outputFormat = rhi::Format::Undefined; // Undefined: the swapchain's
    rhi::ColorSpace outputColorSpace = rhi::ColorSpace::SrgbNonLinear;
};

// Where a view keeps what it learns over time: temporal history, exposure, visibility, GI probes.
using ViewId = u32;
inline constexpr ViewId kMainView = 0; // always there

struct ViewRect {
    u32 x = 0, y = 0;
    u32 width = 0, height = 0; // 0: to the right and bottom edges
};

// A camera's picture of a scene, in a target or a part of it.
struct RenderView {
    Scene* scene = nullptr;
    Camera camera;
    // A color target; materials show those of TexturePool::addTarget. In `targetState` before and after.
    rhi::Texture* target = nullptr;
    rhi::ResourceState targetState = rhi::ResourceState::ColorAttachment;
    ViewRect rect;                            // in pixels of the target
    ViewId id = kMainView;                    // each view of a frame needs its own
    u32 layers = 0xFFFF;                      // draws the instances with any of these layers (Scene::setInstanceLayers)
    const RenderSettings* settings = nullptr; // null: Renderer::settings
};

// Post-processing passes of games: compute shaders over the whole picture (Nothonics/Shaders/Render/PostPass.slang), run
// in the order they were added.
enum class PostStage : u8 {
    BeforeTonemap, // on scene radiance, before bloom
    AfterTonemap,  // on what is displayed: linear, 0 to 1 (HDR displays: their encoding)
};
struct PostPassDesc {
    rhi::ShaderCode shader;
    PostStage stage = PostStage::AfterTonemap;
    const char* name = "Post pass";
};
struct PostPass {
    bool enabled = true;
    const Scene* scene = nullptr;    // null: for all
    Vec4 params[2]{};
    rhi::Texture* texture = nullptr; // gCustomTexture, in ShaderRead
};
using PostPassId = u32;

struct RenderStats {
    u32 instances = 0;
    u32 lights = 0;
    u32 shadowViews = 0;
    u64 shadowTexels = 0; // of all of them
    u32 draws = 0;        // indirect draws of instances that were recorded one by one: where the GPU cannot count them (WebGPU)
    u32 drawsSaved = 0;   // and how many more it would have been, had the CPU not known that they are empty
    RenderPath path = RenderPath::Forward;
    FrameGraph::Stats graph;
};

struct ViewState;

class Renderer {
public:
    Result<void> initialize(rhi::Device* device, const RendererDesc& desc = {});
    void shutdown();

    // Records the frame's views in order: split screens, picture in picture, render targets that later views
    // show on their materials. Call once per frame between beginFrame and endFrame, outside a pass.
    void render(rhi::CommandList* commands, Span<const RenderView> views, f64 deltaSeconds);
    // One view on a whole target, which is in `targetState` before and after (ColorAttachment for the swapchain).
    void render(rhi::CommandList* commands, Scene& scene, const Camera& camera, rhi::Texture* target,
                rhi::ResourceState targetState, f64 deltaSeconds);

    RenderSettings settings;
    // For more than one view at a time, or views that alternate.
    ViewId createView();
    void destroyView(ViewId id);

    // What auto exposure made of a view a few frames ago. The first call asks for it; from then on every frame brings a
    // few bytes back from the GPU. False until the first have arrived, and while the view has no auto exposure.
    struct Exposure {
        f32 multiplier = 1.0f; // of the scene's radiance, before tone mapping
        f32 luminance = 0.0f;  // the average that was measured, cd/m2
        f32 contrast = 0.0f;   // stops by which the bright part of the picture stands out (see exposureHighlights)
        f32 ev100 = 0.0f;      // the multiplier as the setting of a camera
        // How far the picture is from one whose average is a middle grey, in stops and with the compensation: above 0 too
        // bright, below too dark
        f32 over = 0.0f;
    };
    bool exposure(Exposure& out, ViewId id = kMainView);

    // Of a view's last frame.
    const RenderStats& stats(ViewId id = kMainView) const;
    const ViewMatrices& view(ViewId id = kMainView) const;
    GpuProfiler& profiler() { return m_profiler; }
    RenderPath activePath() const { return pathFor(settings); }
    rhi::Device* device() const { return m_device; }
    // Layouts of sets 0 (frame) and 1 (scene), for the pipelines of render features.
    rhi::BindGroupLayout* frameLayout() const;
    rhi::BindGroupLayout* sceneLayout() const;

    // Moves the scene, its features and what the renderer remembers of it by -offset, as if nothing had happened: for
    // worlds so large that positions lose their precision. Cameras are the caller's. Whole multiples of 64 m keep
    // the light of the GI probes.
    void shiftOrigin(Scene& scene, Vec3 offset);

    // Features add geometry and effects to the passes (see RenderFeature.h), of every scene or just one; not owned.
    void addFeature(RenderFeature* feature, const Scene* scene = nullptr);
    void removeFeature(RenderFeature* feature);

    // Materials with a shader of their own (MaterialShader.h), in scenes that this renderer draws. kStandardShader
    // when it cannot be used (logged).
    MaterialShaderId addMaterialShader(const MaterialShaderCode& code, const char* name = "Material shader");
    void removeMaterialShader(MaterialShaderId id); // materials that still use it get the standard one

    // kInvalidId when the shader cannot be used (logged).
    PostPassId addPostPass(const PostPassDesc& desc);
    PostPass& postPass(PostPassId id);
    void removePostPass(PostPassId id);

    // Captures reflection probe `index` of the scene: the scene from the probe's position into a
    // cube, prefiltered for glossy reflections. Record between beginFrame and endFrame, before render().
    void captureReflectionProbe(rhi::CommandList* commands, Scene& scene, u32 index, u32 layers = 0xFFFF);

    // Copies a target of TexturePool::addTarget to the texture that materials show. render() does this for the
    // targets of its views; call it after drawing to one by other means (2D, for example).
    void updateTargetTexture(rhi::CommandList* commands, Scene& scene, TextureId id, rhi::ResourceState targetState);

    // Internal state shared by the renderer's source files.
    struct Internal;

private:
    struct FeatureSlot {
        RenderFeature* feature;
        const Scene* scene; // null: all
    };

    RenderPath pathFor(const RenderSettings& s) const;
    void beginRender(rhi::CommandList* commands, Span<const RenderView> views);
    void renderView(rhi::CommandList* commands, const RenderView& view, ViewState& state, f64 deltaSeconds, bool async, bool capture);

    rhi::Device* m_device = nullptr;
    Internal* m_internal = nullptr;
    GpuProfiler m_profiler;
    Array<FeatureSlot> m_features;
    u64 m_frame = 0;
    f64 m_time = 0.0;
};

} // namespace nt::render
