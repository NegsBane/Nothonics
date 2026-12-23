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
// Leather with scrolls pressed into it, `scrolls` by `scrolls` of them, rubbed bright where they stand out. Repeats.
SurfaceTextures makeTooledLeather(u32 size, u32 scrolls, LinearColor leather, LinearColor rubbed);
// Two layers of cloth sewn together in lozenges, with scrolls woven into them and a stud at each crossing. Repeats.
SurfaceTextures makeQuilt(u32 size, u32 lozenges, LinearColor cloth, LinearColor thread);
// Bark and roots: fibers upwards that twist around each other. Repeats.
SurfaceTextures makeBark(u32 size, LinearColor light, LinearColor dark);
// Metal under many small blows of a hammer, dark in its dents. Repeats.
SurfaceTextures makeHammered(u32 size, u32 dents, LinearColor metal, LinearColor tarnish);
// Skin, with pores and veins. Repeats.
SurfaceTextures makeSkin(u32 size, LinearColor skin);
// Strands of hair upwards, in locks. Repeats.
SurfaceTextures makeHair(u32 size, LinearColor hair);

// Burnt wood and coal, dark with a little ash. Repeats, as does what glows in its cracks, for MaterialDesc::emissiveTexture.
SurfaceTextures makeCoal(u32 size);
asset::Image makeCoalGlow(u32 size);

// uvScale: how often it repeats on a mesh whose texture coordinates go from 0 to 1.
render::MaterialId addMaterial(render::Scene& scene, const SurfaceTextures& textures, f32 uvScale = 1.0f);
// Coals that glow, for under a fire.
render::MaterialId addCoals(render::Scene& scene, f32 nits = 300.0f, f32 uvScale = 1.0f);
// Flat ground of tiles of 1 m around the origin, at height 0. Colors are sRGB.
ecs::Entity addGround(runtime::Engine& engine, f32 size, u32 light = 0x9AA3AD, u32 dark = 0x7C8590);

} // namespace nt::packs::basics
