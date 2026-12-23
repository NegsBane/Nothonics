#pragma once

// Foliage: grass blades instanced from a placement list. Each frame a compute pass culls the list
// (frustum, distance, density thinning with distance) into a visible list and the instance count
// of one indirect draw; blades are built and swayed by the wind in the vertex shader. Draws in the
// depth prepass and the opaque pass (and optionally the shadow maps).

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Render/RenderFeature.h>

namespace nt::render {

class Renderer;

struct FoliageInstance {
    Vec3 position;
    f32 yaw = 0.0f;
    f32 scale = 1.0f;
    f32 variation = 0.5f; // 0..1 color variation
    f32 padding[2] = {};
};
static_assert(sizeof(FoliageInstance) == 32, "Must match FoliageInstance in Foliage.slang");

struct FoliageDesc {
    f32 bladeHeight = 0.5f;
    f32 bladeWidth = 0.05f;
    f32 bend = 0.25f;
    LinearColor baseColor{0.05f, 0.12f, 0.02f, 1};
    LinearColor tipColor{0.25f, 0.45f, 0.08f, 1};
    f32 roughness = 0.65f;
    f32 translucency = 0.6f;
    Vec2 windDirection{1, 0};
    f32 windStrength = 0.25f;
    f32 windFrequency = 1.6f;
    f32 maxDistance = 60.0f;
    f32 thinningStart = 20.0f; // distance where density starts to drop
    f32 minDensity = 0.15f;    // fraction kept at maxDistance
    bool castShadows = false;
};

class FoliageRenderer : public RenderFeature {
public:
    bool initialize(Renderer& renderer, u32 maxInstances = 1u << 20);
    void shutdown();

    void setInstances(Span<const FoliageInstance> instances);
    // Scatters blades over [min, max] (xz) at `density` blades per square meter, on the surface
    // given by height(x, z) (a terrain's heightAt, for example).
    void scatter(Vec2 min, Vec2 max, f32 density, FunctionRef<f32(f32, f32)> height, u32 seed = 1);
    u32 instanceCount() const { return m_count; }
    u32 capacity() const { return m_capacity; }

    FoliageDesc desc;

    void shiftOrigin(Vec3 offset) override { m_origin += offset; }
    void prepare(FeatureContext& context) override;
    void depthNormal(FeatureContext& context) override;
    void shadow(FeatureContext& context) override;
    void opaque(FeatureContext& context) override;
    bool castsShadows() const override { return m_count > 0 && desc.castShadows; }

private:
    void draw(FeatureContext& context, rhi::Pipeline* pipeline, u32 shadowLayer, u32 mode);

    rhi::Device* m_device = nullptr;
    u32 m_capacity = 0;
    u32 m_count = 0;
    Vec3 m_origin{}; // shifted since setInstances
    rhi::BindGroupLayout* m_cullLayout = nullptr;
    rhi::BindGroupLayout* m_drawLayout = nullptr;
    rhi::PipelineLayout* m_cullPipelineLayout = nullptr;
    rhi::PipelineLayout* m_drawPipelineLayout = nullptr;
    rhi::ShaderModule* m_shaders[6] = {};
    rhi::Pipeline* m_reset = nullptr;
    rhi::Pipeline* m_cull = nullptr;
    ScenePipeline m_depthNormal;
    rhi::Pipeline* m_shadow = nullptr;
    ScenePipeline m_forward;
    rhi::Buffer* m_instances = nullptr;
    rhi::Buffer* m_visible = nullptr;
    rhi::Buffer* m_args = nullptr;
    rhi::BindGroup* m_drawGroup = nullptr; // this frame's
};

} // namespace nt::render
