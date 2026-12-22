#include "FrameContext.h"

#include <Nothonics/Math/Scalar.h>

namespace nt::render {

using namespace rhi;

void Renderer::captureReflectionProbe(CommandList* commands, Scene& scene, u32 index, u32 layers) {
    Internal& r = *m_internal;
    if (index >= scene.reflectionProbes.size()) return;
    // A frame of its own, in which no time passes.
    RenderView view;
    view.scene = &scene;
    view.layers = layers;
    // Texture streaming wants to know how large things appear, before there is a target.
    view.rect.width = view.rect.height = kEnvironmentSize;
    view.camera.position = scene.reflectionProbes[index].position;
    view.camera.fovY = 1.5707963f;
    beginRender(commands, {&view, 1});
    if (!r.captureView) r.captureView = createViewState(r);
    SceneState& state = sceneStateOf(r, scene);
    while (state.probes.size() <= index) state.probes.push(ReflectionProbe{});
    ReflectionProbe& probe = state.probes[index];
    const u32 size = kEnvironmentSize;
    const u32 mips = state.environmentMipArrays.size();
    if (!probe.capture) {
        const TextureUsage usage = TextureUsage::Sampled | TextureUsage::Storage | TextureUsage::CopyDest | TextureUsage::CopySource;
        probe.capture = makeTexture(r.device, TextureType::TextureCube, Format::RGBA16Float, size, size, 6, fullMipCount(size, size), usage,
                                    "Probe capture");
        probe.filtered = makeTexture(r.device, TextureType::TextureCube, Format::RGBA16Float, size, size, 6, mips, usage, "Probe (prefiltered)");
        for (u32 mip = 0; mip < mips; ++mip) {
            TextureViewDesc mipView;
            mipView.type = TextureType::Texture2DArray;
            mipView.baseMip = mip;
            mipView.mipCount = 1;
            mipView.debugName = "Probe mip";
            probe.filteredMips.push(createTextureView(r.device, probe.filtered, mipView));
        }
    }
    r.captureFrame = frameNumber(r.device);
    rhi::Texture* face = makeTexture(r.device, TextureType::Texture2D, kHdrFormat, size, size, 1, 1, TextureUsage::ColorAttachment | TextureUsage::Sampled,
                                     "Probe face");
    // A frame-constants block for the copy pass's bind group (unused by the shader).
    const TransientAllocation constants = allocateTransient(r.device, sizeof(gpu::FrameConstants), 256);
    __builtin_memset(constants.cpu, 0, sizeof(gpu::FrameConstants));
    Array<BindGroup*> groups;
    Array<TextureView*> views;

    // Each face through the full renderer (raw HDR), mirrored into its cube layer.
    const ReflectionProbeDesc& desc = scene.reflectionProbes[index];
    const Vec3 forwards[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    const Vec3 ups[6] = {{0, 1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}, {0, 1, 0}, {0, 1, 0}};
    view.target = face;
    cmdBarrier(commands, TextureBarrier{probe.capture, ResourceState::Undefined, ResourceState::ShaderReadWrite});
    for (u32 i = 0; i < 6; ++i) {
        view.camera = Camera{};
        view.camera.position = desc.position;
        view.camera.fovY = 1.5707963f;
        view.camera.nearPlane = 0.05f;
        view.camera.lookAt(desc.position + forwards[i], ups[i]);
        cmdBarrier(commands, TextureBarrier{face, i == 0 ? ResourceState::Undefined : ResourceState::ShaderRead, ResourceState::ColorAttachment});
        renderView(commands, view, *r.captureView, 0.0, false, true);
        cmdBarrier(commands, TextureBarrier{face, ResourceState::ColorAttachment, ResourceState::ShaderRead});
        TextureViewDesc layer;
        layer.type = TextureType::Texture2D;
        layer.baseLayer = i;
        layer.layerCount = 1;
        layer.mipCount = 1;
        TextureView* layerView = createTextureView(r.device, probe.capture, layer);
        views.push(layerView);
        const BindGroupEntry entries[] = {
            bufferEntry(0, constants.buffer, constants.offset, sizeof(gpu::FrameConstants)),
            samplerEntry(1, r.linearClamp),
            samplerEntry(2, r.pointClamp),
            textureEntry(8, textureView(face)),
            textureEntry(9, textureView(face)),
            textureEntry(10, textureView(r.dummyDepth)),
            textureEntry(11, layerView),
            bufferEntry(12, r.captureView->histogram),
            bufferEntry(13, r.captureView->exposure),
            textureEntry(14, textureView(r.white)),
        };
        BindGroup* group = createBindGroup(r.device, {r.postComputeLayout, entries, "Probe face copy"});
        groups.push(group);
        cmdBindPipeline(commands, r.mirrorPipeline);
        cmdBindGroup(commands, 0, group);
        cmdPushConstants(commands, postPush(size, size));
        cmdDispatch(commands, size / 8, size / 8);
    }

    // Mips of the capture for filtered importance sampling, then the GGX prefilter per roughness.
    cmdBarrier(commands, TextureBarrier{probe.capture, ResourceState::ShaderReadWrite, ResourceState::CopyDest});
    cmdGenerateMips(commands, probe.capture, ResourceState::CopyDest);
    cmdBarrier(commands, TextureBarrier{probe.filtered, ResourceState::Undefined, ResourceState::ShaderReadWrite});
    cmdBindPipeline(commands, r.prefilterPipeline);
    for (u32 mip = 0; mip < mips; ++mip) {
        const BindGroupEntry entries[] = {textureEntry(0, textureView(probe.capture)), samplerEntry(1, r.linearClamp),
                                          textureEntry(2, probe.filteredMips[mip]), bufferEntry(3, r.dummyItems),
                                          textureEntry(4, textureView(r.dummyStorage2D))};
        BindGroup* group = createBindGroup(r.device, {r.iblLayout, entries, "Probe prefilter"});
        groups.push(group);
        cmdBindGroup(commands, 0, group);
        const u32 mipSize = mipExtent(size, mip);
        cmdPushConstants(commands, IblPush{mipSize, static_cast<f32>(mip) / static_cast<f32>(max(mips - 1, 1u)), size, 64});
        cmdDispatch(commands, (mipSize + 7) / 8, (mipSize + 7) / 8, 6);
    }
    cmdBarrier(commands, TextureBarrier{probe.filtered, ResourceState::ShaderReadWrite, ResourceState::ShaderRead});
    for (BindGroup* g : groups) destroyBindGroup(r.device, g);
    for (TextureView* v : views) destroyTextureView(r.device, v);
    destroyTexture(r.device, face);
    probe.valid = true;
}

} // namespace nt::render
