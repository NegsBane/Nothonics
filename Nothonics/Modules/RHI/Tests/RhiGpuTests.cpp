// RHI tests on a real GPU: headless devices with validation on, checked by reading results back.
// Without a capable GPU each test reports that and passes.

#if !defined(__wasm__)

#include <Nothonics/Platform/Time.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Process.h>
#include <Nothonics/Platform/Thread.h>
#include <Nothonics/RHI/RHI.h>
#include <Nothonics/Test/Test.h>

#include "RhiTest.bindlessScaleMain.h"
#include "RhiTest.closestHitMain.h"
#include "RhiTest.localReadFragment.h"
#include "RhiTest.meshMain.h"
#include "RhiTest.missMain.h"
#include "RhiTest.rayGenMain.h"
#include "RhiTest.rayQueryMain.h"
#include "RhiTest.sampleMain.h"
#include "RhiTest.scaleMain.h"
#include "RhiTest.triangleFragment.h"
#include "RhiTest.triangleVertex.h"

using namespace nt;
using namespace nt::rhi;

namespace {

// A headless device with validation; reports validation messages at the end.
struct TestDevice {
    Device* device = nullptr;
    explicit TestDevice(Tier maxTier = Tier::Desktop, const char* cachePath = nullptr) {
        DeviceDesc desc;
        desc.applicationName = "RhiTests";
        desc.enableValidation = true;
        desc.maxTier = maxTier;
        desc.pipelineCachePath = cachePath;
        Result<Device*> result = createDevice(desc);
        if (result) {
            device = result.value();
        } else {
            NT_LOG_WARNING("RhiTests", "No GPU device: %s (test skipped)", result.error().message);
        }
    }
    ~TestDevice() {
        if (device) destroyDevice(device);
    }
    explicit operator bool() const { return device != nullptr; }
    const Features& features() const { return deviceFeatures(device); }
};

#define NT_REQUIRE_DEVICE(td)                     \
    if (!(td)) {                                  \
        return;                                   \
    }

// Validation errors are test failures.
#define NT_EXPECT_CLEAN(td)                                                     \
    do {                                                                        \
        waitIdle((td).device);                                                  \
        NT_EXPECT_EQ(debugValidationMessageCount((td).device), 0u);             \
    } while (false)

Buffer* makeBuffer(Device* device, u64 size, BufferUsage usage, MemoryType memory = MemoryType::GpuOnly, const char* name = nullptr) {
    BufferDesc desc;
    desc.size = size;
    desc.usage = usage;
    desc.memory = memory;
    desc.debugName = name;
    return createBuffer(device, desc);
}

// Copies a buffer to the CPU (blocking).
Array<u8> readBuffer(Device* device, Buffer* buffer, u64 size) {
    Buffer* readback = makeBuffer(device, size, BufferUsage::CopyDest, MemoryType::Readback, "Test readback");
    CommandList* cmd = beginCommandList(device, QueueType::Graphics, "Readback");
    cmdBarrier(cmd, BufferBarrier{buffer, ResourceState::General, ResourceState::CopySource});
    cmdCopyBuffer(cmd, buffer, 0, readback, 0, size);
    waitForValue(device, QueueType::Graphics, submit(device, cmd));
    Array<u8> result;
    result.resize(static_cast<u32>(size));
    __builtin_memcpy(result.data(), readbackData(device, readback), size);
    destroyBuffer(device, readback);
    return result;
}

// Copies mip 0 of a 2D texture to the CPU (blocking), rows tightly packed, top row first.
Array<u8> readTexture(Device* device, Texture* texture, ResourceState state) {
    const TextureDesc& t = textureDesc(texture);
    const u32 rowBytes = formatRowBytes(t.format, t.width);
    const u32 pitch = (rowBytes + 255) & ~255u;
    Buffer* readback = makeBuffer(device, static_cast<u64>(pitch) * t.height, BufferUsage::CopyDest, MemoryType::Readback, "Texture readback");
    CommandList* cmd = beginCommandList(device, QueueType::Graphics, "Texture readback");
    cmdBarrier(cmd, TextureBarrier{texture, state, ResourceState::CopySource});
    TextureRegion region;
    cmdCopyTextureToBuffer(cmd, texture, region, readback, 0, pitch);
    cmdBarrier(cmd, TextureBarrier{texture, ResourceState::CopySource, state});
    waitForValue(device, QueueType::Graphics, submit(device, cmd));
    const u8* data = static_cast<const u8*>(readbackData(device, readback));
    Array<u8> result;
    result.resize(rowBytes * t.height);
    for (u32 y = 0; y < t.height; ++y) __builtin_memcpy(result.data() + y * rowBytes, data + static_cast<u64>(y) * pitch, rowBytes);
    destroyBuffer(device, readback);
    return result;
}

struct Pixel {
    u8 r, g, b, a;
};
Pixel pixelAt(const Array<u8>& rgba, u32 width, u32 x, u32 y) {
    const u8* p = rgba.data() + (y * width + x) * 4;
    return {p[0], p[1], p[2], p[3]};
}

struct Vertex {
    f32 x, y, z;
    f32 r, g, b, a;
};

// Compute pipeline for scaleMain: input (read-only), output (read-write), push constants.
struct ScalePipeline {
    Device* device;
    ShaderModule* shader = nullptr;
    BindGroupLayout* groupLayout = nullptr;
    PipelineLayout* layout = nullptr;
    Pipeline* pipeline = nullptr;
    explicit ScalePipeline(Device* d) : device(d) {
        shader = createShaderModule(d, kRhiTest_scaleMain, "scaleMain");
        const BindGroupLayoutEntry entries[] = {
            {0, BindingType::ReadOnlyStorageBuffer, ShaderStage::Compute},
            {1, BindingType::StorageBuffer, ShaderStage::Compute},
        };
        groupLayout = createBindGroupLayout(d, {entries, "Scale bindings"});
        BindGroupLayout* groups[] = {groupLayout};
        layout = createPipelineLayout(d, {groups, 20, "Scale layout"});
        pipeline = createComputePipeline(d, {layout, shader, "Scale"});
    }
    ~ScalePipeline() {
        destroyPipeline(device, pipeline);
        destroyPipelineLayout(device, layout);
        destroyBindGroupLayout(device, groupLayout);
        destroyShaderModule(device, shader);
    }
};

struct ScalePush {
    f32 scale;
    f32 offset;
    u32 count;
    u32 bindlessInput;
    u32 bindlessOutput;
};

} // namespace

// --- Devices -----------------------------------------------------------------------------------

NT_TEST(RhiGpu, DeviceAndTiers) {
    TestDevice td;
    NT_REQUIRE_DEVICE(td);
    const DeviceInfo& info = deviceInfo(td.device);
    NT_EXPECT(!info.adapterName.empty());
    NT_EXPECT(info.apiVersionMajor == 1 && info.apiVersionMinor >= 3);
    NT_EXPECT(info.limits.maxTextureSize2D >= 4096);
    NT_EXPECT(info.limits.maxPushConstantSize >= 128);
    NT_EXPECT(swapchainTexture(td.device) == nullptr); // headless
    NT_LOG_INFO("RhiTests", "%s: tier %u, bindless %d, mesh %d, rt %d", info.adapterName.cStr(), static_cast<u32>(info.tier),
                info.features.bindless, info.features.meshShaders, info.features.rayTracingPipeline);

    // Headless frames work and advance.
    for (u32 i = 0; i < 4; ++i) {
        CommandList* cmd = beginFrame(td.device);
        NT_REQUIRE(cmd != nullptr);
        endFrame(td.device);
    }
    NT_EXPECT_EQ(frameNumber(td.device), 4u);
    NT_EXPECT_CLEAN(td);

    // The same GPU capped to the mobile tier: no bindless, mesh shaders or ray tracing.
    TestDevice mobile(Tier::Mobile);
    NT_REQUIRE_DEVICE(mobile);
    NT_EXPECT(deviceInfo(mobile.device).tier == Tier::Mobile);
    NT_EXPECT(!mobile.features().bindless);
    NT_EXPECT(!mobile.features().meshShaders);
    NT_EXPECT(!mobile.features().rayTracingPipeline);
    NT_EXPECT(bindlessGroup(mobile.device) == nullptr);
    NT_EXPECT_CLEAN(mobile);
}

// --- Buffers, uploads, compute -------------------------------------------------------------------

NT_TEST(RhiGpu, UploadAndComputeDispatch) {
    TestDevice td;
    NT_REQUIRE_DEVICE(td);
    Device* device = td.device;
    constexpr u32 kCount = 1000;
    Array<f32> input;
    for (u32 i = 0; i < kCount; ++i) input.push(static_cast<f32>(i));

    Buffer* inputBuffer = makeBuffer(device, kCount * 4, BufferUsage::Storage, MemoryType::GpuOnly, "Input");
    Buffer* outputBuffer = makeBuffer(device, kCount * 4, BufferUsage::Storage, MemoryType::GpuOnly, "Output");
    uploadBuffer(device, inputBuffer, 0, input.data(), kCount * 4);

    ScalePipeline scale(device);
    NT_REQUIRE(scale.pipeline != nullptr);
    const BindGroupEntry entries[] = {{0, 0, inputBuffer}, {1, 0, outputBuffer}};
    BindGroup* group = createBindGroup(device, {scale.groupLayout, entries, "Scale group"});

    CommandList* cmd = beginCommandList(device, QueueType::Graphics, "Compute");
    cmdBindPipeline(cmd, scale.pipeline);
    cmdBindGroup(cmd, 0, group);
    const ScalePush push{2.0f, 0.5f, kCount, 0, 0};
    cmdPushConstants(cmd, push);
    cmdDispatch(cmd, (kCount + 63) / 64);
    cmdBarrier(cmd, BufferBarrier{outputBuffer, ResourceState::ShaderReadWrite, ResourceState::CopySource});
    waitForValue(device, QueueType::Graphics, submit(device, cmd));

    const Array<u8> bytes = readBuffer(device, outputBuffer, kCount * 4);
    const f32* output = reinterpret_cast<const f32*>(bytes.data());
    u32 wrong = 0;
    for (u32 i = 0; i < kCount; ++i) wrong += output[i] != static_cast<f32>(i) * 2.0f + 0.5f;
    NT_EXPECT_EQ(wrong, 0u);

    destroyBindGroup(device, group);
    destroyBuffer(device, inputBuffer);
    destroyBuffer(device, outputBuffer);
    NT_EXPECT_CLEAN(td);
}

NT_TEST(RhiGpu, BindlessBuffers) {
    TestDevice td;
    NT_REQUIRE_DEVICE(td);
    if (!td.features().bindless) return;
    Device* device = td.device;
    constexpr u32 kCount = 256;
    Array<f32> input;
    for (u32 i = 0; i < kCount; ++i) input.push(static_cast<f32>(i) * 0.25f);
    Buffer* a = makeBuffer(device, kCount * 4, BufferUsage::Storage, MemoryType::GpuOnly, "Bindless input");
    Buffer* b = makeBuffer(device, kCount * 4, BufferUsage::Storage, MemoryType::GpuOnly, "Bindless output");
    NT_REQUIRE(bindlessBufferIndex(a) != kInvalidBindlessIndex && bindlessBufferIndex(b) != kInvalidBindlessIndex);
    NT_EXPECT(bindlessBufferIndex(a) != bindlessBufferIndex(b));
    uploadBuffer(device, a, 0, input.data(), kCount * 4);

    ShaderModule* shader = createShaderModule(device, kRhiTest_bindlessScaleMain, "bindlessScaleMain");
    BindGroupLayout* groups[] = {bindlessLayout(device)};
    PipelineLayout* layout = createPipelineLayout(device, {groups, 20, "Bindless layout"});
    Pipeline* pipeline = createComputePipeline(device, {layout, shader, "Bindless scale"});
    NT_REQUIRE(pipeline != nullptr);

    CommandList* cmd = beginCommandList(device);
    cmdBindPipeline(cmd, pipeline);
    cmdBindGroup(cmd, 0, bindlessGroup(device));
    cmdPushConstants(cmd, ScalePush{4.0f, 1.0f, kCount, bindlessBufferIndex(a), bindlessBufferIndex(b)});
    cmdDispatch(cmd, kCount / 64);
    waitForValue(device, QueueType::Graphics, submit(device, cmd));
    const Array<u8> bytes = readBuffer(device, b, kCount * 4);
    const f32* output = reinterpret_cast<const f32*>(bytes.data());
    u32 wrong = 0;
    for (u32 i = 0; i < kCount; ++i) wrong += output[i] != static_cast<f32>(i) * 0.25f * 4.0f + 1.0f;
    NT_EXPECT_EQ(wrong, 0u);

    // Freed indices are reused once the GPU is done.
    const u32 freedIndex = bindlessBufferIndex(a);
    destroyBuffer(device, a);
    waitIdle(device);
    Buffer* c = makeBuffer(device, 64, BufferUsage::Storage);
    NT_EXPECT_EQ(bindlessBufferIndex(c), freedIndex);
    destroyBuffer(device, c);

    destroyPipeline(device, pipeline);
    destroyPipelineLayout(device, layout);
    destroyShaderModule(device, shader);
    destroyBuffer(device, b);
    NT_EXPECT_CLEAN(td);
}

// --- Rendering -------------------------------------------------------------------------------------

namespace {
struct TrianglePipeline {
    Device* device;
    ShaderModule* vertex = nullptr;
    ShaderModule* fragment = nullptr;
    PipelineLayout* layout = nullptr;
    Pipeline* pipeline = nullptr;
    TrianglePipeline(Device* d, Format color, Format depth, u32 samples = 1) : device(d) {
        vertex = createShaderModule(d, kRhiTest_triangleVertex, "triangleVertex");
        fragment = createShaderModule(d, kRhiTest_triangleFragment, "triangleFragment");
        layout = createPipelineLayout(d, {});
        const VertexAttribute attributes[] = {{0, Format::RGB32Float, 0}, {1, Format::RGBA32Float, 12}};
        const VertexBufferLayout vertexLayout{sizeof(Vertex), false, attributes};
        const ColorTargetState target{color, BlendState::opaque()};
        GraphicsPipelineDesc desc;
        desc.layout = layout;
        desc.vertex = vertex;
        desc.fragment = fragment;
        desc.vertexBuffers = {&vertexLayout, 1};
        desc.colorTargets = {&target, 1};
        desc.depth.format = depth;
        desc.depth.test = depth != Format::Undefined;
        desc.depth.write = depth != Format::Undefined;
        desc.sampleCount = samples;
        desc.debugName = "Triangles";
        pipeline = createGraphicsPipeline(d, desc);
    }
    ~TrianglePipeline() {
        destroyPipeline(device, pipeline);
        destroyPipelineLayout(device, layout);
        destroyShaderModule(device, vertex);
        destroyShaderModule(device, fragment);
    }
};

// Quads (two triangles each) as an indexed mesh.
void addQuad(Array<Vertex>& vertices, Array<u16>& indices, f32 x0, f32 y0, f32 x1, f32 y1, f32 z, LinearColor c) {
    const u16 base = static_cast<u16>(vertices.size());
    vertices.push({x0, y0, z, c.r, c.g, c.b, c.a});
    vertices.push({x1, y0, z, c.r, c.g, c.b, c.a});
    vertices.push({x1, y1, z, c.r, c.g, c.b, c.a});
    vertices.push({x0, y1, z, c.r, c.g, c.b, c.a});
    const u16 quad[] = {0, 1, 2, 0, 2, 3};
    for (u16 i : quad) indices.push(static_cast<u16>(base + i));
}
} // namespace

// Depth test with reversed Z and y-up clip space: the top half of the image is clip y > 0.
NT_TEST(RhiGpu, IndexedDrawWithDepth) {
    TestDevice td;
    NT_REQUIRE_DEVICE(td);
    Device* device = td.device;
    constexpr u32 kSize = 64;
    TextureDesc colorDesc;
    colorDesc.format = Format::RGBA8Unorm;
    colorDesc.width = colorDesc.height = kSize;
    colorDesc.usage = TextureUsage::ColorAttachment | TextureUsage::CopySource;
    colorDesc.debugName = "Color target";
    Texture* color = createTexture(device, colorDesc);
    TextureDesc depthDesc = colorDesc;
    depthDesc.format = Format::D32Float;
    depthDesc.usage = TextureUsage::DepthStencilAttachment;
    depthDesc.debugName = "Depth target";
    Texture* depth = createTexture(device, depthDesc);

    Array<Vertex> vertices;
    Array<u16> indices;
    addQuad(vertices, indices, -1, -1, 1, 1, 0.25f, {1, 0, 0, 1}); // red, far
    addQuad(vertices, indices, -1, 0, 1, 1, 0.75f, {0, 1, 0, 1});  // green, near, top half
    addQuad(vertices, indices, -1, -1, 1, 1, 0.5f, {0, 0, 1, 1});  // blue, middle: hides red only
    Buffer* vertexBuffer = makeBuffer(device, vertices.size() * sizeof(Vertex), BufferUsage::Vertex, MemoryType::GpuOnly, "Vertices");
    Buffer* indexBuffer = makeBuffer(device, indices.size() * sizeof(u16), BufferUsage::Index, MemoryType::GpuOnly, "Indices");
    uploadBuffer(device, vertexBuffer, 0, vertices.data(), vertices.size() * sizeof(Vertex));
    uploadBuffer(device, indexBuffer, 0, indices.data(), indices.size() * sizeof(u16));

    TrianglePipeline triangles(device, Format::RGBA8Unorm, Format::D32Float);
    NT_REQUIRE(triangles.pipeline != nullptr);

    CommandList* cmd = beginFrame(device);
    {
        ScopedMarker marker(cmd, "Depth test");
        const TextureBarrier toTargets[] = {{color, ResourceState::Undefined, ResourceState::ColorAttachment},
                                            {depth, ResourceState::Undefined, ResourceState::DepthWrite}};
        cmdBarrier(cmd, toTargets);
        const ColorAttachment attachment{textureView(color), LoadOp::Clear, StoreOp::Store, {0, 0, 0, 1}};
        RenderingDesc pass;
        pass.colors = {&attachment, 1};
        pass.depth.view = textureView(depth);
        pass.depth.clearDepth = 0.0f;
        pass.debugName = "Quads";
        cmdBeginRendering(cmd, pass);
        cmdBindPipeline(cmd, triangles.pipeline);
        cmdBindVertexBuffer(cmd, 0, vertexBuffer);
        cmdBindIndexBuffer(cmd, indexBuffer, 0, IndexType::UInt16);
        cmdDrawIndexed(cmd, indices.size());
        cmdEndRendering(cmd);
    }
    endFrame(device);
    waitIdle(device);

    const Array<u8> pixels = readTexture(device, color, ResourceState::ColorAttachment);
    const Pixel top = pixelAt(pixels, kSize, kSize / 2, 4);
    const Pixel bottom = pixelAt(pixels, kSize, kSize / 2, kSize - 4);
    NT_EXPECT(top.g == 255 && top.r == 0 && top.b == 0);
    NT_EXPECT(bottom.b == 255 && bottom.r == 0 && bottom.g == 0);

    destroyBuffer(device, vertexBuffer);
    destroyBuffer(device, indexBuffer);
    destroyTexture(device, color);
    destroyTexture(device, depth);
    NT_EXPECT_CLEAN(td);
}

NT_TEST(RhiGpu, MultisampleResolve) {
    TestDevice td;
    NT_REQUIRE_DEVICE(td);
    Device* device = td.device;
    TextureDesc msaaDesc;
    msaaDesc.format = Format::RGBA8Unorm;
    msaaDesc.width = msaaDesc.height = 32;
    msaaDesc.samples = 4;
    msaaDesc.usage = TextureUsage::ColorAttachment | TextureUsage::Transient;
    msaaDesc.debugName = "MSAA (transient)";
    Texture* msaa = createTexture(device, msaaDesc);
    TextureDesc resolveDesc = msaaDesc;
    resolveDesc.samples = 1;
    resolveDesc.usage = TextureUsage::ColorAttachment | TextureUsage::CopySource;
    resolveDesc.debugName = "Resolved";
    Texture* resolved = createTexture(device, resolveDesc);
    NT_REQUIRE(msaa && resolved);

    // One triangle: the left-bottom half of the target. The diagonal pixels get partial coverage.
    const Vertex triangle[] = {{-1, -1, 0, 1, 1, 1, 1}, {1, -1, 0, 1, 1, 1, 1}, {-1, 1, 0, 1, 1, 1, 1}};
    const TransientAllocation vertices = allocateTransient(device, sizeof(triangle));
    __builtin_memcpy(vertices.cpu, triangle, sizeof(triangle));
    TrianglePipeline pipeline(device, Format::RGBA8Unorm, Format::Undefined, 4);

    CommandList* cmd = beginFrame(device);
    const TextureBarrier barriers[] = {{msaa, ResourceState::Undefined, ResourceState::ColorAttachment},
                                       {resolved, ResourceState::Undefined, ResourceState::ColorAttachment}};
    cmdBarrier(cmd, barriers);
    // Store DontCare on the MSAA target: the samples never leave tile memory on tiled GPUs.
    const ColorAttachment attachment{textureView(msaa), LoadOp::Clear, StoreOp::DontCare, {0, 0, 0, 1}, textureView(resolved)};
    RenderingDesc pass;
    pass.colors = {&attachment, 1};
    cmdBeginRendering(cmd, pass);
    cmdBindPipeline(cmd, pipeline.pipeline);
    cmdBindVertexBuffer(cmd, 0, vertices.buffer, vertices.offset);
    cmdDraw(cmd, 3);
    cmdEndRendering(cmd);
    endFrame(device);
    waitIdle(device);

    const Array<u8> pixels = readTexture(device, resolved, ResourceState::ColorAttachment);
    u32 partial = 0;
    for (u32 i = 0; i < 32; ++i) {
        const Pixel p = pixelAt(pixels, 32, i, i); // the edge runs along the image diagonal
        if (p.r > 20 && p.r < 235) ++partial;
    }
    NT_EXPECT(partial > 16); // averaged samples
    NT_EXPECT(pixelAt(pixels, 32, 2, 29).r == 255);   // inside
    NT_EXPECT(pixelAt(pixels, 32, 29, 2).r == 0);     // outside
    destroyTexture(device, msaa);
    destroyTexture(device, resolved);
    NT_EXPECT_CLEAN(td);
}

// --- Textures, samplers, mips --------------------------------------------------------------------------

NT_TEST(RhiGpu, BackgroundUploads) {
    TestDevice td;
    NT_REQUIRE_DEVICE(td);
    Device* device = td.device;
    constexpr u32 kBytes = 24 << 20;
    Array<u8> data;
    data.resize(kBytes);
    for (u32 i = 0; i < kBytes; ++i) data[i] = static_cast<u8>(i * 31 + (i >> 11));
    Buffer* buffers[3] = {};
    u64 tickets[3] = {};
    u64 unrelated = 0;
    for (u32 round = 0; round < 3; ++round) {
        buffers[round] = makeBuffer(device, kBytes, BufferUsage::Storage | BufferUsage::CopySource, MemoryType::GpuOnly, "Background");
        CommandList* frame = beginFrame(device);
        NT_REQUIRE(frame != nullptr);
        tickets[round] = uploadBufferInBackground(device, buffers[round], 0, data.data(), kBytes / 2);
        NT_EXPECT_EQ(uploadBufferInBackground(device, buffers[round], kBytes / 2, data.data() + kBytes / 2, kBytes / 2), tickets[round]);
        NT_EXPECT(!isUploadComplete(device, tickets[round])); // not even submitted
        endFrame(device);
        unrelated = lastSubmittedValue(device, QueueType::Graphics);
    }
    waitForValue(device, QueueType::Graphics, unrelated); // the frames themselves are free to finish first
    NT_EXPECT(tickets[0] < tickets[1] && tickets[1] < tickets[2]);
    for (u32 i = 0; i < 5000 && !isUploadComplete(device, tickets[2]); ++i) platform::sleepSeconds(0.001);
    for (u32 round = 0; round < 3; ++round) {
        NT_EXPECT(isUploadComplete(device, tickets[round]));
        const Array<u8> back = readBuffer(device, buffers[round], kBytes);
        NT_EXPECT(back.size() == kBytes && __builtin_memcmp(back.data(), data.data(), kBytes) == 0);
        destroyBuffer(device, buffers[round]);
    }
    NT_EXPECT_EQ(debugValidationMessageCount(device), 0u);
}

NT_TEST(RhiGpu, TextureUploadMipsAndSampling) {
    TestDevice td;
    NT_REQUIRE_DEVICE(td);
    Device* device = td.device;
    TextureDesc desc;
    desc.format = Format::RGBA8Unorm;
    desc.width = desc.height = 4;
    desc.mipLevels = 3;
    desc.usage = TextureUsage::Sampled | TextureUsage::CopyDest | TextureUsage::CopySource;
    desc.debugName = "Mipped texture";
    Texture* texture = createTexture(device, desc);
    // All red but one green corner texel: the 1x1 mip averages to (15/16, 1/16, 0).
    u8 texels[4 * 4 * 4];
    for (u32 i = 0; i < 16; ++i) {
        texels[i * 4 + 0] = i == 0 ? 0 : 255;
        texels[i * 4 + 1] = i == 0 ? 255 : 0;
        texels[i * 4 + 2] = 0;
        texels[i * 4 + 3] = 255;
    }
    uploadTexture(device, texture, 0, 0, 1, texels);

    SamplerDesc samplerDesc;
    samplerDesc.addressU = samplerDesc.addressV = AddressMode::ClampToEdge;
    samplerDesc.debugName = "Linear clamp";
    Sampler* sampler = createSampler(device, samplerDesc);
    Buffer* samples = makeBuffer(device, 16 * 16, BufferUsage::Storage, MemoryType::GpuOnly, "Samples");

    ShaderModule* shader = createShaderModule(device, kRhiTest_sampleMain);
    const BindGroupLayoutEntry entries[] = {
        {0, BindingType::SampledTexture, ShaderStage::Compute},
        {1, BindingType::Sampler, ShaderStage::Compute},
        {2, BindingType::StorageBuffer, ShaderStage::Compute},
    };
    BindGroupLayout* groupLayout = createBindGroupLayout(device, {entries});
    BindGroupLayout* groups[] = {groupLayout};
    PipelineLayout* layout = createPipelineLayout(device, {groups});
    Pipeline* pipeline = createComputePipeline(device, {layout, shader});
    BindGroupEntry groupEntries[3];
    groupEntries[0].binding = 0;
    groupEntries[0].texture = textureView(texture);
    groupEntries[1].binding = 1;
    groupEntries[1].sampler = sampler;
    groupEntries[2].binding = 2;
    groupEntries[2].buffer = samples;
    BindGroup* group = createBindGroup(device, {groupLayout, groupEntries});

    CommandList* cmd = beginCommandList(device);
    cmdGenerateMips(cmd, texture, ResourceState::ShaderRead);
    cmdBindPipeline(cmd, pipeline);
    cmdBindGroup(cmd, 0, group);
    cmdDispatch(cmd, 1);
    waitForValue(device, QueueType::Graphics, submit(device, cmd));

    const Array<u8> bytes = readBuffer(device, samples, 16 * 16);
    const f32* s = reinterpret_cast<const f32*>(bytes.data());
    NT_EXPECT_NEAR(s[0], 1.0f, 0.01f); // mip 0 at the center: four red texels
    NT_EXPECT_NEAR(s[1], 0.0f, 0.01f);
    NT_EXPECT_NEAR(s[8 + 0], 15.0f / 16.0f, 0.02f); // mip 2
    NT_EXPECT_NEAR(s[8 + 1], 1.0f / 16.0f, 0.02f);

    destroyBindGroup(device, group);
    destroyPipeline(device, pipeline);
    destroyPipelineLayout(device, layout);
    destroyBindGroupLayout(device, groupLayout);
    destroyShaderModule(device, shader);
    destroySampler(device, sampler);
    destroyBuffer(device, samples);
    destroyTexture(device, texture);
    NT_EXPECT_CLEAN(td);
}

// --- Queues and threads ----------------------------------------------------------------------------------

// Compute on the async compute queue, then a copy on the graphics queue that waits for it.
NT_TEST(RhiGpu, CrossQueueTimelineWaits) {
    TestDevice td;
    NT_REQUIRE_DEVICE(td);
    Device* device = td.device;
    constexpr u32 kCount = 4096;
    Array<f32> input;
    for (u32 i = 0; i < kCount; ++i) input.push(static_cast<f32>(i % 100));
    Buffer* in = makeBuffer(device, kCount * 4, BufferUsage::Storage, MemoryType::GpuOnly, "Async input");
    Buffer* out = makeBuffer(device, kCount * 4, BufferUsage::Storage, MemoryType::GpuOnly, "Async output");
    Buffer* readback = makeBuffer(device, kCount * 4, BufferUsage::CopyDest, MemoryType::Readback, "Async readback");
    uploadBuffer(device, in, 0, input.data(), kCount * 4); // transfer queue when there is one

    ScalePipeline scale(device);
    const BindGroupEntry entries[] = {{0, 0, in}, {1, 0, out}};
    BindGroup* group = createBindGroup(device, {scale.groupLayout, entries});

    CommandList* compute = beginCommandList(device, QueueType::Compute, "Async compute");
    cmdBindPipeline(compute, scale.pipeline);
    cmdBindGroup(compute, 0, group);
    cmdPushConstants(compute, ScalePush{-1.0f, 100.0f, kCount, 0, 0});
    cmdDispatch(compute, kCount / 64);
    const u64 computeDone = submit(device, QueueType::Compute, Span<CommandList* const>(&compute, 1));

    CommandList* copy = beginCommandList(device, QueueType::Graphics, "Copy after compute");
    cmdCopyBuffer(copy, out, 0, readback, 0, kCount * 4);
    const QueueWait wait{QueueType::Compute, computeDone};
    const u64 copyDone = submit(device, QueueType::Graphics, Span<CommandList* const>(&copy, 1), Span<const QueueWait>(&wait, 1));
    waitForValue(device, QueueType::Graphics, copyDone);
    NT_EXPECT(isComplete(device, QueueType::Compute, computeDone));

    const f32* result = static_cast<const f32*>(readbackData(device, readback));
    u32 wrong = 0;
    for (u32 i = 0; i < kCount; ++i) wrong += result[i] != 100.0f - static_cast<f32>(i % 100);
    NT_EXPECT_EQ(wrong, 0u);
    NT_LOG_INFO("RhiTests", "async compute queue %d, transfer queue %d", td.features().asyncCompute, td.features().transferQueue);

    destroyBindGroup(device, group);
    destroyBuffer(device, in);
    destroyBuffer(device, out);
    destroyBuffer(device, readback);
    NT_EXPECT_CLEAN(td);
}

namespace {
struct RecordJob {
    Device* device;
    Buffer* buffer;
    u32 index;
    CommandList* list;
};
void recordFill(void* user) {
    RecordJob& job = *static_cast<RecordJob*>(user);
    job.list = beginCommandList(job.device, QueueType::Graphics, "Recorded on a worker thread");
    cmdFillBuffer(job.list, job.buffer, job.index * 1024, 1024, 0x01010101u * (job.index + 1));
}
} // namespace

NT_TEST(RhiGpu, CommandListsFromManyThreads) {
    TestDevice td;
    NT_REQUIRE_DEVICE(td);
    Device* device = td.device;
    constexpr u32 kThreads = 6;
    Buffer* buffer = makeBuffer(device, kThreads * 1024, BufferUsage::Storage, MemoryType::GpuOnly, "Filled by threads");
    RecordJob jobs[kThreads];
    platform::Thread threads[kThreads];
    for (u32 i = 0; i < kThreads; ++i) {
        jobs[i] = {device, buffer, i, nullptr};
        threads[i].start(&recordFill, &jobs[i]);
    }
    CommandList* lists[kThreads];
    for (u32 i = 0; i < kThreads; ++i) {
        threads[i].join();
        lists[i] = jobs[i].list;
    }
    waitForValue(device, QueueType::Graphics, submit(device, QueueType::Graphics, lists));
    const Array<u8> bytes = readBuffer(device, buffer, kThreads * 1024);
    u32 wrong = 0;
    for (u32 i = 0; i < kThreads * 1024; ++i) wrong += bytes[i] != i / 1024 + 1;
    NT_EXPECT_EQ(wrong, 0u);
    destroyBuffer(device, buffer);
    NT_EXPECT_CLEAN(td);
}

// --- Indirect and queries ----------------------------------------------------------------------------------

NT_TEST(RhiGpu, IndirectDrawsAndQueries) {
    TestDevice td;
    NT_REQUIRE_DEVICE(td);
    Device* device = td.device;
    const Features& f = td.features();
    TextureDesc colorDesc;
    colorDesc.format = Format::RGBA8Unorm;
    colorDesc.width = colorDesc.height = 64;
    colorDesc.usage = TextureUsage::ColorAttachment | TextureUsage::CopySource;
    Texture* color = createTexture(device, colorDesc);

    Array<Vertex> vertices;
    Array<u16> indices;
    addQuad(vertices, indices, -1, -1, 0, 1, 0.5f, {1, 0, 0, 1}); // left half
    addQuad(vertices, indices, 0, -1, 1, 1, 0.5f, {0, 1, 0, 1});  // right half
    Buffer* vertexBuffer = makeBuffer(device, vertices.size() * sizeof(Vertex), BufferUsage::Vertex);
    Buffer* indexBuffer = makeBuffer(device, indices.size() * 2, BufferUsage::Index);
    uploadBuffer(device, vertexBuffer, 0, vertices.data(), vertices.size() * sizeof(Vertex));
    uploadBuffer(device, indexBuffer, 0, indices.data(), indices.size() * 2);
    // Two indexed draws in one indirect buffer; the GPU-side count says draw only the first.
    const DrawIndexedIndirectArgs args[] = {{6, 1, 0, 0, 0}, {6, 1, 6, 0, 0}};
    const u32 count = 1;
    Buffer* argsBuffer = makeBuffer(device, sizeof(args) + 16, BufferUsage::Indirect);
    uploadBuffer(device, argsBuffer, 0, args, sizeof(args));
    uploadBuffer(device, argsBuffer, sizeof(args), &count, 4);
    const u64 countOffset = sizeof(args);

    QueryPool* timestamps = createQueryPool(device, QueryType::Timestamp, 2, "Timestamps");
    QueryPool* occlusion = createQueryPool(device, QueryType::Occlusion, 1, "Occlusion");
    QueryPool* statistics = f.pipelineStatistics ? createQueryPool(device, QueryType::PipelineStatistics, 1, "Statistics") : nullptr;
    TrianglePipeline pipeline(device, Format::RGBA8Unorm, Format::Undefined);

    CommandList* cmd = beginCommandList(device);
    cmdResetQueries(cmd, timestamps, 0, 2);
    cmdResetQueries(cmd, occlusion, 0, 1);
    if (statistics) cmdResetQueries(cmd, statistics, 0, 1);
    cmdBarrier(cmd, TextureBarrier{color, ResourceState::Undefined, ResourceState::ColorAttachment});
    const ColorAttachment attachment{textureView(color), LoadOp::Clear, StoreOp::Store, {0, 0, 0, 1}};
    RenderingDesc pass;
    pass.colors = {&attachment, 1};
    pass.timestamps = timestamps;
    pass.occlusionQueries = occlusion;
    cmdBeginRendering(cmd, pass);
    cmdBindPipeline(cmd, pipeline.pipeline);
    cmdBindVertexBuffer(cmd, 0, vertexBuffer);
    cmdBindIndexBuffer(cmd, indexBuffer, 0, IndexType::UInt16);
    cmdBeginQuery(cmd, occlusion, 0);
    if (statistics) cmdBeginQuery(cmd, statistics, 0);
    if (f.drawIndirectCount) {
        cmdDrawIndexedIndirectCount(cmd, argsBuffer, 0, argsBuffer, countOffset, 2);
    } else {
        cmdDrawIndexedIndirect(cmd, argsBuffer, 0, 1);
    }
    if (statistics) cmdEndQuery(cmd, statistics, 0);
    cmdEndQuery(cmd, occlusion, 0);
    cmdEndRendering(cmd);
    cmdResolveQueries(cmd, timestamps, 0, 2);
    waitForValue(device, QueueType::Graphics, submit(device, cmd));

    const Array<u8> pixels = readTexture(device, color, ResourceState::ColorAttachment);
    NT_EXPECT(pixelAt(pixels, 64, 10, 32).r == 255); // the first draw
    NT_EXPECT(pixelAt(pixels, 64, 50, 32).g == 0);   // the second was cut off by the count

    u64 times[2] = {};
    NT_EXPECT(queryResults(device, timestamps, 0, 2, times));
    NT_EXPECT(times[1] >= times[0]);
    u64 samples = 0;
    NT_EXPECT(queryResults(device, occlusion, 0, 1, &samples));
    NT_EXPECT(samples > 0); // visible (Vulkan without precise queries may report any non-zero count)
    if (statistics) {
        u64 stats[static_cast<u32>(PipelineStatistic::Count)] = {};
        NT_EXPECT(queryResults(device, statistics, 0, 1, stats));
        NT_EXPECT_EQ(stats[static_cast<u32>(PipelineStatistic::InputAssemblyVertices)], 6u);
        NT_EXPECT_EQ(stats[static_cast<u32>(PipelineStatistic::FragmentShaderInvocations)] >= 32u * 64u, true);
    }

    destroyQueryPool(device, timestamps);
    destroyQueryPool(device, occlusion);
    destroyQueryPool(device, statistics);
    destroyBuffer(device, vertexBuffer);
    destroyBuffer(device, indexBuffer);
    destroyBuffer(device, argsBuffer);
    destroyTexture(device, color);
    NT_EXPECT_CLEAN(td);
}

// --- Mesh shaders, ray tracing, local read -----------------------------------------------------------------------

NT_TEST(RhiGpu, MeshShaderPipeline) {
    TestDevice td;
    NT_REQUIRE_DEVICE(td);
    if (!td.features().meshShaders) return;
    Device* device = td.device;
    TextureDesc colorDesc;
    colorDesc.format = Format::RGBA8Unorm;
    colorDesc.width = colorDesc.height = 16;
    colorDesc.usage = TextureUsage::ColorAttachment | TextureUsage::CopySource;
    Texture* color = createTexture(device, colorDesc);
    ShaderModule* mesh = createShaderModule(device, kRhiTest_meshMain);
    ShaderModule* fragment = createShaderModule(device, kRhiTest_triangleFragment);
    PipelineLayout* layout = createPipelineLayout(device, {});
    const ColorTargetState target{Format::RGBA8Unorm, BlendState::opaque()};
    GraphicsPipelineDesc desc;
    desc.layout = layout;
    desc.mesh = mesh;
    desc.fragment = fragment;
    desc.colorTargets = {&target, 1};
    desc.debugName = "Mesh shader";
    Pipeline* pipeline = createGraphicsPipeline(device, desc);
    NT_REQUIRE(pipeline != nullptr);

    CommandList* cmd = beginCommandList(device);
    cmdBarrier(cmd, TextureBarrier{color, ResourceState::Undefined, ResourceState::ColorAttachment});
    const ColorAttachment attachment{textureView(color), LoadOp::Clear, StoreOp::Store, {0, 0, 0, 1}};
    RenderingDesc pass;
    pass.colors = {&attachment, 1};
    cmdBeginRendering(cmd, pass);
    cmdBindPipeline(cmd, pipeline);
    cmdDrawMeshTasks(cmd, 1);
    cmdEndRendering(cmd);
    waitForValue(device, QueueType::Graphics, submit(device, cmd));
    const Array<u8> pixels = readTexture(device, color, ResourceState::ColorAttachment);
    const Pixel p = pixelAt(pixels, 16, 8, 8);
    NT_EXPECT(p.r == 0 && p.g == 255 && p.b == 255);

    destroyPipeline(device, pipeline);
    destroyPipelineLayout(device, layout);
    destroyShaderModule(device, mesh);
    destroyShaderModule(device, fragment);
    destroyTexture(device, color);
    NT_EXPECT_CLEAN(td);
}

namespace {
// A BLAS with one triangle covering x,y in [-1, 1] above the line x + y = 0 ... (the lower-left half)
// and a TLAS with it twice: instance 7 at z = 0 and instance 9 moved to x + 4 (out of view).
struct RayScene {
    Device* device;
    Buffer* vertices = nullptr;
    Buffer* instances = nullptr;
    Buffer* scratch = nullptr;
    AccelerationStructure* blas = nullptr;
    AccelerationStructure* tlas = nullptr;
    explicit RayScene(Device* d) : device(d) {
        const f32 triangle[] = {-1, -1, 0, 1, -1, 0, -1, 1, 0};
        vertices = makeBuffer(d, sizeof(triangle), BufferUsage::AccelerationStructureInput, MemoryType::GpuOnly, "RT vertices");
        uploadBuffer(d, vertices, 0, triangle, sizeof(triangle));
        AccelerationStructureGeometry geometry;
        geometry.vertices = vertices;
        geometry.vertexCount = 3;
        BlasDesc blasDesc;
        blasDesc.geometries = {&geometry, 1};
        blasDesc.debugName = "Triangle BLAS";
        blas = createBlas(d, blasDesc);
        tlas = createTlas(d, {2, false, "Test TLAS"});

        AccelerationStructureInstance items[2] = {};
        for (u32 i = 0; i < 2; ++i) {
            items[i].transform[0][0] = items[i].transform[1][1] = items[i].transform[2][2] = 1.0f;
            items[i].mask = 0xFF;
            items[i].flags = kInstanceDisableCulling;
            items[i].blasAddress = accelerationStructureAddress(blas);
        }
        items[0].instanceId = 7;
        items[1].instanceId = 9;
        items[1].transform[0][3] = 4.0f;
        instances = makeBuffer(d, sizeof(items), BufferUsage::AccelerationStructureInput, MemoryType::GpuOnly, "Instances");
        uploadBuffer(d, instances, 0, items, sizeof(items));
        const u64 blasScratch = accelerationStructureScratchSize(blas);
        scratch = makeBuffer(d, blasScratch + accelerationStructureScratchSize(tlas), BufferUsage::AccelerationStructureScratch,
                             MemoryType::GpuOnly, "RT scratch");
        CommandList* cmd = beginCommandList(d, QueueType::Graphics, "Build acceleration structures");
        cmdBuildBlas(cmd, blas, blasDesc, scratch, 0);
        cmdAccelerationStructureBarrier(cmd);
        cmdBuildTlas(cmd, tlas, instances, 0, 2, scratch, blasScratch);
        cmdAccelerationStructureBarrier(cmd);
        waitForValue(d, QueueType::Graphics, submit(d, cmd));
    }
    ~RayScene() {
        destroyAccelerationStructure(device, tlas);
        destroyAccelerationStructure(device, blas);
        destroyBuffer(device, vertices);
        destroyBuffer(device, instances);
        destroyBuffer(device, scratch);
    }
};

// Cell (x, y) of the 8x8 grid is inside the triangle when its center satisfies u + v < 1.
bool cellHits(u32 x, u32 y) {
    const f32 px = (static_cast<f32>(x) + 0.5f) / 4.0f - 1.0f;
    const f32 py = (static_cast<f32>(y) + 0.5f) / 4.0f - 1.0f;
    return (px + 1.0f) / 2.0f + (py + 1.0f) / 2.0f < 1.0f;
}
} // namespace

NT_TEST(RhiGpu, RayTracingPipelineAndRayQueries) {
    TestDevice td;
    NT_REQUIRE_DEVICE(td);
    if (!td.features().rayTracingPipeline || !td.features().rayQuery) return;
    Device* device = td.device;
    RayScene scene(device);
    NT_REQUIRE(scene.blas && scene.tlas);
    Buffer* hits = makeBuffer(device, 64 * 4, BufferUsage::Storage, MemoryType::GpuOnly, "Hits");

    const BindGroupLayoutEntry entries[] = {{0, BindingType::AccelerationStructure, ShaderStage::All},
                                            {1, BindingType::StorageBuffer, ShaderStage::All}};
    BindGroupLayout* groupLayout = createBindGroupLayout(device, {entries});
    BindGroupLayout* groups[] = {groupLayout};
    PipelineLayout* layout = createPipelineLayout(device, {groups});
    BindGroupEntry groupEntries[2];
    groupEntries[0].binding = 0;
    groupEntries[0].accelerationStructure = scene.tlas;
    groupEntries[1].binding = 1;
    groupEntries[1].buffer = hits;
    BindGroup* group = createBindGroup(device, {groupLayout, groupEntries});

    ShaderModule* rayGen = createShaderModule(device, kRhiTest_rayGenMain);
    ShaderModule* miss = createShaderModule(device, kRhiTest_missMain);
    ShaderModule* closestHit = createShaderModule(device, kRhiTest_closestHitMain);
    ShaderModule* rayQuery = createShaderModule(device, kRhiTest_rayQueryMain);
    const HitGroup hitGroup{closestHit, nullptr, nullptr};
    RayTracingPipelineDesc rtDesc;
    rtDesc.layout = layout;
    rtDesc.rayGen = rayGen;
    rtDesc.missShaders = {&miss, 1};
    rtDesc.hitGroups = {&hitGroup, 1};
    rtDesc.debugName = "Test ray tracing";
    Pipeline* rtPipeline = createRayTracingPipeline(device, rtDesc);
    Pipeline* queryPipeline = createComputePipeline(device, {layout, rayQuery, "Ray query"});
    NT_REQUIRE(rtPipeline && queryPipeline);

    auto check = [&](u32 hitValue) {
        const Array<u8> bytes = readBuffer(device, hits, 64 * 4);
        const u32* values = reinterpret_cast<const u32*>(bytes.data());
        u32 wrong = 0;
        for (u32 y = 0; y < 8; ++y) {
            for (u32 x = 0; x < 8; ++x) {
                if (x + y == 7) continue; // centered exactly on the triangle edge: either answer is valid
                wrong += values[y * 8 + x] != (cellHits(x, y) ? hitValue : 0u);
            }
        }
        return wrong;
    };

    CommandList* cmd = beginCommandList(device);
    cmdBindPipeline(cmd, rtPipeline);
    cmdBindGroup(cmd, 0, group);
    cmdTraceRays(cmd, 8, 8);
    waitForValue(device, QueueType::Graphics, submit(device, cmd));
    NT_EXPECT_EQ(check(100 + 7), 0u); // instance 9 is out of the rays' way

    cmd = beginCommandList(device);
    cmdBindPipeline(cmd, queryPipeline);
    cmdBindGroup(cmd, 0, group);
    cmdDispatch(cmd, 1);
    waitForValue(device, QueueType::Graphics, submit(device, cmd));
    NT_EXPECT_EQ(check(200 + 7), 0u);

    destroyPipeline(device, rtPipeline);
    destroyPipeline(device, queryPipeline);
    destroyShaderModule(device, rayGen);
    destroyShaderModule(device, miss);
    destroyShaderModule(device, closestHit);
    destroyShaderModule(device, rayQuery);
    destroyBindGroup(device, group);
    destroyPipelineLayout(device, layout);
    destroyBindGroupLayout(device, groupLayout);
    destroyBuffer(device, hits);
    NT_EXPECT_CLEAN(td);
}

// Two draws in one pass: the second reads what the first wrote, through tile memory.
NT_TEST(RhiGpu, LocalReadInOnePass) {
    TestDevice td;
    NT_REQUIRE_DEVICE(td);
    if (!td.features().localRead) return;
    Device* device = td.device;
    TextureDesc colorDesc;
    colorDesc.format = Format::RGBA8Unorm;
    colorDesc.width = colorDesc.height = 16;
    colorDesc.usage = TextureUsage::ColorAttachment | TextureUsage::InputAttachment | TextureUsage::CopySource;
    Texture* color = createTexture(device, colorDesc);

    const BindGroupLayoutEntry entry{0, BindingType::InputAttachment, ShaderStage::Fragment};
    BindGroupLayout* groupLayout = createBindGroupLayout(device, {{&entry, 1}});
    BindGroupLayout* groups[] = {groupLayout};
    PipelineLayout* readLayout = createPipelineLayout(device, {groups});
    BindGroupEntry groupEntry;
    groupEntry.texture = textureView(color);
    BindGroup* group = createBindGroup(device, {groupLayout, {&groupEntry, 1}});

    TrianglePipeline first(device, Format::RGBA8Unorm, Format::Undefined);
    ShaderModule* vertex = createShaderModule(device, kRhiTest_triangleVertex);
    ShaderModule* fragment = createShaderModule(device, kRhiTest_localReadFragment);
    const VertexAttribute attributes[] = {{0, Format::RGB32Float, 0}, {1, Format::RGBA32Float, 12}};
    const VertexBufferLayout vertexLayout{sizeof(Vertex), false, attributes};
    const ColorTargetState target{Format::RGBA8Unorm, BlendState::opaque()};
    GraphicsPipelineDesc desc;
    desc.layout = readLayout;
    desc.vertex = vertex;
    desc.fragment = fragment;
    desc.vertexBuffers = {&vertexLayout, 1};
    desc.colorTargets = {&target, 1};
    desc.localRead = true;
    Pipeline* second = createGraphicsPipeline(device, desc);
    NT_REQUIRE(second != nullptr);

    const Vertex fullScreen[] = {{-1, -1, 0, 0.25f, 0.125f, 0, 1}, {3, -1, 0, 0.25f, 0.125f, 0, 1}, {-1, 3, 0, 0.25f, 0.125f, 0, 1}};
    const TransientAllocation vertices = allocateTransient(device, sizeof(fullScreen));
    __builtin_memcpy(vertices.cpu, fullScreen, sizeof(fullScreen));

    CommandList* cmd = beginCommandList(device);
    cmdBarrier(cmd, TextureBarrier{color, ResourceState::Undefined, ResourceState::ColorAttachment});
    const ColorAttachment attachment{textureView(color), LoadOp::Clear, StoreOp::Store, {0, 0, 0, 1}};
    RenderingDesc pass;
    pass.colors = {&attachment, 1};
    cmdBeginRendering(cmd, pass);
    cmdBindPipeline(cmd, first.pipeline);
    cmdBindVertexBuffer(cmd, 0, vertices.buffer, vertices.offset);
    cmdDraw(cmd, 3);
    cmdLocalReadBarrier(cmd);
    cmdBindPipeline(cmd, second);
    cmdBindGroup(cmd, 0, group);
    cmdDraw(cmd, 3);
    cmdEndRendering(cmd);
    waitForValue(device, QueueType::Graphics, submit(device, cmd));

    const Array<u8> pixels = readTexture(device, color, ResourceState::ColorAttachment);
    const Pixel p = pixelAt(pixels, 16, 8, 8);
    NT_EXPECT(p.r >= 126 && p.r <= 129); // 0.25 * 2
    NT_EXPECT(p.g >= 62 && p.g <= 65);   // 0.125 * 2
    NT_EXPECT_EQ(p.a, 255u);

    destroyPipeline(device, second);
    destroyPipelineLayout(device, readLayout);
    destroyBindGroup(device, group);
    destroyBindGroupLayout(device, groupLayout);
    destroyShaderModule(device, vertex);
    destroyShaderModule(device, fragment);
    destroyTexture(device, color);
    NT_EXPECT_CLEAN(td);
}

// --- Lifetime, memory, cache, device loss -----------------------------------------------------------------------

NT_TEST(RhiGpu, DeferredDestructionAndMemory) {
    TestDevice td;
    NT_REQUIRE_DEVICE(td);
    Device* device = td.device;
    const MemoryStats before = memoryStats(device);
    Buffer* buffers[64];
    for (Buffer*& b : buffers) b = makeBuffer(device, 1 << 20, BufferUsage::Storage);
    Buffer* big = makeBuffer(device, 300ull << 20, BufferUsage::Storage, MemoryType::GpuOnly, "Big (dedicated)");
    const MemoryStats during = memoryStats(device);
    NT_EXPECT(during.usedBytes >= before.usedBytes + 64ull * (1 << 20));
    NT_EXPECT(during.dedicatedBytes >= 300ull << 20);
    NT_EXPECT(during.deviceLocalBudget == 0 || during.deviceLocalBudget > during.deviceLocalUsage);

    // Destroyed while the GPU still uses them: freed only after that work completes.
    CommandList* cmd = beginFrame(device);
    for (Buffer* b : buffers) cmdFillBuffer(cmd, b, 0, 1 << 20, 7);
    cmdFillBuffer(cmd, big, 0, 300ull << 20, 7);
    endFrame(device);
    for (Buffer* b : buffers) destroyBuffer(device, b);
    destroyBuffer(device, big);
    NT_EXPECT(memoryStats(device).dedicatedBytes >= 300ull << 20); // not yet
    for (u32 i = 0; i < kMaxFramesInFlight + 1; ++i) {
        if (beginFrame(device)) endFrame(device);
    }
    const MemoryStats after = memoryStats(device);
    NT_EXPECT_EQ(after.dedicatedBytes, before.dedicatedBytes);
    NT_EXPECT_EQ(after.usedBytes, before.usedBytes);
    NT_EXPECT_CLEAN(td);
}

NT_TEST(RhiGpu, PipelineCacheRoundTrip) {
    String path;
    platform::currentDirectory(path);
    path.append("/rhi_test_pipeline_cache.bin");
    platform::deleteFile(path.cStr());
    {
        TestDevice td(Tier::Desktop, path.cStr());
        NT_REQUIRE_DEVICE(td);
        ScalePipeline scale(td.device);
        NT_EXPECT(savePipelineCache(td.device));
        NT_EXPECT_CLEAN(td);
    }
    NT_EXPECT(platform::fileExists(path.cStr()));
    {
        TestDevice td(Tier::Desktop, path.cStr()); // loads it
        NT_REQUIRE_DEVICE(td);
        ScalePipeline scale(td.device);
        NT_EXPECT(scale.pipeline != nullptr);
        NT_EXPECT_CLEAN(td);
    }
    platform::deleteFile(path.cStr());
}

namespace {
u32 g_lostCalls = 0;
String g_lostMarkers;
void onLost(void*, const DeviceFaultInfo& info) {
    ++g_lostCalls;
    g_lostMarkers = info.lastMarkers;
}
} // namespace

NT_TEST(RhiGpu, DeviceLostHandling) {
    TestDevice td;
    NT_REQUIRE_DEVICE(td);
    Device* device = td.device;
    setDeviceLostCallback(device, &onLost, nullptr);
    CommandList* cmd = beginFrame(device);
    cmdBeginMarker(cmd, "Shadow pass");
    cmdEndMarker(cmd);
    endFrame(device);
    waitIdle(device);
    g_lostCalls = 0;
    debugSimulateDeviceLost(device);
    NT_EXPECT(isDeviceLost(device));
    NT_EXPECT_EQ(g_lostCalls, 1u);
    NT_EXPECT(g_lostMarkers.view().contains("Shadow pass"));
    NT_EXPECT(beginFrame(device) == nullptr);
    NT_EXPECT(beginCommandList(device) == nullptr);
    debugSimulateDeviceLost(device); // reported once
    NT_EXPECT_EQ(g_lostCalls, 1u);
}

#endif

#if !defined(__wasm__)
#include "RhiTest.constantMain.h"

NT_TEST(RhiGpu, SpecializationConstants) {
    TestDevice td;
    NT_REQUIRE_DEVICE(td);
    Device* device = td.device;
    Buffer* output = makeBuffer(device, 16, BufferUsage::Storage, MemoryType::GpuOnly, "Constant output");
    ShaderModule* shader = createShaderModule(device, kRhiTest_constantMain);
    const BindGroupLayoutEntry entry{1, BindingType::StorageBuffer, ShaderStage::Compute};
    BindGroupLayout* groupLayout = createBindGroupLayout(device, {{&entry, 1}});
    BindGroupLayout* groups[] = {groupLayout};
    PipelineLayout* layout = createPipelineLayout(device, {groups});
    const BindGroupEntry groupEntry{1, 0, output};
    BindGroup* group = createBindGroup(device, {groupLayout, {&groupEntry, 1}});
    const SpecializationConstant constants[] = {SpecializationConstant::uintValue(7, 21), SpecializationConstant::boolValue(8, true),
                                                SpecializationConstant::floatValue(9, 0.5f)};
    ComputePipelineDesc desc{layout, shader, "Specialized"};
    desc.constants = constants;
    Pipeline* pipeline = createComputePipeline(device, desc);
    CommandList* cmd = beginCommandList(device);
    cmdBindPipeline(cmd, pipeline);
    cmdBindGroup(cmd, 0, group);
    cmdDispatch(cmd, 1);
    waitForValue(device, QueueType::Graphics, submit(device, cmd));
    const Array<u8> bytes = readBuffer(device, output, 4);
    NT_EXPECT_EQ(*reinterpret_cast<const f32*>(bytes.data()), 21.0f); // 21 * 2 * 0.5
    destroyPipeline(device, pipeline);
    destroyBindGroup(device, group);
    destroyPipelineLayout(device, layout);
    destroyBindGroupLayout(device, groupLayout);
    destroyShaderModule(device, shader);
    destroyBuffer(device, output);
    NT_EXPECT_CLEAN(td);
}

#if NT_ENABLE_SHADER_RELOAD
// A shader of two files is changed while a pipeline uses it.
NT_TEST(RhiGpu, ShaderReload) {
    TestDevice td;
    NT_REQUIRE_DEVICE(td);
    Device* device = td.device;
    NT_REQUIRE(kRhiTest_constantMain.recipe != nullptr);
    const StringView built = kRhiTest_constantMain.recipe;
    const String compiler(built.substr(0, built.find('\n')));
    String base;
    NT_REQUIRE(platform::knownFolderPath(platform::KnownFolder::Temp, base) == platform::FileError::None);
    const String folder = String::format("%s/Nothonics Reload Test", base.cStr()); // (names have spaces, too)
    NT_REQUIRE(platform::createDirectory(folder.cStr()) == platform::FileError::None);
    const String main = folder + "/Main.slang", part = folder + "/Part.slang", code = folder + "/Main.spv", list = folder + "/Main.d";
    auto write = [](const String& path, StringView text) { return platform::writeFile(path.cStr(), text.data(), text.size()) == platform::FileError::None; };
    NT_REQUIRE(write(main, "#include \"Part.slang\"\n"
                           "[[vk::binding(1, 0)]] RWStructuredBuffer<float> gOutput;\n"
                           "[vk::constant_id(7)] const uint kAnswer = 1;\n"
                           "[shader(\"compute\")] [numthreads(1, 1, 1)]\n"
                           "void reloadMain(uint3 id : SV_DispatchThreadID) { gOutput[0] = value() * kAnswer; }\n"));
    NT_REQUIRE(write(part, "float value() { return 1.0; }\n"));

    const char* flags = "-target\nspirv\n-profile\nspirv_1_6\n-entry\nreloadMain\n-stage\ncompute\n-fvk-use-entrypoint-name";
    const String recipe = String::format("%s\n%s\n%s\n%s", compiler.cStr(), list.cStr(), main.cStr(), flags);
    const StringView arguments[] = {main, "-target", "spirv", "-profile", "spirv_1_6", "-entry", "reloadMain", "-stage", "compute",
                                    "-fvk-use-entrypoint-name", "-o", code, "-depfile", list};
    String printed;
    const i32 result = platform::runProcess(compiler, arguments, &printed);
    if (result != 0) NT_LOG_ERROR("RhiTests", "%s", printed.cStr());
    NT_REQUIRE(result == 0);
    Array<u8> words;
    NT_REQUIRE(platform::readFile(code.cStr(), words) == platform::FileError::None);
    const ShaderCode shaderCode{words.data(), words.size(), "reloadMain", ShaderStage::Compute, recipe.cStr()};

    ShaderModule* shader = createShaderModule(device, shaderCode);
    const BindGroupLayoutEntry entry{1, BindingType::StorageBuffer, ShaderStage::Compute};
    BindGroupLayout* groupLayout = createBindGroupLayout(device, {{&entry, 1}});
    BindGroupLayout* groups[] = {groupLayout};
    PipelineLayout* layout = createPipelineLayout(device, {groups});
    Buffer* output = makeBuffer(device, 16, BufferUsage::Storage, MemoryType::GpuOnly, "Reload output");
    const BindGroupEntry groupEntry{1, 0, output};
    BindGroup* group = createBindGroup(device, {groupLayout, {&groupEntry, 1}});
    const SpecializationConstant constants[] = {SpecializationConstant::uintValue(7, 10)};
    Pipeline* pipeline = createComputePipeline(device, {layout, shader, "Reloaded", constants});
    destroyShaderModule(device, shader); // the pipeline does not need it, not even to reload
    ScalePipeline untouched(device);

    auto run = [&](Pipeline* used) {
        CommandList* cmd = beginCommandList(device);
        cmdBindPipeline(cmd, used);
        cmdBindGroup(cmd, 0, group);
        cmdDispatch(cmd, 1);
        waitForValue(device, QueueType::Graphics, submit(device, cmd));
        const Array<u8> bytes = readBuffer(device, output, 4);
        return *reinterpret_cast<const f32*>(bytes.data());
    };
    ShaderReloader reloader;
    NT_REQUIRE(reloader.start(device));
    // Waits for a change to be noticed and dealt with.
    auto settle = [&] {
        const f64 start = platform::secondsNow();
        bool noticed = false;
        while (platform::secondsNow() - start < 20.0) {
            reloader.update();
            if (reloader.compiling()) noticed = true;
            else if (noticed) return platform::secondsNow() - start;
            platform::sleepSeconds(0.002);
        }
        return -1.0;
    };
    NT_EXPECT_EQ(run(pipeline), 10.0f);
    NT_EXPECT(!reloader.compiling());

    NT_REQUIRE(write(part, "float value() { return 2.5; }\n"));
    const f64 seconds = settle();
    NT_LOG_INFO("RhiTests", "Reloaded %.0f ms after saving", seconds * 1000.0);
    NT_EXPECT(seconds > 0.0);
    NT_EXPECT(reloader.errors().empty());
    NT_EXPECT_EQ(reloader.reloads(), 1u);
    NT_EXPECT_EQ(run(pipeline), 25.0f);

    // Errors keep what works.
    NT_REQUIRE(write(part, "float value() { return nonsense; }\n"));
    NT_EXPECT(settle() > 0.0);
    NT_EXPECT(reloader.errors().view().contains("nonsense"));
    NT_EXPECT_EQ(run(pipeline), 25.0f);

    // So does code that wants more than the program gives.
    NT_REQUIRE(write(part, "[[vk::binding(2, 0)]] RWStructuredBuffer<float> gMore;\nfloat value() { return gMore[0]; }\n"));
    NT_EXPECT(settle() > 0.0);
    NT_EXPECT(reloader.errors().view().contains("binding 0.2"));
    NT_EXPECT_EQ(run(pipeline), 25.0f);
    NT_EXPECT_EQ(reloader.reloads(), 1u);

    NT_REQUIRE(write(part, "float value() { return 4.0; }\n"));
    NT_EXPECT(settle() > 0.0);
    NT_EXPECT(reloader.errors().empty());
    NT_EXPECT_EQ(run(pipeline), 40.0f);
    // Pipelines made later from the program's old code are up to date as well.
    shader = createShaderModule(device, shaderCode);
    Pipeline* later = createComputePipeline(device, {layout, shader, "Later"});
    NT_EXPECT_EQ(run(later), 4.0f);

    reloader.stop();
    destroyPipeline(device, later);
    destroyPipeline(device, pipeline);
    destroyShaderModule(device, shader);
    destroyBindGroup(device, group);
    destroyPipelineLayout(device, layout);
    destroyBindGroupLayout(device, groupLayout);
    destroyBuffer(device, output);
    const String* const files[] = {&main, &part, &code, &list};
    for (const String* file : files) platform::deleteFile(file->cStr());
    platform::deleteDirectory(folder.cStr());
    NT_EXPECT_CLEAN(td);
}
#endif
#endif
