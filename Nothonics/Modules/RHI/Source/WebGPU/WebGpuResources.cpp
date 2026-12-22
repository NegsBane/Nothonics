#include "WebGpuInternal.h"

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Memory.h>

namespace nt::rhi {

namespace {

usize nameLength(const char* name) { return name ? stringLength(name) : 0; }

void writeConstants(Words& w, Span<const SpecializationConstant> constants) {
    w.u(constants.size());
    for (const SpecializationConstant& c : constants) {
        w.u(c.id);
        w.u(static_cast<u32>(c.type));
        w.u(c.bits);
    }
}

u32 stageBits(ShaderStage stages) {
    u32 bits = 0;
    if (any(stages & ShaderStage::Vertex)) bits |= 1;
    if (any(stages & ShaderStage::Fragment)) bits |= 2;
    if (any(stages & ShaderStage::Compute)) bits |= 4;
    return bits;
}

} // namespace

// --- Buffers -----------------------------------------------------------------------------------

Buffer* createBufferInternal(Device* device, const BufferDesc& desc) {
    (void)device;
    NT_ASSERT(desc.size > 0, "Buffer size must be non-zero");
    Buffer* buffer = newObject<Buffer>(heapAllocator());
    buffer->size = desc.size;
    buffer->usage = desc.usage;
    buffer->memoryType = desc.memory;
    const u32 mappable = desc.memory == MemoryType::Readback ? 2 : 0;
    buffer->handle = ntGpuCreateBuffer(static_cast<u32>(desc.size), static_cast<u32>(desc.size >> 32), static_cast<u32>(desc.usage), mappable,
                                       desc.debugName, nameLength(desc.debugName));
    if (desc.memory != MemoryType::GpuOnly) {
        buffer->shadow = static_cast<u8*>(heapAllocator().allocate(static_cast<usize>((desc.size + 3) & ~3ull), 16));
        zeroMemory(buffer->shadow, static_cast<usize>(desc.size));
    }
    return buffer;
}

Buffer* createBuffer(Device* device, const BufferDesc& desc) { return createBufferInternal(device, desc); }

void destroyBufferNow(Buffer* buffer) {
    if (!buffer) return;
    if (buffer->handle) ntGpuRelease(buffer->handle);
    if (buffer->shadow) heapAllocator().deallocate(buffer->shadow, static_cast<usize>((buffer->size + 3) & ~3ull), 16);
    deleteObject(heapAllocator(), buffer);
}

// WebGPU keeps destroyed resources alive until the work using them has finished.
void destroyBuffer(Device* device, Buffer* buffer) {
    if (!buffer) return;
    releaseLater(device, buffer->handle);
    buffer->handle = 0;
    destroyBufferNow(buffer);
}
u64 bufferSize(const Buffer* buffer) { return buffer->size; }
void* bufferMappedData(Buffer* buffer) { return buffer->memoryType == MemoryType::Upload ? buffer->shadow : nullptr; }
u64 bufferDeviceAddress(const Buffer*) { return 0; }

void flushBuffer(Device*, Buffer* buffer, u64 offset, u64 size) {
    if (!buffer->shadow || buffer->memoryType != MemoryType::Upload) return;
    if (size == ~0ull) size = buffer->size - offset;
    const u64 start = offset & ~3ull;
    const u64 end = (offset + size + 3) & ~3ull;
    ntGpuWriteBuffer(buffer->handle, static_cast<u32>(start), static_cast<u32>(start >> 32), buffer->shadow + start, end - start);
}

const void* readbackData(Device*, Buffer* buffer) {
    if (buffer->memoryType != MemoryType::Readback) return nullptr;
    return ntGpuReadBuffer(buffer->handle, buffer->shadow, static_cast<usize>(buffer->size)) ? buffer->shadow : nullptr;
}

// --- Textures ----------------------------------------------------------------------------------

Texture* createTexture(Device* device, const TextureDesc& desc) {
    Words w;
    w.u(static_cast<u32>(desc.type));
    w.u(static_cast<u32>(desc.format));
    w.u(desc.width);
    w.u(desc.height);
    w.u(desc.depth);
    w.u(desc.layers);
    w.u(desc.mipLevels);
    w.u(desc.samples);
    w.u(static_cast<u32>(desc.usage));
    w.string(desc.debugName);
    Texture* texture = newObject<Texture>(heapAllocator());
    texture->desc = desc;
    texture->handle = ntGpuCreateTexture(w.data.data(), w.data.size());
    TextureViewDesc viewDesc;
    viewDesc.type = desc.type;
    viewDesc.debugName = desc.debugName;
    texture->view = createTextureView(device, texture, viewDesc);
    return texture;
}

void destroyTexture(Device* device, Texture* texture) {
    if (!texture || texture->swapchain) return;
    if (texture->view) {
        releaseLater(device, texture->view->handle);
        deleteObject(heapAllocator(), texture->view);
    }
    releaseLater(device, texture->handle);
    deleteObject(heapAllocator(), texture);
}

const TextureDesc& textureDesc(const Texture* texture) { return texture->desc; }
TextureView* textureView(Texture* texture) { return texture->view; }
Texture* viewTexture(const TextureView* view) { return view->texture; }

TextureView* createTextureView(Device*, Texture* texture, const TextureViewDesc& desc) {
    const TextureDesc& t = texture->desc;
    TextureView* view = newObject<TextureView>(heapAllocator());
    view->texture = texture;
    view->desc = desc;
    if (view->desc.format == Format::Undefined) view->desc.format = t.format;
    if (view->desc.mipCount == 0) view->desc.mipCount = t.mipLevels - desc.baseMip;
    const u32 layers = t.type == TextureType::Texture3D ? 1 : t.layers;
    if (view->desc.layerCount == 0) view->desc.layerCount = layers - desc.baseLayer;
    u32 aspect = static_cast<u32>(desc.aspect);
    // Sampled views of depth-stencil textures read depth.
    if (desc.aspect == TextureAspect::Auto && hasStencil(view->desc.format) && any(t.usage & TextureUsage::Sampled) &&
        !any(t.usage & TextureUsage::DepthStencilAttachment)) {
        aspect = static_cast<u32>(TextureAspect::Depth);
    }
    Words w;
    w.u(texture->handle);
    w.u(static_cast<u32>(desc.type));
    w.u(static_cast<u32>(view->desc.format));
    w.u(view->desc.baseMip);
    w.u(view->desc.mipCount);
    w.u(view->desc.baseLayer);
    w.u(view->desc.layerCount);
    w.u(aspect);
    w.string(desc.debugName);
    view->handle = ntGpuCreateView(w.data.data(), w.data.size());
    return view;
}

void destroyTextureView(Device* device, TextureView* view) {
    if (!view) return;
    releaseLater(device, view->handle);
    deleteObject(heapAllocator(), view);
}

// --- Samplers ----------------------------------------------------------------------------------

Sampler* createSampler(Device*, const SamplerDesc& desc) {
    Words w;
    w.u(static_cast<u32>(desc.minFilter));
    w.u(static_cast<u32>(desc.magFilter));
    w.u(static_cast<u32>(desc.mipFilter));
    w.u(static_cast<u32>(desc.addressU));
    w.u(static_cast<u32>(desc.addressV));
    w.u(static_cast<u32>(desc.addressW));
    w.f(desc.minLod);
    w.f(desc.maxLod > 32.0f ? 32.0f : desc.maxLod);
    w.f(desc.maxAnisotropy);
    w.u(static_cast<u32>(desc.compare));
    w.string(desc.debugName);
    Sampler* sampler = newObject<Sampler>(heapAllocator());
    sampler->handle = ntGpuCreateSampler(w.data.data(), w.data.size());
    return sampler;
}

void destroySampler(Device* device, Sampler* sampler) {
    if (!sampler) return;
    releaseLater(device, sampler->handle);
    deleteObject(heapAllocator(), sampler);
}

// --- Bindless: not on the Web tier -------------------------------------------------------------------

u32 bindlessTextureIndex(const TextureView*) { return kInvalidBindlessIndex; }
u32 bindlessImageIndex(const TextureView*) { return kInvalidBindlessIndex; }
u32 bindlessSamplerIndex(const Sampler*) { return kInvalidBindlessIndex; }
u32 bindlessBufferIndex(const Buffer*) { return kInvalidBindlessIndex; }
BindGroupLayout* bindlessLayout(Device*) { return nullptr; }
BindGroup* bindlessGroup(Device*) { return nullptr; }

// --- Bind groups -------------------------------------------------------------------------------

BindGroupLayout* createBindGroupLayout(Device*, const BindGroupLayoutDesc& desc) {
    Words w;
    w.u(desc.entries.size());
    for (const BindGroupLayoutEntry& e : desc.entries) {
        NT_ASSERT(e.count == 1, "WebGPU bind groups have no arrays");
        w.u(e.binding);
        w.u(static_cast<u32>(e.type));
        w.u(stageBits(e.stages));
        w.u(e.dynamicOffset ? 1 : 0);
        w.u(static_cast<u32>(e.viewType));
        w.u(static_cast<u32>(e.sampleType));
        w.u(e.multisampled ? 1 : 0);
        w.u(static_cast<u32>(e.storageFormat));
        w.u(static_cast<u32>(e.storageAccess));
    }
    w.string(desc.debugName);
    BindGroupLayout* layout = newObject<BindGroupLayout>(heapAllocator());
    for (const BindGroupLayoutEntry& e : desc.entries) layout->entries.push(e);
    layout->handle = ntGpuCreateBindGroupLayout(w.data.data(), w.data.size());
    return layout;
}

void destroyBindGroupLayout(Device* device, BindGroupLayout* layout) {
    if (!layout) return;
    releaseLater(device, layout->handle);
    deleteObject(heapAllocator(), layout);
}

BindGroup* createBindGroup(Device*, const BindGroupDesc& desc) {
    Words w;
    w.u(desc.layout->handle);
    w.u(desc.entries.size());
    for (const BindGroupEntry& e : desc.entries) {
        w.u(e.binding);
        if (e.buffer) {
            w.u(0);
            w.u(e.buffer->handle);
            w.u64(e.offset);
            w.u64(e.size);
        } else {
            w.u(1);
            w.u(e.texture ? e.texture->handle : e.sampler->handle);
            w.u64(0);
            w.u64(0);
        }
    }
    w.string(desc.debugName);
    BindGroup* group = newObject<BindGroup>(heapAllocator());
    group->handle = ntGpuCreateBindGroup(w.data.data(), w.data.size());
    return group;
}

void destroyBindGroup(Device* device, BindGroup* group) {
    if (!group) return;
    releaseLater(device, group->handle);
    deleteObject(heapAllocator(), group);
}

// --- Shaders and pipelines ---------------------------------------------------------------------

ShaderModule* createShaderModule(Device*, const ShaderModuleDesc& desc) {
    NT_ASSERT(desc.code.data, "This shader stage has no WebGPU version");
    ShaderModule* module = newObject<ShaderModule>(heapAllocator());
    module->stage = desc.stage != ShaderStage::None ? desc.stage : desc.code.stage;
    module->entryPoint = desc.entryPoint ? desc.entryPoint : desc.code.entryPoint;
    module->handle = ntGpuCreateShaderModule(static_cast<const char*>(desc.code.data), desc.code.size, desc.debugName, nameLength(desc.debugName));
    return module;
}

ShaderModule* createShaderModule(Device* device, const ShaderCode& code, const char* debugName) {
    ShaderModuleDesc desc;
    desc.code = code;
    desc.debugName = debugName;
    return createShaderModule(device, desc);
}

void destroyShaderModule(Device* device, ShaderModule* module) {
    if (!module) return;
    releaseLater(device, module->handle);
    deleteObject(heapAllocator(), module);
}

const ShaderReflection* shaderReflection(const ShaderModule*) { return nullptr; }

PipelineLayout* createPipelineLayout(Device* device, const PipelineLayoutDesc& desc) {
    NT_ASSERT(desc.pushConstantSize <= device->info.limits.maxPushConstantSize, "Push constants exceed the WebGPU immediate data limit");
    Words w;
    w.u(desc.bindGroupLayouts.size());
    for (BindGroupLayout* layout : desc.bindGroupLayouts) w.u(layout->handle);
    w.u(desc.pushConstantSize);
    w.string(desc.debugName);
    PipelineLayout* layout = newObject<PipelineLayout>(heapAllocator());
    layout->pushConstantSize = desc.pushConstantSize;
    layout->handle = ntGpuCreatePipelineLayout(w.data.data(), w.data.size());
    return layout;
}

void destroyPipelineLayout(Device* device, PipelineLayout* layout) {
    if (!layout) return;
    releaseLater(device, layout->handle);
    deleteObject(heapAllocator(), layout);
}

Pipeline* createGraphicsPipeline(Device*, const GraphicsPipelineDesc& desc) {
    NT_ASSERT(desc.vertex, "WebGPU pipelines need a vertex shader (no mesh shaders on the Web tier)");
    Words w;
    w.u(desc.layout->handle);
    w.u(desc.vertex->handle);
    w.string(desc.vertex->entryPoint.cStr());
    w.u(desc.fragment ? desc.fragment->handle : 0);
    w.string(desc.fragment ? desc.fragment->entryPoint.cStr() : "");
    w.u(desc.vertexBuffers.size());
    for (const VertexBufferLayout& b : desc.vertexBuffers) {
        w.u(b.stride);
        w.u(b.perInstance ? 1 : 0);
        w.u(b.attributes.size());
        for (const VertexAttribute& a : b.attributes) {
            w.u(a.location);
            w.u(static_cast<u32>(a.format));
            w.u(a.offset);
        }
    }
    w.u(static_cast<u32>(desc.topology));
    w.u(static_cast<u32>(desc.cull));
    w.u(static_cast<u32>(desc.frontFace));
    w.u(desc.colorTargets.size());
    for (const ColorTargetState& t : desc.colorTargets) {
        w.u(static_cast<u32>(t.format));
        w.u(t.blend.enable ? 1 : 0);
        w.u(static_cast<u32>(t.blend.srcColor));
        w.u(static_cast<u32>(t.blend.dstColor));
        w.u(static_cast<u32>(t.blend.colorOp));
        w.u(static_cast<u32>(t.blend.srcAlpha));
        w.u(static_cast<u32>(t.blend.dstAlpha));
        w.u(static_cast<u32>(t.blend.alphaOp));
        w.u(t.blend.writeMask);
    }
    w.u(static_cast<u32>(desc.depth.format));
    w.u(desc.depth.test ? 1 : 0);
    w.u(desc.depth.write ? 1 : 0);
    w.u(static_cast<u32>(desc.depth.compare));
    w.f(desc.depth.biasConstant);
    w.f(desc.depth.biasSlope);
    w.f(desc.depth.biasClamp);
    w.u(desc.depth.clamp ? 1 : 0);
    w.u(desc.sampleCount);
    w.u(desc.alphaToCoverage ? 1 : 0);
    writeConstants(w, desc.constants);
    w.string(desc.debugName);
    Pipeline* pipeline = newObject<Pipeline>(heapAllocator());
    pipeline->layout = desc.layout;
    pipeline->handle = ntGpuCreateRenderPipeline(w.data.data(), w.data.size());
    return pipeline;
}

Pipeline* createComputePipeline(Device*, const ComputePipelineDesc& desc) {
    Words w;
    w.u(desc.layout->handle);
    w.u(desc.compute->handle);
    w.string(desc.compute->entryPoint.cStr());
    writeConstants(w, desc.constants);
    w.string(desc.debugName);
    Pipeline* pipeline = newObject<Pipeline>(heapAllocator());
    pipeline->layout = desc.layout;
    pipeline->compute = true;
    pipeline->handle = ntGpuCreateComputePipeline(w.data.data(), w.data.size());
    return pipeline;
}

void destroyPipeline(Device* device, Pipeline* pipeline) {
    if (!pipeline) return;
    releaseLater(device, pipeline->handle);
    deleteObject(heapAllocator(), pipeline);
}

// --- Queries -----------------------------------------------------------------------------------

QueryPool* createQueryPool(Device* device, QueryType type, u32 count, const char*) {
    if (type == QueryType::PipelineStatistics || (type == QueryType::Timestamp && !device->info.features.timestampQueries)) return nullptr;
    QueryPool* pool = newObject<QueryPool>(heapAllocator());
    pool->type = type;
    pool->count = count;
    pool->handle = ntGpuCreateQuerySet(type == QueryType::Timestamp ? 0 : 1, count);
    return pool;
}

void destroyQueryPool(Device* device, QueryPool* pool) {
    if (!pool) return;
    releaseLater(device, pool->handle);
    deleteObject(heapAllocator(), pool);
}

bool queryResults(Device*, QueryPool* pool, u32 first, u32 count, u64* out) { return ntGpuQueryResults(pool->handle, first, count, out) != 0; }

// --- Ray tracing: not on the Web tier ------------------------------------------------------------------

AccelerationStructure* createBlas(Device*, const BlasDesc&) { return nullptr; }
AccelerationStructure* createTlas(Device*, const TlasDesc&) { return nullptr; }
void destroyAccelerationStructure(Device*, AccelerationStructure*) {}
u64 accelerationStructureAddress(const AccelerationStructure*) { return 0; }
u64 accelerationStructureScratchSize(const AccelerationStructure*, bool) { return 0; }
void cmdBuildBlas(CommandList*, AccelerationStructure*, const BlasDesc&, Buffer*, u64, bool) {}
void cmdBuildTlas(CommandList*, AccelerationStructure*, Buffer*, u64, u32, Buffer*, u64, bool) {}
void cmdAccelerationStructureBarrier(CommandList*) {}
Pipeline* createRayTracingPipeline(Device*, const RayTracingPipelineDesc&) { return nullptr; }
void cmdTraceRays(CommandList*, u32, u32, u32) {}

} // namespace nt::rhi
