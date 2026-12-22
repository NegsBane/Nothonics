#include "VulkanInternal.h"

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Hash.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::rhi {

using namespace vk;

namespace {

constexpr u64 kTransientChunkSize = 16ull << 20;
constexpr u64 kStagingChunkSize = 32ull << 20;
constexpr u32 kMarkerHistory = 64;

Atomic<u32> g_nextThreadSlot{0};
thread_local u32 t_threadSlot = kMaxU32;

u32 threadSlot() {
    if (t_threadSlot == kMaxU32) {
        t_threadSlot = g_nextThreadSlot.fetchAdd(1);
        NT_ASSERT(t_threadSlot < kMaxRecordingThreads, "Too many threads record GPU commands");
    }
    return t_threadSlot;
}

CommandList* takeList(Device* device, CommandPool& pool, QueueType queue, const char* name) {
    if (!pool.pool) {
        VkCommandPoolCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        info.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
        info.queueFamilyIndex = device->queue(queue).family;
        if (!vkCheck(device, vkCreateCommandPool(device->device, &info, nullptr, &pool.pool), "vkCreateCommandPool")) return nullptr;
    }
    if (pool.used == pool.lists.size()) {
        CommandList* list = newObject<CommandList>(heapAllocator());
        list->device = device;
        list->queue = queue;
        VkCommandBufferAllocateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        info.commandPool = pool.pool;
        info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        info.commandBufferCount = 1;
        if (!vkCheck(device, vkAllocateCommandBuffers(device->device, &info, &list->commandBuffer), "vkAllocateCommandBuffers")) {
            deleteObject(heapAllocator(), list);
            return nullptr;
        }
        pool.lists.push(list);
    }
    CommandList* list = pool.lists[pool.used++];
    list->pipeline = nullptr;
    list->rendering = false;
    list->renderingTimestamps = nullptr;
    list->markers.clear();
    VkCommandBufferBeginInfo begin{};
    begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(list->commandBuffer, &begin);
    list->open = true;
    setDebugName(device, VK_OBJECT_TYPE_COMMAND_BUFFER, reinterpret_cast<u64>(list->commandBuffer), name);
    return list;
}

void resetPool(Device* device, CommandPool& pool) {
    if (pool.pool && pool.used) vkResetCommandPool(device->device, pool.pool, 0);
    pool.used = 0;
}

void destroyPool(Device* device, CommandPool& pool) {
    for (CommandList* list : pool.lists) deleteObject(heapAllocator(), list);
    pool.lists.clear();
    if (pool.pool) vkDestroyCommandPool(device->device, pool.pool, nullptr);
    pool.pool = VK_NULL_HANDLE;
    pool.used = 0;
}

// Linear allocation from a list of host-visible chunks; a new chunk when the last is full.
bool allocateFromChunks(Device* device, Array<TransientChunk>& chunks, u64 chunkSize, u64 size, u64 alignment, BufferUsage usage,
                        MemoryUsage memory, const char* name, Buffer*& buffer, u64& offset) {
    for (TransientChunk& chunk : chunks) {
        const u64 aligned = (chunk.used + alignment - 1) / alignment * alignment;
        if (aligned + size <= chunk.buffer->size) {
            chunk.used = aligned + size;
            buffer = chunk.buffer;
            offset = aligned;
            return true;
        }
    }
    BufferDesc desc;
    desc.size = max(chunkSize, size);
    desc.usage = usage;
    desc.memory = MemoryType::Upload;
    desc.debugName = name;
    Buffer* created = createBufferInternal(device, desc, memory);
    if (!created) return false;
    chunks.push({created, size});
    buffer = created;
    offset = 0;
    return true;
}

const char* internMarker(Device* device, const char* name) {
    const u64 key = fnv1a64(name, stringLength(name));
    MutexGuard guard(device->markerMutex);
    if (String** existing = device->markerNames.find(key)) return (*existing)->cStr();
    String* stored = newObject<String>(heapAllocator(), StringView(name));
    device->markerNames.set(key, stored);
    return stored->cStr();
}

void endList(CommandList* list) {
    if (!list->open) return;
    NT_ASSERT(!list->rendering, "Command list submitted inside a render pass");
    NT_ASSERT(list->markers.empty(), "Command list submitted with open markers");
    vkEndCommandBuffer(list->commandBuffer);
    list->open = false;
}

u64 rawSubmit(Device* device, QueueType queueType, Span<CommandList* const> lists, Span<const QueueWait> waits, VkSemaphore waitBinary,
              VkSemaphore signalBinary) {
    Queue& queue = device->queue(queueType);
    VkCommandBufferSubmitInfo commandInfos[16];
    NT_ASSERT(lists.size() <= 16, "Submit at most 16 command lists at once");
    for (u32 i = 0; i < lists.size(); ++i) {
        endList(lists[i]);
        device->openLists[static_cast<u32>(lists[i]->queue)].fetchSub(1);
        commandInfos[i] = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO, nullptr, lists[i]->commandBuffer, 0};
    }
    VkSemaphoreSubmitInfo waitInfos[kQueueCount + 8];
    u32 waitCount = 0;
    if (waitBinary) {
        waitInfos[waitCount++] = {VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, nullptr, waitBinary, 0,
                                  VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, 0};
    }
    for (const QueueWait& wait : waits) {
        if (wait.value == 0) continue;
        NT_ASSERT(waitCount < NT_ARRAY_COUNT(waitInfos), "Too many waits");
        waitInfos[waitCount++] = {VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, nullptr, device->queue(wait.queue).timeline, wait.value,
                                  VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, 0};
    }

    MutexGuard guard(*queue.mutex);
    // Aliased queues share one timeline: keep their submitted values equal.
    const u64 value = queue.submitted + 1;
    VkSemaphoreSubmitInfo signalInfos[2];
    u32 signalCount = 0;
    signalInfos[signalCount++] = {VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, nullptr, queue.timeline, value,
                                  VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, 0};
    if (signalBinary) {
        signalInfos[signalCount++] = {VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, nullptr, signalBinary, 0,
                                      VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, 0};
    }
    VkSubmitInfo2 submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
    submit.waitSemaphoreInfoCount = waitCount;
    submit.pWaitSemaphoreInfos = waitInfos;
    submit.commandBufferInfoCount = lists.size();
    submit.pCommandBufferInfos = commandInfos;
    submit.signalSemaphoreInfoCount = signalCount;
    submit.pSignalSemaphoreInfos = signalInfos;
    if (!vkCheck(device, vkQueueSubmit2(queue.queue, 1, &submit, VK_NULL_HANDLE), "vkQueueSubmit2")) {
        return queue.submitted;
    }
    for (Queue& q : device->queues) {
        if (q.timeline == queue.timeline) q.submitted = value;
    }
    // Resources of the current frame slot stay alive until this work completes.
    FrameData& frame = device->frames[device->frameIndex];
    for (u32 q = 0; q < kQueueCount; ++q) {
        if (device->queues[q].timeline == queue.timeline) frame.retireValues[q] = value;
    }
    return value;
}

} // namespace

// --- Command lists -----------------------------------------------------------------------------

CommandList* acquireCommandList(Device* device, QueueType queue, const char* name) {
    FrameData& frame = device->frames[device->frameIndex];
    const u32 slot = threadSlot();
    if (!frame.threads[slot]) frame.threads[slot] = newObject<ThreadPools>(heapAllocator());
    CommandList* list = takeList(device, frame.threads[slot]->pools[static_cast<u32>(queue)], queue, name);
    if (list) device->openLists[static_cast<u32>(queue)].fetchAdd(1);
    return list;
}

CommandList* beginCommandList(Device* device, QueueType queue, const char* debugName) {
    if (device->lost) return nullptr;
    return acquireCommandList(device, queue, debugName);
}

void resetFrameResources(Device* device, FrameData& frame) {
    for (ThreadPools* pools : frame.threads) {
        if (!pools) continue;
        for (CommandPool& pool : pools->pools) resetPool(device, pool);
    }
    resetPool(device, frame.uploadPool);
    resetPool(device, frame.updatePool);
    resetPool(device, frame.backgroundPool);
    for (TransientChunk& chunk : frame.transient) chunk.used = 0;
    for (TransientChunk& chunk : frame.staging) chunk.used = 0;
    for (Buffer* buffer : frame.oversized) destroyObjectNow(device, DeletionKind::Buffer, buffer);
    frame.oversized.clear();
}

void destroyFrameResources(Device* device, FrameData& frame) {
    for (ThreadPools*& pools : frame.threads) {
        if (!pools) continue;
        for (CommandPool& pool : pools->pools) destroyPool(device, pool);
        deleteObject(heapAllocator(), pools);
        pools = nullptr;
    }
    destroyPool(device, frame.uploadPool);
    destroyPool(device, frame.updatePool);
    destroyPool(device, frame.backgroundPool);
    for (TransientChunk& chunk : frame.transient) destroyObjectNow(device, DeletionKind::Buffer, chunk.buffer);
    for (TransientChunk& chunk : frame.staging) destroyObjectNow(device, DeletionKind::Buffer, chunk.buffer);
    for (Buffer* buffer : frame.oversized) destroyObjectNow(device, DeletionKind::Buffer, buffer);
    frame.transient.clear();
    frame.staging.clear();
    frame.oversized.clear();
    for (const auto& entry : device->markerNames) deleteObject(heapAllocator(), entry.value);
    device->markerNames.clear();
}

static void memoryBarrier(VkCommandBuffer commandBuffer, VkPipelineStageFlags2 srcStage, VkAccessFlags2 srcAccess, VkPipelineStageFlags2 dstStage,
                          VkAccessFlags2 dstAccess) {
    VkMemoryBarrier2 barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
    barrier.srcStageMask = srcStage;
    barrier.srcAccessMask = srcAccess;
    barrier.dstStageMask = dstStage;
    barrier.dstAccessMask = dstAccess;
    VkDependencyInfo dependency{};
    dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    dependency.memoryBarrierCount = 1;
    dependency.pMemoryBarriers = &barrier;
    vkCmdPipelineBarrier2(commandBuffer, &dependency);
}

void flushUploads(Device* device) {
    MutexGuard guard(device->uploadMutex);
    auto flush = [&](UploadBatch& batch, QueueType queue) {
        CommandList* list = batch.list;
        if (!list) return;
        batch.list = nullptr;
        batch.written.clear();
        if (&batch == &device->updates) {
            memoryBarrier(list->commandBuffer, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                          VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT);
        }
        batch.submitted = rawSubmit(device, queue, Span<CommandList* const>(&list, 1), {}, VK_NULL_HANDLE, VK_NULL_HANDLE);
    };
    BackgroundUploads& background = device->background;
    if (background.batch.list) {
        flush(background.batch, device->uploadQueue);
        background.submitted.push({background.next++, background.batch.submitted});
    }
    flush(device->uploads, device->uploadQueue);
    flush(device->updates, QueueType::Graphics);
}

void submitLists(Device* device, QueueType queue, Span<CommandList* const> lists, Span<const QueueWait> waits, VkSemaphore waitBinary,
                 VkSemaphore signalBinary, u64& signaled) {
    if (device->lost) {
        for (CommandList* list : lists) endList(list);
        signaled = device->queue(queue).submitted;
        return;
    }
    flushUploads(device);
    device->submissions.fetchAdd(1);
    QueueWait allWaits[kQueueCount + 8];
    u32 waitCount = 0;
    if (device->uploads.submitted) allWaits[waitCount++] = {device->uploadQueue, device->uploads.submitted};
    if (device->background.visible) allWaits[waitCount++] = {device->uploadQueue, device->background.visible};
    if (device->updates.submitted) allWaits[waitCount++] = {QueueType::Graphics, device->updates.submitted};
    for (const QueueWait& wait : waits) {
        NT_ASSERT(waitCount < NT_ARRAY_COUNT(allWaits), "Too many waits");
        allWaits[waitCount++] = wait;
    }
    signaled = rawSubmit(device, queue, lists, Span<const QueueWait>(allWaits, waitCount), waitBinary, signalBinary);
}

u64 submit(Device* device, QueueType queue, Span<CommandList* const> lists, Span<const QueueWait> waits) {
    u64 signaled = 0;
    submitLists(device, queue, lists, waits, VK_NULL_HANDLE, VK_NULL_HANDLE, signaled);
    return signaled;
}

// --- Uploads and transient memory ----------------------------------------------------------------

static UploadBatch* backgroundBatch(Device* device) {
    UploadBatch& batch = device->background.batch;
    if (batch.list) return &batch;
    batch.list = takeList(device, device->frames[device->frameIndex].backgroundPool, device->uploadQueue, "Background uploads");
    if (!batch.list) return nullptr;
    device->openLists[static_cast<u32>(device->uploadQueue)].fetchAdd(1);
    return &batch;
}

// The batch for a resource created at `createdAt` (Device::submissions), with its list open.
static UploadBatch* uploadBatch(Device* device, u64 createdAt) {
    const bool inUse = createdAt != device->submissions.load();
    UploadBatch& batch = inUse ? device->updates : device->uploads;
    if (batch.list) return &batch;
    FrameData& frame = device->frames[device->frameIndex];
    const QueueType queue = inUse ? QueueType::Graphics : device->uploadQueue;
    batch.list = takeList(device, inUse ? frame.updatePool : frame.uploadPool, queue, inUse ? "Updates" : "Uploads");
    if (!batch.list) return nullptr;
    device->openLists[static_cast<u32>(queue)].fetchAdd(1);
    if (inUse) {
        memoryBarrier(batch.list->commandBuffer, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                      VK_ACCESS_2_TRANSFER_WRITE_BIT);
    }
    return &batch;
}

static bool stagingAllocation(Device* device, u64 size, Buffer*& buffer, u64& offset) {
    FrameData& frame = device->frames[device->frameIndex];
    if (size > kStagingChunkSize) {
        BufferDesc desc;
        desc.size = size;
        desc.usage = BufferUsage::CopySource;
        desc.memory = MemoryType::Upload;
        desc.debugName = "Staging (large)";
        buffer = createBufferInternal(device, desc, MemoryUsage::Staging);
        if (!buffer) return false;
        frame.oversized.push(buffer);
        offset = 0;
        return true;
    }
    return allocateFromChunks(device, frame.staging, kStagingChunkSize, size, 16, BufferUsage::CopySource, MemoryUsage::Staging, "Staging ring",
                              buffer, offset);
}

// The ticket of the batch it went into, or 0.
static u64 recordBufferUpload(Device* device, Buffer* buffer, u64 offset, const void* data, u64 size, bool background) {
    if (device->lost || size == 0) return 0;
    MutexGuard guard(device->uploadMutex);
    Buffer* staging = nullptr;
    u64 stagingOffset = 0;
    if (!stagingAllocation(device, size, staging, stagingOffset)) return 0;
    __builtin_memcpy(static_cast<u8*>(staging->memory.mapped) + stagingOffset, data, size);
    UploadBatch* batch = background ? backgroundBatch(device) : uploadBatch(device, buffer->createdAt);
    if (!batch) return 0;
    VkCommandBuffer commandBuffer = batch->list->commandBuffer;
    // Copies are unordered: writing a range again needs a barrier.
    const u64 key = reinterpret_cast<u64>(buffer);
    if (UploadBatch::Range* range = batch->written.find(key)) {
        if (offset < range->end && offset + size > range->begin) {
            memoryBarrier(commandBuffer, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                          VK_ACCESS_2_TRANSFER_WRITE_BIT);
            batch->written.clear();
            batch->written.set(key, {offset, offset + size});
        } else {
            range->begin = min(range->begin, offset);
            range->end = max(range->end, offset + size);
        }
    } else {
        batch->written.set(key, {offset, offset + size});
    }
    const VkBufferCopy region{stagingOffset, offset, size};
    vkCmdCopyBuffer(commandBuffer, staging->buffer, buffer->buffer, 1, &region);
    return device->background.next;
}

static u64 recordTextureUpload(Device* device, Texture* texture, u32 mip, u32 baseLayer, u32 layerCount, const void* data, u32 bytesPerRow,
                               bool background) {
    if (device->lost) return 0;
    const TextureDesc& t = texture->desc;
    const FormatInfo& info = formatInfo(t.format);
    const u32 width = mipExtent(t.width, mip);
    const u32 height = mipExtent(t.height, mip);
    const bool volume = t.type == TextureType::Texture3D;
    const u32 rowBytes = formatRowBytes(t.format, width);
    const u32 pitch = bytesPerRow ? bytesPerRow : rowBytes;
    const u32 rows = (height + info.blockHeight - 1) / info.blockHeight;
    const u64 size = static_cast<u64>(rowBytes) * rows * layerCount;

    MutexGuard guard(device->uploadMutex);
    Buffer* staging = nullptr;
    u64 stagingOffset = 0;
    if (!stagingAllocation(device, size, staging, stagingOffset)) return 0;
    u8* destination = static_cast<u8*>(staging->memory.mapped) + stagingOffset;
    const u8* source = static_cast<const u8*>(data);
    for (u32 slice = 0; slice < layerCount; ++slice) {
        for (u32 row = 0; row < rows; ++row) {
            __builtin_memcpy(destination + (static_cast<u64>(slice) * rows + row) * rowBytes, source + (static_cast<u64>(slice) * rows + row) * pitch,
                             rowBytes);
        }
    }

    UploadBatch* batch = background ? backgroundBatch(device) : uploadBatch(device, texture->createdAt);
    if (!batch) return 0;
    CommandList* list = batch->list;
    const u32 barrierLayer = volume ? 0 : baseLayer;
    const u32 barrierLayers = volume ? VK_REMAINING_ARRAY_LAYERS : layerCount;
    imageBarrier(list->commandBuffer, texture->image, texture->aspect, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                 VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, mip, 1, barrierLayer,
                 barrierLayers);
    VkBufferImageCopy region{};
    region.bufferOffset = stagingOffset;
    region.imageSubresource = {texture->aspect & ~VK_IMAGE_ASPECT_STENCIL_BIT, mip, barrierLayer, volume ? 1u : layerCount};
    region.imageOffset = {0, 0, volume ? static_cast<i32>(baseLayer) : 0};
    region.imageExtent = {width, height, volume ? layerCount : 1};
    vkCmdCopyBufferToImage(list->commandBuffer, staging->buffer, texture->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    imageBarrier(list->commandBuffer, texture->image, texture->aspect, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL,
                 VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT, mip, 1, barrierLayer,
                 barrierLayers);
    return device->background.next;
}

void uploadBuffer(Device* device, Buffer* buffer, u64 offset, const void* data, u64 size) {
    (void)recordBufferUpload(device, buffer, offset, data, size, false);
}

u64 uploadBufferInBackground(Device* device, Buffer* buffer, u64 offset, const void* data, u64 size) {
    return recordBufferUpload(device, buffer, offset, data, size, true);
}

void uploadTexture(Device* device, Texture* texture, u32 mip, u32 baseLayer, u32 layerCount, const void* data, u32 bytesPerRow) {
    (void)recordTextureUpload(device, texture, mip, baseLayer, layerCount, data, bytesPerRow, false);
}

u64 uploadTextureInBackground(Device* device, Texture* texture, u32 mip, u32 baseLayer, u32 layerCount, const void* data, u32 bytesPerRow) {
    return recordTextureUpload(device, texture, mip, baseLayer, layerCount, data, bytesPerRow, true);
}

bool isUploadComplete(Device* device, u64 ticket) {
    MutexGuard guard(device->uploadMutex);
    BackgroundUploads& background = device->background;
    if (ticket <= background.done || device->lost) return true;
    const u64 completed = completedValue(device, device->uploadQueue);
    while (!background.submitted.empty() && background.submitted[0].value <= completed) {
        background.done = background.submitted[0].ticket;
        background.visible = background.submitted[0].value;
        background.submitted.removeAt(0);
    }
    return ticket <= background.done;
}

TransientAllocation allocateTransient(Device* device, u64 size, u64 alignment) {
    TransientAllocation allocation;
    if (device->lost) return allocation;
    MutexGuard guard(device->transientMutex);
    FrameData& frame = device->frames[device->frameIndex];
    const BufferUsage usage = BufferUsage::Vertex | BufferUsage::Index | BufferUsage::Uniform | BufferUsage::Storage | BufferUsage::Indirect |
                              BufferUsage::CopySource;
    if (allocateFromChunks(device, frame.transient, kTransientChunkSize, size, alignment, usage, MemoryUsage::Upload, "Transient ring",
                           allocation.buffer, allocation.offset)) {
        allocation.cpu = static_cast<u8*>(allocation.buffer->memory.mapped) + allocation.offset;
    }
    return allocation;
}

// --- Barriers ----------------------------------------------------------------------------------

void cmdBarrier(CommandList* commands, Span<const TextureBarrier> textures, Span<const BufferBarrier> buffers) {
    Device* device = commands->device;
    VkImageMemoryBarrier2 imageBarriers[32];
    VkBufferMemoryBarrier2 bufferBarriers[32];
    NT_ASSERT(textures.size() <= 32 && buffers.size() <= 32, "Too many barriers in one call");
    for (u32 i = 0; i < textures.size(); ++i) {
        const TextureBarrier& b = textures[i];
        const StateInfo before = stateInfo(device, b.before, commands->queue, b.texture->localRead);
        const StateInfo after = stateInfo(device, b.after, commands->queue, b.texture->localRead);
        VkImageMemoryBarrier2& barrier = imageBarriers[i];
        barrier = {};
        barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        barrier.srcStageMask = before.stages;
        barrier.srcAccessMask = before.access;
        barrier.dstStageMask = after.stages;
        barrier.dstAccessMask = after.access;
        barrier.oldLayout = before.layout;
        barrier.newLayout = after.layout;
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = b.texture->image;
        barrier.subresourceRange = {b.texture->aspect, b.baseMip, b.mipCount == kAllMips ? VK_REMAINING_MIP_LEVELS : b.mipCount, b.baseLayer,
                                    b.layerCount == kAllLayers ? VK_REMAINING_ARRAY_LAYERS : b.layerCount};
    }
    for (u32 i = 0; i < buffers.size(); ++i) {
        const BufferBarrier& b = buffers[i];
        const StateInfo before = stateInfo(device, b.before, commands->queue, false);
        const StateInfo after = stateInfo(device, b.after, commands->queue, false);
        VkBufferMemoryBarrier2& barrier = bufferBarriers[i];
        barrier = {};
        barrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2;
        barrier.srcStageMask = before.stages ? before.stages : VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        barrier.srcAccessMask = before.access;
        barrier.dstStageMask = after.stages ? after.stages : VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        barrier.dstAccessMask = after.access;
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.buffer = b.buffer->buffer;
        barrier.offset = 0;
        barrier.size = VK_WHOLE_SIZE;
    }
    VkDependencyInfo dependency{};
    dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    dependency.imageMemoryBarrierCount = textures.size();
    dependency.pImageMemoryBarriers = imageBarriers;
    dependency.bufferMemoryBarrierCount = buffers.size();
    dependency.pBufferMemoryBarriers = bufferBarriers;
    vkCmdPipelineBarrier2(commands->commandBuffer, &dependency);
}

// --- Rendering ---------------------------------------------------------------------------------

void cmdBeginRendering(CommandList* commands, const RenderingDesc& desc) {
    NT_ASSERT(!commands->rendering, "cmdBeginRendering inside a render pass");
    NT_ASSERT(desc.colors.size() <= kMaxColorAttachments, "Too many color attachments");
    VkRenderingAttachmentInfo colors[kMaxColorAttachments]{};
    u32 width = desc.width;
    u32 height = desc.height;
    auto takeSize = [&](const TextureView* view) {
        if (width == 0 && view) {
            width = mipExtent(view->texture->desc.width, view->desc.baseMip);
            height = mipExtent(view->texture->desc.height, view->desc.baseMip);
        }
    };
    for (u32 i = 0; i < desc.colors.size(); ++i) {
        const ColorAttachment& c = desc.colors[i];
        takeSize(c.view);
        VkRenderingAttachmentInfo& a = colors[i];
        a.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        a.imageView = c.view ? c.view->view : VK_NULL_HANDLE;
        a.imageLayout = c.view && c.view->texture->localRead ? VK_IMAGE_LAYOUT_RENDERING_LOCAL_READ_KHR : VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL;
        a.loadOp = c.load == LoadOp::Load ? VK_ATTACHMENT_LOAD_OP_LOAD : c.load == LoadOp::Clear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        a.storeOp = c.store == StoreOp::Store ? VK_ATTACHMENT_STORE_OP_STORE : VK_ATTACHMENT_STORE_OP_DONT_CARE;
        a.clearValue.color = {{c.clear.r, c.clear.g, c.clear.b, c.clear.a}};
        if (c.resolve) {
            a.resolveMode = c.view && isIntegerFormat(c.view->desc.format) ? VK_RESOLVE_MODE_SAMPLE_ZERO_BIT : VK_RESOLVE_MODE_AVERAGE_BIT;
            a.resolveImageView = c.resolve->view;
            a.resolveImageLayout = VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL;
        }
    }
    VkRenderingAttachmentInfo depth{};
    const DepthAttachment& d = desc.depth;
    if (d.view) {
        takeSize(d.view);
        depth.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
        depth.imageView = d.view->view;
        depth.imageLayout = d.readOnly ? VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL;
        depth.loadOp = d.load == LoadOp::Load ? VK_ATTACHMENT_LOAD_OP_LOAD : d.load == LoadOp::Clear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        depth.storeOp = d.store == StoreOp::Store && !d.readOnly ? VK_ATTACHMENT_STORE_OP_STORE : VK_ATTACHMENT_STORE_OP_NONE;
        if (d.store == StoreOp::DontCare) depth.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        depth.clearValue.depthStencil = {d.clearDepth, d.clearStencil};
    }
    const bool stencil = d.view && hasStencil(d.view->desc.format);

    if (desc.timestamps) {
        vkCmdWriteTimestamp2(commands->commandBuffer, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, desc.timestamps->pool, desc.timestampBegin);
        commands->renderingTimestamps = desc.timestamps;
        commands->renderingTimestampEnd = desc.timestampEnd;
    }
    if (desc.debugName) cmdBeginMarker(commands, desc.debugName, {0.4f, 0.7f, 1.0f, 1.0f});

    VkRenderingInfo info{};
    info.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    info.renderArea = {{0, 0}, {width, height}};
    info.layerCount = desc.layers;
    info.colorAttachmentCount = desc.colors.size();
    info.pColorAttachments = colors;
    info.pDepthAttachment = d.view ? &depth : nullptr;
    info.pStencilAttachment = stencil ? &depth : nullptr;
    vkCmdBeginRendering(commands->commandBuffer, &info);
    commands->rendering = true;
    if (desc.debugName) commands->markers.push(nullptr); // closes with cmdEndRendering
    cmdSetViewport(commands, 0, 0, static_cast<f32>(width), static_cast<f32>(height));
    cmdSetScissor(commands, 0, 0, width, height);
}

void cmdEndRendering(CommandList* commands) {
    NT_ASSERT(commands->rendering, "cmdEndRendering without cmdBeginRendering");
    vkCmdEndRendering(commands->commandBuffer);
    commands->rendering = false;
    if (!commands->markers.empty() && commands->markers.back() == nullptr) {
        commands->markers.pop();
        cmdEndMarker(commands);
    }
    if (commands->renderingTimestamps) {
        vkCmdWriteTimestamp2(commands->commandBuffer, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, commands->renderingTimestamps->pool,
                             commands->renderingTimestampEnd);
        commands->renderingTimestamps = nullptr;
    }
}

void cmdLocalReadBarrier(CommandList* commands) {
    VkMemoryBarrier2 barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
    barrier.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    barrier.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
    barrier.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    barrier.dstAccessMask = VK_ACCESS_2_INPUT_ATTACHMENT_READ_BIT;
    VkDependencyInfo dependency{};
    dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    dependency.dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;
    dependency.memoryBarrierCount = 1;
    dependency.pMemoryBarriers = &barrier;
    vkCmdPipelineBarrier2(commands->commandBuffer, &dependency);
}

void cmdBeginSwapchainPass(CommandList* commands, LinearColor clearColor) {
    TextureView* view = swapchainView(commands->device);
    NT_ASSERT(view, "cmdBeginSwapchainPass needs a swapchain image (not a headless device)");
    ColorAttachment color;
    color.view = view;
    color.load = LoadOp::Clear;
    color.clear = clearColor;
    RenderingDesc desc;
    desc.colors = Span<const ColorAttachment>(&color, 1);
    cmdBeginRendering(commands, desc);
}

void cmdEndPass(CommandList* commands) { cmdEndRendering(commands); }

// Viewports are flipped (negative height) so clip space is y-up on every backend, like WebGPU.
void cmdSetViewport(CommandList* commands, f32 x, f32 y, f32 width, f32 height, f32 minDepth, f32 maxDepth) {
    const VkViewport viewport{x, y + height, width, -height, minDepth, maxDepth};
    vkCmdSetViewport(commands->commandBuffer, 0, 1, &viewport);
}

void cmdSetScissor(CommandList* commands, i32 x, i32 y, u32 width, u32 height) {
    const VkRect2D scissor{{x, y}, {width, height}};
    vkCmdSetScissor(commands->commandBuffer, 0, 1, &scissor);
}

// --- State and draws -----------------------------------------------------------------------------

void cmdBindPipeline(CommandList* commands, Pipeline* pipeline) {
    commands->pipeline = pipeline;
    vkCmdBindPipeline(commands->commandBuffer, pipeline->bindPoint, pipeline->pipeline);
}

void cmdBindGroup(CommandList* commands, u32 index, BindGroup* group, Span<const u32> dynamicOffsets) {
    NT_ASSERT(commands->pipeline, "Bind a pipeline before its bind groups");
    vkCmdBindDescriptorSets(commands->commandBuffer, commands->pipeline->bindPoint, commands->pipeline->layout->layout, index, 1, &group->set,
                            dynamicOffsets.size(), dynamicOffsets.data());
}

void cmdPushConstants(CommandList* commands, const void* data, u32 size, u32 offset) {
    NT_ASSERT(commands->pipeline, "Bind a pipeline before pushing constants");
    NT_ASSERT(offset + size <= commands->pipeline->layout->pushConstantSize, "Push constants exceed the pipeline layout");
    vkCmdPushConstants(commands->commandBuffer, commands->pipeline->layout->layout, VK_SHADER_STAGE_ALL, offset, size, data);
}

void cmdBindVertexBuffer(CommandList* commands, u32 slot, Buffer* buffer, u64 offset) {
    vkCmdBindVertexBuffers(commands->commandBuffer, slot, 1, &buffer->buffer, &offset);
}

void cmdBindIndexBuffer(CommandList* commands, Buffer* buffer, u64 offset, IndexType type) {
    vkCmdBindIndexBuffer(commands->commandBuffer, buffer->buffer, offset, type == IndexType::UInt16 ? VK_INDEX_TYPE_UINT16 : VK_INDEX_TYPE_UINT32);
}

void cmdDraw(CommandList* commands, u32 vertexCount, u32 instanceCount, u32 firstVertex, u32 firstInstance) {
    vkCmdDraw(commands->commandBuffer, vertexCount, instanceCount, firstVertex, firstInstance);
}

void cmdDrawIndexed(CommandList* commands, u32 indexCount, u32 instanceCount, u32 firstIndex, i32 vertexOffset, u32 firstInstance) {
    vkCmdDrawIndexed(commands->commandBuffer, indexCount, instanceCount, firstIndex, vertexOffset, firstInstance);
}

void cmdDrawIndirect(CommandList* commands, Buffer* args, u64 offset, u32 drawCount, u32 stride) {
    vkCmdDrawIndirect(commands->commandBuffer, args->buffer, offset, drawCount, stride);
}

void cmdDrawIndexedIndirect(CommandList* commands, Buffer* args, u64 offset, u32 drawCount, u32 stride) {
    vkCmdDrawIndexedIndirect(commands->commandBuffer, args->buffer, offset, drawCount, stride);
}

void cmdDrawIndexedIndirectCount(CommandList* commands, Buffer* args, u64 offset, Buffer* count, u64 countOffset, u32 maxDraws, u32 stride) {
    vkCmdDrawIndexedIndirectCount(commands->commandBuffer, args->buffer, offset, count->buffer, countOffset, maxDraws, stride);
}

void cmdDrawMeshTasks(CommandList* commands, u32 x, u32 y, u32 z) {
    NT_ASSERT(vkCmdDrawMeshTasksEXT, "Mesh shaders are not supported (Features::meshShaders)");
    vkCmdDrawMeshTasksEXT(commands->commandBuffer, x, y, z);
}

void cmdDrawMeshTasksIndirect(CommandList* commands, Buffer* args, u64 offset, u32 drawCount, u32 stride) {
    NT_ASSERT(vkCmdDrawMeshTasksIndirectEXT, "Mesh shaders are not supported (Features::meshShaders)");
    vkCmdDrawMeshTasksIndirectEXT(commands->commandBuffer, args->buffer, offset, drawCount, stride);
}

void cmdDispatch(CommandList* commands, u32 x, u32 y, u32 z) { vkCmdDispatch(commands->commandBuffer, x, y, z); }

void cmdDispatchIndirect(CommandList* commands, Buffer* args, u64 offset) { vkCmdDispatchIndirect(commands->commandBuffer, args->buffer, offset); }

// --- Copies ------------------------------------------------------------------------------------

namespace {

VkBufferImageCopy imageCopyRegion(const Texture* texture, const TextureRegion& region, u64 offset, u32 bytesPerRow) {
    const TextureDesc& t = texture->desc;
    const FormatInfo& info = formatInfo(t.format);
    VkBufferImageCopy copy{};
    copy.bufferOffset = offset;
    copy.bufferRowLength = bytesPerRow ? bytesPerRow / info.bytesPerBlock * info.blockWidth : 0;
    copy.imageSubresource = {texture->aspect & ~VK_IMAGE_ASPECT_STENCIL_BIT, region.mip, region.baseLayer, region.layerCount};
    copy.imageOffset = {static_cast<i32>(region.x), static_cast<i32>(region.y), static_cast<i32>(region.z)};
    copy.imageExtent = {region.width ? region.width : mipExtent(t.width, region.mip) - region.x,
                        region.height ? region.height : mipExtent(t.height, region.mip) - region.y,
                        region.depth ? region.depth : (t.type == TextureType::Texture3D ? mipExtent(t.depth, region.mip) - region.z : 1)};
    return copy;
}

} // namespace

void cmdCopyBuffer(CommandList* commands, Buffer* source, u64 sourceOffset, Buffer* dest, u64 destOffset, u64 size) {
    const VkBufferCopy region{sourceOffset, destOffset, size};
    vkCmdCopyBuffer(commands->commandBuffer, source->buffer, dest->buffer, 1, &region);
}

void cmdCopyBufferToTexture(CommandList* commands, Buffer* source, u64 offset, u32 bytesPerRow, Texture* dest, const TextureRegion& region) {
    const VkBufferImageCopy copy = imageCopyRegion(dest, region, offset, bytesPerRow);
    vkCmdCopyBufferToImage(commands->commandBuffer, source->buffer, dest->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
}

void cmdCopyTextureToBuffer(CommandList* commands, Texture* source, const TextureRegion& region, Buffer* dest, u64 offset, u32 bytesPerRow) {
    const VkBufferImageCopy copy = imageCopyRegion(source, region, offset, bytesPerRow);
    vkCmdCopyImageToBuffer(commands->commandBuffer, source->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dest->buffer, 1, &copy);
}

void cmdCopyTexture(CommandList* commands, Texture* source, const TextureRegion& sourceRegion, Texture* dest, const TextureRegion& destRegion) {
    const VkBufferImageCopy s = imageCopyRegion(source, sourceRegion, 0, 0);
    VkImageCopy copy{};
    copy.srcSubresource = s.imageSubresource;
    copy.srcOffset = s.imageOffset;
    copy.dstSubresource = {dest->aspect & ~VK_IMAGE_ASPECT_STENCIL_BIT, destRegion.mip, destRegion.baseLayer, destRegion.layerCount};
    copy.dstOffset = {static_cast<i32>(destRegion.x), static_cast<i32>(destRegion.y), static_cast<i32>(destRegion.z)};
    copy.extent = s.imageExtent;
    vkCmdCopyImage(commands->commandBuffer, source->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dest->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                   1, &copy);
}

void cmdFillBuffer(CommandList* commands, Buffer* buffer, u64 offset, u64 size, u32 value) {
    vkCmdFillBuffer(commands->commandBuffer, buffer->buffer, offset, size == ~0ull ? VK_WHOLE_SIZE : size, value);
}

void cmdGenerateMips(CommandList* commands, Texture* texture, ResourceState before) {
    const TextureDesc& t = texture->desc;
    NT_ASSERT(!isDepthFormat(t.format), "Mip generation needs a color format");
    VkCommandBuffer cb = commands->commandBuffer;
    const StateInfo from = stateInfo(commands->device, before, commands->queue, false);
    const u32 layers = t.type == TextureType::Texture3D ? 1 : t.layers;
    imageBarrier(cb, texture->image, texture->aspect, from.layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, from.stages, from.access,
                 VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_READ_BIT, 0, 1);
    if (t.mipLevels > 1) {
        imageBarrier(cb, texture->image, texture->aspect, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, from.stages, from.access,
                     VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, 1, t.mipLevels - 1);
    }
    for (u32 mip = 1; mip < t.mipLevels; ++mip) {
        VkImageBlit blit{};
        blit.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, mip - 1, 0, layers};
        blit.srcOffsets[1] = {static_cast<i32>(mipExtent(t.width, mip - 1)), static_cast<i32>(mipExtent(t.height, mip - 1)),
                              static_cast<i32>(t.type == TextureType::Texture3D ? mipExtent(t.depth, mip - 1) : 1)};
        blit.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, mip, 0, layers};
        blit.dstOffsets[1] = {static_cast<i32>(mipExtent(t.width, mip)), static_cast<i32>(mipExtent(t.height, mip)),
                              static_cast<i32>(t.type == TextureType::Texture3D ? mipExtent(t.depth, mip) : 1)};
        vkCmdBlitImage(cb, texture->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, texture->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit,
                       VK_FILTER_LINEAR);
        imageBarrier(cb, texture->image, texture->aspect, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                     VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_READ_BIT, mip, 1);
    }
    const StateInfo to = stateInfo(commands->device, ResourceState::ShaderRead, commands->queue, false);
    imageBarrier(cb, texture->image, texture->aspect, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, to.layout, VK_PIPELINE_STAGE_2_BLIT_BIT,
                 VK_ACCESS_2_TRANSFER_READ_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT, to.stages, to.access, 0, t.mipLevels);
}

// --- Queries -----------------------------------------------------------------------------------

QueryPool* createQueryPool(Device* device, QueryType type, u32 count, const char* debugName) {
    VkQueryPoolCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
    info.queryCount = count;
    QueryPool* pool = newObject<QueryPool>(heapAllocator());
    pool->type = type;
    pool->count = count;
    switch (type) {
    case QueryType::Timestamp: info.queryType = VK_QUERY_TYPE_TIMESTAMP; break;
    case QueryType::Occlusion: info.queryType = VK_QUERY_TYPE_OCCLUSION; break;
    case QueryType::PipelineStatistics:
        info.queryType = VK_QUERY_TYPE_PIPELINE_STATISTICS;
        info.pipelineStatistics = VK_QUERY_PIPELINE_STATISTIC_INPUT_ASSEMBLY_VERTICES_BIT | VK_QUERY_PIPELINE_STATISTIC_VERTEX_SHADER_INVOCATIONS_BIT |
                                  VK_QUERY_PIPELINE_STATISTIC_CLIPPING_PRIMITIVES_BIT |
                                  VK_QUERY_PIPELINE_STATISTIC_FRAGMENT_SHADER_INVOCATIONS_BIT |
                                  VK_QUERY_PIPELINE_STATISTIC_COMPUTE_SHADER_INVOCATIONS_BIT;
        pool->valuesPerQuery = static_cast<u32>(PipelineStatistic::Count);
        break;
    }
    if (!vkCheck(device, vkCreateQueryPool(device->device, &info, nullptr, &pool->pool), "vkCreateQueryPool")) {
        deleteObject(heapAllocator(), pool);
        return nullptr;
    }
    setDebugName(device, VK_OBJECT_TYPE_QUERY_POOL, reinterpret_cast<u64>(pool->pool), debugName);
    return pool;
}

void destroyQueryPool(Device* device, QueryPool* pool) {
    if (pool) enqueueDeletion(device, DeletionKind::QueryPool, pool);
}

void cmdResetQueries(CommandList* commands, QueryPool* pool, u32 first, u32 count) {
    vkCmdResetQueryPool(commands->commandBuffer, pool->pool, first, count);
}

void cmdWriteTimestamp(CommandList* commands, QueryPool* pool, u32 index) {
    vkCmdWriteTimestamp2(commands->commandBuffer, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, pool->pool, index);
}

void cmdBeginQuery(CommandList* commands, QueryPool* pool, u32 index) { vkCmdBeginQuery(commands->commandBuffer, pool->pool, index, 0); }
void cmdEndQuery(CommandList* commands, QueryPool* pool, u32 index) { vkCmdEndQuery(commands->commandBuffer, pool->pool, index); }

// Vulkan reads results straight from the pool.
void cmdResolveQueries(CommandList*, QueryPool*, u32, u32) {}

bool queryResults(Device* device, QueryPool* pool, u32 first, u32 count, u64* out) {
    if (device->lost) return false;
    const u32 stride = pool->valuesPerQuery + 1; // + availability
    Array<u64> data;
    data.resize(count * stride);
    const VkResult result = vkGetQueryPoolResults(device->device, pool->pool, first, count, data.size() * sizeof(u64), data.data(),
                                                  stride * sizeof(u64), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WITH_AVAILABILITY_BIT);
    if (result != VK_SUCCESS && result != VK_NOT_READY) {
        vkCheck(device, result, "vkGetQueryPoolResults");
        return false;
    }
    for (u32 q = 0; q < count; ++q) {
        if (data[q * stride + pool->valuesPerQuery] == 0) return false;
    }
    const f64 period = device->info.limits.timestampPeriodNs;
    for (u32 q = 0; q < count; ++q) {
        for (u32 v = 0; v < pool->valuesPerQuery; ++v) {
            const u64 value = data[q * stride + v];
            out[q * pool->valuesPerQuery + v] = pool->type == QueryType::Timestamp ? static_cast<u64>(static_cast<f64>(value) * period) : value;
        }
    }
    return true;
}

// --- Debug markers -------------------------------------------------------------------------------

void cmdBeginMarker(CommandList* commands, const char* name, LinearColor color) {
    Device* device = commands->device;
    if (vkCmdBeginDebugUtilsLabelEXT) {
        VkDebugUtilsLabelEXT label{};
        label.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT;
        label.pLabelName = name;
        label.color[0] = color.r;
        label.color[1] = color.g;
        label.color[2] = color.b;
        label.color[3] = color.a;
        vkCmdBeginDebugUtilsLabelEXT(commands->commandBuffer, &label);
    }
    const char* interned = internMarker(device, name);
    commands->markers.push(interned);
    if (device->checkpoints && vkCmdSetCheckpointNV) vkCmdSetCheckpointNV(commands->commandBuffer, interned);
    MutexGuard guard(device->markerMutex);
    if (device->inFlightMarkers.size() < kMarkerHistory) {
        device->inFlightMarkers.push(String(StringView(interned)));
    } else {
        device->inFlightMarkers[device->markerCursor] = StringView(interned);
        device->markerCursor = (device->markerCursor + 1) % kMarkerHistory;
    }
}

void cmdEndMarker(CommandList* commands) {
    NT_ASSERT(!commands->markers.empty(), "cmdEndMarker without cmdBeginMarker");
    const char* name = commands->markers.back();
    commands->markers.pop();
    if (vkCmdEndDebugUtilsLabelEXT) vkCmdEndDebugUtilsLabelEXT(commands->commandBuffer);
    if (commands->device->checkpoints && vkCmdSetCheckpointNV && name) vkCmdSetCheckpointNV(commands->commandBuffer, name);
}

void cmdInsertMarker(CommandList* commands, const char* name, LinearColor color) {
    if (vkCmdInsertDebugUtilsLabelEXT) {
        VkDebugUtilsLabelEXT label{};
        label.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT;
        label.pLabelName = name;
        label.color[0] = color.r;
        label.color[1] = color.g;
        label.color[2] = color.b;
        label.color[3] = color.a;
        vkCmdInsertDebugUtilsLabelEXT(commands->commandBuffer, &label);
    }
    if (commands->device->checkpoints && vkCmdSetCheckpointNV) vkCmdSetCheckpointNV(commands->commandBuffer, internMarker(commands->device, name));
}

} // namespace nt::rhi
