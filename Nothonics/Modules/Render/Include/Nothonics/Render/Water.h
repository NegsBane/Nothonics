#pragma once

// Water surfaces: a grid displaced by Gerstner waves, drawn in the transparent pass. The surface
// composites the opaque scene behind it (refraction offset by the waves, absorbed with depth), and
// adds Fresnel reflection of the environment, the sun's highlight with shadows, and crest foam.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Render/RenderFeature.h>

namespace nt::render {

class Renderer;

struct GerstnerWave {
    Vec2 direction{1, 0};
    f32 wavelength = 10.0f; // m
    f32 amplitude = 0.0f;   // m (0: unused)
    f32 steepness = 0.5f;   // 0..1
};

struct WaterDesc {
    Vec3 center{};          // the surface's center at rest (y is the water level)
    f32 size = 200.0f;      // square extent (m)
    u32 resolution = 256;   // grid quads per side
    GerstnerWave waves[4] = {
        {{1.0f, 0.2f}, 14.0f, 0.25f, 0.6f},
        {{0.7f, 0.7f}, 7.0f, 0.12f, 0.5f},
        {{-0.3f, 1.0f}, 3.5f, 0.05f, 0.4f},
        {{0.9f, -0.4f}, 1.7f, 0.02f, 0.3f},
    };
    LinearColor scattering{0.02f, 0.09f, 0.10f, 1}; // the water's color in deep water
    Vec3 absorption{0.45f, 0.09f, 0.06f};          // per meter (red goes first)
    f32 roughness = 0.04f;
    f32 refraction = 0.03f; // screen-space offset of what is seen through the surface
    f32 foam = 0.6f;
    bool enabled = true;
};

class WaterRenderer : public RenderFeature {
public:
    bool initialize(Renderer& renderer);
    void shutdown();

    // Water bodies (each a grid); returns its index.
    u32 add(const WaterDesc& desc);
    WaterDesc& water(u32 index) { return m_bodies[index]; }
    u32 count() const { return m_bodies.size(); }
    // The surface height at a point of body `index` (waves included), for buoyancy and gameplay.
    f32 heightAt(u32 index, f32 x, f32 z) const;
    f64 time() const { return m_time; }

    void shiftOrigin(Vec3 offset) override;
    void prepare(FeatureContext& context) override;
    void transparent(FeatureContext& context) override;

private:
    rhi::Device* m_device = nullptr;
    rhi::BindGroupLayout* m_layout = nullptr;
    rhi::PipelineLayout* m_pipelineLayout = nullptr;
    rhi::ShaderModule* m_vertex = nullptr;
    rhi::ShaderModule* m_fragment = nullptr;
    rhi::Pipeline* m_pipeline = nullptr;
    Array<WaterDesc> m_bodies;
    f64 m_time = 0.0;
    f64 m_origin[2] = {}; // x, z: shifted so far; waves run on across it
    u64 m_frame = ~0ull;
};

} // namespace nt::render
