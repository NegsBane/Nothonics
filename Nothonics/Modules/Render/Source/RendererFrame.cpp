#include "FrameContext.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Projection.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::render {

using namespace rhi;

BindGroup* transientGroup(FrameContext& f, BindGroupLayout* layout, Span<const BindGroupEntry> entries, const char* name) {
    BindGroup* group = createBindGroup(f.r->device, {layout, entries, name});
    f.transientGroups.push(group);
    return group;
}

namespace {

BindGroup* makeFrameGroup(FrameContext& f, bool forShadowPass, BindGroupLayout* layout) {
    Renderer::Internal& r = *f.r;
    Scene& scene = *f.scene;
    TextureView* environment = f.environmentView ? f.environmentView : f.sceneState->environmentValid ? f.sceneState->environmentCube : r.dummyCubeView;
    const BindGroupEntry entries[] = {
        bufferEntry(0, f.frameBuffer.buffer, f.frameBuffer.offset, sizeof(gpu::FrameConstants)),
        bufferEntry(1, f.lights.buffer, f.lights.offset, f.lightBytes),
        bufferEntry(2, r.clusterGrid),
        bufferEntry(3, r.clusterItems),
        textureEntry(4, textureView(forShadowPass || !f.shadowMaps ? r.dummyShadow : f.shadowMaps)),
        bufferEntry(5, f.shadowMatrices.buffer, f.shadowMatrices.offset, kShadowMatricesSize),
        samplerEntry(6, r.shadowSampler),
        samplerEntry(7, r.linearClamp),
        samplerEntry(8, r.linearRepeat),
        textureEntry(9, environment),
        textureEntry(10, textureView(r.brdfReady ? r.brdfLut : r.white)),
        bufferEntry(11, scene.decalBuffer()),
        textureEntry(12, textureView(scene.decalTextures())),
        textureEntry(13, textureView(f.viewState->ambientOcclusion)),
        textureEntry(14, textureView(f.viewState->giAtlas ? f.viewState->giAtlas : r.white)),
        samplerEntry(15, r.pointClamp),
        bufferEntry(16, f.sceneState->irradianceSH),
        textureEntry(17, textureView(f.viewState->shadowMask)),
        textureEntry(18, textureView(f.viewState->reflections)),
    };
    return transientGroup(f, layout, entries, forShadowPass ? "Frame (shadows)" : "Frame");
}

} // namespace

void buildFrameGroups(FrameContext& f) {
    f.frameGroup = makeFrameGroup(f, false, f.r->frameLayout);
    f.litFrameGroup = f.r->litFrameLayout ? makeFrameGroup(f, false, f.r->litFrameLayout) : f.frameGroup;
}

FeatureContext featureContext(FrameContext& f, CommandList* commands) {
    FeatureContext c;
    c.device = f.r->device;
    c.commands = commands;
    c.scene = f.scene;
    c.view = &f.view;
    c.constants = &f.constants;
    c.frameGroup = f.frameGroup;
    c.sceneGroup = f.sceneGroup;
    c.frameLayout = f.r->frameLayout;
    c.sceneLayout = f.r->sceneLayout;
    c.frameBuffer = f.frameBuffer.buffer;
    c.frameOffset = f.frameBuffer.offset;
    c.shadowMatrices = f.shadowMatrices.buffer;
    c.shadowMatricesOffset = f.shadowMatrices.offset;
    c.exposure = f.viewState->exposure;
    c.linearClamp = f.r->linearClamp;
    c.linearRepeat = f.r->linearRepeat;
    c.width = f.width;
    c.height = f.height;
    c.deltaSeconds = f.deltaSeconds;
    c.frameIndex = f.frame;
    c.capture = f.capture;
    c.samples = f.samples;
    return c;
}

FgTexture screenTexture(FrameContext& f, Format format, const char* name, u32 samples) {
    TextureDesc desc;
    desc.samples = samples;
    desc.format = format;
    desc.width = f.width;
    desc.height = f.height;
    return f.r->graph->createTexture(desc, name);
}

void readFrameInputs(FrameContext& f, FrameGraph::Builder& b) {
    const Handles& h = f.h;
    b.read(h.grid, ResourceState::ShaderRead);
    b.read(h.items, ResourceState::ShaderRead);
    if (h.shadowMaps.valid()) b.read(h.shadowMaps, ResourceState::ShaderRead);
    b.read(h.ao, ResourceState::ShaderRead);
    b.read(h.mask, ResourceState::ShaderRead);
    b.read(h.reflections, ResourceState::ShaderRead);
    if (h.gi.valid()) b.read(h.gi, ResourceState::ShaderRead);
}

void addCopy(FrameGraph& graph, const char* name, FgTexture from, FgTexture to) {
    graph.addPass(
        name,
        [&](FrameGraph::Builder& b) {
            b.read(from, ResourceState::CopySource);
            b.write(to, ResourceState::CopyDest);
        },
        [from, to](FrameGraph::Context& ctx) {
            const TextureRegion region;
            cmdCopyTexture(ctx.commands(), ctx.texture(from), region, ctx.texture(to), region);
        });
}

void addClear(FrameGraph& graph, const char* name, FgTexture texture, LinearColor value) {
    graph.addPass(
        name, [&](FrameGraph::Builder& b) { b.write(texture, ResourceState::ColorAttachment); },
        [texture, value](FrameGraph::Context& ctx) {
            const ColorAttachment color{ctx.view(texture), LoadOp::Clear, StoreOp::Store, value};
            RenderingDesc pass;
            pass.colors = {&color, 1};
            cmdBeginRendering(ctx.commands(), pass);
            cmdEndRendering(ctx.commands());
        });
}

namespace {

// A level of detail replaces the finer one completely this much farther than where it first shows.
constexpr f32 kLodFadeBand = 0.25f;

// What this device and view do.
void resolveSettings(FrameContext& f, RenderPath path) {
    Renderer::Internal& r = *f.r;
    RenderSettings& s = f.settings;
    if (!r.rtLayout) {
        if (s.shadows == ShadowMode::RayTraced) s.shadows = ShadowMode::Maps;
        if (s.ambientOcclusion == AmbientOcclusionMode::RayTraced) s.ambientOcclusion = AmbientOcclusionMode::ScreenSpace;
        if (s.reflections == ReflectionMode::RayTraced) s.reflections = ReflectionMode::ScreenSpace;
        s.softwareRays = true;
    }
    if (s.softwareRays && !f.scene->meshes().rayNodeBuffer()) s.globalIllumination = false;
    if (s.giFrames == 0) s.giFrames = s.softwareRays ? 4 : 1;
    if (f.capture) {
        // Probe captures: raw radiance from a still camera, nothing temporal or view-dependent.
        s.taa = s.bloom = s.autoExposure = s.depthOfField = s.motionBlur = false;
        s.occlusionCulling = false;
        s.ambientOcclusion = AmbientOcclusionMode::Off;
        s.reflections = ReflectionMode::Off;
        s.globalIllumination = false;
        s.volumetricFog = false;
    }
    if (s.style == ArtStyle::PixelArt) {
        // Squares have hard sides, and stay as they are while nothing moves
        s.anime = s.pixel.drawn;
        s.taa = s.msaa = s.fxaa = s.depthOfField = s.lodCrossFade = false;
        s.exposureRest = max(s.exposureRest, 0.3f); // else whole lawns and walls would jump by a shade again and again
    }
    if (isDrawn(s.style)) {
        // What belongs to a camera and to polished things in the real world
        s.reflections = ReflectionMode::Off;
        s.motionBlur = false;
        s.filmGrain = s.chromaticAberration = 0.0f;
        s.shadowSoftness = 0.0f;
        s.tonemapper = Tonemapper::Flat;
        s.saturation *= s.anime.saturation;
    }
    if (!s.taa) f.viewState->historyValid = false;
    if (s.reflections == ReflectionMode::ScreenSpace && !f.viewState->historyValid) s.reflections = ReflectionMode::Off; // needs last frame
    f.path = path;
    f.meshlets = s.meshShaders && r.meshletLayout && f.scene->meshes().hasMeshlets();
    if (f.meshlets) f.path = RenderPath::Forward; // meshlets shade forward
    f.compact = r.compactDraws && s.gpuDrawCounts;
    f.samples = s.msaa && !f.capture && f.path == RenderPath::Forward ? kMultisamples : 1;
    f.occlusion = s.occlusionCulling && s.gpuCulling && !f.meshlets;
    f.volumetric = s.volumetricFog && f.scene->fog.enabled;
}

void fillConstants(FrameContext& f, const Camera& camera) {
    gpu::FrameConstants& c = f.constants;
    const ViewMatrices& v = f.view;
    c.view = v.view;
    c.projection = v.jitteredProjection;
    c.viewProjection = v.jitteredViewProjection;
    c.inverseViewProjection = v.inverseViewProjection;
    c.unjitteredViewProjection = v.viewProjection;
    c.previousViewProjection = v.previousViewProjection;
    c.inverseProjection = inverse(v.jitteredProjection);
    c.cameraPosition = Vec4{v.position, static_cast<f32>(f.time)};
    c.viewport = Vec4{static_cast<f32>(f.width), static_cast<f32>(f.height), 1.0f / static_cast<f32>(f.width), 1.0f / static_cast<f32>(f.height)};
    c.jitter = Vec4{v.jitter.x, v.jitter.y, 0, 0};
    const f32 nearPlane = camera.nearPlane;
    const f32 farPlane = camera.effectiveFar(500.0f);
    const f32 logRange = log2(farPlane / nearPlane);
    c.cluster = Vec4{static_cast<f32>(gpu::kClusterZ) / logRange, -static_cast<f32>(gpu::kClusterZ) * log2(nearPlane) / logRange, nearPlane, farPlane};
    const SunDesc& sun = f.scene->sun;
    c.sunDirection = Vec4{normalize(sun.direction), sun.illuminance};
    c.sunColor = Vec4{sun.color.r, sun.color.g, sun.color.b, sun.angularRadius};
    c.ambient = Vec4{f.scene->ambient.r, f.scene->ambient.g, f.scene->ambient.b, f.scene->environmentIntensity};
    const FogDesc& fog = f.scene->fog;
    c.fog = Vec4{fog.density, fog.heightFalloff, fog.baseHeight, fog.maxOpacity};
    c.fogColor = Vec4{fog.color.r, fog.color.g, fog.color.b, fog.anisotropy};
    const f32 pixelsPerUnit = abs(f.view.projection(1, 1)) * 0.5f * static_cast<f32>(f.height); // at distance 1
    c.lod = Vec4{f.settings.lodPixelError > 0.0f ? pixelsPerUnit / f.settings.lodPixelError : 0.0f, f.view.projection(3, 2) != 0.0f ? 1.0f : 0.0f,
                 f.settings.lodCrossFade ? kLodFadeBand : 0.0f, 0.0f};
    c.clearing = f.settings.plantClearing, c.aisle = f.settings.plantAisle;
    c.focus = Vec4{f.settings.yieldTo, f.settings.yieldAround};
    // Exposure from EV100 (Lagarde & de Rousiers): 1 / (1.2 * 2^EV100).
    const f32 ev100 = f.settings.manualEv100 - f.settings.exposureCompensation;
    c.exposure = Vec4{1.0f / (1.2f * pow(2.0f, ev100)), ev100, 0, static_cast<f32>(f.deltaSeconds)};
    c.lightCount = f.scene->gpuLightCount();
    c.decalCount = f.settings.decals ? f.scene->gpuDecalCount() : 0;
    c.instanceCount = f.instanceCount;
    c.frameIndex = noiseFrame(f);
    c.shadowMapSize = f.settings.shadowMapSize;
    c.envMipCount = f.sceneState->environmentMipArrays.size();
    u32 flags = 0;
    if (f.settings.shadows == ShadowMode::Maps) flags |= gpu::kFrameShadows;
    if (f.settings.ibl && f.sceneState->environmentValid) flags |= gpu::kFrameIbl;
    if (fog.enabled) flags |= gpu::kFrameFog;
    if (c.decalCount) flags |= gpu::kFrameDecals;
    if (f.settings.taa) flags |= gpu::kFrameTemporal;
    if (isDrawn(f.settings.style)) flags |= gpu::kFrameAnime;
    if (f.settings.style == ArtStyle::PixelArt) flags |= gpu::kFramePixelArt;
    const AnimeLook& look = f.settings.anime;
    c.anime[0] = Vec4{look.shadowTone, look.middleTone, look.deepTone, look.edgeSoftness};
    c.anime[1] = Vec4{look.shadowSaturation, look.highlight, clamp(look.simplify, 0.0f, 1.0f), max(look.brushSize, 0.01f)};
    c.anime[2] = Vec4{look.bumps, look.saturation, clamp(look.lineWidth, 0.0f, 4.0f) * static_cast<f32>(f.height) / 1080.0f, look.innerWidth};
    c.anime[3] = Vec4{clamp(look.lineDarkness, 0.0f, 1.0f), cos(look.creaseAngle * kDegreesToRadians), look.lineDistance, max(look.tufts, 0.0f)};
    // (A probe captures the sky as it is: it is light for the scene)
    c.anime[4] = Vec4{clamp(look.clouds, 0.0f, 1.0f), max(look.glitter, 0.0f), clamp(look.hazeLayers, 0.0f, 1.0f), f.capture ? 0.0f : 1.0f};
    if (f.settings.style == ArtStyle::PixelArt) {
        const PixelLook& squares = f.settings.pixel;
        c.anime[2].z = 1.0f;
        c.anime[2].w = clamp(squares.inner, 0.0f, 1.0f);
        c.anime[3].x = clamp(squares.outline, 0.0f, 1.0f);
    }
    c.flags = flags;
}

// Diffuse GI probes: a grid around the camera, snapped to the probe spacing.
void placeGiProbes(FrameContext& f) {
    const f32 spacing = kGiSpacing;
    const Vec3 position = f.view.position;
    const Vec3 extent{spacing * (kGiProbes[0] - 1), spacing * (kGiProbes[1] - 1), spacing * (kGiProbes[2] - 1)};
    const Vec3 snapped{floor(position.x / spacing) * spacing, floor(position.y / spacing) * spacing, floor(position.z / spacing) * spacing};
    f.constants.gi = Vec4{spacing, spacing, spacing, 1.0f};
    f.constants.giOrigin = Vec4{snapped - Vec3{extent.x * 0.5f, extent.y * 0.25f, extent.z * 0.5f}, static_cast<f32>(kGiProbesPerRow)};
    u32 wrap[3];
    for (u32 i = 0; i < 3; ++i) {
        const i32 cell = static_cast<i32>(floor(f.constants.giOrigin[i] / spacing + 0.5f)) + f.viewState->giShift[i], count = static_cast<i32>(kGiProbes[i]);
        f.giCell[i] = cell;
        wrap[i] = static_cast<u32>(((cell % count) + count) % count);
    }
    f.constants.giWrap = wrap[0] | (wrap[1] << 10) | (wrap[2] << 20);
    f.constants.giProbeCounts = kGiProbes[0] | (kGiProbes[1] << 10) | (kGiProbes[2] << 20);
}

// The reflection probe whose box holds the camera replaces the sky environment.
void pickReflectionProbe(FrameContext& f) {
    if (f.capture) return;
    const Array<ReflectionProbeDesc>& descs = f.scene->reflectionProbes;
    const Array<ReflectionProbe>& probes = f.sceneState->probes;
    const Vec3 at = f.view.position;
    for (u32 i = 0; i < descs.size() && i < probes.size(); ++i) {
        const ReflectionProbeDesc& p = descs[i];
        const bool inside = at.x >= p.boxMin.x && at.y >= p.boxMin.y && at.z >= p.boxMin.z && at.x <= p.boxMax.x && at.y <= p.boxMax.y && at.z <= p.boxMax.z;
        if (!inside || !probes[i].valid) continue;
        f.environmentView = textureView(probes[i].filtered);
        f.constants.flags |= gpu::kFrameProbe | gpu::kFrameIbl;
        f.constants.probeBoxMin = Vec4{p.boxMin, 0.0f};
        f.constants.probeBoxMax = Vec4{p.boxMax, 0.0f};
        f.constants.probePosition = Vec4{p.position, p.intensity};
        return;
    }
}

// Where the draws of each group of instances go.
void placeDrawGroups(FrameContext& f) {
    f.groupOffsets = allocateTransient(f.r->device, gpu::kDrawGroups * 4, 256);
    u32* offsets = static_cast<u32*>(f.groupOffsets.cpu);
    const Span<const u32> draws = f.scene->groupDraws();
    for (u32 group = 0; group < gpu::kDrawGroups; ++group) {
        offsets[group] = f.drawCapacity;
        if (draws[group] == 0) continue;
        f.drawGroups.push(DrawGroup{group, f.drawCapacity, draws[group]});
        f.drawCapacity += draws[group];
    }
}

// The view's lights and shadow matrices, and the bind groups its passes share.
void createFrameData(FrameContext& f) {
    Renderer::Internal& r = *f.r;
    Scene& scene = *f.scene;
    f.lightBytes = max(scene.gpuLightCount(), 1u) * sizeof(gpu::GpuLight);
    f.lights = allocateTransient(r.device, f.lightBytes, 256);
    gpu::GpuLight* lights = static_cast<gpu::GpuLight*>(f.lights.cpu);
    lights[0] = gpu::GpuLight{};
    for (u32 i = 0; i < scene.gpuLightCount(); ++i) {
        lights[i] = scene.gpuLight(i);
        lights[i].shadow = f.lightShadowLayers[i];
    }
    f.frameBuffer = allocateTransient(r.device, sizeof(gpu::FrameConstants), 256);
    __builtin_memcpy(f.frameBuffer.cpu, &f.constants, sizeof(f.constants));
    f.shadowMatrices = allocateTransient(r.device, kShadowMatricesSize, 256);
    Mat4* matrices = static_cast<Mat4*>(f.shadowMatrices.cpu);
    for (u32 i = 0; i < kMaxShadowLayers; ++i) matrices[i] = Mat4::identity();
    Vec4* fractions = reinterpret_cast<Vec4*>(matrices + kMaxShadowLayers);
    for (u32 i = 0; i < kMaxShadowLayers; ++i) fractions[i] = Vec4{1.0f, 0, 0, 0};
    for (u32 i = 0; i < f.shadowViews.size(); ++i) {
        matrices[f.shadowLayers[i]] = f.shadowViews[i];
        fractions[f.shadowLayers[i]].x = f.shadowFractions[i];
    }
    __builtin_memcpy(fractions + kMaxShadowLayers, f.cascadeVolumes, sizeof(f.cascadeVolumes));

    buildFrameGroups(f);
    MeshPool& meshes = scene.meshes();
    const BindGroupEntry sceneEntries[] = {
        bufferEntry(0, scene.instanceBuffer()), bufferEntry(1, meshes.meshBuffer()),  bufferEntry(2, scene.materialBuffer()),
        bufferEntry(3, meshes.vertexBuffer()),  bufferEntry(6, meshes.indexBuffer()),
    };
    f.sceneGroup = transientGroup(f, r.sceneLayout, sceneEntries, "Scene");
    const TexturePool& textures = scene.textures();
    if (r.textureArrayLayout) {
        BindGroupEntry arrays[TexturePool::kSizes * 2];
        for (u32 i = 0; i < TexturePool::kSizes * 2; ++i) arrays[i] = textureEntry(i, textures.arrayView(i < TexturePool::kSizes, i % TexturePool::kSizes));
        f.materialGroup = transientGroup(f, r.textureArrayLayout, arrays, "Material textures");
    } else {
        f.materialGroup = bindlessGroup(r.device);
    }
    const BindGroupEntry clusterEntries[] = {bufferEntry(0, f.frameBuffer.buffer, f.frameBuffer.offset, sizeof(gpu::FrameConstants)),
                                             bufferEntry(1, f.lights.buffer, f.lights.offset, f.lightBytes), bufferEntry(11, scene.decalBuffer())};
    f.clusterFrameGroup = transientGroup(f, r.clusterFrameLayout, clusterEntries, "Cluster frame");
}

// The graph's handles for what the view keeps, and the targets most passes use.
void declareResources(FrameContext& f, ResourceState targetState) {
    Renderer::Internal& r = *f.r;
    ViewState& v = *f.viewState;
    FrameGraph& graph = *r.graph;
    Handles& h = f.h;
    const u32 slots = 2 + f.shadowViews.size();
    BufferDesc args;
    args.size = static_cast<u64>(slots) * max(f.drawCapacity, 1u) * sizeof(gpu::DrawCommand);
    h.args = graph.createBuffer(args, "Draw commands");
    BufferDesc counts;
    counts.size = slots * gpu::kDrawGroups * 4;
    h.counts = graph.createBuffer(counts, "Draw counts");
    h.visibility = graph.importBuffer(v.visibility, ResourceState::ShaderReadWrite, ResourceState::ShaderReadWrite, "Visibility");
    h.grid = graph.importBuffer(r.clusterGrid, ResourceState::ShaderRead, ResourceState::ShaderRead, "Cluster grid");
    h.items = graph.importBuffer(r.clusterItems, ResourceState::ShaderRead, ResourceState::ShaderRead, "Cluster items");
    h.exposure = graph.importBuffer(v.exposure, ResourceState::ShaderReadWrite, ResourceState::ShaderReadWrite, "Exposure");
    h.histogram = graph.importBuffer(v.histogram, ResourceState::ShaderReadWrite, ResourceState::ShaderReadWrite, "Histogram");
    h.hiz = graph.importTexture(v.hiz, ResourceState::Undefined, ResourceState::ShaderRead, "Hi-Z");
    if (f.shadowMaps) h.shadowMaps = graph.importTexture(f.shadowMaps, ResourceState::Undefined, ResourceState::ShaderRead, "Shadow maps");
    h.output = graph.importTexture(f.target, targetState, targetState, "Output");
    h.ao = graph.importTexture(v.ambientOcclusion, ResourceState::Undefined, ResourceState::ShaderRead, "AO");
    h.mask = graph.importTexture(v.shadowMask, ResourceState::Undefined, ResourceState::ShaderRead, "Shadow mask");
    h.reflections = graph.importTexture(v.reflections, ResourceState::Undefined, ResourceState::ShaderRead, "Reflections");
    if (v.giAtlas) h.gi = graph.importTexture(v.giAtlas, ResourceState::ShaderRead, ResourceState::ShaderRead, "GI probes");
    if (!f.capture) {
        h.historyPrevious = graph.importTexture(v.history[1 - v.historyIndex], v.historyValid ? ResourceState::ShaderRead : ResourceState::Undefined,
                                                ResourceState::ShaderRead, "History (previous)");
        h.historyCurrent = graph.importTexture(v.history[v.historyIndex], ResourceState::Undefined, ResourceState::ShaderRead, "History");
    }
    h.depth = screenTexture(f, kDepthFormat, "Depth");
    h.normals = screenTexture(f, kNormalFormat, "Normals");
    h.hdr = screenTexture(f, kHdrFormat, "Scene color");
    h.motion = screenTexture(f, kMotionFormat, "Motion vectors");
    if (f.samples > 1) {
        h.depthSamples = screenTexture(f, kDepthFormat, "Depth (samples)", f.samples);
        h.normalSamples = screenTexture(f, kNormalFormat, "Normals (samples)", f.samples);
        h.hdrSamples = screenTexture(f, kHdrFormat, "Scene color (samples)", f.samples);
        h.motionSamples = screenTexture(f, kMotionFormat, "Motion vectors (samples)", f.samples);
    }
}

// The profiler has one set of zones per frame: captures come before it starts.
template <typename Function>
void zone(FrameContext& f, GpuProfiler& profiler, CommandList* commands, const char* name, Function&& function) {
    if (f.capture) {
        function();
    } else {
        ScopedGpuZone scope(profiler, commands, name);
        function();
    }
}

} // namespace

// --- The frame -----------------------------------------------------------------------------------------

void Renderer::render(CommandList* commands, Scene& scene, const Camera& camera, rhi::Texture* target, ResourceState targetState,
                      f64 deltaSeconds) {
    RenderView view;
    view.scene = &scene;
    view.camera = camera;
    view.target = target;
    view.targetState = targetState;
    render(commands, {&view, 1}, deltaSeconds);
}

void Renderer::beginRender(CommandList* commands, Span<const RenderView> views) {
    Internal& r = *m_internal;
    ++m_frame;
    if (!r.dummyShadowReady) {
        cmdBarrier(commands, TextureBarrier{r.dummyShadow, ResourceState::Undefined, ResourceState::ShaderRead});
        r.dummyShadowReady = true;
    }
    const u32 slot = frameIndex(r.device);
    r.clusterGrid = r.clusterGrids[slot];
    r.clusterItems = r.clusterItemLists[slot];
    dropUnusedSceneStates(r, m_frame);
    for (const RenderView& view : views) {
        const f32 height = static_cast<f32>(view.rect.height > 0 ? view.rect.height : textureDesc(view.target).height);
        const Mat4 projection = view.camera.projectionMatrix(1.0f);
        view.scene->addStreamingView(view.camera.position, abs(projection(1, 1)) * height * 0.5f, projection(3, 3) == 0.0f);
    }
    for (const RenderView& view : views) {
        SceneState& state = sceneStateOf(r, *view.scene);
        if (state.lastUsed == m_frame) continue; // another view of the same scene
        state.lastUsed = m_frame;
        view.scene->upload();
        view.scene->uploadTextures(commands);
    }
}

void Renderer::render(CommandList* commands, Span<const RenderView> views, f64 deltaSeconds) {
    Internal& r = *m_internal;
    m_time += deltaSeconds;
    m_profiler.beginFrame(commands);
    beginRender(commands, views);
    // Async work is submitted before the frame's command list: it can only start a frame that has nothing recorded
    // yet for the buffers it writes.
    const bool async = views.size() == 1 && r.captureFrame != frameNumber(r.device) && !m_profiler.passes;
    for (usize i = 0; i < views.size(); ++i) {
        const RenderView& view = views[i];
        NT_ASSERT(view.id < r.views.size() && r.views[view.id], "Unknown view");
        NT_ASSERT(r.views[view.id]->lastFrame != m_frame, "Two views of a frame need different ids");
        renderView(commands, view, *r.views[view.id], deltaSeconds, async, false);
        // Materials that show what was just rendered.
        for (usize k = 0; k < views.size(); ++k) {
            bool seen = false;
            for (usize j = 0; j < k; ++j) seen = seen || views[j].scene == views[k].scene;
            const TextureId texture = seen ? kNoTexture : views[k].scene->textures().findTarget(view.target);
            if (texture != kNoTexture) updateTargetTexture(commands, *views[k].scene, texture, view.targetState);
        }
    }
    m_profiler.endFrame(commands);
    for (const RenderView& view : views) view.scene->endFrame(); // does nothing the second time
}

void Renderer::renderView(CommandList* commands, const RenderView& view, ViewState& state, f64 deltaSeconds, bool async, bool capture) {
    Internal& r = *m_internal;
    Scene& scene = *view.scene;
    FrameContext f;
    f.r = &r;
    f.viewState = &state;
    f.sceneState = &sceneStateOf(r, scene);
    f.scene = &scene;
    for (const FeatureSlot& feature : m_features) {
        if (!feature.scene || feature.scene == &scene) f.features.push(feature.feature);
    }
    f.settings = view.settings ? *view.settings : settings;
    f.target = view.target;
    f.deltaSeconds = deltaSeconds;
    f.time = m_time;
    f.frame = m_frame;
    f.capture = capture;
    f.asyncClusters = async;

    if (state.scene != scene.id()) resetView(r, state);
    state.scene = scene.id();
    state.lastFrame = m_frame;
    resolveSettings(f, pathFor(f.settings));
    const RenderSettings& s = f.settings;

    const TextureDesc& targetDesc = textureDesc(f.target);
    f.rect = view.rect;
    f.rect.x = min(f.rect.x, targetDesc.width - 1);
    f.rect.y = min(f.rect.y, targetDesc.height - 1);
    const u32 roomX = targetDesc.width - f.rect.x, roomY = targetDesc.height - f.rect.y;
    f.rect.width = f.rect.width == 0 ? roomX : min(f.rect.width, roomX);
    f.rect.height = f.rect.height == 0 ? roomY : min(f.rect.height, roomY);
    f.outputWidth = f.rect.width;
    f.outputHeight = f.rect.height;
    f.scale = !s.taa ? 1.0f : clamp(s.renderScale, 0.25f, 1.0f); // upscaling is temporal
    f.width = max(1u, static_cast<u32>(static_cast<f32>(f.outputWidth) * f.scale));
    f.height = max(1u, static_cast<u32>(static_cast<f32>(f.outputHeight) * f.scale));
    if (s.style == ArtStyle::PixelArt && !capture) {
        f.square = max(static_cast<u32>(static_cast<f32>(f.outputHeight) / max(s.pixel.rows, 16.0f) + 0.5f), 1u);
        f.width = (f.outputWidth + f.square - 1) / f.square, f.height = (f.outputHeight + f.square - 1) / f.square;
        f.scale = 1.0f / static_cast<f32>(f.square);
        f.settings.lodPixelError *= 0.35f; // simplified ropes and bars are flat, and break into dots where one sees their edge
    }
    f.instanceCount = scene.instanceHighWater();
    prepareView(r, state, {f.width, f.height, f.outputWidth, f.outputHeight, f.instanceCount, !capture, s.globalIllumination,
                           {s.denoise && s.shadows == ShadowMode::RayTraced, s.denoise && s.ambientOcclusion == AmbientOcclusionMode::RayTraced,
                            s.denoise && s.reflections == ReflectionMode::RayTraced}});

    f.view = makeViewMatrices(view.camera, f.width, f.height, m_frame, s.taa, state.hasPrevious ? &state.matrices : nullptr);
    setupShadows(f, view.camera);
    fillConstants(f, view.camera);
    gpu::FrameConstants& c = f.constants;
    c.layerMask = view.layers;
    if (s.shadows == ShadowMode::RayTraced) c.flags |= gpu::kFrameShadows | gpu::kFrameRayTracedShadows;
    if (s.ambientOcclusion != AmbientOcclusionMode::Off) c.flags |= gpu::kFrameAo;
    if (s.reflections != ReflectionMode::Off) c.flags |= gpu::kFrameSsr;
    if (s.globalIllumination && state.giValid) c.flags |= gpu::kFrameGi;
    if (f.volumetric) c.flags &= ~static_cast<u32>(gpu::kFrameFog); // the froxels replace analytic height fog
    if (s.autoExposure) c.exposure.x = 1.0f;                        // the exposure buffer carries it
    c.jitter = Vec4{f.view.jitter.x, f.view.jitter.y, state.matrices.jitter.x, state.matrices.jitter.y};
    placeGiProbes(f);
    pickReflectionProbe(f);
    if (s.autoExposure != state.exposureAuto) {
        const f32 value[4] = {s.autoExposure ? 0.0f : 1.0f, 0, 0, 0}; // 0: adopt the first measurement
        uploadBuffer(r.device, state.exposure, 0, value, sizeof(value));
        state.exposureAuto = s.autoExposure;
    }

    placeDrawGroups(f);
    if (!f.compact && !f.meshlets && f.settings.drawBounds) boundDraws(f);
    createFrameData(f);
    zone(f, m_profiler, commands, "Atmosphere", [&] { updateAtmosphere(f, commands); });
    if (s.ibl && f.sceneState->environmentValid && !(c.flags & gpu::kFrameIbl)) {
        // The environment became valid this frame.
        c.flags |= gpu::kFrameIbl;
        __builtin_memcpy(f.frameBuffer.cpu, &c, sizeof(c));
        buildFrameGroups(f);
    }
    if (!f.shadowViews.empty()) f.shadowFrameGroup = makeFrameGroup(f, true, r.frameLayout);
    // Before the acceleration structures: features deform meshes here.
    for (RenderFeature* feature : f.features) {
        FeatureContext context = featureContext(f, commands);
        feature->prepare(context);
    }
    if (s.shadows == ShadowMode::RayTraced || s.ambientOcclusion == AmbientOcclusionMode::RayTraced || s.reflections == ReflectionMode::RayTraced ||
        (s.globalIllumination && !s.softwareRays)) {
        zone(f, m_profiler, commands, "Acceleration structures", [&] { f.tlas = sceneTlas(r, *f.sceneState, scene, commands, m_frame, capture); });
    }

    if (s.globalIllumination && s.softwareRays) f.softwareScene = updateRayScene(r, state, scene, f.view.position);

    FrameGraph& graph = *r.graph;
    graph.reset();
    declareResources(f, view.targetState);
    addCullingAndPrepass(f);
    addLightClusters(f);
    addShadowMaps(f);
    addScreenEffects(f);
    addGlobalIllumination(f);
    addOpaque(f);
    addInk(f);
    addVolumetricFog(f);
    addTransparency(f);
    addPostProcessing(f);
    graph.compile();
    graph.profiler = m_profiler.passes && !capture ? &m_profiler : nullptr;
    zone(f, m_profiler, commands, "Scene", [&] { graph.execute(commands); });
    for (BindGroup* group : f.transientGroups) destroyBindGroup(r.device, group);
    state.denoiseGeometryValid = f.denoised;

    if (capture) return;
    if (s.taa) {
        state.historyValid = true;
        state.historyIndex = 1 - state.historyIndex;
    }
    state.matrices = f.view;
    state.hasPrevious = true;
    state.stats.instances = f.instanceCount;
    state.stats.lights = scene.gpuLightCount();
    state.stats.shadowViews = f.shadowViews.size();
    state.stats.shadowTexels = 0;
    for (const f32 fraction : f.shadowFractions) {
        const u64 across = static_cast<u64>(fraction * static_cast<f32>(f.settings.shadowMapSize));
        state.stats.shadowTexels += across * across;
    }
    state.stats.path = f.path;
    state.stats.graph = graph.stats();
    state.stats.draws = f.drawsIssued;
    state.stats.drawsSaved = f.drawsSaved;
}

// --- Render targets shown by materials ---------------------------------------------------------------------

void Renderer::updateTargetTexture(CommandList* commands, Scene& scene, TextureId id, ResourceState targetState) {
    Internal& r = *m_internal;
    TexturePool& pool = scene.textures();
    rhi::Texture* target = pool.target(id);
    if (!target) return;
    pool.upload(commands); // it may be new
    u32 layer = 0;
    rhi::Texture* texture = pool.gpuTexture(id, layer);
    const TextureDesc& desc = textureDesc(texture);
    ScopedMarker marker(commands, "Target texture");
    if (targetState != ResourceState::ShaderRead) cmdBarrier(commands, TextureBarrier{target, targetState, ResourceState::ShaderRead});
    Array<TextureView*> views;
    for (u32 mip = 0; mip < desc.mipLevels; ++mip) {
        TextureViewDesc view;
        view.type = TextureType::Texture2D;
        view.baseMip = mip;
        view.mipCount = 1;
        view.baseLayer = layer;
        view.layerCount = 1;
        views.push(createTextureView(r.device, texture, view));
        const BindGroupEntry entries[] = {textureEntry(0, mip == 0 ? textureView(target) : views[mip - 1]), samplerEntry(1, r.linearClamp)};
        BindGroup* group = createBindGroup(r.device, {r.blitLayout, entries, "Target texture"});
        cmdBarrier(commands, TextureBarrier{texture, ResourceState::Undefined, ResourceState::ColorAttachment, mip, 1, layer, 1});
        const ColorAttachment color{views[mip], LoadOp::DontCare, StoreOp::Store, {}};
        RenderingDesc pass;
        pass.colors = {&color, 1};
        cmdBeginRendering(commands, pass);
        cmdBindPipeline(commands, r.blitPipeline);
        cmdBindGroup(commands, 0, group);
        cmdDraw(commands, 3);
        cmdEndRendering(commands);
        cmdBarrier(commands, TextureBarrier{texture, ResourceState::ColorAttachment, ResourceState::ShaderRead, mip, 1, layer, 1});
        destroyBindGroup(r.device, group);
    }
    for (TextureView* view : views) destroyTextureView(r.device, view);
    if (targetState != ResourceState::ShaderRead) cmdBarrier(commands, TextureBarrier{target, ResourceState::ShaderRead, targetState});
}

} // namespace nt::render
