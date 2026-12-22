#include "VulkanInternal.h"

#include <Nothonics/Core/Allocator.h>

namespace nt::rhi {

using namespace vk;

namespace {

VkShaderStageFlagBits toVkStage(ShaderStage stage) { return static_cast<VkShaderStageFlagBits>(toVkStages(stage)); }

VkBlendFactor toVkBlendFactor(BlendFactor f) {
    switch (f) {
    case BlendFactor::Zero: return VK_BLEND_FACTOR_ZERO;
    case BlendFactor::One: return VK_BLEND_FACTOR_ONE;
    case BlendFactor::SrcColor: return VK_BLEND_FACTOR_SRC_COLOR;
    case BlendFactor::OneMinusSrcColor: return VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
    case BlendFactor::DstColor: return VK_BLEND_FACTOR_DST_COLOR;
    case BlendFactor::OneMinusDstColor: return VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR;
    case BlendFactor::SrcAlpha: return VK_BLEND_FACTOR_SRC_ALPHA;
    case BlendFactor::OneMinusSrcAlpha: return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    case BlendFactor::DstAlpha: return VK_BLEND_FACTOR_DST_ALPHA;
    case BlendFactor::OneMinusDstAlpha: return VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA;
    }
    return VK_BLEND_FACTOR_ONE;
}

VkBlendOp toVkBlendOp(BlendOp op) {
    switch (op) {
    case BlendOp::Add: return VK_BLEND_OP_ADD;
    case BlendOp::Subtract: return VK_BLEND_OP_SUBTRACT;
    case BlendOp::ReverseSubtract: return VK_BLEND_OP_REVERSE_SUBTRACT;
    case BlendOp::Min: return VK_BLEND_OP_MIN;
    case BlendOp::Max: return VK_BLEND_OP_MAX;
    }
    return VK_BLEND_OP_ADD;
}

VkPrimitiveTopology toVkTopology(PrimitiveTopology t) {
    switch (t) {
    case PrimitiveTopology::TriangleList: return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    case PrimitiveTopology::TriangleStrip: return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
    case PrimitiveTopology::LineList: return VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
    case PrimitiveTopology::LineStrip: return VK_PRIMITIVE_TOPOLOGY_LINE_STRIP;
    case PrimitiveTopology::PointList: return VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
    }
    return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
}

// Specialization data shared by every stage of a pipeline (ids a stage lacks are ignored).
struct Specialization {
    VkSpecializationMapEntry entries[32];
    u32 values[32];
    VkSpecializationInfo info{};
    explicit Specialization(Span<const SpecializationConstant> constants) {
        NT_ASSERT(constants.size() <= 32, "Too many specialization constants");
        for (u32 i = 0; i < constants.size(); ++i) {
            entries[i] = {constants[i].id, i * 4, 4};
            values[i] = constants[i].bits;
        }
        info.mapEntryCount = constants.size();
        info.pMapEntries = entries;
        info.dataSize = constants.size() * 4;
        info.pData = values;
    }
    const VkSpecializationInfo* get() const { return info.mapEntryCount ? &info : nullptr; }
};

VkPipelineShaderStageCreateInfo stageInfo(const ShaderModule* module, const VkSpecializationInfo* specialization = nullptr) {
    VkPipelineShaderStageCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    info.stage = toVkStage(module->stage);
    info.module = module->module;
    info.pName = module->entryPoint.cStr();
    info.pSpecializationInfo = specialization;
    return info;
}

// Debug builds check that each shader's bindings exist in the layout with a matching type.
void checkLayout([[maybe_unused]] const PipelineLayout* layout, [[maybe_unused]] const ShaderModule* module, [[maybe_unused]] const char* name) {
#if NT_BUILD_DEBUG
    if (String error; module && !validateLayout(layout, module, name, error)) NT_LOG_ERROR(kLog, "%s", error.cStr());
#endif
}

} // namespace

bool validateLayout(const PipelineLayout* layout, const ShaderModule* module, const char* name, String& error) {
    if (!module->reflected) return true;
    const ShaderReflection& r = module->reflection;
    const char* pipeline = name && *name ? name : "?";
    if (r.pushConstantSize > layout->pushConstantSize) {
        error = String::format("Pipeline %s: shader %s reads %u bytes of push constants; the layout has %u", pipeline, r.entryPoint.cStr(),
                               r.pushConstantSize, layout->pushConstantSize);
        return false;
    }
    for (const ReflectedBinding& b : r.bindings) {
        if (b.set >= layout->groupCount || !layout->groups[b.set]) {
            error = String::format("Pipeline %s: shader %s uses set %u, which the layout lacks", pipeline, r.entryPoint.cStr(), b.set);
            return false;
        }
        const BindGroupLayout* group = layout->groups[b.set];
        if (group->bindless) continue;
        bool found = false;
        for (const BindGroupLayoutEntry& e : group->entries) {
            if (e.binding != b.binding) continue;
            found = true;
            const bool storage = b.type == BindingType::StorageBuffer || b.type == BindingType::ReadOnlyStorageBuffer;
            const bool layoutStorage = e.type == BindingType::StorageBuffer || e.type == BindingType::ReadOnlyStorageBuffer;
            const bool sampler = b.type == BindingType::Sampler && e.type == BindingType::ComparisonSampler;
            if (e.type != b.type && !(storage && layoutStorage) && !sampler) {
                error = String::format("Pipeline %s: binding %u.%u (%s) type differs between shader and layout", pipeline, b.set, b.binding,
                                       b.name.cStr());
                return false;
            }
        }
        if (!found) {
            error = String::format("Pipeline %s: binding %u.%u (%s) is not in the layout", pipeline, b.set, b.binding, b.name.cStr());
            return false;
        }
    }
    return true;
}

// --- Shader modules ----------------------------------------------------------------------------

ShaderModule* createShaderModule(Device* device, const ShaderModuleDesc& desc) {
    NT_ASSERT(desc.code.data && desc.code.size % 4 == 0, "SPIR-V must be a whole number of words");
    ShaderModule* module = newObject<ShaderModule>(heapAllocator());
#if NT_ENABLE_SHADER_RELOAD
    module->source = acquireShaderSource(device, desc.code); // perhaps newer than the program's
    const Span<const u32> words = module->source->words;
#else
    const Span<const u32> words(static_cast<const u32*>(desc.code.data), desc.code.size / 4);
#endif
    VkShaderModuleCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    info.codeSize = words.size() * 4;
    info.pCode = words.data();
    module->stage = desc.stage != ShaderStage::None ? desc.stage : desc.code.stage;
    module->entryPoint = desc.entryPoint ? desc.entryPoint : desc.code.entryPoint;
    if (!vkCheck(device, vkCreateShaderModule(device->device, &info, nullptr, &module->module), "vkCreateShaderModule")) {
        releaseShaderSource(module->source);
        deleteObject(heapAllocator(), module);
        return nullptr;
    }
    module->reflected = reflectSpirv(words, module->entryPoint.cStr(), module->reflection);
    if (module->reflected && module->reflection.stage != ShaderStage::None && module->reflection.stage != module->stage) {
        NT_LOG_WARNING(kLog, "Shader %s: declared stage differs from the SPIR-V entry point's", desc.debugName ? desc.debugName : "?");
    }
    setDebugName(device, VK_OBJECT_TYPE_SHADER_MODULE, reinterpret_cast<u64>(module->module), desc.debugName);
    return module;
}

ShaderModule* createShaderModule(Device* device, const ShaderCode& code, const char* debugName) {
    ShaderModuleDesc desc;
    desc.code = code;
    desc.debugName = debugName;
    return createShaderModule(device, desc);
}

void destroyShaderModule(Device* device, ShaderModule* module) {
    if (module) enqueueDeletion(device, DeletionKind::ShaderModule, module);
}

const ShaderReflection* shaderReflection(const ShaderModule* module) { return module->reflected ? &module->reflection : nullptr; }

// --- Layouts -----------------------------------------------------------------------------------

PipelineLayout* createPipelineLayout(Device* device, const PipelineLayoutDesc& desc) {
    NT_ASSERT(desc.bindGroupLayouts.size() <= kMaxBindGroups, "Too many bind groups");
    VkDescriptorSetLayout sets[kMaxBindGroups]{};
    for (u32 i = 0; i < desc.bindGroupLayouts.size(); ++i) {
        NT_ASSERT(desc.bindGroupLayouts[i], "Bind group layouts must not have gaps");
        sets[i] = desc.bindGroupLayouts[i]->layout;
    }
    NT_ASSERT(desc.pushConstantSize <= device->info.limits.maxPushConstantSize, "Push constants exceed the device limit");
    const VkPushConstantRange range{VK_SHADER_STAGE_ALL, 0, desc.pushConstantSize};
    VkPipelineLayoutCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    info.setLayoutCount = desc.bindGroupLayouts.size();
    info.pSetLayouts = sets;
    info.pushConstantRangeCount = desc.pushConstantSize ? 1 : 0;
    info.pPushConstantRanges = &range;
    PipelineLayout* layout = newObject<PipelineLayout>(heapAllocator());
    layout->pushConstantSize = desc.pushConstantSize;
    layout->groupCount = desc.bindGroupLayouts.size();
    for (u32 i = 0; i < desc.bindGroupLayouts.size(); ++i) layout->groups[i] = desc.bindGroupLayouts[i];
    if (!vkCheck(device, vkCreatePipelineLayout(device->device, &info, nullptr, &layout->layout), "vkCreatePipelineLayout")) {
        deleteObject(heapAllocator(), layout);
        return nullptr;
    }
    setDebugName(device, VK_OBJECT_TYPE_PIPELINE_LAYOUT, reinterpret_cast<u64>(layout->layout), desc.debugName);
    return layout;
}

void destroyPipelineLayout(Device* device, PipelineLayout* layout) {
    if (layout) enqueueDeletion(device, DeletionKind::PipelineLayout, layout);
}

// --- Graphics pipelines ------------------------------------------------------------------------

Pipeline* createGraphicsPipeline(Device* device, const GraphicsPipelineDesc& desc) {
    NT_ASSERT(desc.layout, "GraphicsPipelineDesc::layout is required");
    NT_ASSERT((desc.vertex != nullptr) != (desc.mesh != nullptr), "A graphics pipeline needs a vertex shader or a mesh shader");
    NT_ASSERT(desc.colorTargets.size() <= kMaxColorAttachments, "Too many color targets");

    const Specialization specialization(desc.constants);
    VkPipelineShaderStageCreateInfo stages[4];
    u32 stageCount = 0;
    const ShaderModule* const shaderList[] = {desc.task, desc.mesh, desc.vertex, desc.fragment};
    for (const ShaderModule* module : shaderList) {
        if (module) stages[stageCount++] = stageInfo(module, specialization.get());
    }

    VkVertexInputBindingDescription bindings[kMaxVertexBuffers];
    VkVertexInputAttributeDescription attributes[32];
    u32 attributeCount = 0;
    for (u32 b = 0; b < desc.vertexBuffers.size(); ++b) {
        const VertexBufferLayout& layout = desc.vertexBuffers[b];
        bindings[b] = {b, layout.stride, layout.perInstance ? VK_VERTEX_INPUT_RATE_INSTANCE : VK_VERTEX_INPUT_RATE_VERTEX};
        for (const VertexAttribute& a : layout.attributes) {
            NT_ASSERT(attributeCount < 32, "Too many vertex attributes");
            attributes[attributeCount++] = {a.location, b, toVkFormat(a.format), a.offset};
        }
    }
    VkPipelineVertexInputStateCreateInfo vertexInput{};
    vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertexInput.vertexBindingDescriptionCount = desc.vertexBuffers.size();
    vertexInput.pVertexBindingDescriptions = bindings;
    vertexInput.vertexAttributeDescriptionCount = attributeCount;
    vertexInput.pVertexAttributeDescriptions = attributes;

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = toVkTopology(desc.topology);

    VkPipelineViewportStateCreateInfo viewport{};
    viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewport.viewportCount = 1;
    viewport.scissorCount = 1;

    VkPipelineRasterizationStateCreateInfo raster{};
    raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    raster.polygonMode = desc.wireframe && device->info.features.wireframe ? VK_POLYGON_MODE_LINE : VK_POLYGON_MODE_FILL;
    raster.cullMode = desc.cull == CullMode::None ? VK_CULL_MODE_NONE : desc.cull == CullMode::Front ? VK_CULL_MODE_FRONT_BIT : VK_CULL_MODE_BACK_BIT;
    raster.frontFace = desc.frontFace == FrontFace::CounterClockwise ? VK_FRONT_FACE_COUNTER_CLOCKWISE : VK_FRONT_FACE_CLOCKWISE;
    raster.depthClampEnable = desc.depth.clamp && device->info.features.depthClamp;
    raster.depthBiasEnable = desc.depth.biasConstant != 0.0f || desc.depth.biasSlope != 0.0f;
    raster.depthBiasConstantFactor = desc.depth.biasConstant;
    raster.depthBiasSlopeFactor = desc.depth.biasSlope;
    raster.depthBiasClamp = desc.depth.biasClamp;
    raster.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo multisample{};
    multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisample.rasterizationSamples = static_cast<VkSampleCountFlagBits>(desc.sampleCount);
    multisample.alphaToCoverageEnable = desc.alphaToCoverage;

    VkPipelineDepthStencilStateCreateInfo depth{};
    depth.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depth.depthTestEnable = desc.depth.test;
    depth.depthWriteEnable = desc.depth.write;
    depth.depthCompareOp = toVkCompare(desc.depth.compare);

    VkPipelineColorBlendAttachmentState blends[kMaxColorAttachments]{};
    VkFormat colorFormats[kMaxColorAttachments]{};
    for (u32 i = 0; i < desc.colorTargets.size(); ++i) {
        const BlendState& b = desc.colorTargets[i].blend;
        colorFormats[i] = toVkFormat(desc.colorTargets[i].format);
        blends[i].blendEnable = b.enable;
        blends[i].srcColorBlendFactor = toVkBlendFactor(b.srcColor);
        blends[i].dstColorBlendFactor = toVkBlendFactor(b.dstColor);
        blends[i].colorBlendOp = toVkBlendOp(b.colorOp);
        blends[i].srcAlphaBlendFactor = toVkBlendFactor(b.srcAlpha);
        blends[i].dstAlphaBlendFactor = toVkBlendFactor(b.dstAlpha);
        blends[i].alphaBlendOp = toVkBlendOp(b.alphaOp);
        blends[i].colorWriteMask = b.writeMask;
    }
    VkPipelineColorBlendStateCreateInfo blend{};
    blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    blend.attachmentCount = desc.colorTargets.size();
    blend.pAttachments = blends;

    const VkDynamicState dynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic{};
    dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamic.dynamicStateCount = NT_ARRAY_COUNT(dynamicStates);
    dynamic.pDynamicStates = dynamicStates;

    VkPipelineRenderingCreateInfo rendering{};
    rendering.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    rendering.colorAttachmentCount = desc.colorTargets.size();
    rendering.pColorAttachmentFormats = colorFormats;
    if (desc.depth.format != Format::Undefined) {
        rendering.depthAttachmentFormat = toVkFormat(desc.depth.format);
        if (hasStencil(desc.depth.format)) rendering.stencilAttachmentFormat = rendering.depthAttachmentFormat;
    }

    for (const ShaderModule* module : shaderList) checkLayout(desc.layout, module, desc.debugName);
    VkGraphicsPipelineCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    info.pNext = &rendering;
    info.stageCount = stageCount;
    info.pStages = stages;
    info.pVertexInputState = desc.mesh ? nullptr : &vertexInput;
    info.pInputAssemblyState = desc.mesh ? nullptr : &inputAssembly;
    info.pViewportState = &viewport;
    info.pRasterizationState = &raster;
    info.pMultisampleState = &multisample;
    info.pDepthStencilState = &depth;
    info.pColorBlendState = &blend;
    info.pDynamicState = &dynamic;
    info.layout = desc.layout->layout;

    Pipeline* pipeline = newObject<Pipeline>(heapAllocator());
    pipeline->layout = desc.layout;
    pipeline->bindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    if (!vkCheck(device, vkCreateGraphicsPipelines(device->device, device->pipelineCache, 1, &info, nullptr, &pipeline->pipeline),
                 "vkCreateGraphicsPipelines")) {
        deleteObject(heapAllocator(), pipeline);
        return nullptr;
    }
    setDebugName(device, VK_OBJECT_TYPE_PIPELINE, reinterpret_cast<u64>(pipeline->pipeline), desc.debugName);
    recordPipeline(device, pipeline, desc);
    return pipeline;
}

Pipeline* createComputePipeline(Device* device, const ComputePipelineDesc& desc) {
    NT_ASSERT(desc.layout && desc.compute, "ComputePipelineDesc needs a layout and a compute shader");
    checkLayout(desc.layout, desc.compute, desc.debugName);
    VkComputePipelineCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    const Specialization specialization(desc.constants);
    info.stage = stageInfo(desc.compute, specialization.get());
    info.layout = desc.layout->layout;
    Pipeline* pipeline = newObject<Pipeline>(heapAllocator());
    pipeline->layout = desc.layout;
    pipeline->bindPoint = VK_PIPELINE_BIND_POINT_COMPUTE;
    if (!vkCheck(device, vkCreateComputePipelines(device->device, device->pipelineCache, 1, &info, nullptr, &pipeline->pipeline),
                 "vkCreateComputePipelines")) {
        deleteObject(heapAllocator(), pipeline);
        return nullptr;
    }
    setDebugName(device, VK_OBJECT_TYPE_PIPELINE, reinterpret_cast<u64>(pipeline->pipeline), desc.debugName);
    recordPipeline(device, pipeline, desc);
    return pipeline;
}

void destroyPipeline(Device* device, Pipeline* pipeline) {
    if (!pipeline) return;
    forgetPipeline(device, pipeline);
    enqueueDeletion(device, DeletionKind::Pipeline, pipeline);
}

} // namespace nt::rhi
