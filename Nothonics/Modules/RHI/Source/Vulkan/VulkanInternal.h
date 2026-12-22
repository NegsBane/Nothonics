#pragma once

#include "VulkanLoader.h"

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Platform/DynamicLibrary.h>
#include <Nothonics/Platform/Thread.h>
#include <Nothonics/RHI/RHI.h>
#include <Nothonics/RHI/TlsfAllocator.h>

namespace nt::rhi {

using platform::MutexGuard;

inline constexpr u32 kMaxSwapchainImages = 8;
inline constexpr u32 kMaxRecordingThreads = 64;
inline constexpr u32 kQueueCount = static_cast<u32>(QueueType::Count);
inline constexpr const char* kLog = "RHI";

// --- Memory ----------------------------------------------------------------------------------

enum class MemoryUsage : u8 {
    GpuOnly,
    Upload,         // CPU-written; device-local if cheap (resizable BAR)
    Staging,        // CPU-written, read once by copies: plain host memory
    Readback,
    LazilyAllocated, // transient attachments
};

struct MemoryAllocation {
    VkDeviceMemory memory = VK_NULL_HANDLE;
    u64 offset = 0;
    u64 size = 0;
    void* mapped = nullptr; // already offset
    u32 memoryType = 0;
    i32 block = -1; // -1: dedicated
    TlsfAllocator::Allocation range;
    bool coherent = true;
};

class GpuAllocator {
public:
    bool initialize(Device* device);
    void shutdown();
    // dedicatedFor*: hand the resource to the driver for a dedicated allocation when it prefers.
    bool allocate(const VkMemoryRequirements& requirements, MemoryUsage usage, bool linear, bool preferDedicated,
                  MemoryAllocation& out, const char* name);
    void free(MemoryAllocation& allocation);
    void stats(MemoryStats& out) const;

private:
    struct Block {
        VkDeviceMemory memory = VK_NULL_HANDLE;
        void* mapped = nullptr;
        TlsfAllocator ranges;
        u32 memoryType = 0;
        bool linear = true;
        u64 size = 0;
    };
    u32 findMemoryType(u32 typeBits, MemoryUsage usage) const;
    u64 blockSizeFor(u32 memoryType) const;

    Device* m_device = nullptr;
    platform::Mutex m_mutex;
    Array<Block*> m_blocks; // null entries are free slots
    u64 m_dedicatedBytes = 0;
    u32 m_dedicatedCount = 0;
};

// --- Objects ---------------------------------------------------------------------------------

struct Buffer {
    VkBuffer buffer = VK_NULL_HANDLE;
    MemoryAllocation memory;
    u64 size = 0;
    BufferUsage usage = BufferUsage::None;
    MemoryType memoryType = MemoryType::GpuOnly;
    u64 address = 0;
    u64 createdAt = 0; // Device::submissions
    u32 bindless = kInvalidBindlessIndex;
};

struct Texture {
    VkImage image = VK_NULL_HANDLE;
    MemoryAllocation memory;
    TextureDesc desc;
    TextureView* view = nullptr;
    VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT;
    bool swapchain = false;
    bool localRead = false; // attachment states use the local-read layout
    u64 createdAt = 0;      // Device::submissions
};

struct TextureView {
    VkImageView view = VK_NULL_HANDLE;
    Texture* texture = nullptr;
    TextureViewDesc desc; // resolved: format, counts filled in
    VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT;
    u32 bindlessTexture = kInvalidBindlessIndex;
    u32 bindlessImage = kInvalidBindlessIndex;
};

struct Sampler {
    VkSampler sampler = VK_NULL_HANDLE;
    u32 bindless = kInvalidBindlessIndex;
};

struct BindGroupLayout {
    VkDescriptorSetLayout layout = VK_NULL_HANDLE;
    Array<BindGroupLayoutEntry> entries;
    bool bindless = false;
};

struct BindGroup {
    VkDescriptorSet set = VK_NULL_HANDLE;
    BindGroupLayout* layout = nullptr;
    VkDescriptorPool pool = VK_NULL_HANDLE;
};

struct PipelineLayout {
    VkPipelineLayout layout = VK_NULL_HANDLE;
    u32 pushConstantSize = 0;
    u32 groupCount = 0;
    BindGroupLayout* groups[kMaxBindGroups] = {};
};

// For shader reloading: SPIR-V, and how a pipeline was made. Shared by modules and pipelines.
struct ShaderSource {
    String recipe; // empty: unknown, never replaced
    Array<u32> words;
    u64 builtHash = 0; // of the code in the program
    Atomic<u32> references{0};
};
struct PipelineRecord {
    struct Stage {
        ShaderSource* source = nullptr; // null: the pipeline has no such stage
        String entryPoint;
        ShaderStage stage = ShaderStage::None;
    };
    u32 index = 0; // in Device::recordedPipelines
    Array<Stage> stages; // task, mesh, vertex, fragment; or compute; or ray generation, misses, three per hit group
    GraphicsPipelineDesc graphics; // but for pointers: those of the others are valid only during creation
    Array<VertexBufferLayout> vertexBuffers;
    Array<Array<VertexAttribute>> attributes; // per vertex buffer
    Array<ColorTargetState> colorTargets;
    Array<SpecializationConstant> constants;
    String name;
    u32 missShaders = 0;
    u32 maxRecursionDepth = 1;
};

struct ShaderModule {
    ShaderSource* source = nullptr;
    VkShaderModule module = VK_NULL_HANDLE;
    ShaderStage stage = ShaderStage::None;
    String entryPoint;
    ShaderReflection reflection;
    bool reflected = false;
};

struct Pipeline {
    PipelineRecord* record = nullptr;
    VkPipeline pipeline = VK_NULL_HANDLE;
    PipelineLayout* layout = nullptr;
    VkPipelineBindPoint bindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    // Ray tracing: the shader binding table.
    Buffer* sbt = nullptr;
    VkStridedDeviceAddressRegionKHR rayGenRegion{};
    VkStridedDeviceAddressRegionKHR missRegion{};
    VkStridedDeviceAddressRegionKHR hitRegion{};
    VkStridedDeviceAddressRegionKHR callableRegion{};
};

struct QueryPool {
    VkQueryPool pool = VK_NULL_HANDLE;
    QueryType type = QueryType::Timestamp;
    u32 count = 0;
    u32 valuesPerQuery = 1;
};

struct AccelerationStructure {
    VkAccelerationStructureKHR handle = VK_NULL_HANDLE;
    Buffer* buffer = nullptr;
    u64 address = 0;
    bool top = false;
    bool allowUpdate = false;
    u64 buildScratchSize = 0;
    u64 updateScratchSize = 0;
    u32 maxInstances = 0;
};

// --- Command recording -----------------------------------------------------------------------

class CommandList {
public:
    Device* device = nullptr;
    VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
    QueueType queue = QueueType::Graphics;
    Pipeline* pipeline = nullptr;
    bool rendering = false;
    QueryPool* renderingTimestamps = nullptr;
    u32 renderingTimestampEnd = 0;
    bool open = false;
    Array<const char*> markers; // open marker names (breadcrumbs)
};

// Buffer and texture uploads recorded since the last submission.
struct UploadBatch {
    struct Range {
        u64 begin, end;
    };
    CommandList* list = nullptr;
    HashMap<u64, Range> written; // per buffer, since the last barrier
    u64 submitted = 0;           // queue value the next submits must wait for
};

// Background uploads: tickets are numbers of batches.
struct BackgroundUploads {
    UploadBatch batch;
    u64 next = 1;    // the ticket of the batch being recorded
    u64 done = 0;    // batches up to this one are complete
    u64 visible = 0; // the queue value of that one: later work waits for it, which takes no time but makes the data visible
    struct Submitted {
        u64 ticket, value;
    };
    Array<Submitted> submitted; // oldest first
};

struct CommandPool {
    VkCommandPool pool = VK_NULL_HANDLE;
    Array<CommandList*> lists;
    u32 used = 0;
};

struct ThreadPools {
    CommandPool pools[kQueueCount];
};

struct TransientChunk {
    Buffer* buffer = nullptr;
    u64 used = 0;
};

struct FrameData {
    ThreadPools* threads[kMaxRecordingThreads] = {};
    CommandPool uploadPool; // the shared upload lists (recorded under Device::uploadMutex)
    CommandPool updatePool;
    CommandPool backgroundPool;
    u64 retireValues[kQueueCount] = {}; // queue values that mark this frame's work done
    VkSemaphore imageAcquired = VK_NULL_HANDLE;
    CommandList* frameList = nullptr;
    Array<TransientChunk> transient; // allocateTransient
    Array<TransientChunk> staging;   // uploads
    Array<Buffer*> oversized;        // one-off staging buffers, destroyed when the frame retires
};

struct Queue {
    VkQueue queue = VK_NULL_HANDLE;
    u32 family = 0;
    VkSemaphore timeline = VK_NULL_HANDLE;
    u64 submitted = 0;
    platform::Mutex* mutex = nullptr; // shared by aliased queues
    bool dedicated = false;
};

// --- Deferred destruction --------------------------------------------------------------------

enum class DeletionKind : u8 {
    Buffer,
    Texture,
    TextureView,
    Sampler,
    BindGroupLayout,
    BindGroup,
    PipelineLayout,
    ShaderModule,
    Pipeline,
    QueryPool,
    AccelerationStructure,
};

struct Deletion {
    u64 retire[kQueueCount];
    DeletionKind kind;
    void* object;
};

// --- Device ----------------------------------------------------------------------------------

class Device {
public:
    platform::DynamicLibrary loader;
    const platform::Window* window = nullptr;
    bool vsync = true;
    bool wantHdr = false;
    DeviceInfo info;
    String pipelineCachePath;

    VkInstance instance = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT messenger = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkPhysicalDeviceProperties properties{};
    VkPhysicalDeviceMemoryProperties memoryProperties{};
    VkDevice device = VK_NULL_HANDLE;
    Queue queues[kQueueCount];
    platform::Mutex queueMutexes[kQueueCount];
    u32 uniqueFamilies[kQueueCount] = {};
    u32 uniqueFamilyCount = 0;
    GpuAllocator allocator;
    VkPipelineCache pipelineCache = VK_NULL_HANDLE;
    bool memoryBudget = false;
    bool lazyMemory = false;
    bool checkpoints = false;
    u64 nonCoherentAtomSize = 64;
    u32 shaderGroupHandleSize = 32;
    u32 shaderGroupHandleAlignment = 32;
    u32 shaderGroupBaseAlignment = 64;
    u32 scratchAlignment = 128;
    Atomic<u32> validationMessages{0};
    Atomic<u32> openLists[kQueueCount]; // command lists begun and not yet submitted (deferred destruction waits for them)

    // Swapchain
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    VkSurfaceFormatKHR surfaceFormat{};
    Format swapFormat = Format::Undefined;
    ColorSpace colorSpace = ColorSpace::SrgbNonLinear;
    VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_KHR;
    VkExtent2D extent{};
    platform::Extent2D windowSizeAtCreation{};
    u32 imageCount = 0;
    Texture swapTextures[kMaxSwapchainImages];
    TextureView swapViews[kMaxSwapchainImages];
    VkSemaphore renderFinished[kMaxSwapchainImages] = {};
    bool swapchainDirty = false;

    // Frames
    FrameData frames[kMaxFramesInFlight];
    u32 frameIndex = 0;
    u64 frameNumber = 0;
    u32 imageIndex = 0;
    bool frameActive = false;
    bool imageAcquired = false;
    QueueWait frameWaits[8];
    u32 frameWaitCount = 0;

    // Uploads
    platform::Mutex uploadMutex;
    // Uploads into resources the GPU has not used yet go through the transfer queue. The others run on the
    // graphics queue, after everything submitted there so far.
    UploadBatch uploads, updates;
    BackgroundUploads background;
    Atomic<u64> submissions{0}; // of the application's command lists
    QueueType uploadQueue = QueueType::Graphics;
    platform::Mutex transientMutex;

    // Bindless
    VkDescriptorPool bindlessPool = VK_NULL_HANDLE;
    BindGroupLayout bindlessLayoutObject;
    BindGroup bindlessGroupObject;
    platform::Mutex bindlessMutex;
    Array<u32> bindlessFree[4];
    u32 bindlessNext[4] = {};
    u32 bindlessCapacity[4] = {};

    // Bind group descriptor pools
    platform::Mutex descriptorMutex;
    Array<VkDescriptorPool> descriptorPools;

    // Deferred destruction
    platform::Mutex deletionMutex;
    Array<Deletion> deletions;

    // Shader reloading (NT_ENABLE_SHADER_RELOAD)
    platform::Mutex reloadMutex;
    Array<ShaderSource*> shaderSources; // those with a recipe
    Array<Pipeline*> recordedPipelines;

    // Device loss
    bool lost = false;
    DeviceFaultInfo fault;
    DeviceLostCallback lostCallback = nullptr;
    void* lostUser = nullptr;
    platform::Mutex inFlightMutex;
    Array<String> inFlightMarkers; // the most recently submitted markers (a ring of 64)
    u32 markerCursor = 0;
    platform::Mutex markerMutex;
    HashMap<u64, String*> markerNames; // interned for GPU checkpoints

    Queue& queue(QueueType type) { return queues[static_cast<u32>(type)]; }
};

// --- Helpers shared by the backend files -----------------------------------------------------

// Logs a failed Vulkan call; returns true on success. VK_ERROR_DEVICE_LOST marks the device lost.
bool vkCheck(Device* device, VkResult result, const char* what);
inline bool vkCheck(VkResult result, const char* what) { return vkCheck(nullptr, result, what); }

void setDebugName(Device* device, VkObjectType type, u64 handle, const char* name);
void markDeviceLost(Device* device, const char* where);

VkFormat toVkFormat(Format format);
Format fromVkFormat(VkFormat format);
VkCompareOp toVkCompare(CompareOp op);
VkShaderStageFlags toVkStages(ShaderStage stages);
VkImageAspectFlags aspectFor(Format format, TextureAspect aspect);

struct StateInfo {
    VkPipelineStageFlags2 stages;
    VkAccessFlags2 access;
    VkImageLayout layout;
};
StateInfo stateInfo(const Device* device, ResourceState state, QueueType queue, bool localRead);

void enqueueDeletion(Device* device, DeletionKind kind, void* object);
void processDeletions(Device* device, bool all);
void destroyObjectNow(Device* device, DeletionKind kind, void* object);

// Whether the layout has all that the shader reads (true if nothing is known of the shader).
bool validateLayout(const PipelineLayout* layout, const ShaderModule* module, const char* pipelineName, String& error);

// Shader reloading
#if NT_ENABLE_SHADER_RELOAD
ShaderSource* acquireShaderSource(Device* device, const ShaderCode& code);
void releaseShaderSource(ShaderSource* source);
void recordPipeline(Device* device, Pipeline* pipeline, const GraphicsPipelineDesc& desc);
void recordPipeline(Device* device, Pipeline* pipeline, const ComputePipelineDesc& desc);
void recordPipeline(Device* device, Pipeline* pipeline, const RayTracingPipelineDesc& desc);
void forgetPipeline(Device* device, Pipeline* pipeline);
void destroyShaderSources(Device* device);
#else
template <typename Desc>
void recordPipeline(Device*, Pipeline*, const Desc&) {}
inline void forgetPipeline(Device*, Pipeline*) {}
inline void releaseShaderSource(ShaderSource*) {}
inline void destroyShaderSources(Device*) {}
#endif

// Bindless
bool createBindlessHeap(Device* device);
void destroyBindlessHeap(Device* device);
u32 allocateBindless(Device* device, u32 binding);
void freeBindless(Device* device, u32 binding, u32 index);
void writeBindlessTexture(Device* device, TextureView* view);
void writeBindlessSampler(Device* device, Sampler* sampler);
void writeBindlessBuffer(Device* device, Buffer* buffer);
inline constexpr u32 kBindlessTextures = 0;
inline constexpr u32 kBindlessImages = 1;
inline constexpr u32 kBindlessSamplers = 2;
inline constexpr u32 kBindlessBuffers = 3;

// Internal buffer creation with a specific memory usage.
Buffer* createBufferInternal(Device* device, const BufferDesc& desc, MemoryUsage usage);

// Command lists
CommandList* acquireCommandList(Device* device, QueueType queue, const char* name);
void flushUploads(Device* device);
void submitLists(Device* device, QueueType queue, Span<CommandList* const> lists, Span<const QueueWait> waits,
                 VkSemaphore waitBinary, VkSemaphore signalBinary, u64& signaled);
void resetFrameResources(Device* device, FrameData& frame);
void destroyFrameResources(Device* device, FrameData& frame);

// Swapchain
bool createSwapchain(Device& d);
void destroySwapchain(Device& d);
void chooseSurfaceFormat(Device& d);
void choosePresentMode(Device& d);

void imageBarrier(VkCommandBuffer commandBuffer, VkImage image, VkImageAspectFlags aspect, VkImageLayout oldLayout,
                  VkImageLayout newLayout, VkPipelineStageFlags2 srcStage, VkAccessFlags2 srcAccess,
                  VkPipelineStageFlags2 dstStage, VkAccessFlags2 dstAccess, u32 baseMip = 0, u32 mipCount = VK_REMAINING_MIP_LEVELS,
                  u32 baseLayer = 0, u32 layerCount = VK_REMAINING_ARRAY_LAYERS);

} // namespace nt::rhi
