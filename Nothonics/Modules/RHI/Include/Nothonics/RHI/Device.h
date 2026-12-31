#pragma once

// Device creation, capabilities, frames, queues and submission.
//
// One backend is compiled per target (Vulkan on Windows, WebGPU on the Web), so
// every call is a direct function call. Typical frame:
//
//   CommandList* cmd = rhi::beginFrame(device);   // null: nothing to present this frame
//   if (cmd) { ... record ...; rhi::endFrame(device); }
//
// Work for other queues, or recorded on job threads, uses beginCommandList + submit.

#include <Nothonics/Core/Result.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Platform/Window.h>
#include <Nothonics/RHI/Types.h>

namespace nt::rhi {

struct Features {
    bool bindless = false;           // descriptor heap of textures, samplers and buffers (see bindless*)
    bool bufferDeviceAddress = false;
    bool asyncCompute = false;       // a compute queue separate from graphics
    bool transferQueue = false;      // a dedicated copy queue
    bool meshShaders = false;        // task + mesh pipelines
    bool rayTracingPipeline = false;
    bool rayQuery = false;
    bool drawIndirectCount = false;  // GPU-written draw counts
    bool multiDrawIndirect = false;  // drawCount > 1 in one indirect call
    bool timestampQueries = false;
    bool timestampInsidePasses = false;
    bool pipelineStatistics = false;
    bool occlusionQueries = false;
    bool localRead = false;          // reading attachments in the same pass (tile memory on mobile GPUs)
    bool transientAttachments = false; // attachments that can live only in tile memory
    bool hdrOutput = false;          // the swapchain can present HDR10 or scRGB
    bool textureCompressionBC = false;
    bool textureCompressionETC2 = false;
    bool textureCompressionASTC = false;
    bool shaderFloat16 = false;
    bool depthClamp = false;
    bool wireframe = false;
    bool anisotropicFiltering = false;
    bool deviceFaultReports = false; // details about the cause of a lost device
    bool pipelineCache = false;
};

struct Limits {
    u32 maxTextureSize2D = 0;
    u32 maxTextureSize3D = 0;
    u32 maxTextureLayers = 0;
    u32 maxPushConstantSize = 0;
    u32 maxComputeWorkgroupSize[3] = {};
    u32 maxComputeWorkgroupInvocations = 0;
    u32 maxBindlessTextures = 0;
    u32 maxBindlessSamplers = 0;
    u32 maxBindlessBuffers = 0;
    u32 minUniformBufferAlignment = 256;
    u32 minStorageBufferAlignment = 256;
    u64 maxStorageBufferSize = 0; // bytes that a shader can see of one buffer; 0: not known
    u32 maxSamples = 1;
    u32 subgroupSize = 0;
    f32 maxAnisotropy = 1.0f;
    f32 timestampPeriodNs = 1.0f; // nanoseconds per timestamp tick
};

struct DeviceDesc {
    const platform::Window* window = nullptr; // presentation target; null creates a headless device
    const char* applicationName = "Nothonics";
    bool enableValidation = false; // GPU API validation layers, when installed
    bool vsync = true;
    bool hdr = false;              // present in HDR when the display supports it (see swapchainColorSpace)
    Tier maxTier = Tier::Desktop;  // cap the tier, to test lower tiers
    const char* pipelineCachePath = nullptr; // loaded at creation, written by savePipelineCache
    bool preferIntegratedGpu = false;
};

struct DeviceInfo {
    String adapterName;
    const char* backend = "";
    u32 vendorId = 0;
    u32 deviceId = 0;
    u32 apiVersionMajor = 0;
    u32 apiVersionMinor = 0;
    bool discreteGpu = false;
    Tier tier = Tier::Web;
    Features features;
    Limits limits;
};

Result<Device*> createDevice(const DeviceDesc& desc);
void destroyDevice(Device* device);
const DeviceInfo& deviceInfo(const Device* device);
inline const Features& deviceFeatures(const Device* device) { return deviceInfo(device).features; }

// Waits until every queue is idle, then runs pending deferred destruction.
void waitIdle(Device* device);

// --- Frames ----------------------------------------------------------------------------------

// Index of the frame being recorded, in [0, kMaxFramesInFlight). Per-frame resources use it.
u32 frameIndex(const Device* device);
// Frames begun since creation.
u64 frameNumber(const Device* device);

// Starts a frame: waits until the frame kMaxFramesInFlight ago has finished, runs deferred
// destruction, acquires the swapchain image and returns the frame's graphics command list.
// Returns null when nothing can be presented (minimized, surface being recreated) or the
// device is lost. Every non-null beginFrame needs an endFrame. Headless devices always get a
// command list (and no swapchain texture).
CommandList* beginFrame(Device* device);
// Submits the frame's command list (after pending uploads) and presents.
void endFrame(Device* device);

// The swapchain image of the current frame, in the ColorAttachment state from beginFrame
// until endFrame (leave it in that state). Null for headless devices.
Texture* swapchainTexture(Device* device);
TextureView* swapchainView(Device* device);
Format swapchainFormat(const Device* device);
ColorSpace swapchainColorSpace(const Device* device);
// Size of the presentation surface in pixels (zero while minimized).
platform::Extent2D swapchainExtent(const Device* device);
void setVsync(Device* device, bool vsync);
bool vsync(const Device* device);

// --- Command lists and submission ---------------------------------------------------------------

// A command list for `queue`, recorded on the calling thread (each thread has its own command
// pools). Valid until submitted; must be submitted during the frame it was begun in.
CommandList* beginCommandList(Device* device, QueueType queue = QueueType::Graphics, const char* debugName = nullptr);

struct QueueWait {
    QueueType queue = QueueType::Graphics;
    u64 value = 0; // a value returned by submit
};

// Submits command lists, in order, after pending uploads; returns the queue's timeline value
// that marks their completion. Waits make the GPU wait for work on other queues first.
u64 submit(Device* device, QueueType queue, Span<CommandList* const> lists, Span<const QueueWait> waits = {});
inline u64 submit(Device* device, CommandList* list, QueueType queue = QueueType::Graphics) {
    return submit(device, queue, Span<CommandList* const>(&list, 1));
}
// Makes the frame's own command list (submitted by endFrame) wait for work on another queue.
void addFrameWait(Device* device, const QueueWait& wait);
// The last value submitted to the queue (what the frame's own work will complete).
u64 lastSubmittedValue(const Device* device, QueueType queue);
u64 completedValue(Device* device, QueueType queue);
inline bool isComplete(Device* device, QueueType queue, u64 value) { return completedValue(device, queue) >= value; }
// Blocks the CPU (desktop). On the Web, poll isComplete instead.
void waitForValue(Device* device, QueueType queue, u64 value);

// --- Uploads ---------------------------------------------------------------------------------

// Copies CPU data into GPU-only resources through a staging ring. The copies run on the
// transfer queue when there is one and complete before any work submitted afterwards.
void uploadBuffer(Device* device, Buffer* buffer, u64 offset, const void* data, u64 size);
// Uploads one mip of `layerCount` layers (or 3D slices); the texture is left in ShaderRead.
// bytesPerRow 0 means tightly packed.
void uploadTexture(Device* device, Texture* texture, u32 mip, u32 baseLayer, u32 layerCount, const void* data,
                   u32 bytesPerRow = 0);

// The same in the background, for streaming: no work waits for these copies, so large ones do not hold up a frame. The
// data may be used (that part of the buffer, those levels of the texture) once isUploadComplete() says so for the
// returned ticket, a frame or a few later. The copies start with the next submission. The resource must not be in use.
u64 uploadBufferInBackground(Device* device, Buffer* buffer, u64 offset, const void* data, u64 size);
u64 uploadTextureInBackground(Device* device, Texture* texture, u32 mip, u32 baseLayer, u32 layerCount, const void* data,
                              u32 bytesPerRow = 0);
bool isUploadComplete(Device* device, u64 ticket);

struct TransientAllocation {
    void* cpu = nullptr;     // write here
    Buffer* buffer = nullptr; // bind this
    u64 offset = 0;
};
// Per-frame CPU-written GPU memory (uniforms, dynamic vertices, indirect arguments). Valid for
// the current frame only; writes are visible to work submitted after the call.
TransientAllocation allocateTransient(Device* device, u64 size, u64 alignment = 256);

// --- Memory ----------------------------------------------------------------------------------

struct MemoryStats {
    u64 blockBytes = 0;      // GPU memory held in allocator blocks
    u64 usedBytes = 0;       // sub-allocated from blocks
    u64 dedicatedBytes = 0;  // resources with their own allocation
    u32 blockCount = 0;
    u32 allocationCount = 0;
    u64 deviceLocalBudget = 0; // what the OS lets this process use (0 if unknown)
    u64 deviceLocalUsage = 0;
};
MemoryStats memoryStats(Device* device);

// --- Pipeline cache --------------------------------------------------------------------------

// Writes compiled pipelines to DeviceDesc::pipelineCachePath for faster starts next time.
bool savePipelineCache(Device* device);

// --- Device loss -----------------------------------------------------------------------------

struct DeviceFaultInfo {
    String description;      // what the driver reports, if anything
    String lastMarkers;      // GPU breadcrumbs: markers in flight when the device was lost
    u64 faultAddress = 0;    // the GPU address that faulted, if known
};

// Once lost, every call becomes a no-op and beginFrame returns null; destroy the device and
// create a new one (and recreate resources) to recover.
bool isDeviceLost(const Device* device);
const DeviceFaultInfo& deviceFaultInfo(const Device* device);
using DeviceLostCallback = void (*)(void* user, const DeviceFaultInfo& info);
void setDeviceLostCallback(Device* device, DeviceLostCallback callback, void* user);
// Testing: runs the device-lost path as if the GPU had been lost.
void debugSimulateDeviceLost(Device* device);

} // namespace nt::rhi

namespace nt::rhi {
// Testing: validation-layer errors and warnings reported since creation (0 without validation).
u32 debugValidationMessageCount(const Device* device);
} // namespace nt::rhi
