#pragma once

#include <Nothonics/Asset/Image.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Runtime/Engine.h>

// Textures computed at the start, so that they need no files.
namespace nt::packs::basics {

struct SurfaceTextures {
    asset::Image color;      // sRGB
    asset::Image normal;     // green up
    asset::Image metalRough; // occlusion, roughness, metallic
};

// Bricks in running bond with mortar between them: `columns` by `rows` (even) repeat seamlessly.
SurfaceTextures makeBricks(u32 size, u32 columns, u32 rows, LinearColor brick, LinearColor mortar);
// Square tiles, every other one darker.
SurfaceTextures makeTiles(u32 size, u32 count, LinearColor light, LinearColor dark);

// Hewn blocks of stone in rows, chipped and stained. Repeats like the bricks.
SurfaceTextures makeStones(u32 size, u32 columns, u32 rows, LinearColor stone, LinearColor mortar);
// Wood with its grain upwards. Repeats.
SurfaceTextures makeWood(u32 size, LinearColor light, LinearColor dark);
// Boards side by side along the texture's width, with dark seams, ends that meet and nails: `rows` of them. Repeats.
SurfaceTextures makePlanks(u32 size, u32 rows, LinearColor light, LinearColor dark, f32 worn = 0.5f);
// Sailcloth: strips that are sewn together, weathered. Repeats.
SurfaceTextures makeCanvas(u32 size, u32 strips, LinearColor cloth);
// Painted pottery: bands around the outside of a vase, whose outline runs down the texture.
SurfaceTextures makeGlaze(u32 size, LinearColor clay, LinearColor paint);

// uvScale: how often it repeats on a mesh whose texture coordinates go from 0 to 1.
render::MaterialId addMaterial(render::Scene& scene, const SurfaceTextures& textures, f32 uvScale = 1.0f);
// Flat ground of tiles of 1 m around the origin, at height 0. Colors are sRGB.
ecs::Entity addGround(runtime::Engine& engine, f32 size, u32 light = 0x9AA3AD, u32 dark = 0x7C8590);

} // namespace nt::packs::basics
