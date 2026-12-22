#pragma once

// Helpers shared by the render features (terrain, foliage, water, particles, skinning, debug
// drawing): bind group entries, the pipeline states of the renderer's passes, and an owner for
// the GPU objects a feature creates.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Render/RenderFeature.h>
#include <Nothonics/Render/Renderer.h>

namespace nt::render::feature {

inline rhi::BindGroupLayoutEntry bufferBinding(u32 binding, rhi::BindingType type, rhi::ShaderStage stages = rhi::ShaderStage::All) {
    rhi::BindGroupLayoutEntry e;
    e.binding = binding;
    e.type = type;
    e.stages = stages;
    return e;
}
inline rhi::BindGroupLayoutEntry textureBinding(u32 binding, rhi::TextureSampleType sample = rhi::TextureSampleType::Float,
                                                rhi::TextureType view = rhi::TextureType::Texture2D) {
    rhi::BindGroupLayoutEntry e;
    e.binding = binding;
    e.type = rhi::BindingType::SampledTexture;
    e.viewType = view;
    e.sampleType = sample;
    return e;
}
inline rhi::BindGroupLayoutEntry samplerBinding(u32 binding) {
    rhi::BindGroupLayoutEntry e;
    e.binding = binding;
    e.type = rhi::BindingType::Sampler;
    return e;
}

inline rhi::BindGroupEntry bufferEntry(u32 binding, rhi::Buffer* buffer, u64 offset = 0, u64 size = 0) {
    rhi::BindGroupEntry e;
    e.binding = binding;
    e.buffer = buffer;
    e.offset = offset;
    e.size = size;
    return e;
}
inline rhi::BindGroupEntry textureEntry(u32 binding, rhi::TextureView* view) {
    rhi::BindGroupEntry e;
    e.binding = binding;
    e.texture = view;
    return e;
}
inline rhi::BindGroupEntry samplerEntry(u32 binding, rhi::Sampler* sampler) {
    rhi::BindGroupEntry e;
    e.binding = binding;
    e.sampler = sampler;
    return e;
}

// Color targets of the scene passes (see RenderFeature.h).
inline constexpr rhi::ColorTargetState kNormalTarget{kNormalFormat, rhi::BlendState::opaque()};
inline constexpr rhi::ColorTargetState kSceneTargets[] = {{kHdrFormat, rhi::BlendState::opaque()}, {kMotionFormat, rhi::BlendState::opaque()}};

inline rhi::BlendState noWrites() {
    rhi::BlendState b = rhi::BlendState::opaque();
    b.writeMask = 0;
    return b;
}

// The shadow pass's depth state (matches the renderer's shadow pipeline).
inline rhi::DepthState shadowDepth(const rhi::Device* device) {
    rhi::DepthState d = rhi::depthTest(kDepthFormat, true);
    d.biasConstant = -1.5f;
    d.biasSlope = -2.5f;
    d.clamp = rhi::deviceInfo(device).features.depthClamp;
    return d;
}

// Owns a feature's GPU objects and destroys them together.
struct GpuObjects {
    rhi::Device* device = nullptr;
    Array<rhi::ShaderModule*> shaders;
    Array<rhi::Pipeline*> pipelines;
    Array<rhi::PipelineLayout*> pipelineLayouts;
    Array<rhi::BindGroupLayout*> groupLayouts;
    Array<rhi::Buffer*> buffers;
    Array<rhi::Texture*> textures;
    bool failed = false;

    rhi::ShaderModule* shader(const rhi::ShaderCode& code) {
        rhi::ShaderModule* m = rhi::createShaderModule(device, code, code.entryPoint);
        if (m) shaders.push(m);
        else failed = true;
        return m;
    }
    rhi::Pipeline* keep(rhi::Pipeline* p) {
        if (p) pipelines.push(p);
        else failed = true;
        return p;
    }
    rhi::BindGroupLayout* layout(Span<const rhi::BindGroupLayoutEntry> entries, const char* name) {
        rhi::BindGroupLayout* l = rhi::createBindGroupLayout(device, {entries, name});
        if (l) groupLayouts.push(l);
        else failed = true;
        return l;
    }
    rhi::PipelineLayout* pipelineLayout(Span<rhi::BindGroupLayout* const> groups, u32 pushSize, const char* name) {
        rhi::PipelineLayout* l = rhi::createPipelineLayout(device, {groups, pushSize, name});
        if (l) pipelineLayouts.push(l);
        else failed = true;
        return l;
    }
    rhi::Buffer* buffer(u64 size, rhi::BufferUsage usage, const char* name) {
        rhi::BufferDesc d;
        d.size = size;
        d.usage = usage;
        d.debugName = name;
        rhi::Buffer* b = rhi::createBuffer(device, d);
        if (b) buffers.push(b);
        else failed = true;
        return b;
    }
    void destroy() {
        if (!device) return;
        for (rhi::Pipeline* p : pipelines) rhi::destroyPipeline(device, p);
        for (rhi::PipelineLayout* l : pipelineLayouts) rhi::destroyPipelineLayout(device, l);
        for (rhi::BindGroupLayout* l : groupLayouts) rhi::destroyBindGroupLayout(device, l);
        for (rhi::ShaderModule* s : shaders) rhi::destroyShaderModule(device, s);
        for (rhi::Buffer* b : buffers) rhi::destroyBuffer(device, b);
        for (rhi::Texture* t : textures) rhi::destroyTexture(device, t);
        pipelines.clear();
        pipelineLayouts.clear();
        groupLayouts.clear();
        shaders.clear();
        buffers.clear();
        textures.clear();
        device = nullptr;
    }
};

// Bind groups used for one draw or dispatch, destroyed once the frame is done with them.
struct FrameGroups {
    Array<rhi::BindGroup*> groups[rhi::kMaxFramesInFlight + 1];
    u64 frames[rhi::kMaxFramesInFlight + 1] = {};

    rhi::BindGroup* make(rhi::Device* device, u64 frame, rhi::BindGroupLayout* layout, Span<const rhi::BindGroupEntry> entries, const char* name) {
        Array<rhi::BindGroup*>& list = slot(device, frame);
        rhi::BindGroup* g = rhi::createBindGroup(device, {layout, entries, name});
        if (g) list.push(g);
        return g;
    }
    // Bind groups are destroyed with deferred destruction, so the slot of an old frame can be freed.
    Array<rhi::BindGroup*>& slot(rhi::Device* device, u64 frame) {
        const u32 i = static_cast<u32>(frame % (rhi::kMaxFramesInFlight + 1));
        if (frames[i] != frame) {
            for (rhi::BindGroup* g : groups[i]) rhi::destroyBindGroup(device, g);
            groups[i].clear();
            frames[i] = frame;
        }
        return groups[i];
    }
    void destroy(rhi::Device* device) {
        for (Array<rhi::BindGroup*>& list : groups) {
            for (rhi::BindGroup* g : list) rhi::destroyBindGroup(device, g);
            list.clear();
        }
    }
};

} // namespace nt::render::feature
