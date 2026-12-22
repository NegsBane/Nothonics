#pragma once

// Light and shadow for 2D pictures: lamps and spotlights with soft shadows, over sprites, tiles and shapes that are
// already drawn. The lights go into a picture of their own, and the target is multiplied by it.
//
//   lighting.begin(camera, extent, ambient);
//   lighting.add({.position = torch, .radius = 6.0f});
//   lighting.addCaster(ShadowCaster2D::box(crate, {0.5f, 0.5f}));
//   lighting.prepare(commands);              // outside of render passes
//   ... in the pass of the target, after the sprites:
//   lighting.render(commands);

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Result.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Render/Camera2D.h>
#include <Nothonics/RHI/RHI.h>

namespace nt::render {

struct Light2D {
    Vec2 position{};
    f32 radius = 5.0f; // its light ends there
    LinearColor color{1, 1, 1, 1};
    f32 intensity = 1.0f; // 1 shows sprites as they are next to the lamp; the sum of all light ends at 2
    f32 falloff = 1.0f;   // higher: darker sooner
    Vec2 direction{0, 1}; // of spotlights
    f32 angle = kPi;      // half of the cone's; pi: a lamp that shines all around
    f32 softness = 0.3f;  // part of the angle over which the edge fades
    f32 size = 0.1f;      // of the lamp: larger ones have softer shadows
    bool shadows = true;
};

struct ShadowCaster2D {
    static constexpr u32 kMaxPoints = 16;
    Vec2 points[kMaxPoints]; // a convex outline, or a line; any direction around
    u32 count = 0;
    bool lit = true; // the shadow begins behind it. False: it is dark itself.

    static ShadowCaster2D box(Vec2 center, Vec2 halfExtents, f32 rotation = 0.0f);
    static ShadowCaster2D circle(Vec2 center, f32 radius);
    static ShadowCaster2D line(Vec2 from, Vec2 to);
};

// How far a lamp's light gets in each direction: the angles from -pi to pi in equal steps.
inline constexpr u32 kShadowAngles2D = 512;
void castShadows2D(Vec2 light, f32 radius, Span<const ShadowCaster2D> casters, f32 (&distances)[kShadowAngles2D]);

class Lighting2D {
public:
    // colorFormat: the target's (Undefined: the swapchain's).
    Result<void> initialize(rhi::Device* device, rhi::Format colorFormat = rhi::Format::Undefined);
    void shutdown();

    // `ambient`: the light everywhere; white leaves the picture as it is. `scale`: resolution of the light's picture.
    void begin(const Camera2D& camera, platform::Extent2D target, LinearColor ambient, f32 scale = 0.5f);
    void add(const Light2D& light);
    void addCaster(const ShadowCaster2D& caster) { m_casters.push(caster); }
    void prepare(rhi::CommandList* commands);
    void render(rhi::CommandList* commands);

private:
    struct Instance {
        Vec4 positionRadius; // position, radius, falloff
        Vec4 color;          // times intensity; size
        Vec4 cone;           // direction, cosines of the edge and of where the fading starts
        Vec4 shadow;         // row in the shadow buffer, or -1
    };
    struct View {
        Vec2 scale, offset;
    };

    rhi::Device* m_device = nullptr;
    rhi::BindGroupLayout* m_lightLayout = nullptr;
    rhi::BindGroupLayout* m_applyLayout = nullptr;
    rhi::PipelineLayout* m_lightPipelineLayout = nullptr;
    rhi::PipelineLayout* m_applyPipelineLayout = nullptr;
    rhi::ShaderModule* m_shaders[4] = {};
    rhi::Pipeline* m_lights = nullptr;
    rhi::Pipeline* m_apply = nullptr;
    rhi::Sampler* m_sampler = nullptr;
    rhi::Texture* m_picture = nullptr;
    rhi::BindGroup* m_applyGroup = nullptr;
    rhi::Buffer* m_noShadows = nullptr;
    Array<Instance> m_instances;
    Array<Light2D> m_shadowLights; // by row
    Array<ShadowCaster2D> m_casters;
    View m_view{};
    Vec2 m_low{}, m_high{}; // what the camera sees
    platform::Extent2D m_size{};
    LinearColor m_ambient{};
    bool m_ready = false;
};

} // namespace nt::render
