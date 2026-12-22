#pragma once

// WebGPU backend. JavaScript (CMake/Web/Features/60-webgpu.js) owns the GPU objects; C++ refers
// to them by integer handles. Descriptors and command lists travel as streams of 32-bit words.
// Resources are created on the main thread; command lists can be recorded on any thread (they
// are only words in memory until submit, which replays them on the main thread).

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Platform/Thread.h>
#include <Nothonics/RHI/RHI.h>

#define NT_GPU_IMPORT(name) extern "C" __attribute__((import_module("nothonics"), import_name(#name)))

using GpuHandle = nt::u32;

NT_GPU_IMPORT(gpuReady) int ntGpuReady();
NT_GPU_IMPORT(gpuError) nt::u32 ntGpuError(char* out, nt::usize capacity);
NT_GPU_IMPORT(gpuAdapterName) nt::u32 ntGpuAdapterName(char* out, nt::usize capacity);
NT_GPU_IMPORT(gpuHasFeature) int ntGpuHasFeature(const char* name, nt::usize length);
NT_GPU_IMPORT(gpuLimit) double ntGpuLimit(const char* name, nt::usize length);
NT_GPU_IMPORT(gpuLost) int ntGpuLost();
NT_GPU_IMPORT(gpuLostMessage) nt::u32 ntGpuLostMessage(char* out, nt::usize capacity);
NT_GPU_IMPORT(gpuDestroyDevice) void ntGpuDestroyDevice();
NT_GPU_IMPORT(gpuErrorCount) nt::u32 ntGpuErrorCount();
NT_GPU_IMPORT(gpuCompletedValue) double ntGpuCompletedValue();
NT_GPU_IMPORT(gpuConfigureCanvas) int ntGpuConfigureCanvas(int canvas);
NT_GPU_IMPORT(gpuAcquireCanvas) int ntGpuAcquireCanvas(GpuHandle textureSlot, GpuHandle viewSlot);
NT_GPU_IMPORT(gpuReserveHandle) GpuHandle ntGpuReserveHandle();
NT_GPU_IMPORT(gpuCanvasSize) void ntGpuCanvasSize(nt::u32* out);
NT_GPU_IMPORT(gpuRelease) void ntGpuRelease(GpuHandle handle);
NT_GPU_IMPORT(gpuCreateBuffer)
GpuHandle ntGpuCreateBuffer(nt::u32 sizeLo, nt::u32 sizeHi, nt::u32 usage, nt::u32 mappable, const char* label, nt::usize labelLength);
NT_GPU_IMPORT(gpuWriteBuffer) void ntGpuWriteBuffer(GpuHandle buffer, nt::u32 offsetLo, nt::u32 offsetHi, const void* data, nt::usize size);
NT_GPU_IMPORT(gpuReadBuffer) int ntGpuReadBuffer(GpuHandle buffer, void* out, nt::usize size);
NT_GPU_IMPORT(gpuCreateTexture) GpuHandle ntGpuCreateTexture(const nt::u32* words, nt::usize count);
NT_GPU_IMPORT(gpuWriteTexture)
void ntGpuWriteTexture(GpuHandle texture, nt::u32 mip, nt::u32 layer, nt::u32 layerCount, const void* data, nt::u32 bytesPerRow,
                       nt::u32 rowsPerImage, nt::u32 width, nt::u32 height, nt::usize size, nt::u32 volume);
NT_GPU_IMPORT(gpuCreateView) GpuHandle ntGpuCreateView(const nt::u32* words, nt::usize count);
NT_GPU_IMPORT(gpuCreateSampler) GpuHandle ntGpuCreateSampler(const nt::u32* words, nt::usize count);
NT_GPU_IMPORT(gpuCreateBindGroupLayout) GpuHandle ntGpuCreateBindGroupLayout(const nt::u32* words, nt::usize count);
NT_GPU_IMPORT(gpuCreateBindGroup) GpuHandle ntGpuCreateBindGroup(const nt::u32* words, nt::usize count);
NT_GPU_IMPORT(gpuCreatePipelineLayout) GpuHandle ntGpuCreatePipelineLayout(const nt::u32* words, nt::usize count);
NT_GPU_IMPORT(gpuCreateShaderModule)
GpuHandle ntGpuCreateShaderModule(const char* code, nt::usize length, const char* label, nt::usize labelLength);
NT_GPU_IMPORT(gpuCreateRenderPipeline) GpuHandle ntGpuCreateRenderPipeline(const nt::u32* words, nt::usize count);
NT_GPU_IMPORT(gpuCreateComputePipeline) GpuHandle ntGpuCreateComputePipeline(const nt::u32* words, nt::usize count);
NT_GPU_IMPORT(gpuCreateQuerySet) GpuHandle ntGpuCreateQuerySet(nt::u32 type, nt::u32 count);
NT_GPU_IMPORT(gpuQueryResults) int ntGpuQueryResults(GpuHandle set, nt::u32 first, nt::u32 count, nt::u64* out);
NT_GPU_IMPORT(gpuSubmit) void ntGpuSubmit(const nt::u32* words, nt::usize count, double value);

namespace nt::rhi {

inline constexpr const char* kLog = "RHI";

// Command opcodes; must match 60-webgpu.js.
enum class Op : u32 {
    BeginRenderPass = 1,
    EndRenderPass,
    SetPipeline,
    SetBindGroup,
    SetImmediates,
    SetVertexBuffer,
    SetIndexBuffer,
    Draw,
    DrawIndexed,
    DrawIndirect,
    DrawIndexedIndirect,
    Dispatch,
    DispatchIndirect,
    CopyBuffer,
    CopyBufferToTexture,
    CopyTextureToBuffer,
    CopyTextureToTexture,
    ClearBuffer,
    GenerateMips,
    WriteTimestamp,
    BeginOcclusion,
    EndOcclusion,
    ResolveQueries,
    PushGroup,
    PopGroup,
    InsertMarker,
    SetViewport,
    SetScissor,
};

// Builds a word stream.
struct Words {
    Array<u32> data;
    void u(u32 value) { data.push(value); }
    void i(i32 value) { data.push(static_cast<u32>(value)); }
    void f(f32 value) {
        u32 bits;
        __builtin_memcpy(&bits, &value, 4);
        data.push(bits);
    }
    void u64(u64 value) {
        data.push(static_cast<u32>(value));
        data.push(static_cast<u32>(value >> 32));
    }
    void op(Op code) { data.push(static_cast<u32>(code)); }
    void bytes(const void* source, u32 length) {
        data.push(length);
        const u32 start = data.size();
        data.resize(start + (length + 3) / 4);
        if (length) {
            data[data.size() - 1] = 0;
            __builtin_memcpy(data.data() + start, source, length);
        }
    }
    void string(const char* text) { bytes(text, text ? static_cast<u32>(stringLength(text)) : 0); }
};

struct Buffer {
    GpuHandle handle = 0;
    u64 size = 0;
    BufferUsage usage = BufferUsage::None;
    MemoryType memoryType = MemoryType::GpuOnly;
    u8* shadow = nullptr; // CPU copy of Upload and Readback buffers
};

struct Texture {
    GpuHandle handle = 0;
    TextureDesc desc;
    TextureView* view = nullptr;
    bool swapchain = false;
};

struct TextureView {
    GpuHandle handle = 0;
    Texture* texture = nullptr;
    TextureViewDesc desc;
};

struct Sampler {
    GpuHandle handle = 0;
};

struct BindGroupLayout {
    GpuHandle handle = 0;
    Array<BindGroupLayoutEntry> entries;
};

struct BindGroup {
    GpuHandle handle = 0;
};

struct PipelineLayout {
    GpuHandle handle = 0;
    u32 pushConstantSize = 0;
};

struct ShaderModule {
    GpuHandle handle = 0;
    ShaderStage stage = ShaderStage::None;
    String entryPoint;
};

struct Pipeline {
    GpuHandle handle = 0;
    PipelineLayout* layout = nullptr;
    bool compute = false;
};

struct QueryPool {
    GpuHandle handle = 0;
    QueryType type = QueryType::Timestamp;
    u32 count = 0;
};

struct AccelerationStructure {};

class CommandList {
public:
    Device* device = nullptr;
    QueueType queue = QueueType::Graphics;
    Words words;
    Pipeline* pipeline = nullptr;
    bool rendering = false;
    bool renderingMarker = false; // the render pass opened a debug group
    bool open = false;
    u32 markerDepth = 0;
};

struct TransientChunk {
    Buffer* buffer = nullptr;
    u64 used = 0;
    u64 flushed = 0;
};

class Device {
public:
    DeviceInfo info;
    const platform::Window* window = nullptr;
    int canvas = 0;
    bool vsync = true;
    Format swapFormat = Format::Undefined;
    Texture swapTexture;
    TextureView swapView;
    bool imageAcquired = false;
    platform::Extent2D extent{};

    u32 frameIndex = 0;
    u64 frameNumber = 0;
    bool frameActive = false;
    CommandList* frameList = nullptr;
    u64 submitted = 0;
    u64 frameRetire[kMaxFramesInFlight] = {};

    platform::Mutex listMutex;
    Array<CommandList*> freeLists;
    Array<CommandList*> allLists;

    platform::Mutex transientMutex;
    Array<TransientChunk> transient[kMaxFramesInFlight];

    bool lost = false;
    DeviceFaultInfo fault;
    DeviceLostCallback lostCallback = nullptr;
    void* lostUser = nullptr;
    Array<String> recentMarkers;
    u32 markerCursor = 0;
    // Handles of destroyed objects, released once no open command list can refer to them.
    Array<GpuHandle> pendingRelease;
    u32 openLists = 0;
};

inline void releaseLater(Device* device, GpuHandle handle) {
    if (handle) device->pendingRelease.push(handle);
}

void checkLost(Device* device);
void flushTransient(Device* device);
Buffer* createBufferInternal(Device* device, const BufferDesc& desc);
void destroyBufferNow(Buffer* buffer);

} // namespace nt::rhi
