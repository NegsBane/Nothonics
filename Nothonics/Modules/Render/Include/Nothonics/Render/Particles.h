#pragma once

// GPU particles: emitters spawn and simulate their particles in a compute pass (gravity, drag,
// ground collision) and draw them as soft, camera-facing billboards in the transparent pass,
// additive (sparks, fire) or alpha-blended and lit by the sky and sun (smoke, dust). Works on
// every tier, the Web included.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Render/RenderFeature.h>
#include <Nothonics/RHI/TlsfAllocator.h>

namespace nt::render {

class Renderer;

struct ParticleEmitterDesc {
    Vec3 position{};
    f32 radius = 0.05f;      // spawn sphere
    Vec3 direction{0, 1, 0}; // emission axis
    f32 spread = 0.4f;       // cone half-angle (radians)
    f32 speedMin = 1.0f;
    f32 speedMax = 3.0f;
    f32 drag = 0.2f;
    f32 rate = 100.0f;       // particles per second
    f32 lifetimeMin = 1.0f;
    f32 lifetimeMax = 2.0f;
    f32 sizeStart = 0.15f;
    f32 sizeEnd = 0.05f;
    LinearColor colorStart{1.0f, 0.6f, 0.2f, 1.0f};
    LinearColor colorEnd{1.0f, 0.1f, 0.0f, 0.0f};
    f32 intensity = 2000.0f; // emissive particles: radiance scale of the colors (nits-like)
    Vec3 gravity{0, -9.81f, 0};
    f32 groundHeight = -1e30f; // particles bounce off this plane
    f32 softness = 0.3f;       // fade distance against the scene (m)
    f32 nearFade = 0.0f;       // fades out this near to the eye (m), so that no flake fills the picture. 0: never
    f32 stretch = 0.0f;        // drawn out along the flight, this many seconds of it: rain, sparks. 0: round
    bool additive = true;
    bool lit = false;          // lit by the sky and sun instead of emissive
    bool enabled = true;
    u32 capacity = 4096;       // live particles at most (rate * max lifetime should fit)
};

using EmitterId = u32;
inline constexpr EmitterId kInvalidEmitter = 0xFFFFFFFFu;

class ParticleSystem : public RenderFeature {
public:
    bool initialize(Renderer& renderer, u32 maxParticles = 1u << 20, u32 maxEmitters = 256);
    void shutdown();

    EmitterId addEmitter(const ParticleEmitterDesc& desc);
    void setEmitter(EmitterId id, const ParticleEmitterDesc& desc); // the capacity stays as added
    const ParticleEmitterDesc& emitter(EmitterId id) const { return m_emitters[id].desc; }
    void removeEmitter(EmitterId id);
    void burst(EmitterId id, u32 count); // spawns `count` extra particles next frame
    u32 emitterCount() const { return m_count; }

    // (Ground heights keep counting from where the origin was at first.)
    void shiftOrigin(Vec3 offset) override;
    void prepare(FeatureContext& context) override;
    void transparent(FeatureContext& context) override;

private:
    struct Emitter {
        bool used = false;
        ParticleEmitterDesc desc;
        rhi::TlsfAllocator::Allocation range;
        f64 accumulator = 0.0;
        u32 cursor = 0;
        u32 burst = 0;
        bool cleared = false; // the slots were zeroed (dead)
    };

    rhi::Device* m_device = nullptr;
    u32 m_maxEmitters = 0;
    rhi::BindGroupLayout* m_simLayout = nullptr;
    rhi::BindGroupLayout* m_drawLayout = nullptr;
    rhi::PipelineLayout* m_simPipelineLayout = nullptr;
    rhi::PipelineLayout* m_drawPipelineLayout = nullptr;
    rhi::ShaderModule* m_shaders[4] = {};
    rhi::Pipeline* m_simulate = nullptr;
    rhi::Pipeline* m_additive = nullptr;
    rhi::Pipeline* m_alpha = nullptr;
    rhi::Buffer* m_particles = nullptr;
    rhi::TlsfAllocator m_ranges;
    Array<Emitter> m_emitters;
    Array<EmitterId> m_free;
    u32 m_count = 0;
    rhi::TransientAllocation m_frameEmitters{}; // this frame's emitter records
    u32 m_frameEmitterCount = 0;
    u64 m_frame = ~0ull;
    Vec3 m_origin{}; // shifted so far
    Vec3 m_shift{};  // since the last simulation
    u32 m_seed = 1;
};

} // namespace nt::render
