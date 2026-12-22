// RHI tests that need no GPU: the range allocator, format tables and SPIR-V reflection.

#include <Nothonics/Core/Random.h>
#include <Nothonics/RHI/RHI.h>
#include <Nothonics/RHI/TlsfAllocator.h>
#include <Nothonics/Test/Test.h>

#if !defined(__wasm__)
#include "RhiTest.bindlessScaleMain.h"
#include "RhiTest.rayGenMain.h"
#include "RhiTest.sampleMain.h"
#include "RhiTest.scaleMain.h"
#include "RhiTest.triangleFragment.h"
#include "RhiTest.triangleVertex.h"
#endif

using namespace nt;
using namespace nt::rhi;

NT_TEST(Rhi, TlsfAllocatesAndCoalesces) {
    TlsfAllocator tlsf(1024);
    NT_EXPECT_EQ(tlsf.freeBytes(), 1024u);
    const TlsfAllocator::Allocation a = tlsf.allocate(100);
    const TlsfAllocator::Allocation b = tlsf.allocate(200, 64);
    const TlsfAllocator::Allocation c = tlsf.allocate(300);
    NT_REQUIRE(a.valid() && b.valid() && c.valid());
    NT_EXPECT_EQ(b.offset % 64, 0u);
    NT_EXPECT(a.offset + a.size <= b.offset || b.offset + b.size <= a.offset);
    NT_EXPECT_EQ(tlsf.allocationCount(), 3u);
    NT_EXPECT(!tlsf.allocate(1000).valid()); // too big for what is left

    tlsf.free(b);
    tlsf.free(a);
    tlsf.free(c);
    NT_EXPECT_EQ(tlsf.freeBytes(), 1024u);
    NT_EXPECT_EQ(tlsf.largestFreeRange(), 1024u); // everything merged back into one range
    const TlsfAllocator::Allocation all = tlsf.allocate(1024);
    NT_EXPECT(all.valid());
    NT_EXPECT_EQ(all.offset, 0u);
}

// Random allocations and frees, checked for overlaps and alignment against a simple model.
NT_TEST(Rhi, TlsfRandomStress) {
    constexpr u64 kCapacity = 1ull << 28;
    TlsfAllocator tlsf(kCapacity);
    Random random(1234);
    Array<TlsfAllocator::Allocation> live;
    u64 used = 0;
    u32 failures = 0;
    u32 outOfSpace = 0;
    for (u32 step = 0; step < 20000; ++step) {
        if (live.empty() || random.nextU32() % 100 < 55) {
            const u64 size = 1 + random.nextU32() % 65536;
            const u64 alignment = 1ull << (random.nextU32() % 9);
            const TlsfAllocator::Allocation allocation = tlsf.allocate(size, alignment);
            if (!allocation.valid()) {
                ++outOfSpace; // legitimate when the range is full or fragmented
                continue;
            }
            if (allocation.offset % alignment != 0 || allocation.offset + allocation.size > kCapacity) ++failures;
            live.push(allocation);
            used += allocation.size;
        } else {
            const u32 index = random.nextU32() % live.size();
            used -= live[index].size;
            tlsf.free(live[index]);
            live[index] = live.back();
            live.pop();
        }
        if (step % 1000 == 0) {
            // No two live ranges overlap.
            for (u32 i = 0; i < live.size(); ++i) {
                for (u32 j = i + 1; j < live.size(); ++j) {
                    const bool apart = live[i].offset + live[i].size <= live[j].offset || live[j].offset + live[j].size <= live[i].offset;
                    if (!apart) ++failures;
                }
            }
        }
    }
    NT_EXPECT_EQ(failures, 0u);
    NT_EXPECT(outOfSpace < 100);
    NT_EXPECT_EQ(tlsf.capacity() - tlsf.freeBytes(), used);
    for (const TlsfAllocator::Allocation& allocation : live) tlsf.free(allocation);
    NT_EXPECT_EQ(tlsf.freeBytes(), kCapacity);
    NT_EXPECT_EQ(tlsf.largestFreeRange(), kCapacity);
}

NT_TEST(Rhi, FormatInfo) {
    NT_EXPECT_EQ(formatInfo(Format::RGBA8Unorm).bytesPerBlock, 4u);
    NT_EXPECT_EQ(formatInfo(Format::RGBA16Float).bytesPerBlock, 8u);
    NT_EXPECT(isDepthFormat(Format::D32Float));
    NT_EXPECT(hasStencil(Format::D24UnormS8Uint));
    NT_EXPECT(!hasStencil(Format::D32Float));
    NT_EXPECT(isSrgbFormat(Format::BGRA8Srgb));
    NT_EXPECT(formatInfo(Format::BC7Unorm).compressed);
    NT_EXPECT_EQ(formatRowBytes(Format::BC1Unorm, 10), 24u);             // 3 blocks of 8 bytes
    NT_EXPECT_EQ(formatRegionBytes(Format::BC7Unorm, 8, 8), 4u * 16u); // 2x2 blocks
    NT_EXPECT_EQ(formatRegionBytes(Format::RGBA8Unorm, 16, 16, 2), 16u * 16u * 4u * 2u);
    NT_EXPECT_EQ(fullMipCount(1024, 512), 11u);
    NT_EXPECT_EQ(fullMipCount(1, 1), 1u);
    NT_EXPECT_EQ(mipExtent(5, 2), 1u);
}

#if !defined(__wasm__)

namespace {
Span<const u32> words(const ShaderCode& code) { return Span<const u32>(static_cast<const u32*>(code.data), code.size / 4); }
} // namespace

NT_TEST(Rhi, SpirvReflection) {
    ShaderReflection compute;
    NT_REQUIRE(reflectSpirv(words(kRhiTest_scaleMain), "scaleMain", compute));
    NT_EXPECT(compute.stage == ShaderStage::Compute);
    NT_EXPECT(compute.entryPoint == "scaleMain");
    NT_EXPECT_EQ(compute.workgroupSize[0], 64u);
    NT_EXPECT_EQ(compute.workgroupSize[1], 1u);
    NT_EXPECT_EQ(compute.pushConstantSize, 20u);
    NT_REQUIRE(compute.bindings.size() == 2);
    NT_EXPECT_EQ(compute.bindings[0].binding, 0u);
    NT_EXPECT(compute.bindings[0].type == BindingType::ReadOnlyStorageBuffer);
    NT_EXPECT_EQ(compute.bindings[1].binding, 1u);
    NT_EXPECT(compute.bindings[1].type == BindingType::StorageBuffer);

    ShaderReflection sampling;
    NT_REQUIRE(reflectSpirv(words(kRhiTest_sampleMain), nullptr, sampling));
    NT_REQUIRE(sampling.bindings.size() == 3);
    NT_EXPECT(sampling.bindings[0].type == BindingType::SampledTexture);
    NT_EXPECT(sampling.bindings[0].viewType == TextureType::Texture2D);
    NT_EXPECT(sampling.bindings[1].type == BindingType::Sampler);
    NT_EXPECT(sampling.bindings[2].type == BindingType::StorageBuffer);

    ShaderReflection bindless;
    NT_REQUIRE(reflectSpirv(words(kRhiTest_bindlessScaleMain), nullptr, bindless));
    NT_REQUIRE(bindless.bindings.size() == 1);
    NT_EXPECT_EQ(bindless.bindings[0].binding, 3u);
    NT_EXPECT_EQ(bindless.bindings[0].count, 0u); // runtime-sized

    ShaderReflection vertex;
    NT_REQUIRE(reflectSpirv(words(kRhiTest_triangleVertex), nullptr, vertex));
    NT_EXPECT(vertex.stage == ShaderStage::Vertex);
    NT_REQUIRE(vertex.inputs.size() == 2);
    NT_EXPECT_EQ(vertex.inputs[0].location, 0u);
    NT_EXPECT_EQ(vertex.inputs[0].components, 3u);
    NT_EXPECT_EQ(vertex.inputs[1].components, 4u);
    ShaderReflection fragment;
    NT_REQUIRE(reflectSpirv(words(kRhiTest_triangleFragment), nullptr, fragment));
    NT_EXPECT_EQ(fragment.outputCount, 1u);

    ShaderReflection rayGen;
    NT_REQUIRE(reflectSpirv(words(kRhiTest_rayGenMain), nullptr, rayGen));
    NT_EXPECT(rayGen.stage == ShaderStage::RayGen);
    bool hasScene = false;
    for (const ReflectedBinding& b : rayGen.bindings) hasScene = hasScene || b.type == BindingType::AccelerationStructure;
    NT_EXPECT(hasScene);

    // Layouts merged from several shaders.
    const ShaderReflection* both[] = {&compute, &sampling};
    Array<BindGroupLayoutEntry> entries;
    bindGroupLayoutFromReflection(both, 0, entries);
    NT_EXPECT_EQ(entries.size(), 3u); // bindings 0, 1, 2 (0 and 1 used by both, with different types)
    NT_EXPECT(!reflectSpirv(Span<const u32>(), nullptr, compute));
}

#endif
