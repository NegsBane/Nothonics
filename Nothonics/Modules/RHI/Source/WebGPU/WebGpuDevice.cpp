#include "WebGpuInternal.h"

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::rhi {

namespace {

constexpr u64 kTransientChunkSize = 4ull << 20;
constexpr u32 kMarkerHistory = 64;

bool hasFeature(const char* name) { return ntGpuHasFeature(name, stringLength(name)) != 0; }
u32 limit(const char* name) { return static_cast<u32>(ntGpuLimit(name, stringLength(name))); }

void reportLoss(Device* device, const char* reason) {
    if (device->lost) return;
    device->lost = true;
    char message[512];
    ntGpuLostMessage(message, sizeof(message));
    device->fault.description = reason;
    if (message[0]) {
        device->fault.description.append(": ");
        device->fault.description.append(message);
    }
    for (const String& marker : device->recentMarkers) {
        device->fault.lastMarkers.appendFormat("%srecent marker: %s", device->fault.lastMarkers.empty() ? "" : "\n", marker.cStr());
    }
    NT_LOG_ERROR(kLog, "GPU device lost (%s)", device->fault.description.cStr());
    if (device->lostCallback) device->lostCallback(device->lostUser, device->fault);
}

} // namespace

void checkLost(Device* device) {
    if (!device->lost && ntGpuLost()) reportLoss(device, "WebGPU");
}

Result<Device*> createDevice(const DeviceDesc& desc) {
    if (!ntGpuReady()) {
        char error[256];
        ntGpuError(error, sizeof(error));
        NT_LOG_ERROR(kLog, "WebGPU unavailable: %s", error);
        return makeError("WebGPU is not available");
    }
    Device* device = newObject<Device>(heapAllocator());
    device->window = desc.window;
    device->vsync = desc.vsync;

    char name[256];
    ntGpuAdapterName(name, sizeof(name));
    DeviceInfo& info = device->info;
    info.adapterName = name;
    info.backend = "WebGPU";
    info.apiVersionMajor = 1;
    info.tier = Tier::Web;
    Features& f = info.features;
    f.timestampQueries = hasFeature("timestamp-query");
    f.timestampInsidePasses = f.timestampQueries && hasFeature("chromium-experimental-timestamp-query-inside-passes");
    f.occlusionQueries = true;
    f.textureCompressionBC = hasFeature("texture-compression-bc");
    f.textureCompressionETC2 = hasFeature("texture-compression-etc2");
    f.textureCompressionASTC = hasFeature("texture-compression-astc");
    f.shaderFloat16 = hasFeature("shader-f16");
    f.depthClamp = hasFeature("depth-clip-control");
    f.anisotropicFiltering = true;
    f.multiDrawIndirect = true; // emulated with a loop of indirect draws
    Limits& l = info.limits;
    l.maxTextureSize2D = limit("maxTextureDimension2D");
    l.maxTextureSize3D = limit("maxTextureDimension3D");
    l.maxTextureLayers = limit("maxTextureArrayLayers");
    l.maxPushConstantSize = limit("maxImmediateSize");
    l.maxComputeWorkgroupSize[0] = limit("maxComputeWorkgroupSizeX");
    l.maxComputeWorkgroupSize[1] = limit("maxComputeWorkgroupSizeY");
    l.maxComputeWorkgroupSize[2] = limit("maxComputeWorkgroupSizeZ");
    l.maxComputeWorkgroupInvocations = limit("maxComputeInvocationsPerWorkgroup");
    l.minUniformBufferAlignment = limit("minUniformBufferOffsetAlignment");
    l.minStorageBufferAlignment = limit("minStorageBufferOffsetAlignment");
    l.maxStorageBufferSize = min(limit("maxStorageBufferBindingSize"), limit("maxBufferSize"));
    l.maxSamples = 4;
    l.maxAnisotropy = 16.0f;
    l.timestampPeriodNs = 1.0f; // WebGPU timestamps are nanoseconds
    NT_LOG_INFO(kLog, "WebGPU device: %s (timestamps %d, BC %d, ASTC %d, immediates %u bytes)", name, f.timestampQueries,
                f.textureCompressionBC, f.textureCompressionASTC, l.maxPushConstantSize);

    if (desc.window) {
        const platform::NativeWindowHandles handles = platform::windowNativeHandles(desc.window);
        device->canvas = static_cast<int>(reinterpret_cast<uptr>(handles.window));
        const int format = ntGpuConfigureCanvas(device->canvas);
        if (!format) {
            destroyDevice(device);
            return makeError("Failed to configure the canvas for WebGPU");
        }
        device->swapFormat = format == 2 ? Format::RGBA8Srgb : Format::BGRA8Srgb;
        device->swapTexture.handle = ntGpuReserveHandle();
        device->swapTexture.swapchain = true;
        device->swapView.handle = ntGpuReserveHandle();
        device->swapView.texture = &device->swapTexture;
        device->swapTexture.view = &device->swapView;
    }
    return device;
}

void destroyDevice(Device* device) {
    if (!device) return;
    for (GpuHandle handle : device->pendingRelease) ntGpuRelease(handle);
    for (Array<TransientChunk>& chunks : device->transient) {
        for (TransientChunk& chunk : chunks) destroyBufferNow(chunk.buffer);
    }
    for (CommandList* list : device->allLists) deleteObject(heapAllocator(), list);
    if (device->swapTexture.handle) ntGpuRelease(device->swapTexture.handle);
    if (device->swapView.handle) ntGpuRelease(device->swapView.handle);
    deleteObject(heapAllocator(), device);
}

const DeviceInfo& deviceInfo(const Device* device) { return device->info; }
void waitIdle(Device* device) { checkLost(device); } // WebGPU cannot block; destruction is already deferred by the browser
u32 frameIndex(const Device* device) { return device->frameIndex; }
u64 frameNumber(const Device* device) { return device->frameNumber; }

CommandList* beginCommandList(Device* device, QueueType queue, const char* debugName) {
    if (device->lost) return nullptr;
    CommandList* list = nullptr;
    {
        platform::MutexGuard guard(device->listMutex);
        if (!device->freeLists.empty()) {
            list = device->freeLists.back();
            device->freeLists.pop();
        } else {
            list = newObject<CommandList>(heapAllocator());
            list->device = device;
            device->allLists.push(list);
        }
    }
    list->queue = queue;
    list->words.data.clear();
    list->pipeline = nullptr;
    list->rendering = false;
    list->markerDepth = 0;
    ++device->openLists;
    list->open = true;
    if (debugName) {
        list->words.op(Op::PushGroup);
        list->words.string(debugName);
        list->markerDepth = 1;
    }
    return list;
}

u64 submit(Device* device, QueueType, Span<CommandList* const> lists, Span<const QueueWait>) {
    checkLost(device);
    flushTransient(device);
    Words all;
    for (CommandList* list : lists) {
        NT_ASSERT(!list->rendering, "Command list submitted inside a render pass");
        // A debug name given at creation opened a group.
        for (; list->markerDepth > 0; --list->markerDepth) list->words.op(Op::PopGroup);
        for (u32 word : list->words.data) all.data.push(word);
        list->open = false;
        if (device->openLists) --device->openLists;
        platform::MutexGuard guard(device->listMutex);
        device->freeLists.push(list);
    }
    const u64 value = ++device->submitted;
    if (!device->lost) ntGpuSubmit(all.data.data(), all.data.size(), static_cast<double>(value));
    // Nothing still being recorded can refer to destroyed objects now.
    if (device->openLists == 0) {
        for (GpuHandle handle : device->pendingRelease) ntGpuRelease(handle);
        device->pendingRelease.clear();
    }
    return value;
}

void addFrameWait(Device*, const QueueWait&) {} // one queue: submission order is enough
u64 lastSubmittedValue(const Device* device, QueueType) { return device->submitted; }
u64 completedValue(Device* device, QueueType) {
    checkLost(device);
    return device->lost ? kMaxU64 : static_cast<u64>(ntGpuCompletedValue());
}
void waitForValue(Device*, QueueType, u64) {} // cannot block on the Web: poll isComplete

CommandList* beginFrame(Device* device) {
    NT_ASSERT(!device->frameActive, "beginFrame called twice without endFrame");
    checkLost(device);
    if (device->lost) return nullptr;
    // Frames run ahead at most kMaxFramesInFlight; the transient ring of this slot must be free.
    const u64 retire = device->frameRetire[device->frameIndex];
    if (retire && static_cast<u64>(ntGpuCompletedValue()) < retire) return nullptr;
    for (TransientChunk& chunk : device->transient[device->frameIndex]) chunk.used = chunk.flushed = 0;

    device->imageAcquired = false;
    if (device->canvas) {
        u32 size[2];
        ntGpuCanvasSize(size);
        if (size[0] == 0 || size[1] == 0) return nullptr;
        device->extent = {size[0], size[1]};
        if (!ntGpuAcquireCanvas(device->swapTexture.handle, device->swapView.handle)) return nullptr;
        TextureDesc& desc = device->swapTexture.desc;
        desc.format = device->swapFormat;
        desc.width = size[0];
        desc.height = size[1];
        desc.usage = TextureUsage::ColorAttachment | TextureUsage::CopySource | TextureUsage::CopyDest;
        device->swapView.desc.format = device->swapFormat;
        device->swapView.desc.mipCount = 1;
        device->swapView.desc.layerCount = 1;
        device->imageAcquired = true;
    }
    device->frameList = beginCommandList(device, QueueType::Graphics, "Frame");
    device->frameActive = true;
    ++device->frameNumber;
    return device->frameList;
}

void endFrame(Device* device) {
    NT_ASSERT(device->frameActive, "endFrame without a successful beginFrame");
    CommandList* list = device->frameList;
    device->frameRetire[device->frameIndex] = submit(device, QueueType::Graphics, Span<CommandList* const>(&list, 1));
    device->frameList = nullptr;
    device->imageAcquired = false; // the browser presents the canvas when control returns
    device->frameActive = false;
    device->frameIndex = (device->frameIndex + 1) % kMaxFramesInFlight;
}

Texture* swapchainTexture(Device* device) { return device->imageAcquired ? &device->swapTexture : nullptr; }
TextureView* swapchainView(Device* device) { return device->imageAcquired ? &device->swapView : nullptr; }
Format swapchainFormat(const Device* device) { return device->swapFormat; }
ColorSpace swapchainColorSpace(const Device*) { return ColorSpace::SrgbNonLinear; }
platform::Extent2D swapchainExtent(const Device* device) { return device->extent; }
bool vsync(const Device* device) { return device->vsync; }
void setVsync(Device* device, bool vsync) { device->vsync = vsync; } // the browser paces frames

// --- Uploads and transient memory ----------------------------------------------------------------

void uploadBuffer(Device* device, Buffer* buffer, u64 offset, const void* data, u64 size) {
    if (device->lost || size == 0) return;
    if (size % 4 == 0) {
        ntGpuWriteBuffer(buffer->handle, static_cast<u32>(offset), static_cast<u32>(offset >> 32), data, size);
        return;
    }
    // WebGPU writes whole 4-byte words.
    Array<u8> padded;
    padded.resize(static_cast<u32>((size + 3) & ~3ull));
    __builtin_memcpy(padded.data(), data, size);
    ntGpuWriteBuffer(buffer->handle, static_cast<u32>(offset), static_cast<u32>(offset >> 32), padded.data(), padded.size());
}

void uploadTexture(Device* device, Texture* texture, u32 mip, u32 baseLayer, u32 layerCount, const void* data, u32 bytesPerRow) {
    if (device->lost) return;
    const TextureDesc& t = texture->desc;
    const FormatInfo& info = formatInfo(t.format);
    const u32 width = mipExtent(t.width, mip);
    const u32 height = mipExtent(t.height, mip);
    const u32 pitch = bytesPerRow ? bytesPerRow : formatRowBytes(t.format, width);
    const u32 rows = (height + info.blockHeight - 1) / info.blockHeight;
    ntGpuWriteTexture(texture->handle, mip, baseLayer, layerCount, data, pitch, rows, width, height,
                      static_cast<usize>(pitch) * rows * layerCount, t.type == TextureType::Texture3D);
}

// The browser copies the data at once, and keeps it in order with everything else.
u64 uploadBufferInBackground(Device* device, Buffer* buffer, u64 offset, const void* data, u64 size) {
    uploadBuffer(device, buffer, offset, data, size);
    return 0;
}

u64 uploadTextureInBackground(Device* device, Texture* texture, u32 mip, u32 baseLayer, u32 layerCount, const void* data, u32 bytesPerRow) {
    uploadTexture(device, texture, mip, baseLayer, layerCount, data, bytesPerRow);
    return 0;
}

bool isUploadComplete(Device*, u64) { return true; }

TransientAllocation allocateTransient(Device* device, u64 size, u64 alignment) {
    TransientAllocation allocation;
    if (device->lost) return allocation;
    platform::MutexGuard guard(device->transientMutex);
    Array<TransientChunk>& chunks = device->transient[device->frameIndex];
    alignment = max<u64>(alignment, 4);
    for (TransientChunk& chunk : chunks) {
        const u64 aligned = (chunk.used + alignment - 1) / alignment * alignment;
        if (aligned + size <= chunk.buffer->size) {
            chunk.used = aligned + size;
            allocation.buffer = chunk.buffer;
            allocation.offset = aligned;
            allocation.cpu = chunk.buffer->shadow + aligned;
            return allocation;
        }
    }
    BufferDesc desc;
    desc.size = max(kTransientChunkSize, (size + 255) & ~255ull);
    desc.usage = BufferUsage::Vertex | BufferUsage::Index | BufferUsage::Uniform | BufferUsage::Storage | BufferUsage::Indirect | BufferUsage::CopySource;
    desc.memory = MemoryType::Upload;
    desc.debugName = "Transient ring";
    Buffer* buffer = createBufferInternal(device, desc);
    chunks.push({buffer, size, 0});
    allocation.buffer = buffer;
    allocation.cpu = buffer->shadow;
    return allocation;
}

// Transient writes go to the GPU before each submit.
void flushTransient(Device* device) {
    platform::MutexGuard guard(device->transientMutex);
    for (TransientChunk& chunk : device->transient[device->frameIndex]) {
        if (chunk.used > chunk.flushed) {
            const u64 start = chunk.flushed & ~3ull;
            const u64 end = (chunk.used + 3) & ~3ull;
            ntGpuWriteBuffer(chunk.buffer->handle, static_cast<u32>(start), 0, chunk.buffer->shadow + start, end - start);
            chunk.flushed = chunk.used;
        }
    }
}

MemoryStats memoryStats(Device*) { return {}; } // the browser does not report GPU memory
bool savePipelineCache(Device*) { return false; }

bool isDeviceLost(const Device* device) { return device->lost; }
const DeviceFaultInfo& deviceFaultInfo(const Device* device) { return device->fault; }
void setDeviceLostCallback(Device* device, DeviceLostCallback callback, void* user) {
    device->lostCallback = callback;
    device->lostUser = user;
}
// A real loss: the browser's device is destroyed; the lost promise reports it.
void debugSimulateDeviceLost(Device* device) {
    ntGpuDestroyDevice();
    reportLoss(device, "simulated (device destroyed)");
}
u32 debugValidationMessageCount(const Device*) { return ntGpuErrorCount(); }

void recordMarker(Device* device, const char* name) {
    if (device->recentMarkers.size() < kMarkerHistory) {
        device->recentMarkers.push(String(StringView(name)));
    } else {
        device->recentMarkers[device->markerCursor] = StringView(name);
        device->markerCursor = (device->markerCursor + 1) % kMarkerHistory;
    }
}

} // namespace nt::rhi
