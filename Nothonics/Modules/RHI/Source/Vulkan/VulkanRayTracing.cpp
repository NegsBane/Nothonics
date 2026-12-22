#include "VulkanInternal.h"

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::rhi {

using namespace vk;

namespace {

u64 alignUp(u64 value, u64 alignment) { return (value + alignment - 1) / alignment * alignment; }

VkBuildAccelerationStructureFlagsKHR buildFlags(bool allowUpdate, bool fastBuild) {
    VkBuildAccelerationStructureFlagsKHR flags =
        fastBuild ? VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR : VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR;
    if (allowUpdate) flags |= VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR;
    return flags;
}

// Geometry descriptions for a BLAS; addresses are zero when only sizes are wanted.
void describeGeometry(const BlasDesc& desc, bool withAddresses, Array<VkAccelerationStructureGeometryKHR>& geometries,
                      Array<VkAccelerationStructureBuildRangeInfoKHR>& ranges, Array<u32>& primitiveCounts) {
    for (const AccelerationStructureGeometry& g : desc.geometries) {
        VkAccelerationStructureGeometryKHR geometry{};
        geometry.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
        geometry.geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR;
        geometry.flags = g.opaque ? VK_GEOMETRY_OPAQUE_BIT_KHR : 0;
        VkAccelerationStructureGeometryTrianglesDataKHR& t = geometry.geometry.triangles;
        t.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR;
        t.vertexFormat = toVkFormat(g.vertexFormat);
        t.vertexStride = g.vertexStride;
        t.maxVertex = g.vertexCount ? g.vertexCount - 1 : 0;
        t.indexType = g.indices ? (g.indexType == IndexType::UInt16 ? VK_INDEX_TYPE_UINT16 : VK_INDEX_TYPE_UINT32) : VK_INDEX_TYPE_NONE_KHR;
        if (withAddresses) {
            t.vertexData.deviceAddress = g.vertices->address + g.vertexOffset;
            if (g.indices) t.indexData.deviceAddress = g.indices->address + g.indexOffset;
        }
        geometries.push(geometry);
        const u32 primitives = (g.indices ? g.indexCount : g.vertexCount) / 3;
        primitiveCounts.push(primitives);
        ranges.push({primitives, 0, 0, 0});
    }
}

VkAccelerationStructureGeometryKHR instanceGeometry(u64 address) {
    VkAccelerationStructureGeometryKHR geometry{};
    geometry.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
    geometry.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
    geometry.geometry.instances.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR;
    geometry.geometry.instances.arrayOfPointers = VK_FALSE;
    geometry.geometry.instances.data.deviceAddress = address;
    return geometry;
}

AccelerationStructure* createStructure(Device* device, bool top, const VkAccelerationStructureBuildSizesInfoKHR& sizes, bool allowUpdate,
                                       const char* name) {
    AccelerationStructure* structure = newObject<AccelerationStructure>(heapAllocator());
    structure->top = top;
    structure->allowUpdate = allowUpdate;
    structure->buildScratchSize = alignUp(sizes.buildScratchSize, device->scratchAlignment);
    structure->updateScratchSize = alignUp(sizes.updateScratchSize, device->scratchAlignment);
    BufferDesc bufferDesc;
    bufferDesc.size = sizes.accelerationStructureSize;
    bufferDesc.usage = BufferUsage::AccelerationStructureStorage;
    bufferDesc.debugName = name;
    structure->buffer = createBufferInternal(device, bufferDesc, MemoryUsage::GpuOnly);
    if (!structure->buffer) {
        deleteObject(heapAllocator(), structure);
        return nullptr;
    }
    VkAccelerationStructureCreateInfoKHR info{};
    info.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR;
    info.buffer = structure->buffer->buffer;
    info.size = sizes.accelerationStructureSize;
    info.type = top ? VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR : VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
    if (!vkCheck(device, vkCreateAccelerationStructureKHR(device->device, &info, nullptr, &structure->handle), "vkCreateAccelerationStructureKHR")) {
        destroyObjectNow(device, DeletionKind::Buffer, structure->buffer);
        deleteObject(heapAllocator(), structure);
        return nullptr;
    }
    VkAccelerationStructureDeviceAddressInfoKHR addressInfo{};
    addressInfo.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR;
    addressInfo.accelerationStructure = structure->handle;
    structure->address = vkGetAccelerationStructureDeviceAddressKHR(device->device, &addressInfo);
    setDebugName(device, VK_OBJECT_TYPE_ACCELERATION_STRUCTURE_KHR, reinterpret_cast<u64>(structure->handle), name);
    return structure;
}

} // namespace

AccelerationStructure* createBlas(Device* device, const BlasDesc& desc) {
    NT_ASSERT(vkCreateAccelerationStructureKHR, "Acceleration structures are not supported");
    Array<VkAccelerationStructureGeometryKHR> geometries;
    Array<VkAccelerationStructureBuildRangeInfoKHR> ranges;
    Array<u32> counts;
    describeGeometry(desc, false, geometries, ranges, counts);
    VkAccelerationStructureBuildGeometryInfoKHR build{};
    build.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
    build.type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
    build.flags = buildFlags(desc.allowUpdate, desc.preferFastBuild);
    build.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
    build.geometryCount = geometries.size();
    build.pGeometries = geometries.data();
    VkAccelerationStructureBuildSizesInfoKHR sizes{};
    sizes.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR;
    vkGetAccelerationStructureBuildSizesKHR(device->device, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &build, counts.data(), &sizes);
    return createStructure(device, false, sizes, desc.allowUpdate, desc.debugName);
}

AccelerationStructure* createTlas(Device* device, const TlasDesc& desc) {
    NT_ASSERT(vkCreateAccelerationStructureKHR, "Acceleration structures are not supported");
    VkAccelerationStructureGeometryKHR geometry = instanceGeometry(0);
    VkAccelerationStructureBuildGeometryInfoKHR build{};
    build.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
    build.type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
    build.flags = buildFlags(desc.allowUpdate, false);
    build.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
    build.geometryCount = 1;
    build.pGeometries = &geometry;
    VkAccelerationStructureBuildSizesInfoKHR sizes{};
    sizes.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR;
    vkGetAccelerationStructureBuildSizesKHR(device->device, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &build, &desc.maxInstances, &sizes);
    AccelerationStructure* structure = createStructure(device, true, sizes, desc.allowUpdate, desc.debugName);
    if (structure) structure->maxInstances = desc.maxInstances;
    return structure;
}

void destroyAccelerationStructure(Device* device, AccelerationStructure* structure) {
    if (structure) enqueueDeletion(device, DeletionKind::AccelerationStructure, structure);
}

u64 accelerationStructureAddress(const AccelerationStructure* structure) { return structure->address; }

u64 accelerationStructureScratchSize(const AccelerationStructure* structure, bool update) {
    return update ? structure->updateScratchSize : structure->buildScratchSize;
}

void cmdBuildBlas(CommandList* commands, AccelerationStructure* blas, const BlasDesc& desc, Buffer* scratch, u64 scratchOffset, bool update) {
    Device* device = commands->device;
    NT_ASSERT(scratchOffset % device->scratchAlignment == 0, "Scratch offset must be aligned (see accelerationStructureScratchSize)");
    Array<VkAccelerationStructureGeometryKHR> geometries;
    Array<VkAccelerationStructureBuildRangeInfoKHR> ranges;
    Array<u32> counts;
    describeGeometry(desc, true, geometries, ranges, counts);
    VkAccelerationStructureBuildGeometryInfoKHR build{};
    build.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
    build.type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
    build.flags = buildFlags(desc.allowUpdate, desc.preferFastBuild);
    build.mode = update ? VK_BUILD_ACCELERATION_STRUCTURE_MODE_UPDATE_KHR : VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
    build.srcAccelerationStructure = update ? blas->handle : VK_NULL_HANDLE;
    build.dstAccelerationStructure = blas->handle;
    build.geometryCount = geometries.size();
    build.pGeometries = geometries.data();
    build.scratchData.deviceAddress = scratch->address + scratchOffset;
    const VkAccelerationStructureBuildRangeInfoKHR* rangePointer = ranges.data();
    vkCmdBuildAccelerationStructuresKHR(commands->commandBuffer, 1, &build, &rangePointer);
}

void cmdBuildTlas(CommandList* commands, AccelerationStructure* tlas, Buffer* instances, u64 instanceOffset, u32 instanceCount, Buffer* scratch,
                  u64 scratchOffset, bool update) {
    Device* device = commands->device;
    NT_ASSERT(scratchOffset % device->scratchAlignment == 0, "Scratch offset must be aligned");
    NT_ASSERT(instanceCount <= tlas->maxInstances, "More instances than the TLAS was created for");
    VkAccelerationStructureGeometryKHR geometry = instanceGeometry(instances->address + instanceOffset);
    VkAccelerationStructureBuildGeometryInfoKHR build{};
    build.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
    build.type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
    build.flags = buildFlags(tlas->allowUpdate, false);
    build.mode = update ? VK_BUILD_ACCELERATION_STRUCTURE_MODE_UPDATE_KHR : VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
    build.srcAccelerationStructure = update ? tlas->handle : VK_NULL_HANDLE;
    build.dstAccelerationStructure = tlas->handle;
    build.geometryCount = 1;
    build.pGeometries = &geometry;
    build.scratchData.deviceAddress = scratch->address + scratchOffset;
    const VkAccelerationStructureBuildRangeInfoKHR range{instanceCount, 0, 0, 0};
    const VkAccelerationStructureBuildRangeInfoKHR* rangePointer = &range;
    vkCmdBuildAccelerationStructuresKHR(commands->commandBuffer, 1, &build, &rangePointer);
}

void cmdAccelerationStructureBarrier(CommandList* commands) {
    VkMemoryBarrier2 barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
    barrier.srcStageMask = VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR;
    barrier.srcAccessMask = VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR;
    barrier.dstStageMask = VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    barrier.dstAccessMask = VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR | VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR;
    if (commands->queue == QueueType::Graphics) barrier.dstStageMask |= VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT;
    if (commands->device->info.features.rayTracingPipeline) barrier.dstStageMask |= VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR;
    barrier.srcStageMask |= barrier.dstStageMask;
    VkDependencyInfo dependency{};
    dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    dependency.memoryBarrierCount = 1;
    dependency.pMemoryBarriers = &barrier;
    vkCmdPipelineBarrier2(commands->commandBuffer, &dependency);
}

// --- Ray tracing pipelines -----------------------------------------------------------------------

Pipeline* createRayTracingPipeline(Device* device, const RayTracingPipelineDesc& desc) {
    NT_ASSERT(vkCreateRayTracingPipelinesKHR, "Ray tracing pipelines are not supported");
    NT_ASSERT(desc.layout && desc.rayGen, "A ray tracing pipeline needs a layout and a ray generation shader");
    Array<VkPipelineShaderStageCreateInfo> stages;
    Array<VkRayTracingShaderGroupCreateInfoKHR> groups;
    auto addStage = [&](const ShaderModule* module) {
        VkPipelineShaderStageCreateInfo stage{};
        stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stage.stage = static_cast<VkShaderStageFlagBits>(toVkStages(module->stage));
        stage.module = module->module;
        stage.pName = module->entryPoint.cStr();
        stages.push(stage);
        return stages.size() - 1;
    };
    auto generalGroup = [&](u32 stage) {
        VkRayTracingShaderGroupCreateInfoKHR group{};
        group.sType = VK_STRUCTURE_TYPE_RAY_TRACING_SHADER_GROUP_CREATE_INFO_KHR;
        group.type = VK_RAY_TRACING_SHADER_GROUP_TYPE_GENERAL_KHR;
        group.generalShader = stage;
        group.closestHitShader = VK_SHADER_UNUSED_KHR;
        group.anyHitShader = VK_SHADER_UNUSED_KHR;
        group.intersectionShader = VK_SHADER_UNUSED_KHR;
        groups.push(group);
    };
    generalGroup(addStage(desc.rayGen));
    for (const ShaderModule* miss : desc.missShaders) generalGroup(addStage(miss));
    for (const HitGroup& hit : desc.hitGroups) {
        VkRayTracingShaderGroupCreateInfoKHR group{};
        group.sType = VK_STRUCTURE_TYPE_RAY_TRACING_SHADER_GROUP_CREATE_INFO_KHR;
        group.type = hit.intersection ? VK_RAY_TRACING_SHADER_GROUP_TYPE_PROCEDURAL_HIT_GROUP_KHR
                                      : VK_RAY_TRACING_SHADER_GROUP_TYPE_TRIANGLES_HIT_GROUP_KHR;
        group.generalShader = VK_SHADER_UNUSED_KHR;
        group.closestHitShader = hit.closestHit ? addStage(hit.closestHit) : VK_SHADER_UNUSED_KHR;
        group.anyHitShader = hit.anyHit ? addStage(hit.anyHit) : VK_SHADER_UNUSED_KHR;
        group.intersectionShader = hit.intersection ? addStage(hit.intersection) : VK_SHADER_UNUSED_KHR;
        groups.push(group);
    }

    VkRayTracingPipelineCreateInfoKHR info{};
    info.sType = VK_STRUCTURE_TYPE_RAY_TRACING_PIPELINE_CREATE_INFO_KHR;
    info.stageCount = stages.size();
    info.pStages = stages.data();
    info.groupCount = groups.size();
    info.pGroups = groups.data();
    info.maxPipelineRayRecursionDepth = desc.maxRecursionDepth;
    info.layout = desc.layout->layout;
    Pipeline* pipeline = newObject<Pipeline>(heapAllocator());
    pipeline->layout = desc.layout;
    pipeline->bindPoint = VK_PIPELINE_BIND_POINT_RAY_TRACING_KHR;
    if (!vkCheck(device, vkCreateRayTracingPipelinesKHR(device->device, VK_NULL_HANDLE, device->pipelineCache, 1, &info, nullptr, &pipeline->pipeline),
                 "vkCreateRayTracingPipelinesKHR")) {
        deleteObject(heapAllocator(), pipeline);
        return nullptr;
    }
    setDebugName(device, VK_OBJECT_TYPE_PIPELINE, reinterpret_cast<u64>(pipeline->pipeline), desc.debugName);

    // Shader binding table: [raygen][miss...][hit...], each region base-aligned.
    const u32 handleSize = device->shaderGroupHandleSize;
    const u64 handleStride = alignUp(handleSize, device->shaderGroupHandleAlignment);
    const u64 base = device->shaderGroupBaseAlignment;
    const u32 missCount = desc.missShaders.size();
    const u32 hitCount = desc.hitGroups.size();
    const u64 rayGenSize = alignUp(handleStride, base);
    const u64 missSize = alignUp(handleStride * missCount, base);
    const u64 hitSize = alignUp(handleStride * hitCount, base);
    Array<u8> handles;
    handles.resize(groups.size() * handleSize);
    vkCheck(device, vkGetRayTracingShaderGroupHandlesKHR(device->device, pipeline->pipeline, 0, groups.size(), handles.size(), handles.data()),
            "vkGetRayTracingShaderGroupHandlesKHR");
    BufferDesc sbtDesc;
    sbtDesc.size = rayGenSize + missSize + hitSize + base; // + base for aligning the start
    sbtDesc.usage = BufferUsage::ShaderBindingTable;
    sbtDesc.memory = MemoryType::Upload;
    sbtDesc.debugName = "Shader binding table";
    pipeline->sbt = createBufferInternal(device, sbtDesc, MemoryUsage::Upload);
    if (!pipeline->sbt) {
        destroyObjectNow(device, DeletionKind::Pipeline, pipeline);
        return nullptr;
    }
    const u64 start = alignUp(pipeline->sbt->address, base);
    u8* mapped = static_cast<u8*>(pipeline->sbt->memory.mapped) + (start - pipeline->sbt->address);
    __builtin_memcpy(mapped, handles.data(), handleSize);
    for (u32 i = 0; i < missCount; ++i) __builtin_memcpy(mapped + rayGenSize + i * handleStride, handles.data() + (1 + i) * handleSize, handleSize);
    for (u32 i = 0; i < hitCount; ++i) {
        __builtin_memcpy(mapped + rayGenSize + missSize + i * handleStride, handles.data() + (1 + missCount + i) * handleSize, handleSize);
    }
    flushBuffer(device, pipeline->sbt);
    pipeline->rayGenRegion = {start, rayGenSize, rayGenSize};
    pipeline->missRegion = {missCount ? start + rayGenSize : 0, handleStride, missCount ? missSize : 0};
    pipeline->hitRegion = {hitCount ? start + rayGenSize + missSize : 0, handleStride, hitCount ? hitSize : 0};
    recordPipeline(device, pipeline, desc);
    return pipeline;
}

void cmdTraceRays(CommandList* commands, u32 width, u32 height, u32 depth) {
    Pipeline* pipeline = commands->pipeline;
    NT_ASSERT(pipeline && pipeline->sbt, "Bind a ray tracing pipeline before cmdTraceRays");
    vkCmdTraceRaysKHR(commands->commandBuffer, &pipeline->rayGenRegion, &pipeline->missRegion, &pipeline->hitRegion, &pipeline->callableRegion,
                      width, height, depth);
}

} // namespace nt::rhi
