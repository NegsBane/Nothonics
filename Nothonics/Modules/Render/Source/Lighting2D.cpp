#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/Lighting2D.h>

#include "FeatureCommon.h"
#include "Lighting2D.applyFragment.h"
#include "Lighting2D.applyVertex.h"
#include "Lighting2D.lightFragment.h"
#include "Lighting2D.lightVertex.h"

namespace nt::render {

using namespace rhi;
using namespace feature;

namespace {

f32 cross2(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }

} // namespace

ShadowCaster2D ShadowCaster2D::box(Vec2 center, Vec2 halfExtents, f32 rotation) {
    ShadowCaster2D c;
    c.count = 4;
    const f32 s = sin(rotation), k = cos(rotation);
    const Vec2 corners[4] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    for (u32 i = 0; i < 4; ++i) {
        const Vec2 p = corners[i] * halfExtents;
        c.points[i] = center + Vec2{p.x * k - p.y * s, p.x * s + p.y * k};
    }
    return c;
}

ShadowCaster2D ShadowCaster2D::circle(Vec2 center, f32 radius) {
    ShadowCaster2D c;
    c.count = kMaxPoints;
    for (u32 i = 0; i < kMaxPoints; ++i) {
        const f32 angle = static_cast<f32>(i) * kTwoPi / static_cast<f32>(kMaxPoints);
        c.points[i] = center + Vec2{cos(angle), sin(angle)} * radius;
    }
    return c;
}

ShadowCaster2D ShadowCaster2D::line(Vec2 from, Vec2 to) {
    ShadowCaster2D c;
    c.count = 2;
    c.points[0] = from;
    c.points[1] = to;
    return c;
}

void castShadows2D(Vec2 light, f32 radius, Span<const ShadowCaster2D> casters, f32 (&distances)[kShadowAngles2D]) {
    constexpr f32 kPerAngle = static_cast<f32>(kShadowAngles2D) / kTwoPi;
    for (f32& d : distances) d = 1e6f;
    for (const ShadowCaster2D& caster : casters) {
        if (caster.count < 2) continue;
        Vec2 low = caster.points[0], high = low;
        f32 area = 0.0f;
        for (u32 i = 0; i < caster.count; ++i) {
            low = min(low, caster.points[i]);
            high = max(high, caster.points[i]);
            area += cross2(caster.points[i], caster.points[(i + 1) % caster.count]);
        }
        if (low.x > light.x + radius || high.x < light.x - radius || low.y > light.y + radius || high.y < light.y - radius) continue;
        const u32 edges = caster.count == 2 ? 1 : caster.count;
        // A lamp inside of something shines out of it.
        bool within = caster.count > 2;
        for (u32 i = 0; i < edges && within; ++i) {
            const Vec2 a = caster.points[i], b = caster.points[(i + 1) % caster.count];
            within = cross2(b - a, light - a) * area >= 0.0f;
        }
        if (within) continue;
        for (u32 i = 0; i < edges; ++i) {
            const Vec2 a = caster.points[i] - light, b = caster.points[(i + 1) % caster.count] - light;
            const f32 turn = cross2(a, b);
            // The edges on the far side turn the way the outline does.
            if (caster.count > 2 && caster.lit && turn * area <= 0.0f) continue;
            if (abs(turn) < 1e-9f) continue;
            f32 from = atan2(a.y, a.x), to = atan2(b.y, b.x);
            if (turn < 0.0f) swap(from, to);
            if (to < from) to += kTwoPi;
            const i32 first = static_cast<i32>(ceil((from + kPi) * kPerAngle - 0.5f)), last = static_cast<i32>(floor((to + kPi) * kPerAngle - 0.5f));
            const Vec2 along = b - a;
            for (i32 k = first; k <= last; ++k) {
                const f32 angle = (static_cast<f32>(k) + 0.5f) / kPerAngle - kPi;
                const Vec2 ray{cos(angle), sin(angle)};
                const f32 slope = cross2(ray, along);
                if (abs(slope) < 1e-9f) continue;
                f32& nearest = distances[static_cast<u32>(k + static_cast<i32>(kShadowAngles2D)) % kShadowAngles2D];
                nearest = min(nearest, max(cross2(a, along) / slope, 0.0f));
            }
        }
    }
}

Result<void> Lighting2D::initialize(Device* device, Format colorFormat) {
    shutdown();
    m_device = device;
    if (colorFormat == Format::Undefined) colorFormat = swapchainFormat(device);
    const BindGroupLayoutEntry lights[] = {bufferBinding(0, BindingType::ReadOnlyStorageBuffer)};
    const BindGroupLayoutEntry apply[] = {textureBinding(0), samplerBinding(1)};
    m_lightLayout = createBindGroupLayout(device, {lights, "2D lights"});
    m_applyLayout = createBindGroupLayout(device, {apply, "2D lighting"});
    BindGroupLayout *const lightGroups[] = {m_lightLayout}, *const applyGroups[] = {m_applyLayout};
    m_lightPipelineLayout = createPipelineLayout(device, {lightGroups, sizeof(View), "2D lights"});
    m_applyPipelineLayout = createPipelineLayout(device, {applyGroups, 0, "2D lighting"});
    m_shaders[0] = createShaderModule(device, kLighting2D_lightVertex, "lightVertex");
    m_shaders[1] = createShaderModule(device, kLighting2D_lightFragment, "lightFragment");
    m_shaders[2] = createShaderModule(device, kLighting2D_applyVertex, "applyVertex");
    m_shaders[3] = createShaderModule(device, kLighting2D_applyFragment, "applyFragment");
    const VertexAttribute attributes[] = {{0, Format::RGBA32Float, __builtin_offsetof(Instance, positionRadius)},
                                          {1, Format::RGBA32Float, __builtin_offsetof(Instance, color)},
                                          {2, Format::RGBA32Float, __builtin_offsetof(Instance, cone)},
                                          {3, Format::RGBA32Float, __builtin_offsetof(Instance, shadow)}};
    const VertexBufferLayout instances{sizeof(Instance), true, attributes};
    const ColorTargetState picture{Format::RGBA16Float, BlendState::additive()};
    GraphicsPipelineDesc desc;
    desc.layout = m_lightPipelineLayout;
    desc.vertex = m_shaders[0];
    desc.fragment = m_shaders[1];
    desc.vertexBuffers = {&instances, 1};
    desc.colorTargets = {&picture, 1};
    desc.debugName = "2D lights";
    m_lights = createGraphicsPipeline(device, desc);
    // Twice the product, so that light can also brighten. The target's alpha stays.
    const BlendState twice{true, BlendFactor::DstColor, BlendFactor::SrcColor, BlendOp::Add, BlendFactor::Zero, BlendFactor::One, BlendOp::Add, 0xF};
    const ColorTargetState target{colorFormat, twice};
    GraphicsPipelineDesc over;
    over.layout = m_applyPipelineLayout;
    over.vertex = m_shaders[2];
    over.fragment = m_shaders[3];
    over.colorTargets = {&target, 1};
    over.debugName = "2D lighting";
    m_apply = createGraphicsPipeline(device, over);
    SamplerDesc sampler;
    sampler.addressU = sampler.addressV = sampler.addressW = AddressMode::ClampToEdge;
    sampler.debugName = "2D lighting";
    m_sampler = createSampler(device, sampler);
    BufferDesc none;
    none.size = 16;
    none.usage = BufferUsage::Storage | BufferUsage::CopyDest;
    none.debugName = "No shadows";
    m_noShadows = createBuffer(device, none);
    if (!m_lights || !m_apply || !m_sampler || !m_noShadows) {
        shutdown();
        return makeError("Failed to create the 2D lighting pipelines");
    }
    return {};
}

void Lighting2D::shutdown() {
    if (!m_device) return;
    if (m_applyGroup) destroyBindGroup(m_device, m_applyGroup);
    if (m_picture) destroyTexture(m_device, m_picture);
    if (m_noShadows) destroyBuffer(m_device, m_noShadows);
    if (m_sampler) destroySampler(m_device, m_sampler);
    if (m_lights) destroyPipeline(m_device, m_lights);
    if (m_apply) destroyPipeline(m_device, m_apply);
    for (ShaderModule*& shader : m_shaders) {
        if (shader) destroyShaderModule(m_device, shader);
        shader = nullptr;
    }
    if (m_lightPipelineLayout) destroyPipelineLayout(m_device, m_lightPipelineLayout);
    if (m_applyPipelineLayout) destroyPipelineLayout(m_device, m_applyPipelineLayout);
    if (m_lightLayout) destroyBindGroupLayout(m_device, m_lightLayout);
    if (m_applyLayout) destroyBindGroupLayout(m_device, m_applyLayout);
    m_applyGroup = nullptr;
    m_picture = nullptr;
    m_noShadows = nullptr;
    m_sampler = nullptr;
    m_lights = m_apply = nullptr;
    m_lightPipelineLayout = m_applyPipelineLayout = nullptr;
    m_lightLayout = m_applyLayout = nullptr;
    m_device = nullptr;
}

void Lighting2D::begin(const Camera2D& camera, platform::Extent2D target, LinearColor ambient, f32 scale) {
    m_instances.clear();
    m_shadowLights.clear();
    m_casters.clear();
    m_ready = false;
    const f32 aspect = target.height > 0 ? static_cast<f32>(target.width) / static_cast<f32>(target.height) : 1.0f;
    const Vec2 half{camera.viewWidth(aspect) * 0.5f, camera.viewHeight * 0.5f};
    m_low = camera.center - half;
    m_high = camera.center + half;
    m_view.scale = Vec2{1.0f / half.x, 1.0f / half.y};
    m_view.offset = Vec2{-camera.center.x / half.x, -camera.center.y / half.y};
    m_ambient = ambient;
    m_size.width = max(static_cast<u32>(static_cast<f32>(target.width) * clamp(scale, 0.1f, 1.0f)), 1u);
    m_size.height = max(static_cast<u32>(static_cast<f32>(target.height) * clamp(scale, 0.1f, 1.0f)), 1u);
}

void Lighting2D::add(const Light2D& light) {
    const Vec2 p = light.position;
    if (light.radius <= 0.0f || p.x + light.radius < m_low.x || p.x - light.radius > m_high.x || p.y + light.radius < m_low.y || p.y - light.radius > m_high.y) return;
    Instance i;
    i.positionRadius = Vec4{p.x, p.y, light.radius, max(light.falloff, 0.01f)};
    i.color = Vec4{light.color.r * light.intensity, light.color.g * light.intensity, light.color.b * light.intensity, max(light.size, 0.0f)};
    const bool around = light.angle >= kPi;
    const f32 size = length(light.direction);
    const Vec2 d = size > 0.0f ? light.direction / size : Vec2{0, 1};
    i.cone = around ? Vec4{0, 0, -2.0f, -1.5f} : Vec4{d.x, d.y, cos(light.angle), cos(light.angle * (1.0f - clamp(light.softness, 0.01f, 1.0f)))};
    i.shadow = Vec4{light.shadows ? static_cast<f32>(m_shadowLights.size()) : -1.0f, 0, 0, 0};
    if (light.shadows) m_shadowLights.push(light);
    m_instances.push(i);
}

void Lighting2D::prepare(CommandList* commands) {
    if (!m_picture || textureDesc(m_picture).width != m_size.width || textureDesc(m_picture).height != m_size.height) {
        if (m_applyGroup) destroyBindGroup(m_device, m_applyGroup);
        if (m_picture) destroyTexture(m_device, m_picture);
        m_applyGroup = nullptr;
        TextureDesc desc;
        desc.format = Format::RGBA16Float;
        desc.width = m_size.width;
        desc.height = m_size.height;
        desc.usage = TextureUsage::ColorAttachment | TextureUsage::Sampled;
        desc.debugName = "2D light";
        m_picture = createTexture(m_device, desc);
        if (!m_picture) return;
        const BindGroupEntry entries[] = {textureEntry(0, textureView(m_picture)), samplerEntry(1, m_sampler)};
        m_applyGroup = createBindGroup(m_device, {m_applyLayout, entries, "2D lighting"});
    }
    if (!m_applyGroup) return;
    const u32 count = m_instances.size(), rows = m_shadowLights.size();
    constexpr u64 kRowBytes = kShadowAngles2D * sizeof(f32);
    const TransientAllocation instances = count ? allocateTransient(m_device, count * sizeof(Instance), 16) : TransientAllocation{};
    const TransientAllocation shadows = rows ? allocateTransient(m_device, rows * kRowBytes, 256) : TransientAllocation{};
    if ((count && !instances.cpu) || (rows && !shadows.cpu)) return;
    if (count) __builtin_memcpy(instances.cpu, m_instances.data(), count * sizeof(Instance));
    jobs::parallelFor(rows, 1, [&](u32 begin, u32 end) {
        for (u32 row = begin; row < end; ++row) {
            f32 distances[kShadowAngles2D];
            castShadows2D(m_shadowLights[row].position, m_shadowLights[row].radius, m_casters.span(), distances);
            __builtin_memcpy(static_cast<u8*>(shadows.cpu) + row * kRowBytes, distances, kRowBytes);
        }
    }, jobs::Priority::Normal, "2D shadows");

    cmdBarrier(commands, TextureBarrier{m_picture, ResourceState::Undefined, ResourceState::ColorAttachment});
    const ColorAttachment color{textureView(m_picture), LoadOp::Clear, StoreOp::Store, {m_ambient.r, m_ambient.g, m_ambient.b, 1.0f}};
    RenderingDesc pass;
    pass.colors = {&color, 1};
    pass.debugName = "2D lights";
    cmdBeginRendering(commands, pass);
    if (count) {
        const BindGroupEntry entries[] = {rows ? bufferEntry(0, shadows.buffer, shadows.offset, rows * kRowBytes) : bufferEntry(0, m_noShadows)};
        BindGroup* const group = createBindGroup(m_device, {m_lightLayout, entries, "2D shadows"});
        cmdBindPipeline(commands, m_lights);
        cmdPushConstants(commands, &m_view, sizeof(m_view));
        cmdBindGroup(commands, 0, group);
        cmdBindVertexBuffer(commands, 0, instances.buffer, instances.offset);
        cmdDraw(commands, 6, count);
        destroyBindGroup(m_device, group);
    }
    cmdEndRendering(commands);
    cmdBarrier(commands, TextureBarrier{m_picture, ResourceState::ColorAttachment, ResourceState::ShaderRead});
    m_ready = true;
}

void Lighting2D::render(CommandList* commands) {
    if (!m_ready) return;
    cmdBindPipeline(commands, m_apply);
    cmdBindGroup(commands, 0, m_applyGroup);
    cmdDraw(commands, 3);
}

} // namespace nt::render
