#include "FrameContext.h"

namespace nt::render {

using namespace rhi;

namespace {

// A screen-space (or ray-traced) compute effect writing `output` (8x8 groups over the screen).
void addEffect(FrameGraph& graph, FrameContext* fp, const char* name, Pipeline* pipeline, bool rayTraced, FgTexture input, FgTexture output,
               EffectPush push) {
    graph.addPass(
        name,
        [&](FrameGraph::Builder& b) {
            const Handles& h = fp->h;
            b.read(h.depth, ResourceState::ShaderRead);
            b.read(h.normals, ResourceState::ShaderRead);
            if (input.valid()) b.read(input, ResourceState::ShaderRead);
            if (!rayTraced) b.read(h.historyPrevious, ResourceState::ShaderRead);
            readFrameInputs(*fp, b);
            b.write(output, ResourceState::ShaderReadWrite);
        },
        [fp, pipeline, rayTraced, input, output, push](FrameGraph::Context& ctx) {
            FrameContext& f = *fp;
            Renderer::Internal& r = *f.r;
            CommandList* cmd = ctx.commands();
            BindGroup* group;
            if (rayTraced) {
                BindGroupEntry entries[4];
                entries[0] = textureEntry(0, ctx.view(f.h.depth));
                entries[1] = textureEntry(1, ctx.view(f.h.normals));
                entries[2] = textureEntry(4, ctx.view(output));
                entries[3].binding = 8;
                entries[3].accelerationStructure = f.tlas;
                group = transientGroup(f, r.rtLayout, entries, "Ray tracing");
            } else {
                const BindGroupEntry entries[] = {textureEntry(0, ctx.view(f.h.depth)),
                                                  textureEntry(1, ctx.view(f.h.normals)),
                                                  textureEntry(2, f.viewState->historyValid ? ctx.view(f.h.historyPrevious) : textureView(r.white)),
                                                  textureEntry(3, textureView(f.viewState->hiz)),
                                                  textureEntry(4, ctx.view(output)),
                                                  textureEntry(5, input.valid() ? ctx.view(input) : textureView(r.white))};
                group = transientGroup(f, r.effectLayout, entries, "Effect");
            }
            cmdBindPipeline(cmd, pipeline);
            cmdBindGroup(cmd, 0, f.frameGroup);
            cmdBindGroup(cmd, 1, f.sceneGroup);
            cmdBindGroup(cmd, 2, group);
            if (rayTraced) {
                cmdBindGroup(cmd, 3, f.materialGroup);
            }
            cmdPushConstants(cmd, push);
            cmdDispatch(cmd, (f.width + 7) / 8, (f.height + 7) / 8);
        });
}

// Denoises a ray-traced effect into `output` (one of the persistent textures lighting samples).
void addDenoiser(FrameGraph& graph, FrameContext* fp, DenoisedEffect effect, FgTexture surfaces, FgTexture raw, FgTexture output,
                 f32 maxFrames) {
    FrameContext& f = *fp;
    ViewState& v = *f.viewState;
    const u32 index = static_cast<u32>(effect);
    const bool valid = v.denoisedValid[index] && v.denoiseGeometryValid;
    const ResourceState before = v.denoisedValid[index] ? ResourceState::ShaderRead : ResourceState::Undefined;
    const FgTexture history = graph.importTexture(v.denoised[index], before, ResourceState::ShaderRead, "Denoised (history)");
    const FgTexture averaged = screenTexture(f, Format::RGBA16Float, "Denoised over time");
    const FgTexture filtered = screenTexture(f, Format::RGBA16Float, "Denoised over neighbors");
    const u32 mode = effect == DenoisedEffect::Reflections ? 1 : effect == DenoisedEffect::Shadows ? 8 : 0;
    auto pass = [&](const char* name, Pipeline* pipeline, FgTexture input, FgTexture past, FgTexture target, EffectPush push) {
        graph.addPass(
            name,
            [&](FrameGraph::Builder& b) {
                b.read(f.h.depth, ResourceState::ShaderRead);
                b.read(f.h.normals, ResourceState::ShaderRead);
                b.read(input, ResourceState::ShaderRead);
                if (past.valid()) {
                    b.read(past, ResourceState::ShaderRead);
                    b.read(surfaces, ResourceState::ShaderRead);
                }
                b.write(target, ResourceState::ShaderReadWrite);
            },
            [fp, pipeline, surfaces, input, past, target, push](FrameGraph::Context& ctx) {
                FrameContext& fc = *fp;
                CommandList* cmd = ctx.commands();
                const BindGroupEntry entries[] = {textureEntry(0, ctx.view(fc.h.depth)),
                                                  textureEntry(1, ctx.view(fc.h.normals)),
                                                  textureEntry(2, past.valid() ? ctx.view(past) : textureView(fc.r->white)),
                                                  textureEntry(3, past.valid() ? ctx.view(surfaces) : textureView(fc.r->white)),
                                                  textureEntry(4, ctx.view(target)),
                                                  textureEntry(5, ctx.view(input))};
                cmdBindPipeline(cmd, pipeline);
                cmdBindGroup(cmd, 0, fc.frameGroup);
                cmdBindGroup(cmd, 1, fc.sceneGroup);
                cmdBindGroup(cmd, 2, transientGroup(fc, fc.r->effectLayout, entries, "Denoiser"));
                cmdPushConstants(cmd, push);
                cmdDispatch(cmd, (fc.width + 7) / 8, (fc.height + 7) / 8);
            });
    };
    const u32 frame32 = static_cast<u32>(f.frame);
    pass("Denoise (time)", f.r->denoiseTemporalPipeline, raw, valid ? history : FgTexture{}, averaged,
         EffectPush{maxFrames, 0, 0, frame32, Vec2{}, mode | (valid ? 0u : 2u), 0});
    // The history keeps what was averaged over time alone: blurring it again in every frame would wash shadows out.
    addCopy(graph, "Keep the history", averaged, history);
    const FgTexture again = screenTexture(f, Format::RGBA16Float, "Denoised over more neighbors");
    pass("Denoise (1)", f.r->denoiseSpatialPipeline, averaged, FgTexture{}, filtered, EffectPush{0, 0, 0, frame32, Vec2{1, 0}, mode, 0});
    pass("Denoise (2)", f.r->denoiseSpatialPipeline, filtered, FgTexture{}, again, EffectPush{0, 0, 0, frame32, Vec2{2, 0}, mode, 0});
    pass("Denoise (4)", f.r->denoiseSpatialPipeline, again, FgTexture{}, output, EffectPush{0, 0, 0, frame32, Vec2{4, 0}, mode | 4u, 0});
}

// Keeps the surfaces of this frame for the next one's denoisers.
void storeSurfaces(FrameGraph& graph, FrameContext* fp, FgTexture geometry) {
    graph.addPass(
        "Store surfaces",
        [&](FrameGraph::Builder& b) {
            b.read(fp->h.depth, ResourceState::ShaderRead);
            b.read(fp->h.normals, ResourceState::ShaderRead);
            b.write(geometry, ResourceState::ShaderReadWrite);
        },
        [fp, geometry](FrameGraph::Context& ctx) {
            FrameContext& f = *fp;
            CommandList* cmd = ctx.commands();
            TextureView* white = textureView(f.r->white);
            const BindGroupEntry entries[] = {textureEntry(0, ctx.view(f.h.depth)), textureEntry(1, ctx.view(f.h.normals)), textureEntry(2, white),
                                              textureEntry(3, white), textureEntry(4, ctx.view(geometry)), textureEntry(5, white)};
            cmdBindPipeline(cmd, f.r->storeGeometryPipeline);
            cmdBindGroup(cmd, 0, f.frameGroup);
            cmdBindGroup(cmd, 1, f.sceneGroup);
            cmdBindGroup(cmd, 2, transientGroup(f, f.r->effectLayout, entries, "Store surfaces"));
            cmdPushConstants(cmd, EffectPush{});
            cmdDispatch(cmd, (f.width + 7) / 8, (f.height + 7) / 8);
        });
}

} // namespace

// Screen-space and ray-traced effects: computed into transient textures, then copied into the persistent
// ones the frame group samples (WebGPU forbids sampling and writing one texture in the same dispatch).
void addScreenEffects(FrameContext& f) {
    Renderer::Internal& r = *f.r;
    const RenderSettings& s = f.settings;
    FrameGraph& graph = *f.r->graph;
    Handles& h = f.h;
    FrameContext* fp = &f;
    const u32 frame32 = static_cast<u32>(f.frame);
    bool denoised[3] = {};
    const bool denoising = s.denoise && f.viewState->denoiseGeometry;
    const ResourceState before = f.viewState->denoiseGeometryValid ? ResourceState::ShaderRead : ResourceState::Undefined;
    const FgTexture surfaces = denoising ? graph.importTexture(f.viewState->denoiseGeometry, before, ResourceState::ShaderRead, "Last surfaces") : FgTexture{};
    if (s.ambientOcclusion == AmbientOcclusionMode::ScreenSpace || (s.ambientOcclusion == AmbientOcclusionMode::RayTraced && f.tlas)) {
        const FgTexture raw = screenTexture(f, Format::RGBA16Float, "AO (raw)");
        const FgTexture blurred = screenTexture(f, Format::RGBA16Float, "AO (blurred)");
        if (s.ambientOcclusion == AmbientOcclusionMode::RayTraced) {
            addEffect(graph, fp, "Ray-traced AO", r.rtAoPipeline, true, FgTexture{}, raw, EffectPush{s.aoRadius * 2.0f, s.aoIntensity, 4, frame32, Vec2{}, 0, 0});
        } else {
            addEffect(graph, fp, "SSAO", r.aoPipeline, false, FgTexture{}, raw, EffectPush{s.aoRadius, s.aoIntensity, 16, frame32, Vec2{}, 0, 0});
        }
        if (s.ambientOcclusion == AmbientOcclusionMode::RayTraced && s.denoise) {
            addDenoiser(graph, fp, DenoisedEffect::Occlusion, surfaces, raw, h.ao, 32.0f);
            denoised[static_cast<u32>(DenoisedEffect::Occlusion)] = true;
        } else {
            addEffect(graph, fp, "AO blur (horizontal)", r.blurPipeline, false, raw, blurred, EffectPush{0, 0, 0, frame32, Vec2{1, 0}, 0, 0});
            addEffect(graph, fp, "AO blur (vertical)", r.blurPipeline, false, blurred, raw, EffectPush{0, 0, 0, frame32, Vec2{0, 1}, 0, 0});
            addCopy(graph, "AO copy", raw, h.ao);
        }
    } else {
        addClear(graph, "Clear AO", h.ao, {1, 1, 1, 1});
    }
    if (s.shadows == ShadowMode::RayTraced && f.tlas) {
        const FgTexture raw = screenTexture(f, Format::RGBA16Float, "Shadow mask (raw)");
        addEffect(graph, fp, "Ray-traced shadows", r.rtShadowsPipeline, true, FgTexture{}, raw, EffectPush{0, 0, 1, frame32, Vec2{}, 0, 0});
        if (s.denoise) {
            // Shadows of a sun that jumped are somewhere else.
            const Vec3 sun = normalize(f.scene->sun.direction);
            if (dot(sun, f.viewState->denoiseSun) < 0.9998f) f.viewState->denoisedValid[static_cast<u32>(DenoisedEffect::Shadows)] = false;
            f.viewState->denoiseSun = sun;
            addDenoiser(graph, fp, DenoisedEffect::Shadows, surfaces, raw, h.mask, 24.0f);
            denoised[static_cast<u32>(DenoisedEffect::Shadows)] = true;
        } else {
            addCopy(graph, "Shadow mask copy", raw, h.mask);
        }
    } else {
        addClear(graph, "Clear shadow mask", h.mask, {1, 1, 1, 1});
    }
    if (s.reflections == ReflectionMode::ScreenSpace || (s.reflections == ReflectionMode::RayTraced && f.tlas)) {
        const FgTexture raw = screenTexture(f, Format::RGBA16Float, "Reflections (raw)");
        if (s.reflections == ReflectionMode::RayTraced) {
            addEffect(graph, fp, "Ray-traced reflections", r.rtReflectionsPipeline, true, FgTexture{}, raw, EffectPush{0, 0, 1, frame32, Vec2{}, 0, 0});
        } else {
            addEffect(graph, fp, "SSR", r.ssrPipeline, false, FgTexture{}, raw, EffectPush{30.0f, 1.0f, 48, frame32, Vec2{}, 0, 0});
        }
        if (s.reflections == ReflectionMode::RayTraced && s.denoise) {
            addDenoiser(graph, fp, DenoisedEffect::Reflections, surfaces, raw, h.reflections, 24.0f);
            denoised[static_cast<u32>(DenoisedEffect::Reflections)] = true;
        } else {
            addCopy(graph, "Reflections copy", raw, h.reflections);
        }
    } else {
        addClear(graph, "Clear reflections", h.reflections, {0, 0, 0, 0});
    }
    if (denoised[0] || denoised[1] || denoised[2]) storeSurfaces(graph, fp, surfaces);
    f.denoised = denoised[0] || denoised[1] || denoised[2];
    for (u32 i = 0; i < 3; ++i) f.viewState->denoisedValid[i] = denoised[i];
}

// Whether the scene is lit very differently from the last frame: a lamp switched on in the dark, day to night. What
// the probes have learned is then worthless, and would take seconds to fade.
bool lightJumped(FrameContext& f) {
    constexpr f32 kLampArea = 25.0f; // square meters lit by a lamp, roughly: candela to lux
    ViewState& v = *f.viewState;
    const Scene& scene = *f.scene;
    const Vec3 sun = scene.sun.direction * scene.sun.illuminance;
    f32 lamps = 0.0f;
    for (LightId i = 0; i < scene.lightCount(); ++i) {
        if (scene.lightAlive(i)) lamps += scene.light(i).intensity / kLampArea;
    }
    const f32 change = length(sun - v.giSun) + abs(lamps - v.giLamps);
    const f32 brightest = max(length(sun) + lamps, length(v.giSun) + v.giLamps);
    v.giSun = sun;
    v.giLamps = lamps;
    return change > 0.3f * brightest;
}

// Trace rays from every probe, blend them into a copy of the atlas, publish.
void addGlobalIllumination(FrameContext& f) {
    if (!f.settings.globalIllumination || !(f.settings.softwareRays ? f.softwareScene : f.tlas != nullptr)) return;
    FrameGraph& graph = *f.r->graph;
    Handles& h = f.h;
    FrameContext* fp = &f;
    const u32 frame32 = static_cast<u32>(f.frame);
    const FgTexture scratch = graph.importTexture(f.viewState->giScratch, ResourceState::Undefined, ResourceState::ShaderRead, "GI probes (update)");
    const FgBuffer rays = graph.importBuffer(f.viewState->giRays, ResourceState::ShaderReadWrite, ResourceState::ShaderReadWrite, "GI rays");
    for (u32 i = 0; i < 3; ++i) {
        f.giMoved[i] = f.giCell[i] - f.viewState->giCell[i];
        f.viewState->giCell[i] = f.giCell[i];
    }
    if (lightJumped(f)) {
        f.viewState->giAge = 0;
        addClear(graph, "Clear GI probes", h.gi, {0, 0, 0, 0});
    }
    // The average of all frames at first, then a moving one.
    const u32 turns = f.viewState->giAge == 0 ? 1 : f.settings.giFrames;
    const f32 age = static_cast<f32>((f.viewState->giAge++ + turns - 1) / turns), hysteresis = min(age / (age + 1.0f), turns > 1 ? 0.92f : 0.97f);
    graph.addPass(
        "GI probes",
        [&](FrameGraph::Builder& b) {
            readFrameInputs(f, b);
            b.write(scratch, ResourceState::ShaderReadWrite);
            b.write(rays, ResourceState::ShaderReadWrite);
        },
        [fp, frame32, hysteresis, turns](FrameGraph::Context& ctx) {
            FrameContext& fc = *fp;
            Renderer::Internal& ri = *fc.r;
            CommandList* cmd = ctx.commands();
            const ViewState& v = *fc.viewState;
            const ProbePush push{{kGiProbes[0], kGiProbes[1], kGiProbes[2]}, kGiRaysPerProbe, {fc.giMoved[0], fc.giMoved[1], fc.giMoved[2]}, hysteresis, frame32, turns};
            const bool software = fc.settings.softwareRays;
            BindGroupEntry entries[] = {bufferEntry(9, v.giRays), textureEntry(10, textureView(v.giScratch)), {}};
            entries[2].binding = 8;
            entries[2].accelerationStructure = fc.tlas;
            cmdBindPipeline(cmd, software ? ri.traceProbesSoftwarePipeline : ri.traceProbesPipeline);
            cmdBindGroup(cmd, 0, fc.frameGroup);
            if (software) {
                const MeshPool& meshes = fc.scene->meshes();
                const BindGroupEntry scene[] = {bufferEntry(2, fc.scene->materialBuffer()), bufferEntry(20, meshes.rayNodeBuffer()), bufferEntry(21, meshes.rayTriangleBuffer()),
                                                bufferEntry(22, v.rayTop), bufferEntry(23, v.rayInstances)};
                cmdBindGroup(cmd, 1, transientGroup(fc, ri.raySceneLayout, scene, "Ray scene"));
                cmdBindGroup(cmd, 2, transientGroup(fc, ri.probeLayout, {entries, 2}, "GI probes"));
            } else {
                cmdBindGroup(cmd, 1, fc.sceneGroup);
                cmdBindGroup(cmd, 2, transientGroup(fc, ri.probeHardwareLayout, entries, "GI probes"));
            }
            cmdBindGroup(cmd, 3, fc.materialGroup);
            cmdPushConstants(cmd, push);
            constexpr u32 kProbeCount = kGiProbes[0] * kGiProbes[1] * kGiProbes[2];
            static_assert(kGiRaysPerProbe == 64, "One group per probe (Probes.slang)");
            cmdDispatch(cmd, min(kProbeCount, 1024u), (kProbeCount + 1023) / 1024);
            cmdBarrier(cmd, BufferBarrier{v.giRays, ResourceState::ShaderReadWrite, ResourceState::ShaderReadWrite});
            cmdBindPipeline(cmd, ri.updateProbesPipeline);
            cmdBindGroup(cmd, 0, fc.frameGroup);
            cmdBindGroup(cmd, 1, ri.emptyGroup);
            cmdBindGroup(cmd, 2, transientGroup(fc, ri.probeLayout, {entries, 2}, "GI probes"));
            cmdPushConstants(cmd, push);
            const TextureDesc& atlas = textureDesc(fc.viewState->giScratch);
            cmdDispatch(cmd, atlas.width / 8, atlas.height / 8);
        });
    addCopy(graph, "GI publish", scratch, h.gi);
    f.viewState->giValid = true;
}

// Inject light into froxels, integrate front to back, apply over the scene.
void addVolumetricFog(FrameContext& f) {
    if (!f.volumetric) return;
    FrameGraph& graph = *f.r->graph;
    Handles& h = f.h;
    FrameContext* fp = &f;
    TextureDesc froxel;
    froxel.type = TextureType::Texture3D;
    froxel.format = Format::RGBA16Float;
    froxel.width = kFroxels[0];
    froxel.height = kFroxels[1];
    froxel.depth = kFroxels[2];
    const FgTexture injected = graph.createTexture(froxel, "Froxels");
    const FgTexture integrated = graph.createTexture(froxel, "Froxels (integrated)");
    graph.addPass(
        "Fog injection",
        [&](FrameGraph::Builder& b) {
            readFrameInputs(f, b);
            b.write(injected, ResourceState::ShaderReadWrite);
        },
        [fp, injected](FrameGraph::Context& ctx) {
            FrameContext& fc = *fp;
            Renderer::Internal& ri = *fc.r;
            CommandList* cmd = ctx.commands();
            const BindGroupEntry entries[] = {textureEntry(0, textureView(ri.dummyDepth)), textureEntry(6, ctx.view(injected)),
                                              textureEntry(7, textureView(ri.dummyVolume))};
            cmdBindPipeline(cmd, ri.injectFogPipeline);
            cmdBindGroup(cmd, 0, fc.litFrameGroup);
            cmdBindGroup(cmd, 1, fc.sceneGroup);
            cmdBindGroup(cmd, 2, transientGroup(fc, ri.fogLayout, entries, "Fog injection"));
            cmdPushConstants(cmd, EffectPush{0, 0, 0, static_cast<u32>(fc.frame), Vec2{}, 0, 0});
            cmdDispatch(cmd, (kFroxels[0] + 7) / 8, (kFroxels[1] + 7) / 8, kFroxels[2]);
        });
    graph.addPass(
        "Fog integration",
        [&](FrameGraph::Builder& b) {
            b.read(injected, ResourceState::ShaderRead);
            b.write(integrated, ResourceState::ShaderReadWrite);
        },
        [fp, injected, integrated](FrameGraph::Context& ctx) {
            FrameContext& fc = *fp;
            Renderer::Internal& ri = *fc.r;
            CommandList* cmd = ctx.commands();
            const BindGroupEntry entries[] = {textureEntry(0, textureView(ri.dummyDepth)), textureEntry(6, ctx.view(integrated)),
                                              textureEntry(7, ctx.view(injected))};
            cmdBindPipeline(cmd, ri.integrateFogPipeline);
            cmdBindGroup(cmd, 0, fc.litFrameGroup);
            cmdBindGroup(cmd, 1, fc.sceneGroup);
            cmdBindGroup(cmd, 2, transientGroup(fc, ri.fogLayout, entries, "Fog integration"));
            cmdPushConstants(cmd, EffectPush{0, 0, 0, 0, Vec2{}, 0, 0});
            cmdDispatch(cmd, (kFroxels[0] + 7) / 8, (kFroxels[1] + 7) / 8);
        });
    graph.addPass(
        "Fog",
        [&](FrameGraph::Builder& b) {
            b.read(integrated, ResourceState::ShaderRead);
            b.read(h.depth, ResourceState::ShaderRead);
            readFrameInputs(f, b);
            b.write(h.hdr, ResourceState::ColorAttachment);
        },
        [fp, integrated](FrameGraph::Context& ctx) {
            FrameContext& fc = *fp;
            Renderer::Internal& ri = *fc.r;
            CommandList* cmd = ctx.commands();
            const BindGroupEntry entries[] = {textureEntry(0, ctx.view(fc.h.depth)), textureEntry(6, textureView(ri.dummyVolume)),
                                              textureEntry(7, ctx.view(integrated))};
            const ColorAttachment color{ctx.view(fc.h.hdr), LoadOp::Load, StoreOp::Store, {}};
            RenderingDesc pass;
            pass.colors = {&color, 1};
            cmdBeginRendering(cmd, pass);
            cmdBindPipeline(cmd, ri.applyFogPipeline);
            cmdBindGroup(cmd, 0, fc.litFrameGroup);
            cmdBindGroup(cmd, 1, fc.sceneGroup);
            cmdBindGroup(cmd, 2, transientGroup(fc, ri.fogLayout, entries, "Fog"));
            cmdPushConstants(cmd, EffectPush{0, 0, 0, 0, Vec2{}, 0, 0});
            cmdDraw(cmd, 3);
            cmdEndRendering(cmd);
        });
}

} // namespace nt::render
