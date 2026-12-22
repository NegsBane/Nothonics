#include "VulkanInternal.h"

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::rhi {

using namespace vk;

// Memory comes in blocks (256 MiB for large device heaps), each sub-allocated with a TLSF
// allocator. Buffers and images live in separate blocks so bufferImageGranularity never
// matters. Large resources, and those the driver wants alone, get dedicated allocations.

bool GpuAllocator::initialize(Device* device) {
    m_device = device;
    return true;
}

void GpuAllocator::shutdown() {
    for (Block* block : m_blocks) {
        if (!block) continue;
        if (!block->ranges.empty()) {
            NT_LOG_WARNING(kLog, "GPU memory block freed with %u live allocations", block->ranges.allocationCount());
        }
        vkFreeMemory(m_device->device, block->memory, nullptr);
        deleteObject(heapAllocator(), block);
    }
    m_blocks.clear();
}

u32 GpuAllocator::findMemoryType(u32 typeBits, MemoryUsage usage) const {
    const VkPhysicalDeviceMemoryProperties& memory = m_device->memoryProperties;
    VkMemoryPropertyFlags required = 0;
    VkMemoryPropertyFlags preferred = 0;
    VkMemoryPropertyFlags avoided = 0;
    switch (usage) {
    case MemoryUsage::GpuOnly:
        required = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        avoided = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
        break;
    case MemoryUsage::Upload:
        required = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        preferred = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        break;
    case MemoryUsage::Staging:
        required = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        avoided = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        break;
    case MemoryUsage::Readback:
        required = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
        preferred = VK_MEMORY_PROPERTY_HOST_CACHED_BIT;
        break;
    case MemoryUsage::LazilyAllocated:
        required = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        preferred = VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT;
        avoided = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
        break;
    }
    // Best match: all required, then most preferred, then fewest avoided bits.
    u32 best = kMaxU32;
    i32 bestScore = -1;
    for (u32 i = 0; i < memory.memoryTypeCount; ++i) {
        if (!(typeBits & (1u << i))) continue;
        const VkMemoryPropertyFlags flags = memory.memoryTypes[i].propertyFlags;
        if ((flags & required) != required) continue;
        // Device-local host-visible memory on small BAR heaps (256 MiB) is too precious for uploads.
        if (usage == MemoryUsage::Upload && (flags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)) {
            const u64 heapSize = memory.memoryHeaps[memory.memoryTypes[i].heapIndex].size;
            if (heapSize <= 512ull << 20) continue;
        }
        i32 score = 0;
        if ((flags & preferred) == preferred) score += 4;
        if (!(flags & avoided)) score += 2;
        if (score > bestScore) {
            bestScore = score;
            best = i;
        }
    }
    return best;
}

u64 GpuAllocator::blockSizeFor(u32 memoryType) const {
    const VkPhysicalDeviceMemoryProperties& memory = m_device->memoryProperties;
    const u64 heapSize = memory.memoryHeaps[memory.memoryTypes[memoryType].heapIndex].size;
    if (heapSize <= (1ull << 30)) return heapSize / 8;
    return 256ull << 20;
}

bool GpuAllocator::allocate(const VkMemoryRequirements& requirements, MemoryUsage usage, bool linear, bool preferDedicated,
                            MemoryAllocation& out, const char* name) {
    u32 memoryType = findMemoryType(requirements.memoryTypeBits, usage);
    if (memoryType == kMaxU32 && usage == MemoryUsage::Upload) {
        memoryType = findMemoryType(requirements.memoryTypeBits, MemoryUsage::Staging);
    }
    if (memoryType == kMaxU32) {
        NT_LOG_ERROR(kLog, "No memory type for %s", name ? name : "resource");
        return false;
    }
    const VkMemoryPropertyFlags flags = m_device->memoryProperties.memoryTypes[memoryType].propertyFlags;
    const bool hostVisible = flags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
    const u64 blockSize = blockSizeFor(memoryType);
    out = MemoryAllocation{};
    out.memoryType = memoryType;
    out.coherent = (flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) != 0;

    auto allocateMemory = [&](u64 size, VkDeviceMemory& memory) {
        VkMemoryAllocateFlagsInfo flagsInfo{};
        flagsInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO;
        flagsInfo.flags = m_device->info.features.bufferDeviceAddress ? VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT : 0;
        VkMemoryAllocateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        info.pNext = flagsInfo.flags ? &flagsInfo : nullptr;
        info.allocationSize = size;
        info.memoryTypeIndex = memoryType;
        return vkCheck(m_device, vkAllocateMemory(m_device->device, &info, nullptr, &memory), "vkAllocateMemory");
    };

    if (preferDedicated || requirements.size > blockSize / 2) {
        if (!allocateMemory(requirements.size, out.memory)) return false;
        out.size = requirements.size;
        if (hostVisible) vkMapMemory(m_device->device, out.memory, 0, VK_WHOLE_SIZE, 0, &out.mapped);
        setDebugName(m_device, VK_OBJECT_TYPE_DEVICE_MEMORY, reinterpret_cast<u64>(out.memory), name);
        MutexGuard guard(m_mutex);
        m_dedicatedBytes += out.size;
        ++m_dedicatedCount;
        return true;
    }

    MutexGuard guard(m_mutex);
    for (u32 i = 0; i < m_blocks.size(); ++i) {
        Block* block = m_blocks[i];
        if (!block || block->memoryType != memoryType || block->linear != linear) continue;
        const TlsfAllocator::Allocation range = block->ranges.allocate(requirements.size, requirements.alignment);
        if (!range.valid()) continue;
        out.memory = block->memory;
        out.offset = range.offset;
        out.size = requirements.size;
        out.block = static_cast<i32>(i);
        out.range = range;
        out.mapped = block->mapped ? static_cast<u8*>(block->mapped) + range.offset : nullptr;
        return true;
    }

    Block* block = newObject<Block>(heapAllocator());
    if (!allocateMemory(blockSize, block->memory)) {
        deleteObject(heapAllocator(), block);
        return false;
    }
    block->memoryType = memoryType;
    block->linear = linear;
    block->size = blockSize;
    block->ranges.reset(blockSize);
    if (hostVisible) vkMapMemory(m_device->device, block->memory, 0, VK_WHOLE_SIZE, 0, &block->mapped);
    setDebugName(m_device, VK_OBJECT_TYPE_DEVICE_MEMORY, reinterpret_cast<u64>(block->memory),
                 linear ? "Buffer memory block" : "Image memory block");
    u32 slot = m_blocks.size();
    for (u32 i = 0; i < m_blocks.size(); ++i) {
        if (!m_blocks[i]) {
            slot = i;
            break;
        }
    }
    if (slot == m_blocks.size()) m_blocks.push(nullptr);
    m_blocks[slot] = block;

    const TlsfAllocator::Allocation range = block->ranges.allocate(requirements.size, requirements.alignment);
    out.memory = block->memory;
    out.offset = range.offset;
    out.size = requirements.size;
    out.block = static_cast<i32>(slot);
    out.range = range;
    out.mapped = block->mapped ? static_cast<u8*>(block->mapped) + range.offset : nullptr;
    return true;
}

void GpuAllocator::free(MemoryAllocation& allocation) {
    if (!allocation.memory) return;
    MutexGuard guard(m_mutex);
    if (allocation.block < 0) {
        vkFreeMemory(m_device->device, allocation.memory, nullptr);
        m_dedicatedBytes -= allocation.size;
        --m_dedicatedCount;
    } else {
        Block* block = m_blocks[static_cast<u32>(allocation.block)];
        block->ranges.free(allocation.range);
        // Keep one empty block per memory type around to avoid churn; free the others.
        if (block->ranges.empty()) {
            u32 emptyOfType = 0;
            for (Block* other : m_blocks) {
                if (other && other != block && other->memoryType == block->memoryType && other->linear == block->linear &&
                    other->ranges.empty()) {
                    ++emptyOfType;
                }
            }
            if (emptyOfType > 0) {
                vkFreeMemory(m_device->device, block->memory, nullptr);
                deleteObject(heapAllocator(), block);
                m_blocks[static_cast<u32>(allocation.block)] = nullptr;
            }
        }
    }
    allocation = MemoryAllocation{};
}

void GpuAllocator::stats(MemoryStats& out) const {
    MutexGuard guard(const_cast<platform::Mutex&>(m_mutex));
    out.dedicatedBytes = m_dedicatedBytes;
    out.allocationCount = m_dedicatedCount;
    for (const Block* block : m_blocks) {
        if (!block) continue;
        ++out.blockCount;
        out.blockBytes += block->size;
        out.usedBytes += block->size - block->ranges.freeBytes();
        out.allocationCount += block->ranges.allocationCount();
    }
}

} // namespace nt::rhi
