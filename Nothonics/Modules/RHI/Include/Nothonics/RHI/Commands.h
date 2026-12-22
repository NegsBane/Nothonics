#pragma once

// Command recording: barriers, rendering, draws, dispatches, copies, queries and markers.

#include <Nothonics/Math/Color.h>
#include <Nothonics/RHI/Resources.h>

namespace nt::rhi {

// --- Barriers --------------------------------------------------------------------------------
//
// Resources move between states explicitly (the WebGPU backend ignores barriers; WebGPU tracks
// them itself). Textures start Undefined; uploadTexture leaves them in ShaderRead.

enum class ResourceState : u8 {
    Undefined,        // contents may be discarded
    General,          // any access (slow; for unusual cases)
    CopySource,
    CopyDest,
    VertexBuffer,
    IndexBuffer,
    IndirectArgument, // and read-only storage
    UniformBuffer,
    ShaderRead,       // sampled / read-only storage, any shader stage
    ShaderReadWrite,  // storage read-write, any shader stage
    ColorAttachment,
    DepthWrite,
    DepthRead,        // read-only depth attachment, and sampled
    InputAttachment,  // read in the pass with local read
    Present,
    AccelerationStructureBuild,
    AccelerationStructureRead,
};

inline constexpr u32 kAllMips = 0xFFFFFFFFu;
inline constexpr u32 kAllLayers = 0xFFFFFFFFu;

struct TextureBarrier {
    Texture* texture = nullptr;
    ResourceState before = ResourceState::Undefined;
    ResourceState after = ResourceState::ShaderRead;
    u32 baseMip = 0;
    u32 mipCount = kAllMips;
    u32 baseLayer = 0;
    u32 layerCount = kAllLayers;
};

struct BufferBarrier {
    Buffer* buffer = nullptr;
    ResourceState before = ResourceState::General;
    ResourceState after = ResourceState::General;
};

void cmdBarrier(CommandList* commands, Span<const TextureBarrier> textures, Span<const BufferBarrier> buffers = {});
inline void cmdBarrier(CommandList* commands, const TextureBarrier& texture) {
    cmdBarrier(commands, Span<const TextureBarrier>(&texture, 1));
}
inline void cmdBarrier(CommandList* commands, const BufferBarrier& buffer) {
    cmdBarrier(commands, {}, Span<const BufferBarrier>(&buffer, 1));
}

// --- Rendering -------------------------------------------------------------------------------

enum class LoadOp : u8 { Load, Clear, DontCare };
enum class StoreOp : u8 { Store, DontCare };

struct ColorAttachment {
    TextureView* view = nullptr;
    LoadOp load = LoadOp::Clear;
    StoreOp store = StoreOp::Store;
    LinearColor clear{0, 0, 0, 0};
    TextureView* resolve = nullptr; // multisample resolve target (resolved on tile where possible)
};

struct DepthAttachment {
    TextureView* view = nullptr;
    LoadOp load = LoadOp::Clear;
    StoreOp store = StoreOp::Store;
    f32 clearDepth = 0.0f; // reversed Z: far = 0
    u8 clearStencil = 0;
    bool readOnly = false;
};

struct RenderingDesc {
    Span<const ColorAttachment> colors;
    DepthAttachment depth;
    u32 width = 0; // 0: from the first attachment
    u32 height = 0;
    u32 layers = 1;
    QueryPool* occlusionQueries = nullptr; // occlusion queries used inside this pass
    QueryPool* timestamps = nullptr;       // optional: write timestamps at pass start and end
    u32 timestampBegin = 0;
    u32 timestampEnd = 1;
    const char* debugName = nullptr;
};

// Attachments must be in ColorAttachment / DepthWrite (DepthRead when readOnly); the begin
// also sets a full-target viewport and scissor.
void cmdBeginRendering(CommandList* commands, const RenderingDesc& desc);
void cmdEndRendering(CommandList* commands);
// With local read: makes attachment writes of earlier draws readable as input attachments.
void cmdLocalReadBarrier(CommandList* commands);

// Convenience: renders to the frame's swapchain image, clearing it.
void cmdBeginSwapchainPass(CommandList* commands, LinearColor clearColor);
void cmdEndPass(CommandList* commands);

void cmdSetViewport(CommandList* commands, f32 x, f32 y, f32 width, f32 height, f32 minDepth = 0.0f, f32 maxDepth = 1.0f);
void cmdSetScissor(CommandList* commands, i32 x, i32 y, u32 width, u32 height);

// --- State and draws -------------------------------------------------------------------------

void cmdBindPipeline(CommandList* commands, Pipeline* pipeline);
void cmdBindGroup(CommandList* commands, u32 index, BindGroup* group, Span<const u32> dynamicOffsets = {});
void cmdPushConstants(CommandList* commands, const void* data, u32 size, u32 offset = 0);
template <typename T>
void cmdPushConstants(CommandList* commands, const T& data) {
    cmdPushConstants(commands, &data, sizeof(T));
}
void cmdBindVertexBuffer(CommandList* commands, u32 slot, Buffer* buffer, u64 offset = 0);
void cmdBindIndexBuffer(CommandList* commands, Buffer* buffer, u64 offset = 0, IndexType type = IndexType::UInt32);

void cmdDraw(CommandList* commands, u32 vertexCount, u32 instanceCount = 1, u32 firstVertex = 0, u32 firstInstance = 0);
void cmdDrawIndexed(CommandList* commands, u32 indexCount, u32 instanceCount = 1, u32 firstIndex = 0, i32 vertexOffset = 0,
                    u32 firstInstance = 0);

// Argument layouts in GPU memory.
struct DrawIndirectArgs {
    u32 vertexCount;
    u32 instanceCount;
    u32 firstVertex;
    u32 firstInstance;
};
struct DrawIndexedIndirectArgs {
    u32 indexCount;
    u32 instanceCount;
    u32 firstIndex;
    i32 vertexOffset;
    u32 firstInstance;
};
struct DispatchIndirectArgs {
    u32 x, y, z;
};

void cmdDrawIndirect(CommandList* commands, Buffer* args, u64 offset, u32 drawCount = 1, u32 stride = sizeof(DrawIndirectArgs));
void cmdDrawIndexedIndirect(CommandList* commands, Buffer* args, u64 offset, u32 drawCount = 1,
                            u32 stride = sizeof(DrawIndexedIndirectArgs));
// Draw count read from the GPU (Features::drawIndirectCount).
void cmdDrawIndexedIndirectCount(CommandList* commands, Buffer* args, u64 offset, Buffer* count, u64 countOffset, u32 maxDraws,
                                 u32 stride = sizeof(DrawIndexedIndirectArgs));

// Mesh shaders (Features::meshShaders).
void cmdDrawMeshTasks(CommandList* commands, u32 x, u32 y = 1, u32 z = 1);
void cmdDrawMeshTasksIndirect(CommandList* commands, Buffer* args, u64 offset, u32 drawCount = 1,
                              u32 stride = sizeof(DispatchIndirectArgs));

void cmdDispatch(CommandList* commands, u32 x, u32 y = 1, u32 z = 1);
void cmdDispatchIndirect(CommandList* commands, Buffer* args, u64 offset);

// --- Copies ----------------------------------------------------------------------------------

struct TextureRegion {
    u32 mip = 0;
    u32 baseLayer = 0;
    u32 layerCount = 1;
    u32 x = 0, y = 0, z = 0;
    u32 width = 0, height = 0, depth = 0; // 0: the whole mip
};

// Buffers are CopySource / CopyDest, textures likewise.
void cmdCopyBuffer(CommandList* commands, Buffer* source, u64 sourceOffset, Buffer* dest, u64 destOffset, u64 size);
// bytesPerRow 0 means tightly packed (WebGPU needs multiples of 256).
void cmdCopyBufferToTexture(CommandList* commands, Buffer* source, u64 offset, u32 bytesPerRow, Texture* dest,
                            const TextureRegion& region);
void cmdCopyTextureToBuffer(CommandList* commands, Texture* source, const TextureRegion& region, Buffer* dest, u64 offset,
                            u32 bytesPerRow);
void cmdCopyTexture(CommandList* commands, Texture* source, const TextureRegion& sourceRegion, Texture* dest,
                    const TextureRegion& destRegion);
// Fills `size` bytes with a repeated 32-bit value (the WebGPU backend supports only zero).
void cmdFillBuffer(CommandList* commands, Buffer* buffer, u64 offset, u64 size, u32 value);
// Builds mips 1.. from mip 0 with linear filtering. Every mip is `before` on entry (mip 0 with
// valid contents) and ShaderRead on exit.
void cmdGenerateMips(CommandList* commands, Texture* texture, ResourceState before);

// --- Queries ---------------------------------------------------------------------------------

enum class QueryType : u8 { Timestamp, Occlusion, PipelineStatistics };

// Pipeline statistics results, in this order (u64 each).
enum class PipelineStatistic : u8 {
    InputAssemblyVertices,
    VertexShaderInvocations,
    ClippingPrimitives,
    FragmentShaderInvocations,
    ComputeShaderInvocations,
    Count,
};

QueryPool* createQueryPool(Device* device, QueryType type, u32 count, const char* debugName = nullptr);
void destroyQueryPool(Device* device, QueryPool* pool);
// Resets queries before reuse (outside render passes).
void cmdResetQueries(CommandList* commands, QueryPool* pool, u32 first, u32 count);
void cmdWriteTimestamp(CommandList* commands, QueryPool* pool, u32 index);
void cmdBeginQuery(CommandList* commands, QueryPool* pool, u32 index);
void cmdEndQuery(CommandList* commands, QueryPool* pool, u32 index);
// Copies results to the CPU side; call after the submit that wrote them. queryResults then
// returns them once the GPU has finished.
void cmdResolveQueries(CommandList* commands, QueryPool* pool, u32 first, u32 count);
// Results of resolved queries: timestamps in nanoseconds; occlusion: 0 when no samples passed,
// more than 0 otherwise (a sample count on some backends, just 1 on others); statistics
// (PipelineStatistic::Count values per query). False if not available yet.
bool queryResults(Device* device, QueryPool* pool, u32 first, u32 count, u64* out);

// --- Debug markers ---------------------------------------------------------------------------

// Named regions in GPU captures and profilers; also the breadcrumbs of DeviceFaultInfo.
void cmdBeginMarker(CommandList* commands, const char* name, LinearColor color = {1, 1, 1, 1});
void cmdEndMarker(CommandList* commands);
void cmdInsertMarker(CommandList* commands, const char* name, LinearColor color = {1, 1, 1, 1});

struct ScopedMarker {
    ScopedMarker(CommandList* list, const char* name, LinearColor color = {1, 1, 1, 1}) : commands(list) {
        cmdBeginMarker(list, name, color);
    }
    ~ScopedMarker() { cmdEndMarker(commands); }
    ScopedMarker(const ScopedMarker&) = delete;
    ScopedMarker& operator=(const ScopedMarker&) = delete;
    CommandList* commands;
};

} // namespace nt::rhi
