#include "FrameContext.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::render {

using namespace rhi;

namespace {

BindGroup* postGroup(FrameContext& f, TextureView* a, TextureView* b, TextureView* depth, TextureView* out, TextureView* motion) {
    Renderer::Internal& r = *f.r;
    const BindGroupEntry entries[] = {
        bufferEntry(0, f.frameBuffer.buffer, f.frameBuffer.offset, sizeof(gpu::FrameConstants)),
        samplerEntry(1, r.linearClamp),
        samplerEntry(2, r.pointClamp),
        textureEntry(8, a),
        textureEntry(9, b),
        textureEntry(10, depth),
        textureEntry(11, out),
        bufferEntry(12, f.viewState->histogram),
        bufferEntry(13, f.viewState->exposure),
        textureEntry(14, motion),
    };
    return transientGroup(f, r.postComputeLayout, entries, "Post");
}

// A post-processing compute pass: inputs a (and b), output `output` of the push's size.
void addPost(FrameGraph& graph, FrameContext* fp, const char* name, Pipeline* pipeline, FgTexture a, FgTexture b, FgTexture output, PostPush push,
             bool motion) {
    graph.addPass(
        name,
        [&](FrameGraph::Builder& builder) {
            builder.read(a, ResourceState::ShaderRead);
            if (b.valid()) builder.read(b, ResourceState::ShaderRead);
            builder.read(fp->h.depth, ResourceState::ShaderRead);
            if (motion) builder.read(fp->h.motion, ResourceState::ShaderRead);
            builder.write(output, ResourceState::ShaderReadWrite);
        },
        [fp, pipeline, a, b, output, push, motion](FrameGraph::Context& ctx) {
            FrameContext& f = *fp;
            CommandList* cmd = ctx.commands();
            cmdBindPipeline(cmd, pipeline);
            cmdBindGroup(cmd, 0,
                         postGroup(f, ctx.view(a), ctx.view(b.valid() ? b : a), ctx.view(f.h.depth), ctx.view(output),
                                   motion ? ctx.view(f.h.motion) : textureView(f.r->white)));
            cmdPushConstants(cmd, push);
            cmdDispatch(cmd, (push.size[0] + 7) / 8, (push.size[1] + 7) / 8);
        });
}

Pipeline* outputPipeline(Renderer::Internal& r, OutputPass pass, Format format) {
    for (const OutputPipeline& p : r.outputPipelines) {
        if (p.pass == pass && p.format == format) return p.pipeline;
    }
    const bool tonemap = pass == OutputPass::Tonemap;
    const ColorTargetState output{format, pass == OutputPass::Outlines ? BlendState::alpha() : BlendState::opaque()};
    GraphicsPipelineDesc desc;
    desc.layout = tonemap ? r.postPipelineLayout : r.displayPipelineLayout;
    desc.vertex = tonemap ? r.fullscreenVertex : r.displayVertex;
    desc.fragment = tonemap ? r.tonemapFragment : r.displayFragments[static_cast<u32>(pass) - 1];
    desc.colorTargets = {&output, 1};
    const char* const names[] = {"Tonemap", "Display", "FXAA", "Outlines", "Pixel art"};
    desc.debugName = names[static_cast<u32>(pass)];
    Pipeline* pipeline = createGraphicsPipeline(r.device, desc);
    NT_ASSERT(pipeline, "The view's target format cannot be rendered to");
    r.pipelines.push(pipeline);
    r.outputPipelines.push(OutputPipeline{pass, format, pipeline});
    return pipeline;
}

// Rendering to the view's part of its target; `keep` what is there.
void beginOutput(FrameContext& f, FrameGraph::Context& ctx, bool keep) {
    CommandList* cmd = ctx.commands();
    // A view on part of the target keeps the rest of it.
    const TextureDesc& target = textureDesc(f.target);
    const bool whole = f.rect.width == target.width && f.rect.height == target.height;
    const ColorAttachment color{ctx.view(f.h.output), whole && !keep ? LoadOp::DontCare : LoadOp::Load, StoreOp::Store, {0, 0, 0, 1}};
    RenderingDesc pass;
    pass.colors = {&color, 1};
    cmdBeginRendering(cmd, pass);
    cmdSetViewport(cmd, static_cast<f32>(f.rect.x), static_cast<f32>(f.rect.y), static_cast<f32>(f.rect.width), static_cast<f32>(f.rect.height));
    cmdSetScissor(cmd, static_cast<i32>(f.rect.x), static_cast<i32>(f.rect.y), f.rect.width, f.rect.height);
}

BindGroup* displayGroup(FrameContext& f, TextureView* picture, TextureView* marks, TextureView* depth) {
    Renderer::Internal& r = *f.r;
    OutlineParams params{};
    for (u32 i = 0; i < kOutlineStyles; ++i) {
        const OutlineStyle& style = f.scene->outlines[i];
        params.color[i] = Vec4{style.color.r, style.color.g, style.color.b, style.color.a};
        params.options[i] = Vec4{clamp(style.width, 0.0f, 5.0f), style.hidden, style.fill, 0.0f};
        // Pixel art: whole squares, without those that only touch the corner of a thing
        if (f.square > 1 && style.width > 0.0f) params.options[i].x = max(floor(style.width / static_cast<f32>(f.square) + 0.5f), 1.0f) - 0.1f;
    }
    params.options[0] = Vec4{static_cast<f32>(f.outputWidth), static_cast<f32>(f.outputHeight), static_cast<f32>(f.square), 0.0f}; // no style has this number
    const TransientAllocation buffer = allocateTransient(r.device, sizeof(params), 256);
    __builtin_memcpy(buffer.cpu, &params, sizeof(params));
    const BindGroupEntry entries[] = {textureEntry(0, picture), samplerEntry(1, r.linearClamp), textureEntry(2, marks), textureEntry(3, depth),
                                      bufferEntry(4, buffer.buffer, buffer.offset, sizeof(params))};
    return transientGroup(f, r.displayLayout, entries, "Display");
}

BindGroup* pixelGroup(FrameContext& f, TextureView* picture) {
    Renderer::Internal& r = *f.r;
    const PixelLook& look = f.settings.pixel;
    PixelParams params{};
    params.colorful = look.colorful;
    params.steps = Vec4{max(look.shades, 2.0f), max(look.hues, 3.0f), max(look.strengths, 0.002f), look.contrast};
    params.more = Vec4{look.shift, static_cast<f32>(f.square), static_cast<f32>(f.outputWidth), static_cast<f32>(f.outputHeight)};
    const TransientAllocation buffer = allocateTransient(r.device, sizeof(params), 256);
    __builtin_memcpy(buffer.cpu, &params, sizeof(params));
    TextureView* unused = textureView(r.dummyDepth);
    const BindGroupEntry entries[] = {textureEntry(0, picture), samplerEntry(1, r.linearClamp), textureEntry(2, unused), textureEntry(3, unused),
                                      bufferEntry(4, buffer.buffer, buffer.offset, sizeof(params))};
    return transientGroup(f, r.displayLayout, entries, "Pixel art");
}

bool runs(const CustomPostPass& p, const FrameContext& f, PostStage stage) {
    return p.pipeline && p.pass.enabled && p.stage == stage && (!p.pass.scene || p.pass.scene == f.scene);
}

// The game's passes of a stage. Returns the last one's output.
FgTexture addCustomPasses(FrameContext& f, PostStage stage, FgTexture picture) {
    if (f.capture) return picture;
    FrameGraph& graph = *f.r->graph;
    FrameContext* fp = &f;
    // Pixel art: before its colors are chosen, a square is one pixel
    const bool small = f.square > 1 && stage == PostStage::BeforeTonemap;
    const u32 width = small ? f.width : f.outputWidth, height = small ? f.height : f.outputHeight;
    for (PostPassId id : f.r->postOrder) {
        const CustomPostPass& custom = f.r->postPasses[id];
        if (!runs(custom, f, stage)) continue;
        TextureDesc desc;
        desc.format = kHdrFormat;
        desc.width = width;
        desc.height = height;
        const FgTexture input = picture, output = graph.createTexture(desc, custom.name);
        PostPush push = postPush(width, height, custom.pass.params[0], static_cast<u32>(f.frame));
        push.params2 = custom.pass.params[1];
        push.padding = __builtin_bit_cast(u32, static_cast<f32>(f.time));
        Pipeline* pipeline = custom.pipeline;
        rhi::Texture* extra = custom.pass.texture;
        graph.addPass(
            custom.name,
            [&](FrameGraph::Builder& b) {
                b.read(input, ResourceState::ShaderRead);
                b.read(f.h.depth, ResourceState::ShaderRead);
                b.read(f.h.motion, ResourceState::ShaderRead);
                b.write(output, ResourceState::ShaderReadWrite);
            },
            [fp, pipeline, extra, input, output, push](FrameGraph::Context& ctx) {
                CommandList* cmd = ctx.commands();
                cmdBindPipeline(cmd, pipeline);
                cmdBindGroup(cmd, 0,
                             postGroup(*fp, ctx.view(input), extra ? textureView(extra) : ctx.view(input), ctx.view(fp->h.depth), ctx.view(output),
                                       ctx.view(fp->h.motion)));
                cmdPushConstants(cmd, push);
                cmdDispatch(cmd, (push.size[0] + 7) / 8, (push.size[1] + 7) / 8);
            });
        picture = output;
    }
    return picture;
}

// Marks the outlined instances in a picture of their own, then draws the outlines over the target.
void addOutlines(FrameContext& f) {
    if (f.capture || f.scene->outlinedInstances() == 0) return;
    FrameGraph& graph = *f.r->graph;
    FrameContext* fp = &f;
    TextureDesc desc;
    desc.format = kMarkFormat;
    desc.width = f.square > 1 ? f.width : f.outputWidth; // in pixel art of the same squares as the picture
    desc.height = f.square > 1 ? f.height : f.outputHeight;
    const FgTexture marks = graph.createTexture(desc, "Outline marks");
    desc.format = kDepthFormat;
    const FgTexture depth = graph.createTexture(desc, "Outline depth");
    graph.addPass(
        "Outline marks",
        [&](FrameGraph::Builder& b) {
            b.write(marks, ResourceState::ColorAttachment);
            b.write(depth, ResourceState::DepthWrite);
        },
        [fp, marks, depth](FrameGraph::Context& ctx) {
            FrameContext& fc = *fp;
            Scene& scene = *fc.scene;
            CommandList* cmd = ctx.commands();
            const ColorAttachment color{ctx.view(marks), LoadOp::Clear, StoreOp::Store, {0, 0, 0, 0}};
            RenderingDesc pass;
            pass.colors = {&color, 1};
            pass.depth.view = ctx.view(depth);
            pass.depth.load = LoadOp::Clear;
            cmdBeginRendering(cmd, pass);
            Pipeline* bound = nullptr;
            for (InstanceId i = 0; i < scene.instanceHighWater(); ++i) {
                const u32 style = scene.instanceOutline(i);
                if (style == 0 || !scene.instanceAlive(i) || (scene.instanceLayers(i) & fc.constants.layerMask) == 0) continue;
                Pipeline* pipeline = drawPipeline(*fc.r, DrawPass::Marks, scene.instanceGroup(i), false, 1);
                if (!pipeline) continue;
                if (pipeline != bound) cmdBindPipeline(cmd, pipeline);
                if (!bound) {
                    cmdBindGroup(cmd, 0, fc.shadowFrameGroup ? fc.shadowFrameGroup : fc.frameGroup);
                    cmdBindGroup(cmd, 1, fc.sceneGroup);
                    cmdBindGroup(cmd, 2, fc.materialGroup);
                    cmdBindIndexBuffer(cmd, scene.meshes().indexBuffer(), 0, IndexType::UInt32);
                }
                bound = pipeline;
                const GpuMesh& mesh = scene.meshes().mesh(scene.instanceMesh(i));
                cmdPushConstants(cmd, DrawPush{style, 2, 0, 0});
                cmdDrawIndexed(cmd, mesh.indexCount, 1, mesh.firstIndex, 0, i);
            }
            cmdEndRendering(cmd);
        });
    graph.addPass(
        "Outlines",
        [&](FrameGraph::Builder& b) {
            b.read(marks, ResourceState::ShaderRead);
            b.read(depth, ResourceState::ShaderRead);
            b.read(f.h.depth, ResourceState::ShaderRead);
            b.write(f.h.output, ResourceState::ColorAttachment);
        },
        [fp, marks, depth](FrameGraph::Context& ctx) {
            CommandList* cmd = ctx.commands();
            beginOutput(*fp, ctx, true);
            cmdBindPipeline(cmd, outputPipeline(*fp->r, OutputPass::Outlines, textureDesc(fp->target).format));
            cmdBindGroup(cmd, 0, displayGroup(*fp, ctx.view(marks), ctx.view(depth), ctx.view(fp->h.depth)));
            cmdDraw(cmd, 3);
            cmdEndRendering(cmd);
        });
}

} // namespace

PostPush postPush(u32 width, u32 height, Vec4 params, u32 mode) {
    PostPush p{};
    p.params = params;
    p.size[0] = width;
    p.size[1] = height;
    p.mode = mode;
    return p;
}

// Post-processing in HDR (compute), then tonemapping to the output (raw radiance for probe captures).
void addPostProcessing(FrameContext& f) {
    Renderer::Internal& r = *f.r;
    const RenderSettings& s = f.settings;
    FrameGraph& graph = *f.r->graph;
    Handles& h = f.h;
    FrameContext* fp = &f;
    FgTexture result = h.hdr;
    u32 resultWidth = f.width, resultHeight = f.height;
    TextureDesc outputDesc;
    outputDesc.format = kHdrFormat;
    outputDesc.width = f.outputWidth;
    outputDesc.height = f.outputHeight;
    if (s.taa) {
        // Temporal anti-aliasing, and upscaling to the output when rendering smaller.
        addPost(graph, fp, "Temporal resolve", r.temporalPipeline, h.hdr, h.historyPrevious, h.historyCurrent,
                postPush(f.outputWidth, f.outputHeight, Vec4{0.1f, f.scale, 0, 0}, f.viewState->historyValid ? 0u : 1u), true);
        result = h.historyCurrent;
        resultWidth = f.outputWidth;
        resultHeight = f.outputHeight;
    }
    if (s.autoExposure) {
        const FgTexture source = result;
        const u32 w = resultWidth, hgt = resultHeight;
        graph.addPass(
            "Exposure",
            [&](FrameGraph::Builder& b) {
                b.read(source, ResourceState::ShaderRead);
                b.read(h.depth, ResourceState::ShaderRead);
                b.write(h.histogram, ResourceState::ShaderReadWrite);
                b.write(h.exposure, ResourceState::ShaderReadWrite);
            },
            [fp, source, w, hgt](FrameGraph::Context& ctx) {
                FrameContext& fc = *fp;
                Renderer::Internal& ri = *fc.r;
                CommandList* cmd = ctx.commands();
                cmdBindPipeline(cmd, ri.histogramPipeline);
                cmdBindGroup(cmd, 0,
                             postGroup(fc, ctx.view(source), ctx.view(source), ctx.view(fc.h.depth), textureView(ri.dummyStorage2D), textureView(ri.white)));
                // A large picture is measured by every fourth pixel of every fourth row, others in each frame: all of them
                // within sixteen frames. Counting every pixel into the same few bins is slow, and says no more.
                constexpr u32 kTurns[16] = {0, 10, 2, 8, 5, 15, 7, 13, 1, 11, 3, 9, 4, 14, 6, 12};
                const u32 step = w * hgt > 400000u ? 4u : 1u, turn = kTurns[fc.frame % 16];
                const u32 startX = step > 1 ? turn % 4 : 0, startY = step > 1 ? turn / 4 : 0;
                const u32 across = (w - startX + step - 1) / step, down = (hgt - startY + step - 1) / step;
                cmdPushConstants(cmd, postPush(across, down, Vec4{static_cast<f32>(startX), static_cast<f32>(startY), 0, 0}, step));
                cmdDispatch(cmd, (across + 15) / 16, (down + 15) / 16);
                cmdBarrier(cmd, BufferBarrier{fc.viewState->histogram, ResourceState::ShaderReadWrite, ResourceState::ShaderReadWrite});
                // Seconds for most of the way are rates: 3 of them leave a twentieth
                const RenderSettings& set = fc.settings;
                const f32 brighter = 3.0f / max(set.exposureBrighter, 1e-3f), darker = 3.0f / max(set.exposureDarker, 1e-3f);
                PostPush push = postPush(across, down, Vec4{set.exposureCompensation, brighter, static_cast<f32>(fc.deltaSeconds), set.exposureLowest}); // as many as were counted
                push.params2 = Vec4{max(set.exposureHighest, set.exposureLowest), darker, set.exposureHighlights, set.exposureRest};
                cmdBindPipeline(cmd, ri.exposurePipeline);
                cmdPushConstants(cmd, push);
                cmdDispatch(cmd, 1);
                if (fc.viewState->exposureAsked) readExposure(ri, cmd, *fc.viewState, set.exposureCompensation);
            });
    }
    if (s.depthOfField) {
        const FgTexture out = graph.createTexture(outputDesc, "Depth of field");
        addPost(graph, fp, "Depth of field", r.dofPipeline, result, FgTexture{}, out,
                postPush(f.outputWidth, f.outputHeight, Vec4{s.focusDistance, s.aperture, 0.05f, 24.0f}), false);
        result = out;
        resultWidth = f.outputWidth;
        resultHeight = f.outputHeight;
    }
    if (s.motionBlur) {
        const FgTexture out = graph.createTexture(outputDesc, "Motion blur");
        addPost(graph, fp, "Motion blur", r.motionBlurPipeline, result, FgTexture{}, out,
                postPush(f.outputWidth, f.outputHeight, Vec4{s.motionBlurStrength, 32.0f, 0, 0}), true);
        result = out;
        resultWidth = f.outputWidth;
        resultHeight = f.outputHeight;
    }
    const FgTexture custom = addCustomPasses(f, PostStage::BeforeTonemap, result);
    if (custom.index != result.index) {
        result = custom;
        resultWidth = f.outputWidth;
        resultHeight = f.outputHeight;
    }
    FgTexture bloom = result;
    if (s.bloom) {
        FgTexture levels[kBloomLevels];
        u32 sizes[kBloomLevels][2];
        FgTexture previous = result;
        u32 w = resultWidth, hgt = resultHeight;
        for (u32 level = 0; level < kBloomLevels; ++level) {
            w = max(w / 2, 1u);
            hgt = max(hgt / 2, 1u);
            TextureDesc d;
            d.format = kHdrFormat;
            d.width = w;
            d.height = hgt;
            levels[level] = graph.createTexture(d, "Bloom (down)");
            sizes[level][0] = w;
            sizes[level][1] = hgt;
            addPost(graph, fp, "Bloom downsample", r.bloomDownPipeline, previous, FgTexture{}, levels[level], postPush(w, hgt, {}, level == 0 ? 1u : 0u),
                    false);
            previous = levels[level];
        }
        for (i32 level = static_cast<i32>(kBloomLevels) - 2; level >= 0; --level) {
            TextureDesc d;
            d.format = kHdrFormat;
            d.width = sizes[level][0];
            d.height = sizes[level][1];
            const FgTexture up = graph.createTexture(d, "Bloom (up)");
            addPost(graph, fp, "Bloom upsample", r.bloomUpPipeline, levels[level], previous, up, postPush(d.width, d.height, Vec4{1.0f, 0, 0, 0}), false);
            previous = up;
        }
        bloom = previous;
    }

    // Passes after tonemapping need its result in a texture; the last one draws to the target.
    const bool pixels = s.style == ArtStyle::PixelArt && !f.capture;
    bool after = false;
    for (PostPassId id : r.postOrder) after = after || (!f.capture && runs(r.postPasses[id], f, PostStage::AfterTonemap));
    const bool more = (s.fxaa && !f.capture) || after || pixels;
    TextureDesc tonemappedDesc = outputDesc;
    if (pixels) tonemappedDesc.width = f.width, tonemappedDesc.height = f.height;
    const FgTexture tonemapped = more ? graph.createTexture(tonemappedDesc, "Tonemapped") : FgTexture{};
    const FgTexture tonemapInput = result;
    const FgTexture bloomInput = bloom;
    graph.addPass(
        "Tonemap",
        [&](FrameGraph::Builder& b) {
            b.read(tonemapInput, ResourceState::ShaderRead);
            if (bloomInput.index != tonemapInput.index) b.read(bloomInput, ResourceState::ShaderRead);
            b.read(h.exposure, ResourceState::ShaderRead);
            b.write(more ? tonemapped : h.output, ResourceState::ColorAttachment);
        },
        [fp, tonemapInput, bloomInput, tonemapped](FrameGraph::Context& ctx) {
            FrameContext& fc = *fp;
            Renderer::Internal& ri = *fc.r;
            CommandList* cmd = ctx.commands();
            const RenderSettings& rs = fc.settings;
            TonemapParams params{};
            params.operatorKind = static_cast<u32>(rs.tonemapper);
            // The display's color space applies to its own format; other targets get sRGB.
            const ColorSpace space = textureDesc(fc.target).format == ri.outputFormat ? ri.outputColorSpace : ColorSpace::SrgbNonLinear;
            params.outputSpace = fc.capture                                              ? 3
                                 : space == ColorSpace::Hdr10St2084        ? 1
                                 : space == ColorSpace::ExtendedSrgbLinear ? 2
                                                                                         : 0;
            params.paperWhite = rs.hdrPaperWhite;
            params.maxNits = rs.hdrMaxNits;
            params.saturation = rs.saturation;
            params.contrast = rs.contrast;
            params.vignette = rs.vignette;
            params.lift = Vec4{rs.lift.r, rs.lift.g, rs.lift.b, 0};
            params.gamma = Vec4{rs.gamma.r, rs.gamma.g, rs.gamma.b, 0};
            params.gain = Vec4{rs.gain.r, rs.gain.g, rs.gain.b, 0};
            params.filmGrain = rs.filmGrain;
            params.chromaticAberration = rs.chromaticAberration;
            params.bloomStrength = rs.bloom ? rs.bloomStrength : 0.0f;
            const TransientAllocation tonemap = allocateTransient(ri.device, sizeof(params), 256);
            __builtin_memcpy(tonemap.cpu, &params, sizeof(params));
            const BindGroupEntry entries[] = {
                bufferEntry(0, fc.frameBuffer.buffer, fc.frameBuffer.offset, sizeof(gpu::FrameConstants)),
                samplerEntry(1, ri.linearClamp),
                samplerEntry(2, ri.pointClamp),
                bufferEntry(3, tonemap.buffer, tonemap.offset, sizeof(params)),
                textureEntry(4, ctx.view(tonemapInput)),
                textureEntry(5, ctx.view(bloomInput)),
                textureEntry(6, textureView(ri.dummyLut3D)),
                bufferEntry(7, fc.viewState->exposure),
            };
            if (tonemapped.valid()) {
                const ColorAttachment color{ctx.view(tonemapped), LoadOp::DontCare, StoreOp::Store, {0, 0, 0, 1}};
                RenderingDesc pass;
                pass.colors = {&color, 1};
                cmdBeginRendering(cmd, pass);
            } else {
                beginOutput(fc, ctx, false);
            }
            cmdBindPipeline(cmd, outputPipeline(ri, OutputPass::Tonemap, tonemapped.valid() ? kHdrFormat : textureDesc(fc.target).format));
            cmdBindGroup(cmd, 0, transientGroup(fc, ri.postLayout, entries, "Tonemap"));
            cmdDraw(cmd, 3);
            cmdEndRendering(cmd);
        });
    FgTexture shown = tonemapped;
    if (pixels) {
        // Few colors, and squares of the display's pixels. The passes of a game see the finished squares
        shown = after ? graph.createTexture(outputDesc, "Pixel art") : FgTexture{};
        const FgTexture small = tonemapped, large = shown;
        graph.addPass(
            "Pixel art",
            [&](FrameGraph::Builder& b) {
                b.read(small, ResourceState::ShaderRead);
                b.write(after ? large : h.output, ResourceState::ColorAttachment);
            },
            [fp, small, large](FrameGraph::Context& ctx) {
                CommandList* cmd = ctx.commands();
                if (large.valid()) {
                    const ColorAttachment color{ctx.view(large), LoadOp::DontCare, StoreOp::Store, {0, 0, 0, 1}};
                    RenderingDesc pass;
                    pass.colors = {&color, 1};
                    cmdBeginRendering(cmd, pass);
                } else {
                    beginOutput(*fp, ctx, false);
                }
                cmdBindPipeline(cmd, outputPipeline(*fp->r, OutputPass::Pixels, large.valid() ? kHdrFormat : textureDesc(fp->target).format));
                cmdBindGroup(cmd, 0, pixelGroup(*fp, ctx.view(small)));
                cmdDraw(cmd, 3);
                cmdEndRendering(cmd);
            });
    }
    if (more && (after || !pixels)) {
        const FgTexture picture = addCustomPasses(f, PostStage::AfterTonemap, shown);
        const OutputPass last = s.fxaa ? OutputPass::Fxaa : OutputPass::Copy;
        graph.addPass(
            s.fxaa ? "FXAA" : "Display",
            [&](FrameGraph::Builder& b) {
                b.read(picture, ResourceState::ShaderRead);
                b.write(h.output, ResourceState::ColorAttachment);
            },
            [fp, picture, last](FrameGraph::Context& ctx) {
                CommandList* cmd = ctx.commands();
                TextureView* unused = textureView(fp->r->dummyDepth);
                beginOutput(*fp, ctx, false);
                cmdBindPipeline(cmd, outputPipeline(*fp->r, last, textureDesc(fp->target).format));
                cmdBindGroup(cmd, 0, displayGroup(*fp, ctx.view(picture), unused, unused));
                cmdDraw(cmd, 3);
                cmdEndRendering(cmd);
            });
    }
    addOutlines(f);
}

PostPassId Renderer::addPostPass(const PostPassDesc& desc) {
    Internal& r = *m_internal;
    CustomPostPass custom;
    custom.stage = desc.stage;
    custom.name = desc.name;
    custom.shader = createShaderModule(m_device, desc.shader, desc.name);
    if (custom.shader) custom.pipeline = createComputePipeline(m_device, {r.postComputePipelineLayout, custom.shader, desc.name});
    if (!custom.pipeline) {
        if (custom.shader) destroyShaderModule(m_device, custom.shader);
        NT_LOG_ERROR("Render", "The post-processing pass '%s' cannot be used", desc.name);
        return kInvalidId;
    }
    PostPassId id = 0;
    while (id < r.postPasses.size() && r.postPasses[id].pipeline) ++id;
    if (id == r.postPasses.size()) r.postPasses.push(custom);
    else r.postPasses[id] = custom;
    r.postOrder.push(id);
    return id;
}

PostPass& Renderer::postPass(PostPassId id) { return m_internal->postPasses[id].pass; }

void Renderer::removePostPass(PostPassId id) {
    Internal& r = *m_internal;
    if (id >= r.postPasses.size() || !r.postPasses[id].pipeline) return;
    destroyPipeline(m_device, r.postPasses[id].pipeline);
    destroyShaderModule(m_device, r.postPasses[id].shader);
    r.postPasses[id] = CustomPostPass{};
    for (u32 i = 0; i < r.postOrder.size(); ++i) {
        if (r.postOrder[i] == id) {
            r.postOrder.removeAt(i);
            break;
        }
    }
}

} // namespace nt::render
