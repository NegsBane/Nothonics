#pragma once

#include <Nothonics/Asset/Image.h>
#include <Nothonics/Math/Color.h>

// Textures computed for the demos.
namespace sandbox {

struct SurfaceTextures {
    nt::asset::Image color;      // sRGB
    nt::asset::Image normal;     // green up
    nt::asset::Image metalRough; // occlusion, roughness, metallic
};

// Bricks in running bond with mortar between them: `columns` by `rows` (even) repeat seamlessly.
SurfaceTextures makeBricks(nt::u32 size, nt::u32 columns, nt::u32 rows, nt::LinearColor brick, nt::LinearColor mortar);
// Square tiles, every other one darker.
SurfaceTextures makeTiles(nt::u32 size, nt::u32 count, nt::LinearColor light, nt::LinearColor dark);

} // namespace sandbox
