#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/Foliage.h>
#include <Nothonics/Render/Renderer.h>

#include "FeatureCommon.h"
#include "Foliage.cullFoliage.h"
#include "Foliage.foliageDepthNormalFragment.h"
#include "Foliage.foliageForwardFragment.h"
#include "Foliage.foliageShadowFragment.h"
#include "Foliage.foliageVertex.h"
#include "Foliage.resetFoliage.h"

namespace nt::render {

using namespace rhi;
using namespace feature;

namespace {
struct alignas(16) FoliageParams { // must match Foliage.slang
    Vec4 blade;
    Vec4 baseColor;
    Vec4 tipColor;
    Vec4 wind;
    Vec4 cull;
    Vec4 origin;
};

struct FoliagePush {
    u32 shadowLayer;
    u32 mode;
    u32 padding[2];
};

constexpr f32 kTwoPi = 6.28318530718f;
} // namespace

bool FoliageRenderer::initialize(Renderer& renderer, u32 maxInstances) {
    m_device = renderer.device();
    m_capacity = max(maxInstances, 1u);
    const BindGroupLayoutEntry cull[] = {bufferBinding(0, BindingType::UniformBuffer), bufferBinding(1, BindingType::ReadOnlyStorageBuffer, ShaderStage::Compute),
                                         bufferBinding(3, BindingType::StorageBuffer, ShaderStage::Compute), bufferBinding(4, BindingType::StorageBuffer, ShaderStage::Compute)};
    const BindGroupLayoutEntry draw[] = {bufferBinding(0, BindingType::UniformBuffer), bufferBinding(1, BindingType::ReadOnlyStorageBuffer),
                                         bufferBinding(2, BindingType::ReadOnlyStorageBuffer)};
    m_cullLayout = createBindGroupLayout(m_device, {cull, "Foliage culling"});
    m_drawLayout = createBindGroupLayout(m_device, {draw, "Foliage"});
    BindGroupLayout* cullGroups[] = {renderer.frameLayout(), renderer.sceneLayout(), m_cullLayout};
    BindGroupLayout* drawGroups[] = {renderer.frameLayout(), renderer.sceneLayout(), m_drawLayout};
    m_cullPipelineLayout = createPipelineLayout(m_device, {cullGroups, sizeof(FoliagePush), "Foliage culling"});
    m_drawPipelineLayout = createPipelineLayout(m_device, {drawGroups, sizeof(FoliagePush), "Foliage"});
    m_shaders[0] = createShaderModule(m_device, kFoliage_resetFoliage, "resetFoliage");
    m_shaders[1] = createShaderModule(m_device, kFoliage_cullFoliage, "cullFoliage");
    m_shaders[2] = createShaderModule(m_device, kFoliage_foliageVertex, "foliageVertex");
    m_shaders[3] = createShaderModule(m_device, kFoliage_foliageDepthNormalFragment, "foliageDepthNormalFragment");
    m_shaders[4] = createShaderModule(m_device, kFoliage_foliageShadowFragment, "foliageShadowFragment");
    m_shaders[5] = createShaderModule(m_device, kFoliage_foliageForwardFragment, "foliageForwardFragment");
    m_reset = createComputePipeline(m_device, {m_cullPipelineLayout, m_shaders[0], "Reset foliage"});
    m_cull = createComputePipeline(m_device, {m_cullPipelineLayout, m_shaders[1], "Cull foliage"});

    GraphicsPipelineDesc pipeline;
    pipeline.layout = m_drawPipelineLayout;
    pipeline.vertex = m_shaders[2];
    pipeline.fragment = m_shaders[3];
    pipeline.colorTargets = {&kNormalTarget, 1};
    pipeline.depth = depthTest(kDepthFormat, true);
    pipeline.debugName = "Foliage (depth + normals)";
    const bool depthReady = m_depthNormal.create(m_device, pipeline);
    pipeline.fragment = m_shaders[4];
    pipeline.colorTargets = {};
    pipeline.depth = shadowDepth(m_device);
    pipeline.debugName = "Foliage (shadow)";
    m_shadow = createGraphicsPipeline(m_device, pipeline);
    pipeline.fragment = m_shaders[5];
    pipeline.colorTargets = kSceneTargets;
    pipeline.depth = depthTest(kDepthFormat, false);
    pipeline.debugName = "Foliage";
    const bool forwardReady = m_forward.create(m_device, pipeline);

    BufferDesc buffer;
    buffer.size = static_cast<u64>(m_capacity) * sizeof(FoliageInstance);
    buffer.usage = BufferUsage::Storage | BufferUsage::CopyDest;
    buffer.debugName = "Foliage instances";
    m_instances = createBuffer(m_device, buffer);
    buffer.size = static_cast<u64>(m_capacity) * 4;
    buffer.usage = BufferUsage::Storage;
    buffer.debugName = "Visible foliage";
    m_visible = createBuffer(m_device, buffer);
    buffer.size = 16;
    buffer.usage = BufferUsage::Storage | BufferUsage::Indirect;
    buffer.debugName = "Foliage draw";
    m_args = createBuffer(m_device, buffer);
    if (!m_reset || !m_cull || !depthReady || !m_shadow || !forwardReady || !m_instances || !m_visible || !m_args) {
        NT_LOG_ERROR("Render", "Foliage: GPU objects could not be created");
        shutdown();
        return false;
    }
    return true;
}

void FoliageRenderer::shutdown() {
    if (!m_device) return;
    if (m_drawGroup) destroyBindGroup(m_device, m_drawGroup);
    Pipeline* pipelines[] = {m_reset, m_cull, m_shadow};
    m_depthNormal.destroy(m_device);
    m_forward.destroy(m_device);
    for (Pipeline* p : pipelines) {
        if (p) destroyPipeline(m_device, p);
    }
    for (ShaderModule*& s : m_shaders) {
        if (s) destroyShaderModule(m_device, s);
        s = nullptr;
    }
    PipelineLayout* layouts[] = {m_cullPipelineLayout, m_drawPipelineLayout};
    for (PipelineLayout* l : layouts) {
        if (l) destroyPipelineLayout(m_device, l);
    }
    if (m_cullLayout) destroyBindGroupLayout(m_device, m_cullLayout);
    if (m_drawLayout) destroyBindGroupLayout(m_device, m_drawLayout);
    Buffer* buffers[] = {m_instances, m_visible, m_args};
    for (Buffer* b : buffers) {
        if (b) destroyBuffer(m_device, b);
    }
    m_drawGroup = nullptr;
    m_reset = m_cull = m_shadow = nullptr;
    m_cullPipelineLayout = m_drawPipelineLayout = nullptr;
    m_cullLayout = m_drawLayout = nullptr;
    m_instances = m_visible = m_args = nullptr;
    m_count = 0;
    m_device = nullptr;
}

void FoliageRenderer::setInstances(Span<const FoliageInstance> instances) {
    m_origin = {};
    m_count = min(static_cast<u32>(instances.size()), m_capacity);
    if (m_count) uploadBuffer(m_device, m_instances, 0, instances.data(), m_count * sizeof(FoliageInstance));
}

void FoliageRenderer::scatter(Vec2 min, Vec2 max, f32 density, FunctionRef<f32(f32, f32)> height, u32 seed) {
    const f32 area = (max.x - min.x) * (max.y - min.y);
    const u32 count = nt::min(static_cast<u32>(nt::max(area * density, 0.0f)), m_capacity);
    Array<FoliageInstance> instances;
    instances.resize(count);
    Pcg32 random(seed);
    for (FoliageInstance& i : instances) {
        const f32 x = random.nextFloat(min.x, max.x);
        const f32 z = random.nextFloat(min.y, max.y);
        i.position = Vec3{x, height(x, z), z};
        i.yaw = random.nextFloat(0.0f, kTwoPi);
        i.scale = random.nextFloat(0.7f, 1.3f);
        i.variation = random.nextFloat();
    }
    setInstances(instances);
}

void FoliageRenderer::prepare(FeatureContext& context) {
    if (m_drawGroup) destroyBindGroup(m_device, m_drawGroup);
    m_drawGroup = nullptr;
    if (m_count == 0) return;
    FoliageParams p{};
    p.blade = Vec4{desc.bladeHeight, desc.bladeWidth, desc.bend, 3.0f};
    p.baseColor = Vec4{desc.baseColor.r, desc.baseColor.g, desc.baseColor.b, desc.roughness};
    p.tipColor = Vec4{desc.tipColor.r, desc.tipColor.g, desc.tipColor.b, desc.translucency};
    const Vec2 wind = lengthSquared(desc.windDirection) > 0.0f ? normalize(desc.windDirection) : Vec2{1, 0};
    p.wind = Vec4{wind.x, wind.y, desc.windStrength, desc.windFrequency};
    p.cull = Vec4{desc.maxDistance, desc.thinningStart, static_cast<f32>(m_count), clamp(desc.minDensity, 0.0f, 1.0f)};
    p.origin = Vec4{m_origin, 0.0f};
    const TransientAllocation params = allocateTransient(m_device, sizeof(p), 256);
    if (!params.cpu) return;
    __builtin_memcpy(params.cpu, &p, sizeof(p));

    const BindGroupEntry cullEntries[] = {bufferEntry(0, params.buffer, params.offset, sizeof(p)), bufferEntry(1, m_instances),
                                          bufferEntry(3, m_visible), bufferEntry(4, m_args)};
    BindGroup* cullGroup = createBindGroup(m_device, {m_cullLayout, cullEntries, "Foliage culling"});
    CommandList* cmd = context.commands;
    cmdBeginMarker(cmd, "Foliage culling");
    const BufferBarrier toCompute[] = {{m_visible, ResourceState::ShaderRead, ResourceState::ShaderReadWrite},
                                       {m_args, ResourceState::IndirectArgument, ResourceState::ShaderReadWrite}};
    cmdBarrier(cmd, {}, toCompute);
    cmdBindPipeline(cmd, m_reset);
    cmdBindGroup(cmd, 0, context.frameGroup);
    cmdBindGroup(cmd, 1, context.sceneGroup);
    cmdBindGroup(cmd, 2, cullGroup);
    cmdPushConstants(cmd, FoliagePush{});
    cmdDispatch(cmd, 1);
    cmdBarrier(cmd, BufferBarrier{m_args, ResourceState::ShaderReadWrite, ResourceState::ShaderReadWrite});
    cmdBindPipeline(cmd, m_cull);
    cmdPushConstants(cmd, FoliagePush{});
    cmdDispatch(cmd, (m_count + 63) / 64);
    const BufferBarrier toDraw[] = {{m_visible, ResourceState::ShaderReadWrite, ResourceState::ShaderRead},
                                    {m_args, ResourceState::ShaderReadWrite, ResourceState::IndirectArgument}};
    cmdBarrier(cmd, {}, toDraw);
    cmdEndMarker(cmd);
    destroyBindGroup(m_device, cullGroup);

    const BindGroupEntry drawEntries[] = {bufferEntry(0, params.buffer, params.offset, sizeof(p)), bufferEntry(1, m_instances),
                                          bufferEntry(2, m_visible)};
    m_drawGroup = createBindGroup(m_device, {m_drawLayout, drawEntries, "Foliage"});
}

void FoliageRenderer::draw(FeatureContext& context, Pipeline* pipeline, u32 shadowLayer, u32 mode) {
    if (m_count == 0 || !m_drawGroup) return;
    CommandList* cmd = context.commands;
    cmdBindPipeline(cmd, pipeline);
    cmdBindGroup(cmd, 0, context.frameGroup);
    cmdBindGroup(cmd, 1, context.sceneGroup);
    cmdBindGroup(cmd, 2, m_drawGroup);
    cmdPushConstants(cmd, FoliagePush{shadowLayer, mode, {}});
    cmdDrawIndirect(cmd, m_args, 0);
}

void FoliageRenderer::depthNormal(FeatureContext& context) { draw(context, m_depthNormal.get(m_device, context.samples), 0, 0); }
void FoliageRenderer::shadow(FeatureContext& context) { draw(context, m_shadow, context.shadowLayer, 1); }
void FoliageRenderer::opaque(FeatureContext& context) { draw(context, m_forward.get(m_device, context.samples), 0, 0); }

} // namespace nt::render
