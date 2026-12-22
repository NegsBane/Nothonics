#include "VulkanInternal.h"

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::rhi {

using namespace vk;

// --- Formats -----------------------------------------------------------------------------------

namespace {

constexpr VkFormat kVkFormats[] = {
    VK_FORMAT_UNDEFINED,
    VK_FORMAT_R8_UNORM,
    VK_FORMAT_R8_SNORM,
    VK_FORMAT_R8_UINT,
    VK_FORMAT_R8G8_UNORM,
    VK_FORMAT_R8G8_SNORM,
    VK_FORMAT_R8G8B8A8_UNORM,
    VK_FORMAT_R8G8B8A8_SNORM,
    VK_FORMAT_R8G8B8A8_UINT,
    VK_FORMAT_R8G8B8A8_SRGB,
    VK_FORMAT_B8G8R8A8_UNORM,
    VK_FORMAT_B8G8R8A8_SRGB,
    VK_FORMAT_R16_UINT,
    VK_FORMAT_R16_UNORM,
    VK_FORMAT_R16_SFLOAT,
    VK_FORMAT_R16G16_SFLOAT,
    VK_FORMAT_R16G16_UNORM,
    VK_FORMAT_R16G16B16A16_SFLOAT,
    VK_FORMAT_R16G16B16A16_UNORM,
    VK_FORMAT_R32_UINT,
    VK_FORMAT_R32_SINT,
    VK_FORMAT_R32_SFLOAT,
    VK_FORMAT_R32G32_UINT,
    VK_FORMAT_R32G32_SFLOAT,
    VK_FORMAT_R32G32B32_SFLOAT,
    VK_FORMAT_R32G32B32A32_UINT,
    VK_FORMAT_R32G32B32A32_SFLOAT,
    VK_FORMAT_A2B10G10R10_UNORM_PACK32,
    VK_FORMAT_B10G11R11_UFLOAT_PACK32,
    VK_FORMAT_E5B9G9R9_UFLOAT_PACK32,
    VK_FORMAT_D16_UNORM,
    VK_FORMAT_D24_UNORM_S8_UINT,
    VK_FORMAT_D32_SFLOAT,
    VK_FORMAT_D32_SFLOAT_S8_UINT,
    VK_FORMAT_BC1_RGBA_UNORM_BLOCK,
    VK_FORMAT_BC1_RGBA_SRGB_BLOCK,
    VK_FORMAT_BC3_UNORM_BLOCK,
    VK_FORMAT_BC3_SRGB_BLOCK,
    VK_FORMAT_BC4_UNORM_BLOCK,
    VK_FORMAT_BC5_UNORM_BLOCK,
    VK_FORMAT_BC6H_UFLOAT_BLOCK,
    VK_FORMAT_BC7_UNORM_BLOCK,
    VK_FORMAT_BC7_SRGB_BLOCK,
    VK_FORMAT_ETC2_R8G8B8_UNORM_BLOCK,
    VK_FORMAT_ETC2_R8G8B8_SRGB_BLOCK,
    VK_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK,
    VK_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK,
    VK_FORMAT_EAC_R11_UNORM_BLOCK,
    VK_FORMAT_EAC_R11G11_UNORM_BLOCK,
    VK_FORMAT_ASTC_4x4_UNORM_BLOCK,
    VK_FORMAT_ASTC_4x4_SRGB_BLOCK,
};
static_assert(sizeof(kVkFormats) / sizeof(kVkFormats[0]) == static_cast<u32>(Format::Count), "Vulkan format table out of date");

VkBufferUsageFlags toVkBufferUsage(BufferUsage usage, bool deviceAddress) {
    VkBufferUsageFlags flags = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    if (any(usage & BufferUsage::Vertex)) flags |= VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
    if (any(usage & BufferUsage::Index)) flags |= VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
    if (any(usage & BufferUsage::Uniform)) flags |= VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
    if (any(usage & (BufferUsage::Storage | BufferUsage::AccelerationStructureScratch))) flags |= VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    if (any(usage & BufferUsage::Indirect)) flags |= VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT;
    if (any(usage & BufferUsage::AccelerationStructureInput)) {
        flags |= VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR;
    }
    if (any(usage & BufferUsage::AccelerationStructureStorage)) flags |= VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR;
    if (any(usage & BufferUsage::ShaderBindingTable)) flags |= VK_BUFFER_USAGE_SHADER_BINDING_TABLE_BIT_KHR;
    if (deviceAddress) flags |= VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    return flags;
}

VkImageViewType toVkViewType(TextureType type) {
    switch (type) {
    case TextureType::Texture2D: return VK_IMAGE_VIEW_TYPE_2D;
    case TextureType::Texture2DArray: return VK_IMAGE_VIEW_TYPE_2D_ARRAY;
    case TextureType::TextureCube: return VK_IMAGE_VIEW_TYPE_CUBE;
    case TextureType::TextureCubeArray: return VK_IMAGE_VIEW_TYPE_CUBE_ARRAY;
    case TextureType::Texture3D: return VK_IMAGE_VIEW_TYPE_3D;
    }
    return VK_IMAGE_VIEW_TYPE_2D;
}

VkFilter toVkFilter(Filter f) { return f == Filter::Nearest ? VK_FILTER_NEAREST : VK_FILTER_LINEAR; }

VkSamplerAddressMode toVkAddress(AddressMode mode) {
    switch (mode) {
    case AddressMode::Repeat: return VK_SAMPLER_ADDRESS_MODE_REPEAT;
    case AddressMode::MirrorRepeat: return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
    case AddressMode::ClampToEdge: return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    case AddressMode::ClampToBorder: return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    }
    return VK_SAMPLER_ADDRESS_MODE_REPEAT;
}

VkDescriptorType toVkDescriptorType(const BindGroupLayoutEntry& entry) {
    switch (entry.type) {
    case BindingType::UniformBuffer: return entry.dynamicOffset ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC : VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    case BindingType::StorageBuffer:
    case BindingType::ReadOnlyStorageBuffer: return VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    case BindingType::SampledTexture: return VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    case BindingType::StorageTexture: return VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    case BindingType::Sampler:
    case BindingType::ComparisonSampler: return VK_DESCRIPTOR_TYPE_SAMPLER;
    case BindingType::AccelerationStructure: return VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
    case BindingType::InputAttachment: return VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT;
    }
    return VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
}

// Pipeline stages a queue may name in barriers.
VkPipelineStageFlags2 queueStages(const Device* device, QueueType queue) {
    VkPipelineStageFlags2 rt = 0;
    if (device->info.features.rayTracingPipeline) rt |= VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR;
    if (device->info.features.rayQuery || device->info.features.rayTracingPipeline) {
        rt |= VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR;
    }
    switch (queue) {
    case QueueType::Graphics: return VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    case QueueType::Compute:
        return VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT | VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT | rt;
    case QueueType::Transfer:
    case QueueType::Count: break;
    }
    return VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
}

} // namespace

VkFormat toVkFormat(Format format) {
    const u32 index = static_cast<u32>(format);
    return kVkFormats[index < static_cast<u32>(Format::Count) ? index : 0];
}

Format fromVkFormat(VkFormat format) {
    for (u32 i = 0; i < static_cast<u32>(Format::Count); ++i) {
        if (kVkFormats[i] == format) return static_cast<Format>(i);
    }
    if (format == VK_FORMAT_A2R10G10B10_UNORM_PACK32) return Format::RGB10A2Unorm;
    return Format::Undefined;
}

VkCompareOp toVkCompare(CompareOp op) { return static_cast<VkCompareOp>(op); } // same order

VkShaderStageFlags toVkStages(ShaderStage stages) {
    VkShaderStageFlags flags = 0;
    if (any(stages & ShaderStage::Vertex)) flags |= VK_SHADER_STAGE_VERTEX_BIT;
    if (any(stages & ShaderStage::Fragment)) flags |= VK_SHADER_STAGE_FRAGMENT_BIT;
    if (any(stages & ShaderStage::Compute)) flags |= VK_SHADER_STAGE_COMPUTE_BIT;
    if (any(stages & ShaderStage::Task)) flags |= VK_SHADER_STAGE_TASK_BIT_EXT;
    if (any(stages & ShaderStage::Mesh)) flags |= VK_SHADER_STAGE_MESH_BIT_EXT;
    if (any(stages & ShaderStage::RayGen)) flags |= VK_SHADER_STAGE_RAYGEN_BIT_KHR;
    if (any(stages & ShaderStage::Miss)) flags |= VK_SHADER_STAGE_MISS_BIT_KHR;
    if (any(stages & ShaderStage::ClosestHit)) flags |= VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR;
    if (any(stages & ShaderStage::AnyHit)) flags |= VK_SHADER_STAGE_ANY_HIT_BIT_KHR;
    if (any(stages & ShaderStage::Intersection)) flags |= VK_SHADER_STAGE_INTERSECTION_BIT_KHR;
    if (any(stages & ShaderStage::Callable)) flags |= VK_SHADER_STAGE_CALLABLE_BIT_KHR;
    return flags;
}

VkImageAspectFlags aspectFor(Format format, TextureAspect aspect) {
    switch (aspect) {
    case TextureAspect::Color: return VK_IMAGE_ASPECT_COLOR_BIT;
    case TextureAspect::Depth: return VK_IMAGE_ASPECT_DEPTH_BIT;
    case TextureAspect::Stencil: return VK_IMAGE_ASPECT_STENCIL_BIT;
    case TextureAspect::Auto: break;
    }
    if (!isDepthFormat(format)) return VK_IMAGE_ASPECT_COLOR_BIT;
    return hasStencil(format) ? (VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT) : VK_IMAGE_ASPECT_DEPTH_BIT;
}

StateInfo stateInfo(const Device* device, ResourceState state, QueueType queue, bool localRead) {
    VkPipelineStageFlags2 shaders = VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT |
                                    VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    if (device->info.features.meshShaders) shaders |= VK_PIPELINE_STAGE_2_TASK_SHADER_BIT_EXT | VK_PIPELINE_STAGE_2_MESH_SHADER_BIT_EXT;
    if (device->info.features.rayTracingPipeline) shaders |= VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR;
    StateInfo info{};
    switch (state) {
    case ResourceState::Undefined: // the contents do not matter, but whatever used them before must have finished
        info = {VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT, VK_IMAGE_LAYOUT_UNDEFINED};
        break;
    case ResourceState::General:
        info = {VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT, VK_IMAGE_LAYOUT_GENERAL};
        break;
    case ResourceState::CopySource:
        info = {VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL};
        break;
    case ResourceState::CopyDest:
        info = {VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL};
        break;
    case ResourceState::VertexBuffer:
        info = {VK_PIPELINE_STAGE_2_VERTEX_ATTRIBUTE_INPUT_BIT, VK_ACCESS_2_VERTEX_ATTRIBUTE_READ_BIT, VK_IMAGE_LAYOUT_UNDEFINED};
        break;
    case ResourceState::IndexBuffer: info = {VK_PIPELINE_STAGE_2_INDEX_INPUT_BIT, VK_ACCESS_2_INDEX_READ_BIT, VK_IMAGE_LAYOUT_UNDEFINED}; break;
    case ResourceState::IndirectArgument:
        info = {VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT | shaders, VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_2_SHADER_READ_BIT, VK_IMAGE_LAYOUT_UNDEFINED};
        break;
    case ResourceState::UniformBuffer: info = {shaders, VK_ACCESS_2_UNIFORM_READ_BIT, VK_IMAGE_LAYOUT_UNDEFINED}; break;
    case ResourceState::ShaderRead: info = {shaders, VK_ACCESS_2_SHADER_READ_BIT, VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL}; break;
    case ResourceState::ShaderReadWrite:
        info = {shaders, VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT, VK_IMAGE_LAYOUT_GENERAL};
        break;
    case ResourceState::ColorAttachment:
        info = {VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                localRead ? VK_IMAGE_LAYOUT_RENDERING_LOCAL_READ_KHR : VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL};
        if (localRead) {
            info.stages |= VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
            info.access |= VK_ACCESS_2_INPUT_ATTACHMENT_READ_BIT;
        }
        break;
    case ResourceState::DepthWrite:
        info = {VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL};
        break;
    case ResourceState::DepthRead:
        info = {VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT | shaders,
                VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_SHADER_READ_BIT, VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL};
        break;
    case ResourceState::InputAttachment:
        info = {VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                VK_ACCESS_2_INPUT_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_RENDERING_LOCAL_READ_KHR};
        break;
    case ResourceState::Present: info = {VK_PIPELINE_STAGE_2_NONE, 0, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR}; break;
    case ResourceState::AccelerationStructureBuild:
        info = {VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
                VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR | VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR | VK_ACCESS_2_SHADER_READ_BIT,
                VK_IMAGE_LAYOUT_UNDEFINED};
        break;
    case ResourceState::AccelerationStructureRead:
        info = {shaders, VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR, VK_IMAGE_LAYOUT_UNDEFINED};
        break;
    }
    if (info.stages != VK_PIPELINE_STAGE_2_NONE && info.stages != VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT) {
        const VkPipelineStageFlags2 allowed = queueStages(device, queue);
        if (allowed != VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT) {
            info.stages &= allowed;
            if (info.stages == 0) info.stages = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        }
    }
    return info;
}

// --- Buffers -----------------------------------------------------------------------------------

Buffer* createBufferInternal(Device* device, const BufferDesc& desc, MemoryUsage usage) {
    NT_ASSERT(desc.size > 0, "Buffer size must be non-zero");
    const bool deviceAddress = device->info.features.bufferDeviceAddress;
    VkBufferCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    info.size = desc.size;
    info.usage = toVkBufferUsage(desc.usage, deviceAddress);
    if (device->uniqueFamilyCount > 1) {
        info.sharingMode = VK_SHARING_MODE_CONCURRENT;
        info.queueFamilyIndexCount = device->uniqueFamilyCount;
        info.pQueueFamilyIndices = device->uniqueFamilies;
    }

    Buffer* buffer = newObject<Buffer>(heapAllocator());
    buffer->size = desc.size;
    buffer->createdAt = device->submissions.load();
    buffer->usage = desc.usage;
    buffer->memoryType = desc.memory;
    if (!vkCheck(device, vkCreateBuffer(device->device, &info, nullptr, &buffer->buffer), "vkCreateBuffer")) {
        deleteObject(heapAllocator(), buffer);
        return nullptr;
    }
    VkMemoryDedicatedRequirements dedicated{};
    dedicated.sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_REQUIREMENTS;
    VkMemoryRequirements2 requirements{};
    requirements.sType = VK_STRUCTURE_TYPE_MEMORY_REQUIREMENTS_2;
    requirements.pNext = &dedicated;
    VkBufferMemoryRequirementsInfo2 requirementsInfo{};
    requirementsInfo.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_REQUIREMENTS_INFO_2;
    requirementsInfo.buffer = buffer->buffer;
    vkGetBufferMemoryRequirements2(device->device, &requirementsInfo, &requirements);
    // These are used by address, and the driver's requirements don't include what those uses need.
    VkDeviceSize& alignment = requirements.memoryRequirements.alignment;
    if (any(desc.usage & BufferUsage::AccelerationStructureStorage)) alignment = max(alignment, VkDeviceSize{256});
    if (any(desc.usage & BufferUsage::AccelerationStructureScratch)) alignment = max(alignment, VkDeviceSize{device->scratchAlignment});
    if (any(desc.usage & BufferUsage::ShaderBindingTable)) alignment = max(alignment, VkDeviceSize{device->shaderGroupBaseAlignment});
    if (!device->allocator.allocate(requirements.memoryRequirements, usage, true, dedicated.prefersDedicatedAllocation, buffer->memory,
                                    desc.debugName) ||
        !vkCheck(device, vkBindBufferMemory(device->device, buffer->buffer, buffer->memory.memory, buffer->memory.offset),
                 "vkBindBufferMemory")) {
        vkDestroyBuffer(device->device, buffer->buffer, nullptr);
        device->allocator.free(buffer->memory);
        deleteObject(heapAllocator(), buffer);
        return nullptr;
    }
    if (deviceAddress) {
        VkBufferDeviceAddressInfo addressInfo{};
        addressInfo.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
        addressInfo.buffer = buffer->buffer;
        buffer->address = vkGetBufferDeviceAddress(device->device, &addressInfo);
    }
    if (device->info.features.bindless && any(desc.usage & BufferUsage::Storage)) {
        buffer->bindless = allocateBindless(device, kBindlessBuffers);
        writeBindlessBuffer(device, buffer);
    }
    setDebugName(device, VK_OBJECT_TYPE_BUFFER, reinterpret_cast<u64>(buffer->buffer), desc.debugName);
    return buffer;
}

Buffer* createBuffer(Device* device, const BufferDesc& desc) {
    MemoryUsage usage = MemoryUsage::GpuOnly;
    if (desc.memory == MemoryType::Upload) usage = MemoryUsage::Upload;
    if (desc.memory == MemoryType::Readback) usage = MemoryUsage::Readback;
    return createBufferInternal(device, desc, usage);
}

void destroyBuffer(Device* device, Buffer* buffer) {
    if (buffer) enqueueDeletion(device, DeletionKind::Buffer, buffer);
}

u64 bufferSize(const Buffer* buffer) { return buffer->size; }
void* bufferMappedData(Buffer* buffer) { return buffer->memoryType == MemoryType::GpuOnly ? nullptr : buffer->memory.mapped; }
u64 bufferDeviceAddress(const Buffer* buffer) { return buffer->address; }

void flushBuffer(Device* device, Buffer* buffer, u64 offset, u64 size) {
    if (buffer->memory.coherent || !buffer->memory.mapped) return;
    const u64 atom = device->nonCoherentAtomSize;
    const u64 start = (buffer->memory.offset + offset) / atom * atom;
    const u64 end = size == ~0ull ? buffer->memory.offset + buffer->size : buffer->memory.offset + offset + size;
    VkMappedMemoryRange range{};
    range.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
    range.memory = buffer->memory.memory;
    range.offset = start;
    range.size = (end - start + atom - 1) / atom * atom;
    vkFlushMappedMemoryRanges(device->device, 1, &range);
}

const void* readbackData(Device* device, Buffer* buffer) {
    if (!buffer->memory.mapped) return nullptr;
    if (!buffer->memory.coherent) {
        const u64 atom = device->nonCoherentAtomSize;
        VkMappedMemoryRange range{};
        range.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
        range.memory = buffer->memory.memory;
        range.offset = buffer->memory.offset / atom * atom;
        range.size = VK_WHOLE_SIZE;
        if (buffer->memory.block >= 0) {
            range.size = (buffer->memory.offset + buffer->size - range.offset + atom - 1) / atom * atom;
        }
        vkInvalidateMappedMemoryRanges(device->device, 1, &range);
    }
    return buffer->memory.mapped;
}

// --- Textures ----------------------------------------------------------------------------------

Texture* createTexture(Device* device, const TextureDesc& desc) {
    NT_ASSERT(desc.width > 0 && desc.height > 0 && desc.mipLevels > 0, "Invalid texture size");
    const bool cube = desc.type == TextureType::TextureCube || desc.type == TextureType::TextureCubeArray;
    const bool transient = any(desc.usage & TextureUsage::Transient);
    VkImageCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    info.flags = cube ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0;
    if (desc.type == TextureType::Texture3D) info.flags |= VK_IMAGE_CREATE_2D_ARRAY_COMPATIBLE_BIT;
    info.imageType = desc.type == TextureType::Texture3D ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D;
    info.format = toVkFormat(desc.format);
    info.extent = {desc.width, desc.height, desc.type == TextureType::Texture3D ? desc.depth : 1};
    info.mipLevels = desc.mipLevels;
    info.arrayLayers = desc.type == TextureType::Texture3D ? 1 : desc.layers;
    info.samples = static_cast<VkSampleCountFlagBits>(desc.samples);
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    VkImageUsageFlags usage = 0;
    if (any(desc.usage & TextureUsage::Sampled)) usage |= VK_IMAGE_USAGE_SAMPLED_BIT;
    if (any(desc.usage & TextureUsage::Storage)) usage |= VK_IMAGE_USAGE_STORAGE_BIT;
    if (any(desc.usage & TextureUsage::ColorAttachment)) usage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    if (any(desc.usage & TextureUsage::DepthStencilAttachment)) usage |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    if (any(desc.usage & TextureUsage::InputAttachment)) usage |= VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT;
    if (transient) {
        usage |= VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT; // only attachment usages are allowed with it
    } else {
        usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    }
    info.usage = usage;
    if (device->uniqueFamilyCount > 1 && !transient) {
        info.sharingMode = VK_SHARING_MODE_CONCURRENT;
        info.queueFamilyIndexCount = device->uniqueFamilyCount;
        info.pQueueFamilyIndices = device->uniqueFamilies;
    }

    Texture* texture = newObject<Texture>(heapAllocator());
    texture->desc = desc;
    texture->createdAt = device->submissions.load();
    texture->aspect = aspectFor(desc.format, TextureAspect::Auto);
    texture->localRead = device->info.features.localRead && any(desc.usage & TextureUsage::InputAttachment);
    if (!vkCheck(device, vkCreateImage(device->device, &info, nullptr, &texture->image), "vkCreateImage")) {
        deleteObject(heapAllocator(), texture);
        return nullptr;
    }
    VkMemoryDedicatedRequirements dedicated{};
    dedicated.sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_REQUIREMENTS;
    VkMemoryRequirements2 requirements{};
    requirements.sType = VK_STRUCTURE_TYPE_MEMORY_REQUIREMENTS_2;
    requirements.pNext = &dedicated;
    VkImageMemoryRequirementsInfo2 requirementsInfo{};
    requirementsInfo.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_REQUIREMENTS_INFO_2;
    requirementsInfo.image = texture->image;
    vkGetImageMemoryRequirements2(device->device, &requirementsInfo, &requirements);
    const MemoryUsage memoryUsage = transient && device->lazyMemory ? MemoryUsage::LazilyAllocated : MemoryUsage::GpuOnly;
    if (!device->allocator.allocate(requirements.memoryRequirements, memoryUsage, false,
                                    dedicated.prefersDedicatedAllocation || dedicated.requiresDedicatedAllocation, texture->memory,
                                    desc.debugName) ||
        !vkCheck(device, vkBindImageMemory(device->device, texture->image, texture->memory.memory, texture->memory.offset),
                 "vkBindImageMemory")) {
        vkDestroyImage(device->device, texture->image, nullptr);
        device->allocator.free(texture->memory);
        deleteObject(heapAllocator(), texture);
        return nullptr;
    }
    setDebugName(device, VK_OBJECT_TYPE_IMAGE, reinterpret_cast<u64>(texture->image), desc.debugName);

    TextureViewDesc viewDesc;
    viewDesc.type = desc.type;
    viewDesc.debugName = desc.debugName;
    texture->view = createTextureView(device, texture, viewDesc);
    if (!texture->view) {
        destroyObjectNow(device, DeletionKind::Texture, texture);
        return nullptr;
    }
    return texture;
}

void destroyTexture(Device* device, Texture* texture) {
    if (texture && !texture->swapchain) enqueueDeletion(device, DeletionKind::Texture, texture);
}

const TextureDesc& textureDesc(const Texture* texture) { return texture->desc; }
TextureView* textureView(Texture* texture) { return texture->view; }
Texture* viewTexture(const TextureView* view) { return view->texture; }

TextureView* createTextureView(Device* device, Texture* texture, const TextureViewDesc& desc) {
    const TextureDesc& t = texture->desc;
    TextureView* view = newObject<TextureView>(heapAllocator());
    view->texture = texture;
    view->desc = desc;
    if (view->desc.format == Format::Undefined) view->desc.format = t.format;
    if (view->desc.mipCount == 0) view->desc.mipCount = t.mipLevels - desc.baseMip;
    const u32 layers = t.type == TextureType::Texture3D ? 1 : t.layers;
    if (view->desc.layerCount == 0) view->desc.layerCount = layers - desc.baseLayer;
    view->aspect = aspectFor(view->desc.format, desc.aspect);
    // Sampled views of depth-stencil textures read depth.
    if (desc.aspect == TextureAspect::Auto && (view->aspect & VK_IMAGE_ASPECT_STENCIL_BIT) &&
        !any(t.usage & TextureUsage::DepthStencilAttachment)) {
        view->aspect = VK_IMAGE_ASPECT_DEPTH_BIT;
    }

    VkImageViewCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    info.image = texture->image;
    info.viewType = toVkViewType(desc.type);
    info.format = toVkFormat(view->desc.format);
    info.subresourceRange = {view->aspect, desc.baseMip, view->desc.mipCount, desc.baseLayer, view->desc.layerCount};
    if (!vkCheck(device, vkCreateImageView(device->device, &info, nullptr, &view->view), "vkCreateImageView")) {
        deleteObject(heapAllocator(), view);
        return nullptr;
    }
    setDebugName(device, VK_OBJECT_TYPE_IMAGE_VIEW, reinterpret_cast<u64>(view->view), desc.debugName);

    if (device->info.features.bindless) {
        const bool depthStencilBoth = (view->aspect & VK_IMAGE_ASPECT_DEPTH_BIT) && (view->aspect & VK_IMAGE_ASPECT_STENCIL_BIT);
        if (any(t.usage & TextureUsage::Sampled) && !depthStencilBoth && t.samples == 1) {
            view->bindlessTexture = allocateBindless(device, kBindlessTextures);
        }
        if (any(t.usage & TextureUsage::Storage) && view->desc.mipCount == 1 && desc.type != TextureType::TextureCube &&
            desc.type != TextureType::TextureCubeArray) {
            view->bindlessImage = allocateBindless(device, kBindlessImages);
        }
        writeBindlessTexture(device, view);
    }
    return view;
}

void destroyTextureView(Device* device, TextureView* view) {
    if (view) enqueueDeletion(device, DeletionKind::TextureView, view);
}

// --- Samplers ----------------------------------------------------------------------------------

Sampler* createSampler(Device* device, const SamplerDesc& desc) {
    VkSamplerCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    info.magFilter = toVkFilter(desc.magFilter);
    info.minFilter = toVkFilter(desc.minFilter);
    info.mipmapMode = desc.mipFilter == Filter::Nearest ? VK_SAMPLER_MIPMAP_MODE_NEAREST : VK_SAMPLER_MIPMAP_MODE_LINEAR;
    info.addressModeU = toVkAddress(desc.addressU);
    info.addressModeV = toVkAddress(desc.addressV);
    info.addressModeW = toVkAddress(desc.addressW);
    info.mipLodBias = desc.mipLodBias;
    info.anisotropyEnable = desc.maxAnisotropy > 1.0f && device->info.features.anisotropicFiltering;
    info.maxAnisotropy = min(desc.maxAnisotropy, device->info.limits.maxAnisotropy);
    info.compareEnable = desc.compare != CompareOp::Never;
    info.compareOp = toVkCompare(desc.compare);
    info.minLod = desc.minLod;
    info.maxLod = desc.maxLod;
    switch (desc.border) {
    case BorderColor::TransparentBlack: info.borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK; break;
    case BorderColor::OpaqueBlack: info.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK; break;
    case BorderColor::OpaqueWhite: info.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE; break;
    }
    Sampler* sampler = newObject<Sampler>(heapAllocator());
    if (!vkCheck(device, vkCreateSampler(device->device, &info, nullptr, &sampler->sampler), "vkCreateSampler")) {
        deleteObject(heapAllocator(), sampler);
        return nullptr;
    }
    setDebugName(device, VK_OBJECT_TYPE_SAMPLER, reinterpret_cast<u64>(sampler->sampler), desc.debugName);
    if (device->info.features.bindless) {
        sampler->bindless = allocateBindless(device, kBindlessSamplers);
        writeBindlessSampler(device, sampler);
    }
    return sampler;
}

void destroySampler(Device* device, Sampler* sampler) {
    if (sampler) enqueueDeletion(device, DeletionKind::Sampler, sampler);
}

// --- Bindless heap -----------------------------------------------------------------------------

bool createBindlessHeap(Device* device) {
    const Limits& l = device->info.limits;
    device->bindlessCapacity[kBindlessTextures] = l.maxBindlessTextures;
    device->bindlessCapacity[kBindlessImages] = min(l.maxBindlessTextures, 16384u);
    device->bindlessCapacity[kBindlessSamplers] = l.maxBindlessSamplers;
    device->bindlessCapacity[kBindlessBuffers] = l.maxBindlessBuffers;
    const VkDescriptorType types[4] = {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_DESCRIPTOR_TYPE_SAMPLER,
                                       VK_DESCRIPTOR_TYPE_STORAGE_BUFFER};
    VkDescriptorSetLayoutBinding bindings[4]{};
    VkDescriptorBindingFlags flags[4]{};
    VkDescriptorPoolSize sizes[4]{};
    for (u32 i = 0; i < 4; ++i) {
        bindings[i].binding = i;
        bindings[i].descriptorType = types[i];
        bindings[i].descriptorCount = device->bindlessCapacity[i];
        bindings[i].stageFlags = VK_SHADER_STAGE_ALL;
        flags[i] = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT |
                   VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT;
        sizes[i] = {types[i], device->bindlessCapacity[i]};
    }
    VkDescriptorSetLayoutBindingFlagsCreateInfo flagsInfo{};
    flagsInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO;
    flagsInfo.bindingCount = 4;
    flagsInfo.pBindingFlags = flags;
    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.pNext = &flagsInfo;
    layoutInfo.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
    layoutInfo.bindingCount = 4;
    layoutInfo.pBindings = bindings;
    if (!vkCheck(device, vkCreateDescriptorSetLayout(device->device, &layoutInfo, nullptr, &device->bindlessLayoutObject.layout),
                 "vkCreateDescriptorSetLayout (bindless)")) {
        return false;
    }
    device->bindlessLayoutObject.bindless = true;
    setDebugName(device, VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT, reinterpret_cast<u64>(device->bindlessLayoutObject.layout), "Bindless layout");

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT;
    poolInfo.maxSets = 1;
    poolInfo.poolSizeCount = 4;
    poolInfo.pPoolSizes = sizes;
    if (!vkCheck(device, vkCreateDescriptorPool(device->device, &poolInfo, nullptr, &device->bindlessPool), "vkCreateDescriptorPool (bindless)")) {
        return false;
    }
    VkDescriptorSetAllocateInfo allocateInfo{};
    allocateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocateInfo.descriptorPool = device->bindlessPool;
    allocateInfo.descriptorSetCount = 1;
    allocateInfo.pSetLayouts = &device->bindlessLayoutObject.layout;
    if (!vkCheck(device, vkAllocateDescriptorSets(device->device, &allocateInfo, &device->bindlessGroupObject.set),
                 "vkAllocateDescriptorSets (bindless)")) {
        return false;
    }
    device->bindlessGroupObject.layout = &device->bindlessLayoutObject;
    setDebugName(device, VK_OBJECT_TYPE_DESCRIPTOR_SET, reinterpret_cast<u64>(device->bindlessGroupObject.set), "Bindless heap");
    return true;
}

void destroyBindlessHeap(Device* device) {
    if (device->bindlessPool) vkDestroyDescriptorPool(device->device, device->bindlessPool, nullptr);
    if (device->bindlessLayoutObject.layout) vkDestroyDescriptorSetLayout(device->device, device->bindlessLayoutObject.layout, nullptr);
    device->bindlessPool = VK_NULL_HANDLE;
    device->bindlessLayoutObject.layout = VK_NULL_HANDLE;
}

u32 allocateBindless(Device* device, u32 binding) {
    MutexGuard guard(device->bindlessMutex);
    if (!device->bindlessFree[binding].empty()) {
        const u32 index = device->bindlessFree[binding].back();
        device->bindlessFree[binding].pop();
        return index;
    }
    if (device->bindlessNext[binding] >= device->bindlessCapacity[binding]) {
        NT_LOG_ERROR(kLog, "Bindless heap binding %u is full (%u)", binding, device->bindlessCapacity[binding]);
        return kInvalidBindlessIndex;
    }
    return device->bindlessNext[binding]++;
}

void freeBindless(Device* device, u32 binding, u32 index) {
    if (index == kInvalidBindlessIndex) return;
    MutexGuard guard(device->bindlessMutex);
    device->bindlessFree[binding].push(index);
}

void writeBindlessTexture(Device* device, TextureView* view) {
    VkDescriptorImageInfo images[2]{};
    VkWriteDescriptorSet writes[2]{};
    u32 count = 0;
    if (view->bindlessTexture != kInvalidBindlessIndex) {
        images[count] = {VK_NULL_HANDLE, view->view, VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL};
        writes[count] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, device->bindlessGroupObject.set, kBindlessTextures,
                         view->bindlessTexture, 1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &images[count], nullptr, nullptr};
        ++count;
    }
    if (view->bindlessImage != kInvalidBindlessIndex) {
        images[count] = {VK_NULL_HANDLE, view->view, VK_IMAGE_LAYOUT_GENERAL};
        writes[count] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, device->bindlessGroupObject.set, kBindlessImages,
                         view->bindlessImage, 1, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, &images[count], nullptr, nullptr};
        ++count;
    }
    if (count) vkUpdateDescriptorSets(device->device, count, writes, 0, nullptr);
}

void writeBindlessSampler(Device* device, Sampler* sampler) {
    if (sampler->bindless == kInvalidBindlessIndex) return;
    const VkDescriptorImageInfo image{sampler->sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED};
    const VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, device->bindlessGroupObject.set, kBindlessSamplers,
                                     sampler->bindless, 1, VK_DESCRIPTOR_TYPE_SAMPLER, &image, nullptr, nullptr};
    vkUpdateDescriptorSets(device->device, 1, &write, 0, nullptr);
}

void writeBindlessBuffer(Device* device, Buffer* buffer) {
    if (buffer->bindless == kInvalidBindlessIndex) return;
    const VkDescriptorBufferInfo info{buffer->buffer, 0, VK_WHOLE_SIZE};
    const VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, device->bindlessGroupObject.set, kBindlessBuffers,
                                     buffer->bindless, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &info, nullptr};
    vkUpdateDescriptorSets(device->device, 1, &write, 0, nullptr);
}

u32 bindlessTextureIndex(const TextureView* view) { return view->bindlessTexture; }
u32 bindlessImageIndex(const TextureView* view) { return view->bindlessImage; }
u32 bindlessSamplerIndex(const Sampler* sampler) { return sampler->bindless; }
u32 bindlessBufferIndex(const Buffer* buffer) { return buffer->bindless; }
BindGroupLayout* bindlessLayout(Device* device) { return device->info.features.bindless ? &device->bindlessLayoutObject : nullptr; }
BindGroup* bindlessGroup(Device* device) { return device->info.features.bindless ? &device->bindlessGroupObject : nullptr; }

// --- Bind groups -------------------------------------------------------------------------------

BindGroupLayout* createBindGroupLayout(Device* device, const BindGroupLayoutDesc& desc) {
    Array<VkDescriptorSetLayoutBinding> bindings;
    for (const BindGroupLayoutEntry& entry : desc.entries) {
        VkDescriptorSetLayoutBinding binding{};
        binding.binding = entry.binding;
        binding.descriptorType = toVkDescriptorType(entry);
        binding.descriptorCount = entry.count;
        binding.stageFlags = entry.stages == ShaderStage::All ? VK_SHADER_STAGE_ALL : toVkStages(entry.stages);
        if (entry.type == BindingType::InputAttachment) binding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
        bindings.push(binding);
    }
    VkDescriptorSetLayoutCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    info.bindingCount = bindings.size();
    info.pBindings = bindings.data();
    BindGroupLayout* layout = newObject<BindGroupLayout>(heapAllocator());
    for (const BindGroupLayoutEntry& entry : desc.entries) layout->entries.push(entry);
    if (!vkCheck(device, vkCreateDescriptorSetLayout(device->device, &info, nullptr, &layout->layout), "vkCreateDescriptorSetLayout")) {
        deleteObject(heapAllocator(), layout);
        return nullptr;
    }
    setDebugName(device, VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT, reinterpret_cast<u64>(layout->layout), desc.debugName);
    return layout;
}

void destroyBindGroupLayout(Device* device, BindGroupLayout* layout) {
    if (layout && !layout->bindless) enqueueDeletion(device, DeletionKind::BindGroupLayout, layout);
}

static VkDescriptorPool newDescriptorPool(Device* device) {
    const VkDescriptorPoolSize sizes[] = {
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1024},
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 512},
        {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 2048},
        {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 4096},
        {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1024},
        {VK_DESCRIPTOR_TYPE_SAMPLER, 1024},
        {VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 256},
        {VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 128},
    };
    const bool accel = device->info.features.rayQuery || device->info.features.rayTracingPipeline;
    VkDescriptorPoolCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    info.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    info.maxSets = 1024;
    info.poolSizeCount = accel ? 8 : 7;
    info.pPoolSizes = sizes;
    VkDescriptorPool pool = VK_NULL_HANDLE;
    vkCheck(device, vkCreateDescriptorPool(device->device, &info, nullptr, &pool), "vkCreateDescriptorPool");
    return pool;
}

BindGroup* createBindGroup(Device* device, const BindGroupDesc& desc) {
    NT_ASSERT(desc.layout, "BindGroupDesc::layout is required");
    BindGroup* group = newObject<BindGroup>(heapAllocator());
    group->layout = desc.layout;
    {
        MutexGuard guard(device->descriptorMutex);
        VkDescriptorSetAllocateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        info.descriptorSetCount = 1;
        info.pSetLayouts = &desc.layout->layout;
        VkResult result = VK_ERROR_OUT_OF_POOL_MEMORY;
        for (i32 i = static_cast<i32>(device->descriptorPools.size()) - 1; i >= 0 && result != VK_SUCCESS; --i) {
            info.descriptorPool = device->descriptorPools[static_cast<u32>(i)];
            result = vkAllocateDescriptorSets(device->device, &info, &group->set);
        }
        if (result != VK_SUCCESS) {
            VkDescriptorPool pool = newDescriptorPool(device);
            if (pool) {
                device->descriptorPools.push(pool);
                info.descriptorPool = pool;
                result = vkAllocateDescriptorSets(device->device, &info, &group->set);
            }
        }
        if (!vkCheck(device, result, "vkAllocateDescriptorSets")) {
            deleteObject(heapAllocator(), group);
            return nullptr;
        }
        group->pool = info.descriptorPool;
    }

    const u32 count = desc.entries.size();
    Array<VkWriteDescriptorSet> writes;
    Array<VkDescriptorBufferInfo> buffers;
    Array<VkDescriptorImageInfo> images;
    Array<VkWriteDescriptorSetAccelerationStructureKHR> accelWrites;
    Array<VkAccelerationStructureKHR> accelHandles;
    // Reserved up front: writes point into these arrays.
    buffers.reserve(count);
    images.reserve(count);
    accelWrites.reserve(count);
    accelHandles.reserve(count);
    for (const BindGroupEntry& entry : desc.entries) {
        const BindGroupLayoutEntry* layoutEntry = nullptr;
        for (const BindGroupLayoutEntry& e : desc.layout->entries) {
            if (e.binding == entry.binding) layoutEntry = &e;
        }
        NT_ASSERT(layoutEntry, "Bind group entry for a binding the layout does not have");
        if (!layoutEntry) continue;
        VkWriteDescriptorSet write{};
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet = group->set;
        write.dstBinding = entry.binding;
        write.dstArrayElement = entry.arrayElement;
        write.descriptorCount = 1;
        write.descriptorType = toVkDescriptorType(*layoutEntry);
        switch (layoutEntry->type) {
        case BindingType::UniformBuffer:
        case BindingType::StorageBuffer:
        case BindingType::ReadOnlyStorageBuffer:
            buffers.push({entry.buffer->buffer, entry.offset, entry.size ? entry.size : VK_WHOLE_SIZE});
            write.pBufferInfo = &buffers.back();
            break;
        case BindingType::SampledTexture:
            images.push({VK_NULL_HANDLE, entry.texture->view, VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL});
            write.pImageInfo = &images.back();
            break;
        case BindingType::StorageTexture:
            images.push({VK_NULL_HANDLE, entry.texture->view, VK_IMAGE_LAYOUT_GENERAL});
            write.pImageInfo = &images.back();
            break;
        case BindingType::InputAttachment:
            images.push({VK_NULL_HANDLE, entry.texture->view,
                         device->info.features.localRead ? VK_IMAGE_LAYOUT_RENDERING_LOCAL_READ_KHR : VK_IMAGE_LAYOUT_GENERAL});
            write.pImageInfo = &images.back();
            break;
        case BindingType::Sampler:
        case BindingType::ComparisonSampler:
            images.push({entry.sampler->sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED});
            write.pImageInfo = &images.back();
            break;
        case BindingType::AccelerationStructure: {
            accelHandles.push(entry.accelerationStructure->handle);
            VkWriteDescriptorSetAccelerationStructureKHR accel{};
            accel.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR;
            accel.accelerationStructureCount = 1;
            accel.pAccelerationStructures = &accelHandles.back();
            accelWrites.push(accel);
            write.pNext = &accelWrites.back();
            break;
        }
        }
        writes.push(write);
    }
    vkUpdateDescriptorSets(device->device, writes.size(), writes.data(), 0, nullptr);
    setDebugName(device, VK_OBJECT_TYPE_DESCRIPTOR_SET, reinterpret_cast<u64>(group->set), desc.debugName);
    return group;
}

void destroyBindGroup(Device* device, BindGroup* group) {
    if (group && group != &device->bindlessGroupObject) enqueueDeletion(device, DeletionKind::BindGroup, group);
}

// --- Deferred destruction ----------------------------------------------------------------------

void enqueueDeletion(Device* device, DeletionKind kind, void* object) {
    Deletion deletion;
    // Lists recorded but not yet submitted may use the object: wait until all of them are submitted (each on
    // its own at worst), and the uploads that may go before them.
    for (u32 q = 0; q < kQueueCount; ++q) {
        u32 open = 0;
        for (u32 other = 0; other < kQueueCount; ++other) { // queues may share a timeline
            if (device->queues[other].timeline == device->queues[q].timeline) open += device->openLists[other].load();
        }
        deletion.retire[q] = device->queues[q].submitted + (open > 0 ? open + 2 : 0);
    }
    deletion.kind = kind;
    deletion.object = object;
    MutexGuard guard(device->deletionMutex);
    device->deletions.push(deletion);
}

void destroyObjectNow(Device* device, DeletionKind kind, void* object) {
    VkDevice d = device->device;
    switch (kind) {
    case DeletionKind::Buffer: {
        Buffer* buffer = static_cast<Buffer*>(object);
        freeBindless(device, kBindlessBuffers, buffer->bindless);
        vkDestroyBuffer(d, buffer->buffer, nullptr);
        device->allocator.free(buffer->memory);
        deleteObject(heapAllocator(), buffer);
        break;
    }
    case DeletionKind::Texture: {
        Texture* texture = static_cast<Texture*>(object);
        if (texture->view) destroyObjectNow(device, DeletionKind::TextureView, texture->view);
        vkDestroyImage(d, texture->image, nullptr);
        device->allocator.free(texture->memory);
        deleteObject(heapAllocator(), texture);
        break;
    }
    case DeletionKind::TextureView: {
        TextureView* view = static_cast<TextureView*>(object);
        freeBindless(device, kBindlessTextures, view->bindlessTexture);
        freeBindless(device, kBindlessImages, view->bindlessImage);
        vkDestroyImageView(d, view->view, nullptr);
        deleteObject(heapAllocator(), view);
        break;
    }
    case DeletionKind::Sampler: {
        Sampler* sampler = static_cast<Sampler*>(object);
        freeBindless(device, kBindlessSamplers, sampler->bindless);
        vkDestroySampler(d, sampler->sampler, nullptr);
        deleteObject(heapAllocator(), sampler);
        break;
    }
    case DeletionKind::BindGroupLayout: {
        BindGroupLayout* layout = static_cast<BindGroupLayout*>(object);
        vkDestroyDescriptorSetLayout(d, layout->layout, nullptr);
        deleteObject(heapAllocator(), layout);
        break;
    }
    case DeletionKind::BindGroup: {
        BindGroup* group = static_cast<BindGroup*>(object);
        {
            MutexGuard guard(device->descriptorMutex);
            vkFreeDescriptorSets(d, group->pool, 1, &group->set);
        }
        deleteObject(heapAllocator(), group);
        break;
    }
    case DeletionKind::PipelineLayout: {
        PipelineLayout* layout = static_cast<PipelineLayout*>(object);
        vkDestroyPipelineLayout(d, layout->layout, nullptr);
        deleteObject(heapAllocator(), layout);
        break;
    }
    case DeletionKind::ShaderModule: {
        ShaderModule* module = static_cast<ShaderModule*>(object);
        vkDestroyShaderModule(d, module->module, nullptr);
        releaseShaderSource(module->source);
        deleteObject(heapAllocator(), module);
        break;
    }
    case DeletionKind::Pipeline: {
        Pipeline* pipeline = static_cast<Pipeline*>(object);
        forgetPipeline(device, pipeline);
        vkDestroyPipeline(d, pipeline->pipeline, nullptr);
        if (pipeline->sbt) destroyObjectNow(device, DeletionKind::Buffer, pipeline->sbt);
        deleteObject(heapAllocator(), pipeline);
        break;
    }
    case DeletionKind::QueryPool: {
        QueryPool* pool = static_cast<QueryPool*>(object);
        vkDestroyQueryPool(d, pool->pool, nullptr);
        deleteObject(heapAllocator(), pool);
        break;
    }
    case DeletionKind::AccelerationStructure: {
        AccelerationStructure* structure = static_cast<AccelerationStructure*>(object);
        if (vkDestroyAccelerationStructureKHR) vkDestroyAccelerationStructureKHR(d, structure->handle, nullptr);
        if (structure->buffer) destroyObjectNow(device, DeletionKind::Buffer, structure->buffer);
        deleteObject(heapAllocator(), structure);
        break;
    }
    }
}

void processDeletions(Device* device, bool all) {
    u64 completed[kQueueCount];
    for (u32 q = 0; q < kQueueCount; ++q) completed[q] = all ? kMaxU64 : completedValue(device, static_cast<QueueType>(q));
    Array<Deletion> ready;
    {
        MutexGuard guard(device->deletionMutex);
        u32 kept = 0;
        for (u32 i = 0; i < device->deletions.size(); ++i) {
            const Deletion& deletion = device->deletions[i];
            bool done = true;
            for (u32 q = 0; q < kQueueCount; ++q) done = done && deletion.retire[q] <= completed[q];
            if (done) {
                ready.push(deletion);
            } else {
                device->deletions[kept++] = deletion;
            }
        }
        device->deletions.resize(kept);
    }
    for (const Deletion& deletion : ready) destroyObjectNow(device, deletion.kind, deletion.object);
}

} // namespace nt::rhi
