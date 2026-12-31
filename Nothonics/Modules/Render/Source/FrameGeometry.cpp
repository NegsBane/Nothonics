#include "FrameContext.h"

#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::render {

using namespace rhi;

void bindCull(FrameContext& f, FrameGraph::Context& ctx, Pipeline* pipeline) {
    Renderer::Internal& r = *f.r;
    const BindGroupEntry entries[] = {bufferEntry(0, ctx.buffer(f.h.args)), bufferEntry(1, ctx.buffer(f.h.counts)),
                                      bufferEntry(2, ctx.buffer(f.h.visibility)), textureEntry(3, textureView(f.viewState->hiz)),
                                      bufferEntry(4, f.groupOffsets.buffer, f.groupOffsets.offset, gpu::kDrawGroups * 4)};
    BindGroup* group = transientGroup(f, r.cullLayout, entries, "Culling");
    cmdBindPipeline(ctx.commands(), pipeline);
    cmdBindGroup(ctx.commands(), 0, f.frameGroup);
    cmdBindGroup(ctx.commands(), 1, f.sceneGroup);
    cmdBindGroup(ctx.commands(), 2, group);
}

void cullDispatch(FrameContext& f, CommandList* cmd, u32 mode, u32 slot, u32 layer) {
    const CullPush push{mode,
                        f.instanceCount,
                        f.viewState->hizMipCount,
                        layer,
                        Vec2{static_cast<f32>(f.width), static_cast<f32>(f.height)},
                        slot * f.drawCapacity,
                        slot};
    cmdPushConstants(cmd, push);
    cmdDispatch(cmd, (f.instanceCount + 63) / 64);
}

Pipeline* cullPipelineOf(const FrameContext& f) { return f.meshlets ? f.r->cullMeshletPipeline : f.r->cullPipeline; }

void drawInstances(FrameContext& f, FrameGraph::Context& ctx, DrawPass pass, u32 firstView, u32 viewCount, u32 shadowLayer) {
    Renderer::Internal& r = *f.r;
    CommandList* cmd = ctx.commands();
    const bool meshlets = f.meshlets;
    const bool shadow = pass == DrawPass::Shadow;
    bool bound = false;
    const u32 groups = f.drawGroups.size();
    for (u32 k = 0; k < groups; ++k) {
        const DrawGroup& g = f.drawGroups[k];
        // How many draws each view needs: all of the range, or what the CPU knows to be enough.
        const auto countOf = [&](u32 view) { return f.drawBounds.empty() ? g.count : min(g.count, f.drawBounds[view * groups + k]); };
        u32 most = 0;
        for (u32 view = firstView; view < firstView + viewCount; ++view) most = max(most, countOf(view));
        if (most == 0) continue;
        Pipeline* pipeline = drawPipeline(r, pass, g.group, meshlets, shadow ? 1 : f.samples);
        if (!pipeline) continue;
        cmdBindPipeline(cmd, pipeline);
        if (!bound) {
            // The pipelines of a pass share a layout: what is bound stays.
            cmdBindGroup(cmd, 0, shadow ? f.shadowFrameGroup : f.frameGroup);
            cmdBindGroup(cmd, 1, f.sceneGroup);
            cmdBindGroup(cmd, 2, f.materialGroup);
            if (meshlets) {
                MeshPool& pool = f.scene->meshes();
                const BindGroupEntry entries[] = {bufferEntry(0, pool.meshletBuffer()), bufferEntry(1, pool.meshletVertexBuffer()),
                                                  bufferEntry(2, pool.meshletTriangleBuffer()), bufferEntry(3, ctx.buffer(f.h.args))};
                cmdBindGroup(cmd, 3, transientGroup(f, r.meshletLayout, entries, "Meshlets"));
            } else {
                cmdBindIndexBuffer(cmd, f.scene->meshes().indexBuffer(), 0, IndexType::UInt32);
                cmdPushConstants(cmd, DrawPush{shadowLayer, 0, 0, 0});
            }
            bound = true;
        }
        for (u32 view = firstView; view < firstView + viewCount; ++view) {
            const u32 first = view * f.drawCapacity + g.first;
            const u64 offset = static_cast<u64>(first) * sizeof(gpu::DrawCommand);
            if (meshlets) {
                cmdPushConstants(cmd, DrawPush{shadowLayer, shadow ? 1u : 0u, first, 0});
                cmdDrawMeshTasksIndirect(cmd, ctx.buffer(f.h.args), offset, g.count, sizeof(gpu::DrawCommand));
            } else if (f.compact) {
                const u64 counter = (static_cast<u64>(view) * gpu::kDrawGroups + g.group) * 4;
                cmdDrawIndexedIndirectCount(cmd, ctx.buffer(f.h.args), offset, ctx.buffer(f.h.counts), counter, g.count, sizeof(gpu::DrawCommand));
            } else if (const u32 count = countOf(view); count > 0) {
                cmdDrawIndexedIndirect(cmd, ctx.buffer(f.h.args), offset, count, sizeof(gpu::DrawCommand));
                f.drawsIssued += count;
                f.drawsSaved += g.count - count;
            }
        }
    }
}

void drawCamera(FrameContext& f, FrameGraph::Context& ctx, DrawPass pass) { drawInstances(f, ctx, pass, 0, f.occlusion ? 2 : 1); }

namespace {

// The planes of Culling.slang's sphereInFrustum, with the lengths of their normals.
struct CullPlanes {
    Vec4 planes[5];
    f32 lengths[5];

    explicit CullPlanes(const Mat4& m) {
        const Vec4 r0 = m.row(0), r1 = m.row(1), r2 = m.row(2), r3 = m.row(3);
        const Vec4 all[5] = {r3 + r0, r3 - r0, r3 + r1, r3 - r1, r3 - r2};
        for (u32 i = 0; i < 5; ++i) planes[i] = all[i], lengths[i] = length(all[i].xyz());
    }
    bool holds(Vec3 center, f32 radius) const {
        for (u32 i = 0; i < 5; ++i) {
            if (dot(planes[i].xyz(), center) + planes[i].w < -radius * lengths[i]) return false;
        }
        return true;
    }
};

} // namespace

// Where the device cannot count the draws that culling leaves (WebGPU), a view records a draw for every instance of a
// group, and those that were culled are empty. They still cost time, most of all in a browser. So the CPU says how many
// there can be at most: it makes the tests of Culling.slang that need no picture, with a little room, so that it never
// finds fewer than the GPU.
void boundDraws(FrameContext& f) {
    const Scene& scene = *f.scene;
    const u32 groups = f.drawGroups.size(), shadows = f.shadowViews.size();
    f.drawBounds.resize((2 + shadows) * groups);
    for (u32& bound : f.drawBounds) bound = 0;
    u8 slots[gpu::kDrawGroups] = {};
    for (u32 k = 0; k < groups; ++k) slots[f.drawGroups[k].group] = static_cast<u8>(k);
    const CullPlanes camera(f.constants.unjitteredViewProjection);
    Array<CullPlanes> lights;
    for (const Mat4& m : f.shadowViews) lights.push(CullPlanes(m));
    for (u32 i = 0; i < scene.instanceHighWater(); ++i) {
        const u32 draws = scene.instanceDraws(i);
        const Vec4 sphere = scene.instanceSphere(i);
        if (draws == 0 || !(sphere.w > 0.0f)) continue;
        const u32 group = scene.instanceGroup(i), k = slots[group];
        f32 radius = sphere.w;
        if (group >= 4) radius += scene.material(scene.instanceMaterial(i)).displacement;
        radius = radius * 1.01f + 0.01f;
        const Vec3 center = sphere.xyz();
        if ((scene.instanceLayers(i) & f.constants.layerMask) != 0 && camera.holds(center, radius)) {
            f.drawBounds[k] += draws; // either phase may draw it
            f.drawBounds[groups + k] += draws;
        }
        if (!scene.instanceCastsShadows(i)) continue;
        for (u32 v = 0; v < shadows; ++v) {
            const u32 layer = f.shadowLayers[v];
            if (layer < kCascadeLayers && !f.cascadeVolumes[layer].mayCast(center, radius)) continue;
            if (lights[v].holds(center, radius)) ++f.drawBounds[(2 + v) * groups + k];
        }
    }
}

namespace {

// Scene color and motion over the depth buffer (read-only).
RenderingDesc scenePass(FrameGraph::Context& ctx, const FrameContext& f, ColorAttachment (&colors)[2], LoadOp load) {
    const bool multisampled = f.samples > 1 && load == LoadOp::Clear; // the opaque pass
    colors[0] = ColorAttachment{ctx.view(multisampled ? f.h.hdrSamples : f.h.hdr), load, StoreOp::Store, {0, 0, 0, 1}};
    colors[1] = ColorAttachment{ctx.view(multisampled ? f.h.motionSamples : f.h.motion), load, StoreOp::Store, {0, 0, 0, 0}};
    RenderingDesc pass;
    pass.colors = colors;
    pass.depth.view = ctx.view(multisampled ? f.h.depthSamples : f.h.depth);
    pass.depth.load = LoadOp::Load;
    pass.depth.readOnly = true;
    return pass;
}

void drawSkyAndFeatures(FrameContext& f, CommandList* cmd) {
    Renderer::Internal& r = *f.r;
    cmdBindPipeline(cmd, r.skyPipeline.get(r.device, f.samples));
    cmdBindGroup(cmd, 0, f.frameGroup);
    cmdBindGroup(cmd, 1, f.sceneGroup);
    cmdBindGroup(cmd, 2, f.skyGroup);
    cmdPushConstants(cmd, CapturePush{0, {}});
    cmdDraw(cmd, 3);
    for (RenderFeature* feature : f.features) {
        FeatureContext fc = featureContext(f, cmd);
        feature->opaque(fc);
    }
}

// Multisampled targets into the plain ones that later passes read: `geometry`, or color and motion.
void addResolve(FrameContext& f, bool geometry) {
    if (f.samples == 1) return;
    FrameContext* fp = &f;
    const Handles& h = f.h;
    f.r->graph->addPass(
        geometry ? "Resolve depth + normals" : "Resolve color",
        [&](FrameGraph::Builder& b) {
            b.read(h.depthSamples, ResourceState::ShaderRead);
            b.read(geometry ? h.normalSamples : h.hdrSamples, ResourceState::ShaderRead);
            if (!geometry) b.read(h.motionSamples, ResourceState::ShaderRead);
            b.write(geometry ? h.normals : h.hdr, ResourceState::ColorAttachment);
            if (geometry) b.write(h.depth, ResourceState::DepthWrite);
            else b.write(h.motion, ResourceState::ColorAttachment);
        },
        [fp, geometry](FrameGraph::Context& ctx) {
            FrameContext& fc = *fp;
            const Handles& hh = fc.h;
            CommandList* cmd = ctx.commands();
            const ColorAttachment colors[] = {{ctx.view(geometry ? hh.normals : hh.hdr), LoadOp::DontCare, StoreOp::Store, {}},
                                              {ctx.view(geometry ? hh.normals : hh.motion), LoadOp::DontCare, StoreOp::Store, {}}};
            RenderingDesc pass;
            pass.colors = {colors, geometry ? 1u : 2u};
            if (geometry) {
                pass.depth.view = ctx.view(hh.depth);
                pass.depth.load = LoadOp::Clear;
            }
            TextureView* first = ctx.view(geometry ? hh.normalSamples : hh.hdrSamples);
            const BindGroupEntry entries[] = {textureEntry(0, first), textureEntry(1, geometry ? first : ctx.view(hh.motionSamples)),
                                              textureEntry(2, ctx.view(hh.depthSamples))};
            cmdBeginRendering(cmd, pass);
            cmdBindPipeline(cmd, geometry ? fc.r->resolveGeometryPipeline : fc.r->resolveColorPipeline);
            cmdBindGroup(cmd, 0, transientGroup(fc, fc.r->resolveLayout, entries, "Resolve"));
            cmdDraw(cmd, 3);
            cmdEndRendering(cmd);
        });
}

} // namespace

// Culling and the depth + normal prepass (two-phase occlusion).
void addCullingAndPrepass(FrameContext& f) {
    FrameGraph& graph = *f.r->graph;
    Handles& h = f.h;
    FrameContext* fp = &f;
    graph.addPass(
        "Cull (phase 1)",
        [&](FrameGraph::Builder& b) {
            b.write(h.args, ResourceState::ShaderReadWrite);
            b.write(h.counts, ResourceState::ShaderReadWrite);
            b.read(h.visibility, ResourceState::ShaderReadWrite);
            b.read(h.hiz, ResourceState::ShaderRead);
        },
        [fp](FrameGraph::Context& ctx) {
            FrameContext& fc = *fp;
            CommandList* cmd = ctx.commands();
            bindCull(fc, ctx, cullPipelineOf(fc));
            if (!fc.compact || fc.meshlets) {
                // Every draw of the ranges is executed: unused ones must be empty.
                rhi::Buffer* args = ctx.buffer(fc.h.args);
                cmdBarrier(cmd, BufferBarrier{args, ResourceState::ShaderReadWrite, ResourceState::CopyDest});
                cmdFillBuffer(cmd, args, 0, static_cast<u64>(2 + fc.shadowViews.size()) * max(fc.drawCapacity, 1u) * sizeof(gpu::DrawCommand), 0);
                cmdBarrier(cmd, BufferBarrier{args, ResourceState::CopyDest, ResourceState::ShaderReadWrite});
            }
            const u32 counters = (2 + fc.shadowViews.size()) * gpu::kDrawGroups;
            cmdBindPipeline(cmd, fc.r->clearCountsPipeline);
            cmdPushConstants(cmd, CullPush{0, counters, 0, 0, Vec2{}, 0, 0});
            cmdDispatch(cmd, (counters + 63) / 64);
            cmdBarrier(cmd, BufferBarrier{ctx.buffer(fc.h.counts), ResourceState::ShaderReadWrite, ResourceState::ShaderReadWrite});
            cmdBindPipeline(cmd, cullPipelineOf(fc));
            cullDispatch(fc, cmd, fc.occlusion ? kCullPhase1 : kCullAll, 0, 0);
        });
    auto depthPass = [&](const char* name, u32 viewSlot, bool first) {
        graph.addPass(
            name,
            [&](FrameGraph::Builder& b) {
                b.read(h.args, ResourceState::IndirectArgument);
                b.read(h.counts, ResourceState::IndirectArgument);
                b.write(f.samples > 1 ? h.depthSamples : h.depth, ResourceState::DepthWrite);
                b.write(f.samples > 1 ? h.normalSamples : h.normals, ResourceState::ColorAttachment);
            },
            [fp, viewSlot, first](FrameGraph::Context& ctx) {
                FrameContext& fc = *fp;
                CommandList* cmd = ctx.commands();
                const ColorAttachment normal{ctx.view(fc.samples > 1 ? fc.h.normalSamples : fc.h.normals), first ? LoadOp::Clear : LoadOp::Load, StoreOp::Store, {0.5f, 0.5f, 1, 0}};
                RenderingDesc pass;
                pass.colors = {&normal, 1};
                pass.depth.view = ctx.view(fc.samples > 1 ? fc.h.depthSamples : fc.h.depth);
                pass.depth.load = first ? LoadOp::Clear : LoadOp::Load;
                cmdBeginRendering(cmd, pass);
                drawInstances(fc, ctx, DrawPass::DepthNormal, viewSlot, 1);
                if (first) {
                    for (RenderFeature* feature : fc.features) {
                        FeatureContext context = featureContext(fc, cmd);
                        feature->depthNormal(context);
                    }
                }
                cmdEndRendering(cmd);
            });
        addResolve(f, true);
    };
    depthPass("Depth + normals (phase 1)", 0, true);
    if (f.occlusion) {
        graph.addPass(
            "Hi-Z",
            [&](FrameGraph::Builder& b) {
                b.read(h.depth, ResourceState::ShaderRead);
                b.write(h.hiz, ResourceState::ShaderReadWrite);
            },
            [fp](FrameGraph::Context& ctx) {
                FrameContext& fc = *fp;
                Renderer::Internal& ri = *fc.r;
                CommandList* cmd = ctx.commands();
                cmdBindPipeline(cmd, ri.hizPipeline);
                u32 w = fc.width, hh = fc.height;
                for (u32 mip = 0; mip < fc.viewState->hizMipCount; ++mip) {
                    const u32 dw = mipExtent(fc.width, mip), dh = mipExtent(fc.height, mip);
                    const BindGroupEntry entries[] = {textureEntry(0, mip == 0 ? ctx.view(fc.h.depth) : fc.viewState->hizMips[mip - 1]),
                                                      textureEntry(1, fc.viewState->hizMips[mip])};
                    cmdBindGroup(cmd, 0, transientGroup(fc, ri.hizLayout, entries, "Hi-Z mip"));
                    const HiZPush push{{static_cast<i32>(w), static_cast<i32>(hh)}, {static_cast<i32>(dw), static_cast<i32>(dh)}, mip == 0 ? 1u : 0u, {}};
                    cmdPushConstants(cmd, push);
                    cmdDispatch(cmd, (dw + 7) / 8, (dh + 7) / 8);
                    cmdBarrier(cmd, TextureBarrier{fc.viewState->hiz, ResourceState::ShaderReadWrite, ResourceState::ShaderRead, mip, 1});
                    w = dw;
                    hh = dh;
                }
                cmdBarrier(cmd, TextureBarrier{fc.viewState->hiz, ResourceState::ShaderRead, ResourceState::ShaderReadWrite}); // what the graph expects
            });
        graph.addPass(
            "Cull (phase 2)",
            [&](FrameGraph::Builder& b) {
                b.write(h.args, ResourceState::ShaderReadWrite);
                b.write(h.counts, ResourceState::ShaderReadWrite);
                b.write(h.visibility, ResourceState::ShaderReadWrite);
                b.read(h.hiz, ResourceState::ShaderRead);
            },
            [fp](FrameGraph::Context& ctx) {
                bindCull(*fp, ctx, cullPipelineOf(*fp));
                cullDispatch(*fp, ctx.commands(), kCullPhase2, 1, 0);
            });
        depthPass("Depth + normals (phase 2)", 1, false);
    }
}

void addLightClusters(FrameContext& f) {
    FrameGraph& graph = *f.r->graph;
    Handles& h = f.h;
    FrameContext* fp = &f;
    graph.addPass(
        "Light clusters",
        [&](FrameGraph::Builder& b) {
            b.write(h.grid, ResourceState::ShaderReadWrite);
            b.write(h.items, ResourceState::ShaderReadWrite);
            if (f.asyncClusters) b.asyncCompute();
        },
        [fp](FrameGraph::Context& ctx) {
            FrameContext& fc = *fp;
            Renderer::Internal& ri = *fc.r;
            const BindGroupEntry entries[] = {bufferEntry(0, ctx.buffer(fc.h.grid)), bufferEntry(1, ctx.buffer(fc.h.items))};
            cmdBindPipeline(ctx.commands(), ri.clusterPipeline);
            cmdBindGroup(ctx.commands(), 0, fc.clusterFrameGroup);
            cmdBindGroup(ctx.commands(), 1, ri.emptyGroup);
            cmdBindGroup(ctx.commands(), 2, transientGroup(fc, ri.clusterOutLayout, entries, "Cluster output"));
            cmdPushConstants(ctx.commands(), ClusterPush{gpu::kMaxItemsPerCluster, {}});
            cmdDispatch(ctx.commands(), 1, 1, gpu::kClusterZ);
        });
}

void addOpaque(FrameContext& f) {
    FrameGraph& graph = *f.r->graph;
    Handles& h = f.h;
    FrameContext* fp = &f;
    if (f.path == RenderPath::Forward) {
        graph.addPass(
            "Opaque (forward)",
            [&](FrameGraph::Builder& b) {
                b.read(h.args, ResourceState::IndirectArgument);
                b.read(h.counts, ResourceState::IndirectArgument);
                b.read(f.samples > 1 ? h.depthSamples : h.depth, ResourceState::DepthRead);
                readFrameInputs(f, b);
                b.write(f.samples > 1 ? h.hdrSamples : h.hdr, ResourceState::ColorAttachment);
                b.write(f.samples > 1 ? h.motionSamples : h.motion, ResourceState::ColorAttachment);
            },
            [fp](FrameGraph::Context& ctx) {
                FrameContext& fc = *fp;
                CommandList* cmd = ctx.commands();
                ColorAttachment colors[2];
                cmdBeginRendering(cmd, scenePass(ctx, fc, colors, LoadOp::Clear));
                drawCamera(fc, ctx, DrawPass::Forward);
                drawSkyAndFeatures(fc, cmd);
                cmdEndRendering(cmd);
            });
        addResolve(f, false);
    } else if (f.path == RenderPath::Deferred) {
        h.albedo = screenTexture(f, Format::RGBA8Srgb, "G-buffer albedo");
        h.gnormal = screenTexture(f, Format::RG16Float, "G-buffer normal");
        h.material = screenTexture(f, Format::RGBA8Unorm, "G-buffer material");
        h.emissive = screenTexture(f, kHdrFormat, "G-buffer emissive");
        graph.addPass(
            "G-buffer",
            [&](FrameGraph::Builder& b) {
                b.read(h.args, ResourceState::IndirectArgument);
                b.read(h.counts, ResourceState::IndirectArgument);
                b.read(h.depth, ResourceState::DepthRead);
                b.write(h.albedo, ResourceState::ColorAttachment);
                b.write(h.gnormal, ResourceState::ColorAttachment);
                b.write(h.material, ResourceState::ColorAttachment);
                b.write(h.emissive, ResourceState::ColorAttachment);
                b.write(h.motion, ResourceState::ColorAttachment);
            },
            [fp](FrameGraph::Context& ctx) {
                FrameContext& fc = *fp;
                CommandList* cmd = ctx.commands();
                const ColorAttachment colors[] = {{ctx.view(fc.h.albedo), LoadOp::Clear, StoreOp::Store, {0, 0, 0, 0}},
                                                  {ctx.view(fc.h.gnormal), LoadOp::Clear, StoreOp::Store, {0, 0, 0, 0}},
                                                  {ctx.view(fc.h.material), LoadOp::Clear, StoreOp::Store, {0, 0, 0, 0}},
                                                  {ctx.view(fc.h.emissive), LoadOp::Clear, StoreOp::Store, {0, 0, 0, 0}},
                                                  {ctx.view(fc.h.motion), LoadOp::Clear, StoreOp::Store, {0, 0, 0, 0}}};
                RenderingDesc pass;
                pass.colors = colors;
                pass.depth.view = ctx.view(fc.h.depth);
                pass.depth.load = LoadOp::Load;
                pass.depth.readOnly = true;
                cmdBeginRendering(cmd, pass);
                drawCamera(fc, ctx, DrawPass::GBuffer);
                cmdEndRendering(cmd);
            });
        graph.addPass(
            "Deferred lighting",
            [&](FrameGraph::Builder& b) {
                b.read(h.albedo, ResourceState::ShaderRead);
                b.read(h.gnormal, ResourceState::ShaderRead);
                b.read(h.material, ResourceState::ShaderRead);
                b.read(h.emissive, ResourceState::ShaderRead);
                b.read(h.depth, ResourceState::ShaderRead);
                readFrameInputs(f, b);
                b.write(h.hdr, ResourceState::ShaderReadWrite);
            },
            [fp](FrameGraph::Context& ctx) {
                FrameContext& fc = *fp;
                Renderer::Internal& ri = *fc.r;
                CommandList* cmd = ctx.commands();
                const BindGroupEntry entries[] = {textureEntry(0, ctx.view(fc.h.albedo)), textureEntry(1, ctx.view(fc.h.gnormal)),
                                                  textureEntry(2, ctx.view(fc.h.material)), textureEntry(3, ctx.view(fc.h.emissive)),
                                                  textureEntry(4, ctx.view(fc.h.depth)),    textureEntry(5, ctx.view(fc.h.hdr))};
                cmdBindPipeline(cmd, ri.deferredPipeline);
                cmdBindGroup(cmd, 0, fc.litFrameGroup);
                cmdBindGroup(cmd, 1, fc.sceneGroup);
                cmdBindGroup(cmd, 2, transientGroup(fc, ri.deferredLayout, entries, "Deferred"));
                cmdDispatch(cmd, (fc.width + 7) / 8, (fc.height + 7) / 8);
            });
    } else {
        // Tile-based deferred: G-buffer and lighting in one render pass; the G-buffer stays in tile
        // memory (read back with local read, never stored).
        h.albedo = screenTexture(f, Format::RGBA8Unorm, "Tile albedo");
        h.gnormal = screenTexture(f, Format::RG16Float, "Tile normal");
        h.material = screenTexture(f, Format::RGBA8Unorm, "Tile material");
        h.linearDepth = screenTexture(f, Format::R32Float, "Tile depth");
        graph.addPass(
            "Tiled deferred",
            [&](FrameGraph::Builder& b) {
                b.read(h.args, ResourceState::IndirectArgument);
                b.read(h.counts, ResourceState::IndirectArgument);
                b.read(h.depth, ResourceState::DepthRead);
                readFrameInputs(f, b);
                b.write(h.albedo, ResourceState::InputAttachment);
                b.write(h.gnormal, ResourceState::InputAttachment);
                b.write(h.material, ResourceState::InputAttachment);
                b.write(h.linearDepth, ResourceState::InputAttachment);
                b.write(h.hdr, ResourceState::ColorAttachment);
                b.write(h.motion, ResourceState::ColorAttachment);
            },
            [fp](FrameGraph::Context& ctx) {
                FrameContext& fc = *fp;
                Renderer::Internal& ri = *fc.r;
                CommandList* cmd = ctx.commands();
                const ColorAttachment colors[] = {{ctx.view(fc.h.albedo), LoadOp::Clear, StoreOp::DontCare, {0, 0, 0, 0}},
                                                  {ctx.view(fc.h.gnormal), LoadOp::Clear, StoreOp::DontCare, {0, 0, 0, 0}},
                                                  {ctx.view(fc.h.material), LoadOp::Clear, StoreOp::DontCare, {0, 0, 0, 0}},
                                                  {ctx.view(fc.h.linearDepth), LoadOp::Clear, StoreOp::DontCare, {0, 0, 0, 0}},
                                                  {ctx.view(fc.h.hdr), LoadOp::Clear, StoreOp::Store, {0, 0, 0, 1}},
                                                  {ctx.view(fc.h.motion), LoadOp::Clear, StoreOp::Store, {0, 0, 0, 0}}};
                RenderingDesc pass;
                pass.colors = colors;
                pass.depth.view = ctx.view(fc.h.depth);
                pass.depth.load = LoadOp::Load;
                pass.depth.readOnly = true;
                cmdBeginRendering(cmd, pass);
                const BindGroupEntry inputs[] = {textureEntry(0, ctx.view(fc.h.albedo)), textureEntry(1, ctx.view(fc.h.gnormal)),
                                                 textureEntry(2, ctx.view(fc.h.material)), textureEntry(3, ctx.view(fc.h.linearDepth))};
                drawCamera(fc, ctx, DrawPass::TiledGBuffer);
                cmdLocalReadBarrier(cmd);
                cmdBindPipeline(cmd, ri.tiledLightingPipeline);
                cmdBindGroup(cmd, 0, fc.frameGroup);
                cmdBindGroup(cmd, 1, fc.sceneGroup);
                cmdBindGroup(cmd, 2, transientGroup(fc, ri.tiledLayout, inputs, "Tile inputs"));
                cmdDraw(cmd, 3);
                cmdEndRendering(cmd);
            });
    }
    if (f.path != RenderPath::Forward) {
        graph.addPass(
            "Sky",
            [&](FrameGraph::Builder& b) {
                b.read(h.depth, ResourceState::DepthRead);
                readFrameInputs(f, b);
                b.write(h.hdr, ResourceState::ColorAttachment);
                b.write(h.motion, ResourceState::ColorAttachment);
            },
            [fp](FrameGraph::Context& ctx) {
                ColorAttachment colors[2];
                cmdBeginRendering(ctx.commands(), scenePass(ctx, *fp, colors, LoadOp::Load));
                drawSkyAndFeatures(*fp, ctx.commands());
                cmdEndRendering(ctx.commands());
            });
    }
}

// Sorted instances and feature hooks over a copy of the opaque scene.
void addTransparency(FrameContext& f) {
    // Transparent instances, back to front.
    const Scene& scene = *f.scene;
    bool water = false; // has somebody who draws it
    for (const RenderFeature* feature : f.features) water |= feature->drawsWater();
    for (u32 i = 0; i < scene.instanceHighWater(); ++i) {
        if (!scene.instanceAlive(i) || !scene.material(scene.instanceMaterial(i)).transparent) continue;
        if (water && scene.material(scene.instanceMaterial(i)).water) continue;
        if ((scene.instanceLayers(i) & f.constants.layerMask) == 0) continue;
        f.transparents.push(TransparentDraw{i, lengthSquared(scene.instanceSphere(i).xyz() - f.view.position)});
    }
    sort(f.transparents.span(), [](const TransparentDraw& a, const TransparentDraw& b) {
        return a.distance != b.distance ? a.distance > b.distance : a.instance < b.instance;
    });
    if (f.transparents.empty() && f.features.empty()) return;

    FrameGraph& graph = *f.r->graph;
    Handles& h = f.h;
    FrameContext* fp = &f;
    const FgTexture sceneColor = screenTexture(f, kHdrFormat, "Scene color (copy)");
    addCopy(graph, "Scene color copy", h.hdr, sceneColor);
    graph.addPass(
        "Transparent",
        [&](FrameGraph::Builder& b) {
            b.read(sceneColor, ResourceState::ShaderRead);
            b.read(h.depth, ResourceState::DepthRead);
            readFrameInputs(f, b);
            b.write(h.hdr, ResourceState::ColorAttachment);
            b.write(h.motion, ResourceState::ColorAttachment);
        },
        [fp, sceneColor](FrameGraph::Context& ctx) {
            FrameContext& fc = *fp;
            Renderer::Internal& ri = *fc.r;
            CommandList* cmd = ctx.commands();
            ColorAttachment colors[2];
            cmdBeginRendering(cmd, scenePass(ctx, fc, colors, LoadOp::Load));
            // Features first (water composites the scene behind it), then sorted instances over them.
            for (RenderFeature* feature : fc.features) {
                FeatureContext context = featureContext(fc, cmd);
                context.sceneColor = ctx.view(sceneColor);
                context.sceneDepth = ctx.view(fc.h.depth);
                feature->transparent(context);
            }
            Pipeline* bound = nullptr;
            for (const TransparentDraw& t : fc.transparents) {
                Pipeline* pipeline = drawPipeline(ri, DrawPass::Transparent, fc.scene->instanceGroup(t.instance), false, 1);
                if (!pipeline) continue;
                if (pipeline != bound) cmdBindPipeline(cmd, pipeline);
                if (!bound) {
                    cmdBindGroup(cmd, 0, fc.frameGroup);
                    cmdBindGroup(cmd, 1, fc.sceneGroup);
                    cmdBindGroup(cmd, 2, fc.materialGroup);
                    cmdBindIndexBuffer(cmd, fc.scene->meshes().indexBuffer(), 0, IndexType::UInt32);
                    cmdPushConstants(cmd, DrawPush{0, 0, 0, 0});
                }
                bound = pipeline;
                const GpuMesh& mesh = fc.scene->meshes().mesh(fc.scene->instanceMesh(t.instance));
                cmdDrawIndexed(cmd, mesh.indexCount, 1, mesh.firstIndex, 0, t.instance);
            }
            cmdEndRendering(cmd);
        });
}

} // namespace nt::render
