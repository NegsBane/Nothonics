#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Render/Particles.h>
#include <Nothonics/Render/Renderer.h>

#include "FeatureCommon.h"
#include "Particles.particleAdditiveFragment.h"
#include "Particles.particleAlphaFragment.h"
#include "Particles.particleVertex.h"
#include "Particles.simulateParticles.h"

namespace nt::render {

using namespace rhi;
using namespace feature;

namespace {
constexpr u32 kParticleSize = 32; // must match Particle in Particles.slang

struct alignas(16) GpuEmitter { // must match Emitter in Particles.slang
    Vec4 position;
    Vec4 direction;
    Vec4 speed;
    Vec4 life;
    Vec4 colorStart;
    Vec4 colorEnd;
    Vec4 gravity;
    Vec4 shift;
    u32 offset;
    u32 capacity;
    u32 spawnStart;
    u32 spawnCount;
    f32 deltaTime;
    u32 seed;
    u32 lit;
    f32 stretch;
};
static_assert(sizeof(GpuEmitter) == 160, "Must match Emitter in Particles.slang");

struct ParticlePush {
    u32 emitter;
    u32 padding[3];
};
} // namespace

bool ParticleSystem::initialize(Renderer& renderer, u32 maxParticles, u32 maxEmitters) {
    m_device = renderer.device();
    m_maxEmitters = maxEmitters;
    const BindGroupLayoutEntry sim[] = {bufferBinding(0, BindingType::StorageBuffer, ShaderStage::Compute), bufferBinding(1, BindingType::ReadOnlyStorageBuffer, ShaderStage::Compute)};
    const BindGroupLayoutEntry draw[] = {bufferBinding(2, BindingType::ReadOnlyStorageBuffer), bufferBinding(3, BindingType::ReadOnlyStorageBuffer),
                                         textureBinding(4, TextureSampleType::UnfilterableFloat)};
    m_simLayout = createBindGroupLayout(m_device, {sim, "Particle simulation"});
    m_drawLayout = createBindGroupLayout(m_device, {draw, "Particles"});
    BindGroupLayout* simGroups[] = {renderer.frameLayout(), renderer.sceneLayout(), m_simLayout};
    BindGroupLayout* drawGroups[] = {renderer.frameLayout(), renderer.sceneLayout(), m_drawLayout};
    m_simPipelineLayout = createPipelineLayout(m_device, {simGroups, sizeof(ParticlePush), "Particle simulation"});
    m_drawPipelineLayout = createPipelineLayout(m_device, {drawGroups, sizeof(ParticlePush), "Particles"});
    m_shaders[0] = createShaderModule(m_device, kParticles_simulateParticles, "simulateParticles");
    m_shaders[1] = createShaderModule(m_device, kParticles_particleVertex, "particleVertex");
    m_shaders[2] = createShaderModule(m_device, kParticles_particleAdditiveFragment, "particleAdditiveFragment");
    m_shaders[3] = createShaderModule(m_device, kParticles_particleAlphaFragment, "particleAlphaFragment");
    m_simulate = createComputePipeline(m_device, {m_simPipelineLayout, m_shaders[0], "Simulate particles"});

    const ColorTargetState additive[] = {{kHdrFormat, BlendState::additive()}, {kMotionFormat, noWrites()}};
    const ColorTargetState alpha[] = {{kHdrFormat, BlendState::alpha()}, {kMotionFormat, noWrites()}};
    GraphicsPipelineDesc desc;
    desc.layout = m_drawPipelineLayout;
    desc.vertex = m_shaders[1];
    desc.fragment = m_shaders[2];
    desc.colorTargets = additive;
    desc.depth = depthTest(kDepthFormat, false);
    desc.debugName = "Particles (additive)";
    m_additive = createGraphicsPipeline(m_device, desc);
    desc.fragment = m_shaders[3];
    desc.colorTargets = alpha;
    desc.debugName = "Particles (alpha)";
    m_alpha = createGraphicsPipeline(m_device, desc);

    BufferDesc buffer;
    buffer.size = static_cast<u64>(max(maxParticles, 64u)) * kParticleSize;
    buffer.usage = BufferUsage::Storage | BufferUsage::CopyDest;
    buffer.debugName = "Particles";
    m_particles = createBuffer(m_device, buffer);
    m_ranges.reset(max(maxParticles, 64u));
    if (!m_simulate || !m_additive || !m_alpha || !m_particles) {
        NT_LOG_ERROR("Render", "Particles: GPU objects could not be created");
        shutdown();
        return false;
    }
    return true;
}

void ParticleSystem::shutdown() {
    if (!m_device) return;
    Pipeline* pipelines[] = {m_simulate, m_additive, m_alpha};
    for (Pipeline* p : pipelines) {
        if (p) destroyPipeline(m_device, p);
    }
    for (ShaderModule*& s : m_shaders) {
        if (s) destroyShaderModule(m_device, s);
        s = nullptr;
    }
    if (m_simPipelineLayout) destroyPipelineLayout(m_device, m_simPipelineLayout);
    if (m_drawPipelineLayout) destroyPipelineLayout(m_device, m_drawPipelineLayout);
    if (m_simLayout) destroyBindGroupLayout(m_device, m_simLayout);
    if (m_drawLayout) destroyBindGroupLayout(m_device, m_drawLayout);
    if (m_particles) destroyBuffer(m_device, m_particles);
    m_simulate = m_additive = m_alpha = nullptr;
    m_simPipelineLayout = m_drawPipelineLayout = nullptr;
    m_simLayout = m_drawLayout = nullptr;
    m_particles = nullptr;
    m_emitters.clear();
    m_free.clear();
    m_count = 0;
    m_device = nullptr;
}

EmitterId ParticleSystem::addEmitter(const ParticleEmitterDesc& desc) {
    if (m_count >= m_maxEmitters) {
        NT_LOG_ERROR("Render", "Particles: too many emitters (%u)", m_maxEmitters);
        return kInvalidEmitter;
    }
    Emitter e;
    e.desc = desc;
    e.desc.capacity = max(desc.capacity, 1u);
    e.range = m_ranges.allocate(e.desc.capacity);
    if (!e.range.valid()) {
        NT_LOG_ERROR("Render", "Particles: out of particle space for %u particles", e.desc.capacity);
        return kInvalidEmitter;
    }
    // Zeroed slots are dead (age 0, lifetime 0).
    Array<u8> zeros;
    zeros.resize(e.desc.capacity * kParticleSize);
    for (u8& z : zeros) z = 0;
    uploadBuffer(m_device, m_particles, e.range.offset * kParticleSize, zeros.data(), zeros.size());
    e.used = true;
    EmitterId id;
    if (!m_free.empty()) {
        id = m_free.back();
        m_free.pop();
        m_emitters[id] = e;
    } else {
        id = m_emitters.size();
        m_emitters.push(e);
    }
    ++m_count;
    return id;
}

void ParticleSystem::setEmitter(EmitterId id, const ParticleEmitterDesc& desc) {
    Emitter& e = m_emitters[id];
    const u32 capacity = e.desc.capacity;
    e.desc = desc;
    e.desc.capacity = capacity;
}

void ParticleSystem::removeEmitter(EmitterId id) {
    if (id >= m_emitters.size() || !m_emitters[id].used) return;
    m_ranges.free(m_emitters[id].range);
    m_emitters[id] = Emitter{};
    m_free.push(id);
    --m_count;
}

void ParticleSystem::shiftOrigin(Vec3 offset) {
    m_origin += offset;
    m_shift += offset;
    for (Emitter& e : m_emitters) e.desc.position -= offset;
}

void ParticleSystem::burst(EmitterId id, u32 count) { m_emitters[id].burst += count; }

void ParticleSystem::prepare(FeatureContext& context) {
    if (m_count == 0) return;
    // Probe captures render the same frame again: draw what this frame simulated.
    if (context.frameIndex == m_frame) return;
    m_frame = context.frameIndex;
    const f32 dt = static_cast<f32>(min(context.deltaSeconds, 0.1));
    m_frameEmitterCount = m_emitters.size();
    m_frameEmitters = allocateTransient(m_device, m_frameEmitterCount * sizeof(GpuEmitter), 256);
    if (!m_frameEmitters.cpu) {
        m_frameEmitterCount = 0;
        return;
    }
    GpuEmitter* records = static_cast<GpuEmitter*>(m_frameEmitters.cpu);
    for (u32 i = 0; i < m_emitters.size(); ++i) {
        Emitter& e = m_emitters[i];
        GpuEmitter& g = records[i];
        g = GpuEmitter{};
        if (!e.used) continue;
        const ParticleEmitterDesc& d = e.desc;
        u32 spawn = 0;
        if (d.enabled) {
            e.accumulator += static_cast<f64>(d.rate) * dt;
            spawn = static_cast<u32>(e.accumulator);
            e.accumulator -= spawn;
        }
        spawn = min(spawn + e.burst, d.capacity);
        e.burst = 0;
        const f32 intensity = d.additive && !d.lit ? d.intensity : 1.0f;
        g.position = Vec4{d.position, d.radius};
        g.direction = Vec4{normalize(d.direction), cos(d.spread)};
        g.speed = Vec4{d.speedMin, d.speedMax, d.drag, d.softness};
        g.life = Vec4{d.lifetimeMin, max(d.lifetimeMax, d.lifetimeMin), d.sizeStart, d.sizeEnd};
        g.colorStart = Vec4{d.colorStart.r * intensity, d.colorStart.g * intensity, d.colorStart.b * intensity, d.colorStart.a};
        g.colorEnd = Vec4{d.colorEnd.r * intensity, d.colorEnd.g * intensity, d.colorEnd.b * intensity, d.colorEnd.a};
        g.gravity = Vec4{d.gravity, d.groundHeight - m_origin.y};
        g.shift = Vec4{m_shift, d.nearFade};
        g.offset = static_cast<u32>(e.range.offset);
        g.capacity = d.capacity;
        g.spawnStart = e.cursor;
        g.spawnCount = spawn;
        g.deltaTime = dt;
        g.seed = m_seed++;
        g.lit = d.lit ? 1u : 0u;
        g.stretch = d.stretch;
        e.cursor = (e.cursor + spawn) % d.capacity;
    }
    m_shift = {};
    CommandList* cmd = context.commands;
    const BindGroupEntry entries[] = {bufferEntry(0, m_particles),
                                      bufferEntry(1, m_frameEmitters.buffer, m_frameEmitters.offset, m_frameEmitterCount * sizeof(GpuEmitter))};
    BindGroup* group = createBindGroup(m_device, {m_simLayout, entries, "Particle simulation"});
    cmdBeginMarker(cmd, "Particles");
    cmdBarrier(cmd, BufferBarrier{m_particles, ResourceState::ShaderRead, ResourceState::ShaderReadWrite});
    cmdBindPipeline(cmd, m_simulate);
    cmdBindGroup(cmd, 0, context.frameGroup);
    cmdBindGroup(cmd, 1, context.sceneGroup);
    cmdBindGroup(cmd, 2, group);
    for (u32 i = 0; i < m_emitters.size(); ++i) {
        if (!m_emitters[i].used) continue;
        cmdPushConstants(cmd, ParticlePush{i, {}});
        cmdDispatch(cmd, (m_emitters[i].desc.capacity + 63) / 64);
    }
    cmdBarrier(cmd, BufferBarrier{m_particles, ResourceState::ShaderReadWrite, ResourceState::ShaderRead});
    cmdEndMarker(cmd);
    destroyBindGroup(m_device, group);
}

void ParticleSystem::transparent(FeatureContext& context) {
    if (m_count == 0 || m_frameEmitterCount == 0 || !context.sceneDepth) return;
    const BindGroupEntry entries[] = {bufferEntry(2, m_particles),
                                      bufferEntry(3, m_frameEmitters.buffer, m_frameEmitters.offset, m_frameEmitterCount * sizeof(GpuEmitter)),
                                      textureEntry(4, context.sceneDepth)};
    BindGroup* group = createBindGroup(m_device, {m_drawLayout, entries, "Particles"});
    CommandList* cmd = context.commands;
    // Additive emitters first (order-independent), then alpha-blended ones.
    for (u32 pass = 0; pass < 2; ++pass) {
        bool bound = false;
        for (u32 i = 0; i < m_emitters.size() && i < m_frameEmitterCount; ++i) {
            const Emitter& e = m_emitters[i];
            if (!e.used || e.desc.additive != (pass == 0)) continue;
            if (!bound) {
                cmdBindPipeline(cmd, pass == 0 ? m_additive : m_alpha);
                cmdBindGroup(cmd, 0, context.frameGroup);
                cmdBindGroup(cmd, 1, context.sceneGroup);
                cmdBindGroup(cmd, 2, group);
                bound = true;
            }
            cmdPushConstants(cmd, ParticlePush{i, {}});
            cmdDraw(cmd, 6, e.desc.capacity);
        }
    }
    destroyBindGroup(m_device, group);
}

} // namespace nt::render
