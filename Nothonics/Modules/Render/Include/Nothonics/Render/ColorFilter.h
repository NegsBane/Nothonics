#pragma once

// Color-blind modes: changes the colors of the whole picture, whatever drew it, just before it goes to the screen. About
// one man in twelve cannot tell red from green well, or, rarely, blue from yellow.
//
//   filter.vision = ColorVision::Deuteranopia;
//   if (rhi::Texture* picture = filter.begin(commands, target)) { ...draw to it...; filter.end(commands, target); }

#include <Nothonics/Core/Result.h>
#include <Nothonics/Math/Matrix.h>
#include <Nothonics/RHI/RHI.h>

namespace nt::render {

enum class ColorVision : u8 {
    Normal,
    Protanopia,   // no red cones
    Deuteranopia, // no green cones, the most common kind
    Tritanopia,   // no blue cones
};

// What people with that vision see of linear Rec. 709 colors (Machado and others, 2009).
Mat3 simulateColorVision(ColorVision vision);
// Moves the differences that they cannot see to colors where they can. Greys stay as they are.
Mat3 correctColorVision(ColorVision vision);

class ColorFilter {
public:
    // Of the targets; Undefined: the swapchain's.
    Result<void> initialize(rhi::Device* device, rhi::Format format = rhi::Format::Undefined, rhi::ColorSpace space = rhi::ColorSpace::SrgbNonLinear);
    void shutdown(); // the device must be idle

    ColorVision vision = ColorVision::Normal;
    f32 strength = 1.0f;   // 0 to 1
    bool simulate = false; // for the developer: shows what such players see, rather than helping them

    bool active() const { return m_pipeline && vision != ColorVision::Normal && strength > 0.0f; }
    // A picture like the target, to be drawn completely in its place; it is in ColorAttachment, with undefined contents.
    // Null while there is nothing to change: then draw to the target.
    rhi::Texture* begin(rhi::CommandList* commands, rhi::Texture* target);
    // The target is in `state` before and after.
    void end(rhi::CommandList* commands, rhi::Texture* target, rhi::ResourceState state = rhi::ResourceState::ColorAttachment);

private:
    rhi::Device* m_device = nullptr;
    rhi::ColorSpace m_space = rhi::ColorSpace::SrgbNonLinear;
    rhi::ShaderModule* m_vertex = nullptr;
    rhi::ShaderModule* m_fragment = nullptr;
    rhi::BindGroupLayout* m_groupLayout = nullptr;
    rhi::PipelineLayout* m_layout = nullptr;
    rhi::Pipeline* m_pipeline = nullptr;
    rhi::Texture* m_picture = nullptr;
    rhi::BindGroup* m_group = nullptr;
};

} // namespace nt::render
