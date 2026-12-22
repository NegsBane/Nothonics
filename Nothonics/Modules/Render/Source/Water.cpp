#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/Renderer.h>
#include <Nothonics/Render/Water.h>

#include "FeatureCommon.h"
#include "Water.waterFragment.h"
#include "Water.waterVertex.h"

namespace nt::render {

using namespace rhi;
using namespace feature;

namespace {
constexpr f64 kRipplePeriod = 6.28318530717959 / (1.7 * 0.1); // of all ripples in Water.slang, m

struct alignas(16) WaterParams { // must match Water.slang
    Vec4 area;
    Vec4 waves[4];
    Vec4 steepness;
    Vec4 shallow;
    Vec4 deep;
    Vec4 misc;
    Vec4 phases;
    Vec4 ripples;
};

// The Gerstner displacement at rest position xz (matches the shader).
// Of a wave where the origin is now, from where it was at first.
f32 phaseOf(const GerstnerWave& wave, const f64 (&origin)[2]) {
    const Vec2 d = lengthSquared(wave.direction) > 0.0f ? normalize(wave.direction) : Vec2{1, 0};
    const f64 waves = (origin[0] * static_cast<f64>(d.x) + origin[1] * static_cast<f64>(d.y)) / static_cast<f64>(max(wave.wavelength, 0.01f));
    return static_cast<f32>(waves - floor(waves)) * kTwoPi;
}

Vec3 gerstner(const WaterDesc& w, Vec2 xz, f32 time, const f64 (&origin)[2]) {
    Vec3 offset{};
    for (const GerstnerWave& wave : w.waves) {
        if (wave.amplitude <= 0.0f) continue;
        const f32 k = 2.0f * kPi / max(wave.wavelength, 0.01f);
        const f32 c = sqrt(9.81f / k);
        const Vec2 d = normalize(wave.direction);
        const f32 f = k * (dot(d, xz) - c * time) + phaseOf(wave, origin);
        const f32 q = wave.steepness / (k * wave.amplitude * 4.0f);
        offset += Vec3{d.x * q * wave.amplitude * cos(f), wave.amplitude * sin(f), d.y * q * wave.amplitude * cos(f)};
    }
    return offset;
}
} // namespace

bool WaterRenderer::initialize(Renderer& renderer) {
    m_device = renderer.device();
    const BindGroupLayoutEntry entries[] = {bufferBinding(0, BindingType::UniformBuffer), textureBinding(1),
                                            textureBinding(2, TextureSampleType::UnfilterableFloat)};
    m_layout = createBindGroupLayout(m_device, {entries, "Water"});
    BindGroupLayout* groups[] = {renderer.frameLayout(), renderer.sceneLayout(), m_layout};
    m_pipelineLayout = createPipelineLayout(m_device, {groups, 0, "Water"});
    m_vertex = createShaderModule(m_device, kWater_waterVertex, "waterVertex");
    m_fragment = createShaderModule(m_device, kWater_waterFragment, "waterFragment");
    GraphicsPipelineDesc desc;
    desc.layout = m_pipelineLayout;
    desc.vertex = m_vertex;
    desc.fragment = m_fragment;
    desc.colorTargets = kSceneTargets; // the surface composites the scene itself: no blending
    desc.depth = depthTest(kDepthFormat, false);
    desc.debugName = "Water";
    m_pipeline = createGraphicsPipeline(m_device, desc);
    if (!m_pipeline) {
        NT_LOG_ERROR("Render", "Water: the pipeline could not be created");
        shutdown();
        return false;
    }
    return true;
}

void WaterRenderer::shutdown() {
    if (!m_device) return;
    if (m_pipeline) destroyPipeline(m_device, m_pipeline);
    if (m_pipelineLayout) destroyPipelineLayout(m_device, m_pipelineLayout);
    if (m_layout) destroyBindGroupLayout(m_device, m_layout);
    if (m_vertex) destroyShaderModule(m_device, m_vertex);
    if (m_fragment) destroyShaderModule(m_device, m_fragment);
    m_pipeline = nullptr;
    m_pipelineLayout = nullptr;
    m_layout = nullptr;
    m_vertex = m_fragment = nullptr;
    m_bodies.clear();
    m_device = nullptr;
}

u32 WaterRenderer::add(const WaterDesc& desc) {
    m_bodies.push(desc);
    return m_bodies.size() - 1;
}

f32 WaterRenderer::heightAt(u32 index, f32 x, f32 z) const {
    const WaterDesc& w = m_bodies[index];
    const f32 time = static_cast<f32>(m_time);
    // Waves move points sideways: find the rest position that lands on (x, z).
    Vec2 rest{x, z};
    for (u32 i = 0; i < 4; ++i) {
        const Vec3 d = gerstner(w, rest, time, m_origin);
        rest = Vec2{x - d.x, z - d.z};
    }
    return w.center.y + gerstner(w, rest, time, m_origin).y;
}

void WaterRenderer::shiftOrigin(Vec3 offset) {
    m_origin[0] += static_cast<f64>(offset.x);
    m_origin[1] += static_cast<f64>(offset.z);
    for (WaterDesc& w : m_bodies) w.center -= offset;
}

void WaterRenderer::prepare(FeatureContext& context) {
    if (context.frameIndex == m_frame) return;
    m_frame = context.frameIndex;
    m_time += context.deltaSeconds;
}

void WaterRenderer::transparent(FeatureContext& context) {
    if (m_bodies.empty() || !context.sceneColor || !context.sceneDepth) return;
    CommandList* cmd = context.commands;
    bool bound = false;
    for (const WaterDesc& w : m_bodies) {
        if (!w.enabled) continue;
        WaterParams p{};
        p.area = Vec4{w.center.x, w.center.z, w.size, w.center.y};
        for (u32 i = 0; i < 4; ++i) {
            const GerstnerWave& wave = w.waves[i];
            const Vec2 d = lengthSquared(wave.direction) > 0.0f ? normalize(wave.direction) : Vec2{1, 0};
            p.waves[i] = Vec4{d.x, d.y, wave.wavelength, wave.amplitude};
            p.phases[i] = phaseOf(wave, m_origin);
        }
        p.steepness = Vec4{w.waves[0].steepness, w.waves[1].steepness, w.waves[2].steepness, w.waves[3].steepness};
        p.shallow = Vec4{w.scattering.r, w.scattering.g, w.scattering.b, w.roughness};
        p.deep = Vec4{w.absorption, w.refraction};
        p.misc = Vec4{static_cast<f32>(max(w.resolution, 1u)), static_cast<f32>(m_time), w.foam, 0.0f};
        for (u32 i = 0; i < 2; ++i) p.ripples[i] = static_cast<f32>(m_origin[i] - floor(m_origin[i] / kRipplePeriod) * kRipplePeriod);
        const TransientAllocation params = allocateTransient(m_device, sizeof(p), 256);
        if (!params.cpu) return;
        __builtin_memcpy(params.cpu, &p, sizeof(p));
        const BindGroupEntry entries[] = {bufferEntry(0, params.buffer, params.offset, sizeof(p)), textureEntry(1, context.sceneColor),
                                          textureEntry(2, context.sceneDepth)};
        BindGroup* group = createBindGroup(m_device, {m_layout, entries, "Water"});
        if (!bound) {
            cmdBindPipeline(cmd, m_pipeline);
            cmdBindGroup(cmd, 0, context.frameGroup);
            cmdBindGroup(cmd, 1, context.sceneGroup);
            bound = true;
        }
        cmdBindGroup(cmd, 2, group);
        const u32 n = max(w.resolution, 1u);
        cmdDraw(cmd, n * n * 6);
        destroyBindGroup(m_device, group);
    }
}

} // namespace nt::render
