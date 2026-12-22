// RHI tests for the WebGPU backend, run in a headless browser. GPU work completes
// asynchronously on the Web, so each test submits, then polls across frames for the results.

#if defined(__wasm__)

#include <Nothonics/Core/Log.h>
#include <Nothonics/RHI/RHI.h>
#include <Nothonics/Test/Test.h>

#include "RhiTest.constantMain.h"
#include "RhiTest.sampleMain.h"
#include "RhiTest.scaleMain.h"
#include "RhiTest.triangleFragment.h"
#include "RhiTest.triangleVertex.h"

using namespace nt;
using namespace nt::rhi;

namespace {

Device* g_device = nullptr;
bool g_unavailable = false;

Device* device() {
    if (!g_device && !g_unavailable) {
        Result<Device*> result = createDevice(DeviceDesc{});
        if (result) {
            g_device = result.value();
        } else {
            g_unavailable = true;
            NT_LOG_WARNING("RhiTests", "No WebGPU device: %s (tests skipped)", result.error().message);
        }
    }
    return g_device;
}

Buffer* makeBuffer(u64 size, BufferUsage usage, MemoryType memory = MemoryType::GpuOnly) {
    BufferDesc desc;
    desc.size = size;
    desc.usage = usage;
    desc.memory = memory;
    return createBuffer(device(), desc);
}

struct Vertex {
    f32 x, y, z;
    f32 r, g, b, a;
};

void addQuad(Array<Vertex>& vertices, Array<u16>& indices, f32 x0, f32 y0, f32 x1, f32 y1, f32 z, LinearColor c) {
    const u16 base = static_cast<u16>(vertices.size());
    vertices.push({x0, y0, z, c.r, c.g, c.b, c.a});
    vertices.push({x1, y0, z, c.r, c.g, c.b, c.a});
    vertices.push({x1, y1, z, c.r, c.g, c.b, c.a});
    vertices.push({x0, y1, z, c.r, c.g, c.b, c.a});
    const u16 quad[] = {0, 1, 2, 0, 2, 3};
    for (u16 i : quad) indices.push(static_cast<u16>(base + i));
}

struct ScalePush {
    f32 scale;
    f32 offset;
    u32 count;
    u32 bindlessInput;
    u32 bindlessOutput;
};

} // namespace

NT_ASYNC_TEST(RhiWebGpu, Device) {
    if (!device()) return true;
    const DeviceInfo& info = deviceInfo(device());
    NT_EXPECT(info.tier == Tier::Web);
    NT_EXPECT(!info.features.bindless && !info.features.meshShaders && !info.features.rayTracingPipeline);
    NT_EXPECT(info.limits.maxTextureSize2D >= 8192);
    NT_EXPECT(info.limits.maxPushConstantSize >= 64);
    NT_LOG_INFO("RhiTests", "WebGPU adapter: %s", info.adapterName.cStr());
    return true;
}

NT_ASYNC_TEST(RhiWebGpu, ComputeAndReadback) {
    static Buffer* input;
    static Buffer* output;
    static Buffer* readback;
    static u64 done;
    constexpr u32 kCount = 1000;
    if (!device()) return true;
    if (step == 0) {
        Array<f32> values;
        for (u32 i = 0; i < kCount; ++i) values.push(static_cast<f32>(i));
        input = makeBuffer(kCount * 4, BufferUsage::Storage);
        output = makeBuffer(kCount * 4, BufferUsage::Storage);
        readback = makeBuffer(kCount * 4, BufferUsage::CopyDest, MemoryType::Readback);
        uploadBuffer(device(), input, 0, values.data(), kCount * 4);

        ShaderModule* shader = createShaderModule(device(), kRhiTest_scaleMain, "scaleMain");
        const BindGroupLayoutEntry entries[] = {{0, BindingType::ReadOnlyStorageBuffer, ShaderStage::Compute},
                                                {1, BindingType::StorageBuffer, ShaderStage::Compute}};
        BindGroupLayout* groupLayout = createBindGroupLayout(device(), {entries});
        BindGroupLayout* groups[] = {groupLayout};
        PipelineLayout* layout = createPipelineLayout(device(), {groups, 20});
        Pipeline* pipeline = createComputePipeline(device(), {layout, shader, "Scale"});
        const BindGroupEntry groupEntries[] = {{0, 0, input}, {1, 0, output}};
        BindGroup* group = createBindGroup(device(), {groupLayout, groupEntries});

        CommandList* cmd = beginCommandList(device(), QueueType::Graphics, "Compute test");
        cmdBindPipeline(cmd, pipeline);
        cmdBindGroup(cmd, 0, group);
        cmdPushConstants(cmd, ScalePush{2.0f, 0.5f, kCount, 0, 0});
        cmdDispatch(cmd, (kCount + 63) / 64);
        cmdCopyBuffer(cmd, output, 0, readback, 0, kCount * 4);
        done = submit(device(), cmd);
        destroyBindGroup(device(), group);
        destroyPipeline(device(), pipeline);
        destroyPipelineLayout(device(), layout);
        destroyBindGroupLayout(device(), groupLayout);
        destroyShaderModule(device(), shader);
        return false;
    }
    if (!isComplete(device(), QueueType::Graphics, done)) return false;
    const f32* result = static_cast<const f32*>(readbackData(device(), readback));
    if (!result) return false; // mapping
    u32 wrong = 0;
    for (u32 i = 0; i < kCount; ++i) wrong += result[i] != static_cast<f32>(i) * 2.0f + 0.5f;
    NT_EXPECT_EQ(wrong, 0u);
    NT_EXPECT_EQ(debugValidationMessageCount(device()), 0u);
    destroyBuffer(device(), input);
    destroyBuffer(device(), output);
    destroyBuffer(device(), readback);
    return true;
}

// The same scene as the Vulkan test: y-up clip space and reversed-Z depth give the same image.
NT_ASYNC_TEST(RhiWebGpu, IndexedDrawWithDepth) {
    static Texture* color;
    static Texture* depth;
    static Buffer* readback;
    constexpr u32 kSize = 64;
    constexpr u32 kPitch = 256;
    if (!device()) return true;
    if (step == 0) {
        TextureDesc colorDesc;
        colorDesc.format = Format::RGBA8Unorm;
        colorDesc.width = colorDesc.height = kSize;
        colorDesc.usage = TextureUsage::ColorAttachment | TextureUsage::CopySource;
        color = createTexture(device(), colorDesc);
        TextureDesc depthDesc = colorDesc;
        depthDesc.format = Format::D32Float;
        depthDesc.usage = TextureUsage::DepthStencilAttachment;
        depth = createTexture(device(), depthDesc);
        readback = makeBuffer(kPitch * kSize, BufferUsage::CopyDest, MemoryType::Readback);

        Array<Vertex> vertices;
        Array<u16> indices;
        addQuad(vertices, indices, -1, -1, 1, 1, 0.25f, {1, 0, 0, 1});
        addQuad(vertices, indices, -1, 0, 1, 1, 0.75f, {0, 1, 0, 1});
        addQuad(vertices, indices, -1, -1, 1, 1, 0.5f, {0, 0, 1, 1});
        Buffer* vertexBuffer = makeBuffer(vertices.size() * sizeof(Vertex), BufferUsage::Vertex);
        Buffer* indexBuffer = makeBuffer(indices.size() * 2, BufferUsage::Index);
        uploadBuffer(device(), vertexBuffer, 0, vertices.data(), vertices.size() * sizeof(Vertex));
        uploadBuffer(device(), indexBuffer, 0, indices.data(), indices.size() * 2);

        ShaderModule* vertex = createShaderModule(device(), kRhiTest_triangleVertex);
        ShaderModule* fragment = createShaderModule(device(), kRhiTest_triangleFragment);
        PipelineLayout* layout = createPipelineLayout(device(), {});
        const VertexAttribute attributes[] = {{0, Format::RGB32Float, 0}, {1, Format::RGBA32Float, 12}};
        const VertexBufferLayout vertexLayout{sizeof(Vertex), false, attributes};
        const ColorTargetState target{Format::RGBA8Unorm, BlendState::opaque()};
        GraphicsPipelineDesc desc;
        desc.layout = layout;
        desc.vertex = vertex;
        desc.fragment = fragment;
        desc.vertexBuffers = {&vertexLayout, 1};
        desc.colorTargets = {&target, 1};
        desc.depth.format = Format::D32Float;
        desc.depth.test = desc.depth.write = true;
        Pipeline* pipeline = createGraphicsPipeline(device(), desc);

        CommandList* cmd = beginFrame(device());
        NT_REQUIRE_ASYNC(cmd != nullptr);
        const ColorAttachment attachment{textureView(color), LoadOp::Clear, StoreOp::Store, {0, 0, 0, 1}};
        RenderingDesc pass;
        pass.colors = {&attachment, 1};
        pass.depth.view = textureView(depth);
        pass.debugName = "Quads";
        cmdBeginRendering(cmd, pass);
        cmdBindPipeline(cmd, pipeline);
        cmdBindVertexBuffer(cmd, 0, vertexBuffer);
        cmdBindIndexBuffer(cmd, indexBuffer, 0, IndexType::UInt16);
        cmdDrawIndexed(cmd, indices.size());
        cmdEndRendering(cmd);
        TextureRegion region;
        cmdCopyTextureToBuffer(cmd, color, region, readback, 0, kPitch);
        endFrame(device());
        destroyPipeline(device(), pipeline);
        destroyPipelineLayout(device(), layout);
        destroyShaderModule(device(), vertex);
        destroyShaderModule(device(), fragment);
        destroyBuffer(device(), vertexBuffer);
        destroyBuffer(device(), indexBuffer);
        return false;
    }
    const u8* pixels = static_cast<const u8*>(readbackData(device(), readback));
    if (!pixels) return false;
    const u8* top = pixels + 4 * kPitch + kSize / 2 * 4;
    const u8* bottom = pixels + (kSize - 4) * kPitch + kSize / 2 * 4;
    NT_EXPECT(top[0] == 0 && top[1] == 255 && top[2] == 0);
    NT_EXPECT(bottom[0] == 0 && bottom[1] == 0 && bottom[2] == 255);
    NT_EXPECT_EQ(debugValidationMessageCount(device()), 0u);
    destroyTexture(device(), color);
    destroyTexture(device(), depth);
    destroyBuffer(device(), readback);
    return true;
}

NT_ASYNC_TEST(RhiWebGpu, TextureMipsAndSampling) {
    static Texture* texture;
    static Buffer* samples;
    static Buffer* readback;
    if (!device()) return true;
    if (step == 0) {
        TextureDesc desc;
        desc.format = Format::RGBA8Unorm;
        desc.width = desc.height = 4;
        desc.mipLevels = 3;
        desc.usage = TextureUsage::Sampled | TextureUsage::CopyDest;
        texture = createTexture(device(), desc);
        u8 texels[4 * 4 * 4];
        for (u32 i = 0; i < 16; ++i) {
            texels[i * 4 + 0] = i == 0 ? 0 : 255;
            texels[i * 4 + 1] = i == 0 ? 255 : 0;
            texels[i * 4 + 2] = 0;
            texels[i * 4 + 3] = 255;
        }
        uploadTexture(device(), texture, 0, 0, 1, texels);
        SamplerDesc samplerDesc;
        samplerDesc.addressU = samplerDesc.addressV = AddressMode::ClampToEdge;
        Sampler* sampler = createSampler(device(), samplerDesc);
        samples = makeBuffer(16 * 16, BufferUsage::Storage);
        readback = makeBuffer(16 * 16, BufferUsage::CopyDest, MemoryType::Readback);
        ShaderModule* shader = createShaderModule(device(), kRhiTest_sampleMain);
        const BindGroupLayoutEntry entries[] = {{0, BindingType::SampledTexture, ShaderStage::Compute},
                                                {1, BindingType::Sampler, ShaderStage::Compute},
                                                {2, BindingType::StorageBuffer, ShaderStage::Compute}};
        BindGroupLayout* groupLayout = createBindGroupLayout(device(), {entries});
        BindGroupLayout* groups[] = {groupLayout};
        PipelineLayout* layout = createPipelineLayout(device(), {groups});
        Pipeline* pipeline = createComputePipeline(device(), {layout, shader});
        BindGroupEntry groupEntries[3];
        groupEntries[0].binding = 0;
        groupEntries[0].texture = textureView(texture);
        groupEntries[1].binding = 1;
        groupEntries[1].sampler = sampler;
        groupEntries[2].binding = 2;
        groupEntries[2].buffer = samples;
        BindGroup* group = createBindGroup(device(), {groupLayout, groupEntries});
        CommandList* cmd = beginCommandList(device());
        cmdGenerateMips(cmd, texture, ResourceState::ShaderRead);
        cmdBindPipeline(cmd, pipeline);
        cmdBindGroup(cmd, 0, group);
        cmdDispatch(cmd, 1);
        cmdCopyBuffer(cmd, samples, 0, readback, 0, 16 * 16);
        submit(device(), cmd);
        destroyBindGroup(device(), group);
        destroyPipeline(device(), pipeline);
        destroyPipelineLayout(device(), layout);
        destroyBindGroupLayout(device(), groupLayout);
        destroyShaderModule(device(), shader);
        destroySampler(device(), sampler);
        return false;
    }
    const f32* s = static_cast<const f32*>(readbackData(device(), readback));
    if (!s) return false;
    NT_EXPECT_NEAR(s[0], 1.0f, 0.01f);
    NT_EXPECT_NEAR(s[8 + 0], 15.0f / 16.0f, 0.02f);
    NT_EXPECT_NEAR(s[8 + 1], 1.0f / 16.0f, 0.02f);
    NT_EXPECT_EQ(debugValidationMessageCount(device()), 0u);
    destroyTexture(device(), texture);
    destroyBuffer(device(), samples);
    destroyBuffer(device(), readback);
    return true;
}

NT_ASYNC_TEST(RhiWebGpu, OcclusionAndTimestampQueries) {
    static QueryPool* occlusion;
    static QueryPool* timestamps;
    static Texture* color;
    if (!device()) return true;
    if (step == 0) {
        TextureDesc colorDesc;
        colorDesc.format = Format::RGBA8Unorm;
        colorDesc.width = colorDesc.height = 64;
        colorDesc.usage = TextureUsage::ColorAttachment;
        color = createTexture(device(), colorDesc);
        occlusion = createQueryPool(device(), QueryType::Occlusion, 1);
        timestamps = createQueryPool(device(), QueryType::Timestamp, 2); // null without the feature
        Array<Vertex> vertices;
        Array<u16> indices;
        addQuad(vertices, indices, 0, -1, 1, 1, 0.5f, {0, 1, 0, 1}); // right half
        const TransientAllocation vb = allocateTransient(device(), vertices.size() * sizeof(Vertex));
        __builtin_memcpy(vb.cpu, vertices.data(), vertices.size() * sizeof(Vertex));
        const TransientAllocation ib = allocateTransient(device(), 16);
        __builtin_memcpy(ib.cpu, indices.data(), indices.size() * 2);

        ShaderModule* vertex = createShaderModule(device(), kRhiTest_triangleVertex);
        ShaderModule* fragment = createShaderModule(device(), kRhiTest_triangleFragment);
        PipelineLayout* layout = createPipelineLayout(device(), {});
        const VertexAttribute attributes[] = {{0, Format::RGB32Float, 0}, {1, Format::RGBA32Float, 12}};
        const VertexBufferLayout vertexLayout{sizeof(Vertex), false, attributes};
        const ColorTargetState target{Format::RGBA8Unorm, BlendState::opaque()};
        GraphicsPipelineDesc desc;
        desc.layout = layout;
        desc.vertex = vertex;
        desc.fragment = fragment;
        desc.vertexBuffers = {&vertexLayout, 1};
        desc.colorTargets = {&target, 1};
        Pipeline* pipeline = createGraphicsPipeline(device(), desc);

        CommandList* cmd = beginCommandList(device());
        const ColorAttachment attachment{textureView(color), LoadOp::Clear, StoreOp::Store, {0, 0, 0, 1}};
        RenderingDesc pass;
        pass.colors = {&attachment, 1};
        pass.occlusionQueries = occlusion;
        pass.timestamps = timestamps;
        cmdBeginRendering(cmd, pass);
        cmdBindPipeline(cmd, pipeline);
        cmdBindVertexBuffer(cmd, 0, vb.buffer, vb.offset);
        cmdBindIndexBuffer(cmd, ib.buffer, ib.offset, IndexType::UInt16);
        cmdBeginQuery(cmd, occlusion, 0);
        cmdDrawIndexed(cmd, 6);
        cmdEndQuery(cmd, occlusion, 0);
        cmdEndRendering(cmd);
        cmdResolveQueries(cmd, occlusion, 0, 1);
        if (timestamps) cmdResolveQueries(cmd, timestamps, 0, 2);
        submit(device(), cmd);
        destroyPipeline(device(), pipeline);
        destroyPipelineLayout(device(), layout);
        destroyShaderModule(device(), vertex);
        destroyShaderModule(device(), fragment);
        return false;
    }
    u64 samples = 0;
    if (!queryResults(device(), occlusion, 0, 1, &samples)) return false;
    NT_EXPECT(samples > 0); // WebGPU only promises zero or non-zero
    if (timestamps) {
        u64 times[2] = {};
        if (!queryResults(device(), timestamps, 0, 2, times)) return false;
        NT_EXPECT(times[1] >= times[0]);
    }
    NT_EXPECT_EQ(debugValidationMessageCount(device()), 0u);
    destroyQueryPool(device(), occlusion);
    destroyQueryPool(device(), timestamps);
    destroyTexture(device(), color);
    return true;
}

NT_ASYNC_TEST(RhiWebGpu, SpecializationConstants) {
    static Buffer* output;
    static Buffer* readback;
    if (!device()) return true;
    if (step == 0) {
        output = makeBuffer(16, BufferUsage::Storage);
        readback = makeBuffer(16, BufferUsage::CopyDest, MemoryType::Readback);
        ShaderModule* shader = createShaderModule(device(), kRhiTest_constantMain);
        const BindGroupLayoutEntry entry{1, BindingType::StorageBuffer, ShaderStage::Compute};
        BindGroupLayout* groupLayout = createBindGroupLayout(device(), {{&entry, 1}});
        BindGroupLayout* groups[] = {groupLayout};
        PipelineLayout* layout = createPipelineLayout(device(), {groups});
        const BindGroupEntry groupEntry{1, 0, output};
        BindGroup* group = createBindGroup(device(), {groupLayout, {&groupEntry, 1}});
        const SpecializationConstant constants[] = {SpecializationConstant::uintValue(7, 21), SpecializationConstant::boolValue(8, true),
                                                    SpecializationConstant::floatValue(9, 0.5f)};
        ComputePipelineDesc desc{layout, shader, "Specialized"};
        desc.constants = constants;
        Pipeline* pipeline = createComputePipeline(device(), desc);
        CommandList* cmd = beginCommandList(device());
        cmdBindPipeline(cmd, pipeline);
        cmdBindGroup(cmd, 0, group);
        cmdDispatch(cmd, 1);
        cmdCopyBuffer(cmd, output, 0, readback, 0, 16);
        submit(device(), cmd);
        destroyPipeline(device(), pipeline);
        destroyBindGroup(device(), group);
        destroyPipelineLayout(device(), layout);
        destroyBindGroupLayout(device(), groupLayout);
        destroyShaderModule(device(), shader);
        return false;
    }
    const f32* value = static_cast<const f32*>(readbackData(device(), readback));
    if (!value) return false;
    NT_EXPECT_EQ(value[0], 21.0f);
    NT_EXPECT_EQ(debugValidationMessageCount(device()), 0u);
    destroyBuffer(device(), output);
    destroyBuffer(device(), readback);
    return true;
}

namespace {
u32 g_lostCalls = 0;
void onLost(void*, const DeviceFaultInfo&) { ++g_lostCalls; }
} // namespace

// Runs last: it really destroys the browser's GPU device.
NT_ASYNC_TEST(RhiWebGpu, ZDeviceLost) {
    if (!device()) return true;
    if (step == 0) {
        setDeviceLostCallback(device(), &onLost, nullptr);
        CommandList* cmd = beginFrame(device());
        if (cmd) {
            cmdBeginMarker(cmd, "Before loss");
            cmdEndMarker(cmd);
            endFrame(device());
        }
        debugSimulateDeviceLost(device());
        NT_EXPECT(isDeviceLost(device()));
        NT_EXPECT_EQ(g_lostCalls, 1u);
        NT_EXPECT(deviceFaultInfo(device()).lastMarkers.view().contains("Before loss"));
        NT_EXPECT(beginFrame(device()) == nullptr);
        return false;
    }
    NT_EXPECT_EQ(g_lostCalls, 1u);
    destroyDevice(g_device);
    g_device = nullptr;
    g_unavailable = true;
    return true;
}

#endif
