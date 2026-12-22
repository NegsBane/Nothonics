// The block encoders and decoders against the decoder in the GPU, which has the last word on the formats.

#if !defined(__wasm__)

#include "RenderTestUtil.h"

#include <Nothonics/Asset/BlockCompression.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Half.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/TexturePool.h>

#include "Texels.loadTexels.h"

using namespace nt;
using namespace nt::rhi;
using asset::BlockFormat;

using rendertest::Gpu;

namespace {

Format gpuFormat(BlockFormat format) {
    switch (format) {
    case BlockFormat::BC1: return Format::BC1Unorm;
    case BlockFormat::BC3: return Format::BC3Unorm;
    case BlockFormat::BC4: return Format::BC4Unorm;
    case BlockFormat::BC5: return Format::BC5Unorm;
    case BlockFormat::BC6H: return Format::BC6HUfloat;
    case BlockFormat::BC7: return Format::BC7Unorm;
    case BlockFormat::ETC2: return Format::ETC2RGB8Unorm;
    case BlockFormat::ETC2A: return Format::ETC2RGBA8Unorm;
    case BlockFormat::EACR: return Format::EACR11Unorm;
    case BlockFormat::EACRG: return Format::EACRG11Unorm;
    case BlockFormat::ASTC4x4: return Format::ASTC4x4Unorm;
    }
    return Format::Undefined;
}

// Four floats per pixel, as a shader reads them.
Array<f32> decodeOnGpu(Device* device, Span<const u8> blocks, BlockFormat format, u32 width, u32 height) {
    TextureDesc desc;
    desc.format = gpuFormat(format);
    desc.width = width;
    desc.height = height;
    desc.usage = TextureUsage::Sampled | TextureUsage::CopyDest;
    Texture* texture = createTexture(device, desc);
    uploadTexture(device, texture, 0, 0, 1, blocks.data());
    const u64 size = static_cast<u64>(width) * height * 16;
    BufferDesc bufferDesc;
    bufferDesc.size = size;
    bufferDesc.usage = BufferUsage::Storage | BufferUsage::CopySource;
    Buffer* texels = createBuffer(device, bufferDesc);
    bufferDesc.usage = BufferUsage::CopyDest;
    bufferDesc.memory = MemoryType::Readback;
    Buffer* readback = createBuffer(device, bufferDesc);
    ShaderModule* shader = createShaderModule(device, kTexels_loadTexels);
    const BindGroupLayoutEntry entries[] = {{0, BindingType::SampledTexture, ShaderStage::Compute}, {1, BindingType::StorageBuffer, ShaderStage::Compute}};
    BindGroupLayout* groupLayout = createBindGroupLayout(device, {entries});
    BindGroupLayout* groups[] = {groupLayout};
    PipelineLayout* layout = createPipelineLayout(device, {groups});
    Pipeline* pipeline = createComputePipeline(device, {layout, shader});
    BindGroupEntry groupEntries[2];
    groupEntries[0].binding = 0;
    groupEntries[0].texture = textureView(texture);
    groupEntries[1].binding = 1;
    groupEntries[1].buffer = texels;
    BindGroup* group = createBindGroup(device, {groupLayout, groupEntries});
    CommandList* commands = beginCommandList(device);
    cmdBindPipeline(commands, pipeline);
    cmdBindGroup(commands, 0, group);
    cmdDispatch(commands, (width + 7) / 8, (height + 7) / 8);
    cmdBarrier(commands, BufferBarrier{texels, ResourceState::General, ResourceState::CopySource});
    cmdCopyBuffer(commands, texels, 0, readback, 0, size);
    waitForValue(device, QueueType::Graphics, submit(device, commands));
    Array<f32> result;
    result.resize(width * height * 4);
    __builtin_memcpy(result.data(), readbackData(device, readback), static_cast<usize>(size));
    destroyBindGroup(device, group);
    destroyPipeline(device, pipeline);
    destroyPipelineLayout(device, layout);
    destroyBindGroupLayout(device, groupLayout);
    destroyShaderModule(device, shader);
    destroyBuffer(device, readback);
    destroyBuffer(device, texels);
    destroyTexture(device, texture);
    return result;
}

} // namespace

NT_TEST(BlockCompression, DecodesLikeTheGpu) {
    Gpu gpu;
    if (!gpu) return;
    constexpr u32 kWidth = 256, kHeight = 256, kBlocks = kWidth * kHeight / 16;
    const BlockFormat formats[] = {BlockFormat::BC1, BlockFormat::BC3, BlockFormat::BC4, BlockFormat::BC5, BlockFormat::BC7,
                                   BlockFormat::ETC2, BlockFormat::ETC2A, BlockFormat::EACR, BlockFormat::EACRG, BlockFormat::ASTC4x4};
    Pcg32 random(11);
    for (const BlockFormat format : formats) {
        if (!render::gpuReads(gpu.device, gpuFormat(format))) continue; // computers know BC, phones the others, and software all
        Array<u8> blocks;
        for (u32 i = 0; i < kBlocks * asset::blockBytes(format); ++i) blocks.push(static_cast<u8>(random.nextU32() >> 24));
        if (format == BlockFormat::BC7) { // every mode as often as the others, and the reserved one
            for (u32 b = 0; b < kBlocks; ++b) {
                const u32 mode = b % 9;
                blocks[b * 16] = mode == 8 ? u8{0} : static_cast<u8>((blocks[b * 16] | 1u) << mode);
            }
        }
        const Array<f32> expected = decodeOnGpu(gpu.device, blocks.span(), format, kWidth, kHeight);
        asset::Image decoded;
        NT_REQUIRE(asset::decodeBlocks(blocks.span(), format, kWidth, kHeight, decoded));
        // BC7 is exact by definition. In the others GPUs weigh the values between the ends a little differently:
        // NVIDIA's take 0.187 for a fifth.
        const bool phone = format >= BlockFormat::ETC2;
        const f32 allowed = phone ? 1.01f : format == BlockFormat::BC7 ? 0.01f : 8.0f, allowedMean = phone ? 0.6f : format == BlockFormat::BC7 ? 0.01f : 1.5f;
        f32 worst = 0.0f, sum = 0.0f;
        for (u32 i = 0; i < kWidth * kHeight * 4; ++i) {
            const f32 off = abs(expected[i] * 255.0f - static_cast<f32>(decoded.pixels[i]));
            worst = max(worst, off);
            sum += off;
        }
        const f32 mean = sum / static_cast<f32>(kWidth * kHeight * 4);
        if (!NT_EXPECT(worst <= allowed && mean <= allowedMean)) {
            NT_LOG_ERROR("RenderTests", "Format %u: off by %.2f, %.2f on average", static_cast<u32>(format), static_cast<f64>(worst), static_cast<f64>(mean));
        }
    }
    NT_EXPECT_EQ(debugValidationMessageCount(gpu.device), 0u);
}

NT_TEST(BlockCompression, Bc6hOnTheGpu) {
    Gpu gpu;
    if (!gpu) return;
    // Smooth, with a range from shadow to sun, and a hard edge.
    asset::Image sky;
    sky.width = 128;
    sky.height = 64;
    sky.channels = 3;
    sky.type = asset::SampleType::F32;
    sky.pixels.resize(sky.width * sky.height * 12);
    for (u32 y = 0; y < sky.height; ++y) {
        for (u32 x = 0; x < sky.width; ++x) {
            const f32 u = static_cast<f32>(x) / 127.0f, v = static_cast<f32>(y) / 63.0f, sun = exp(-20.0f * ((u - 0.7f) * (u - 0.7f) + (v - 0.4f) * (v - 0.4f)));
            f32 color[3] = {0.2f + v * 0.5f + sun * 500.0f, 0.4f + v * 0.3f + sun * 400.0f, 1.0f + sun * 300.0f};
            if (v > 0.8f) color[0] = 0.02f, color[1] = 0.03f * u, color[2] = 0.0f;
            __builtin_memcpy(sky.at(x, y), color, 12);
        }
    }
    f32 previous = 1e30f;
    const asset::BlockQuality qualities[] = {asset::BlockQuality::Fast, asset::BlockQuality::High};
    for (const asset::BlockQuality quality : qualities) {
        Array<u8> blocks;
        asset::encodeBlocks(sky, BlockFormat::BC6H, quality, blocks);
        const Array<f32> shown = decodeOnGpu(gpu.device, blocks.span(), BlockFormat::BC6H, sky.width, sky.height);
        f64 sums[2] = {}; // where it is smooth, and in the row of blocks with the edge
        const f64 counts[2] = {60.0 * 128.0 * 3.0, 4.0 * 128.0 * 3.0};
        for (u32 y = 0; y < sky.height; ++y) {
            for (u32 x = 0; x < sky.width; ++x) {
                for (u32 k = 0; k < 3; ++k) {
                    const f32 wanted = sky.sample(x, y, k), relative = abs(shown[(y * sky.width + x) * 4 + k] - wanted) / (wanted + 0.05f);
                    sums[y / 4 == 12] += static_cast<f64>(relative) * static_cast<f64>(relative);
                }
            }
        }
        const f32 smooth = sqrt(static_cast<f32>(sums[0] / counts[0])), edge = sqrt(static_cast<f32>(sums[1] / counts[1]));
        NT_LOG_INFO("RenderTests", "BC6H: error %.4f, at the edge %.4f", static_cast<f64>(smooth), static_cast<f64>(edge));
        NT_EXPECT(smooth < 0.015f);
        NT_EXPECT(edge < 0.15f); // three kinds of color on one line
        NT_EXPECT(smooth <= previous);
        previous = smooth;
    }
    NT_EXPECT_EQ(debugValidationMessageCount(gpu.device), 0u);
}

#endif
