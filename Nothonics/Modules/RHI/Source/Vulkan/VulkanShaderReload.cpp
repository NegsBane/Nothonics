// Which shaders and pipelines there are, and how to make the pipelines again with other code.

#include "VulkanInternal.h"

#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Hash.h>
#include <Nothonics/RHI/ShaderReload.h>

#if NT_ENABLE_SHADER_RELOAD

namespace nt::rhi {

using namespace vk;

namespace {

PipelineRecord::Stage stageOf(const ShaderModule* module) {
    PipelineRecord::Stage stage;
    if (!module) return stage;
    stage.source = module->source;
    stage.entryPoint = module->entryPoint;
    stage.stage = module->stage;
    module->source->references.fetchAdd(1);
    return stage;
}

void addRecord(Device* device, Pipeline* pipeline, PipelineRecord* record) {
    pipeline->record = record;
    MutexGuard guard(device->reloadMutex);
    record->index = device->recordedPipelines.size();
    device->recordedPipelines.push(pipeline);
}

template <typename T>
Array<T> copyOf(Span<const T> values) {
    Array<T> copy;
    for (const T& value : values) copy.push(value);
    return copy;
}

} // namespace

// The code of a module. That of the same recipe is kept once, so that it can be replaced.
ShaderSource* acquireShaderSource(Device* device, const ShaderCode& code) {
    const u64 hash = hash64(code.data, code.size);
    const u32* words = static_cast<const u32*>(code.data);
    MutexGuard guard(device->reloadMutex);
    ShaderSource* source = nullptr;
    if (code.recipe) {
        for (ShaderSource* s : device->shaderSources) {
            if (s->recipe == StringView(code.recipe)) source = s;
        }
    }
    if (!source) {
        source = newObject<ShaderSource>(heapAllocator());
        if (code.recipe) {
            source->recipe = code.recipe;
            device->shaderSources.push(source);
            source->references.store(1); // the device's
        }
    }
    source->references.fetchAdd(1);
    // The first time, or the program itself has been built again meanwhile (hot reloading of code).
    if (source->builtHash != hash || source->words.empty()) {
        source->builtHash = hash;
        source->words.clear();
        for (usize i = 0; i < code.size / 4; ++i) source->words.push(words[i]);
    }
    return source;
}

void releaseShaderSource(ShaderSource* source) {
    if (source && source->references.fetchSub(1) == 1) deleteObject(heapAllocator(), source);
}

void recordPipeline(Device* device, Pipeline* pipeline, const GraphicsPipelineDesc& desc) {
    PipelineRecord* r = newObject<PipelineRecord>(heapAllocator());
    r->graphics = desc;
    r->stages.pushAll(stageOf(desc.task), stageOf(desc.mesh), stageOf(desc.vertex), stageOf(desc.fragment));
    r->vertexBuffers = copyOf(desc.vertexBuffers);
    r->colorTargets = copyOf(desc.colorTargets);
    r->constants = copyOf(desc.constants);
    for (const VertexBufferLayout& buffer : desc.vertexBuffers) r->attributes.push(copyOf(buffer.attributes));
    r->name = desc.debugName ? desc.debugName : "";
    addRecord(device, pipeline, r);
}

void recordPipeline(Device* device, Pipeline* pipeline, const ComputePipelineDesc& desc) {
    PipelineRecord* r = newObject<PipelineRecord>(heapAllocator());
    r->stages.push(stageOf(desc.compute));
    r->constants = copyOf(desc.constants);
    r->name = desc.debugName ? desc.debugName : "";
    addRecord(device, pipeline, r);
}

void recordPipeline(Device* device, Pipeline* pipeline, const RayTracingPipelineDesc& desc) {
    PipelineRecord* r = newObject<PipelineRecord>(heapAllocator());
    r->stages.push(stageOf(desc.rayGen));
    for (const ShaderModule* miss : desc.missShaders) r->stages.push(stageOf(miss));
    for (const HitGroup& hit : desc.hitGroups) r->stages.pushAll(stageOf(hit.closestHit), stageOf(hit.anyHit), stageOf(hit.intersection));
    r->missShaders = desc.missShaders.size();
    r->maxRecursionDepth = desc.maxRecursionDepth;
    r->name = desc.debugName ? desc.debugName : "";
    addRecord(device, pipeline, r);
}

void forgetPipeline(Device* device, Pipeline* pipeline) {
    PipelineRecord* record = pipeline->record;
    if (!record) return;
    {
        MutexGuard guard(device->reloadMutex);
        device->recordedPipelines.removeAtSwap(record->index);
        if (record->index < device->recordedPipelines.size()) device->recordedPipelines[record->index]->record->index = record->index;
    }
    for (const PipelineRecord::Stage& stage : record->stages) releaseShaderSource(stage.source);
    deleteObject(heapAllocator(), record);
    pipeline->record = nullptr;
}

void destroyShaderSources(Device* device) {
    for (ShaderSource* source : device->shaderSources) releaseShaderSource(source);
    device->shaderSources.clear();
}

u32 shaderRecipeCount(const Device* device) { return device->shaderSources.size(); }
const String& shaderRecipe(const Device* device, u32 index) { return device->shaderSources[index]->recipe; }

namespace {

// The same pipeline from the present code of its shaders.
Pipeline* createAgain(Device* device, const Pipeline* old, String& error) {
    const PipelineRecord& r = *old->record;
    Array<ShaderModule*> modules;
    bool good = true;
    for (const PipelineRecord::Stage& stage : r.stages) {
        ShaderModule* module = nullptr;
        if (stage.source) {
            module = newObject<ShaderModule>(heapAllocator());
            module->stage = stage.stage;
            module->entryPoint = stage.entryPoint;
            module->source = stage.source;
            stage.source->references.fetchAdd(1);
            VkShaderModuleCreateInfo info{};
            info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
            info.codeSize = stage.source->words.size() * 4;
            info.pCode = stage.source->words.data();
            good = vkCheck(device, vkCreateShaderModule(device->device, &info, nullptr, &module->module), "vkCreateShaderModule") && good;
            module->reflected = reflectSpirv(stage.source->words, module->entryPoint.cStr(), module->reflection);
            good = module->reflected && validateLayout(old->layout, module, r.name.cStr(), error) && good;
        }
        modules.push(module);
    }
    Pipeline* created = nullptr;
    if (good && old->bindPoint == VK_PIPELINE_BIND_POINT_GRAPHICS) {
        Array<VertexBufferLayout> buffers = copyOf(Span<const VertexBufferLayout>(r.vertexBuffers));
        for (u32 i = 0; i < buffers.size(); ++i) buffers[i].attributes = r.attributes[i];
        GraphicsPipelineDesc desc = r.graphics;
        desc.layout = old->layout;
        desc.task = modules[0];
        desc.mesh = modules[1];
        desc.vertex = modules[2];
        desc.fragment = modules[3];
        desc.vertexBuffers = buffers;
        desc.colorTargets = r.colorTargets;
        desc.constants = r.constants;
        desc.debugName = r.name.cStr();
        created = createGraphicsPipeline(device, desc);
    } else if (good && old->bindPoint == VK_PIPELINE_BIND_POINT_COMPUTE) {
        created = createComputePipeline(device, {old->layout, modules[0], r.name.cStr(), r.constants});
    } else if (good) {
        Array<HitGroup> hitGroups;
        for (u32 i = 1 + r.missShaders; i < modules.size(); i += 3) hitGroups.push({modules[i], modules[i + 1], modules[i + 2]});
        RayTracingPipelineDesc desc;
        desc.layout = old->layout;
        desc.rayGen = modules[0];
        desc.missShaders = Span<ShaderModule* const>(modules.data() + 1, r.missShaders);
        desc.hitGroups = hitGroups;
        desc.maxRecursionDepth = r.maxRecursionDepth;
        desc.debugName = r.name.cStr();
        created = createRayTracingPipeline(device, desc);
    }
    for (ShaderModule* module : modules) {
        if (module) destroyObjectNow(device, DeletionKind::ShaderModule, module);
    }
    if (!created && error.empty()) error = String::format("Pipeline %s: the driver does not take the new code", r.name.cStr());
    return created;
}

} // namespace

bool replaceShaders(Device* device, Span<const ShaderReplacement> shaders, String& error) {
    error.clear();
    Array<ShaderSource*> sources;
    Array<Array<u32>> before;
    for (const ShaderReplacement& shader : shaders) {
        NT_ASSERT(shader.recipe < device->shaderSources.size(), "No such shader");
        if (shader.code.size() < 20 || shader.code.size() % 4 != 0) {
            error = "This is not SPIR-V";
            return false;
        }
    }
    for (const ShaderReplacement& shader : shaders) {
        ShaderSource* source = device->shaderSources[shader.recipe];
        Array<u32> words;
        words.resize(static_cast<u32>(shader.code.size() / 4));
        __builtin_memcpy(words.data(), shader.code.data(), shader.code.size());
        swap(source->words, words);
        sources.push(source);
        before.push(static_cast<Array<u32>&&>(words));
    }

    Array<Pipeline*> old, created;
    for (Pipeline* pipeline : device->recordedPipelines) {
        bool uses = false;
        for (const PipelineRecord::Stage& stage : pipeline->record->stages) {
            for (const ShaderSource* source : sources) uses = uses || stage.source == source;
        }
        if (uses) old.push(pipeline);
    }
    for (const Pipeline* pipeline : old) {
        Pipeline* again = createAgain(device, pipeline, error);
        if (!again) break;
        created.push(again);
    }
    const bool complete = created.size() == old.size();
    if (complete) {
        // What the old ones were made of goes with the new objects, once the GPU is done with it.
        for (u32 i = 0; i < old.size(); ++i) {
            swap(old[i]->pipeline, created[i]->pipeline);
            swap(old[i]->sbt, created[i]->sbt);
            swap(old[i]->rayGenRegion, created[i]->rayGenRegion);
            swap(old[i]->missRegion, created[i]->missRegion);
            swap(old[i]->hitRegion, created[i]->hitRegion);
        }
    } else {
        for (u32 i = sources.size(); i > 0; --i) swap(sources[i - 1]->words, before[i - 1]);
    }
    for (Pipeline* pipeline : created) destroyPipeline(device, pipeline);
    return complete;
}

} // namespace nt::rhi

#endif
