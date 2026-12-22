#pragma once

#include <Nothonics/Math/Vector.h>

namespace nt::render {

// Orthographic 2D camera in world units (y up). The visible width follows the target's aspect ratio.
struct Camera2D {
    Vec2 center{};
    f32 viewHeight = 10.0f;

    f32 viewWidth(f32 aspectRatio) const { return viewHeight * aspectRatio; }

    // World units covered by one pixel on a target `targetHeight` pixels tall.
    f32 worldUnitsPerPixel(u32 targetHeight) const {
        return targetHeight > 0 ? viewHeight / static_cast<f32>(targetHeight) : 0.0f;
    }
};

} // namespace nt::render
