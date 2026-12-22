#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Result.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Math/Vector.h>
#include <Nothonics/Render/Camera2D.h>
#include <Nothonics/RHI/RHI.h>

namespace nt::render {

// Batches filled 2D shapes and draws each batch in one instanced draw call.
// Per frame: beginFrame(), then any number of batches inside the swapchain pass:
//   begin(camera, extent) or beginScreen(extent) -> draw*() -> render(commands)
// World batches (begin) use y up; screen batches (beginScreen) use pixels with y down.
// maxShapes bounds the total across all batches in a frame.
class ShapeRenderer2D {
public:
    // colorFormat: the target's format (Undefined: the swapchain's).
    Result<void> initialize(rhi::Device* device, u32 maxShapes = 16384, rhi::Format colorFormat = rhi::Format::Undefined);
    void shutdown();

    void beginFrame();
    void begin(const Camera2D& camera, platform::Extent2D target);
    void beginScreen(platform::Extent2D target);
    void drawRect(Vec2 center, Vec2 halfSize, LinearColor color);
    void drawCircle(Vec2 center, f32 radius, LinearColor color);
    void render(rhi::CommandList* commands);

    u32 shapeCount() const { return m_shapes.size(); }

private:
    struct alignas(16) ShapeInstance {
        Vec2 center;
        Vec2 halfSize;
        LinearColor color;
        u32 kind;
        u32 padding[3];
    };
    static_assert(sizeof(ShapeInstance) == 48, "ShapeInstance must match the Shape2D shader layout");

    struct ViewParams {
        Vec2 scale;
        Vec2 offset;
    };

    rhi::Device* m_device = nullptr;
    rhi::Pipeline* m_pipeline = nullptr;
    rhi::PipelineLayout* m_layout = nullptr;
    rhi::ShaderModule* m_vertexShader = nullptr;
    rhi::ShaderModule* m_fragmentShader = nullptr;
    u32 m_maxShapes = 0;
    u32 m_frameUsed = 0; // instances already submitted this frame
    Array<ShapeInstance> m_shapes;
    ViewParams m_view{};
};

} // namespace nt::render
