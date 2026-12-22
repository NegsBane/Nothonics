#pragma once

#include <Nothonics/Core/AssetText.h>
#include <Nothonics/Terrain/Heightfield.h>
#include <Nothonics/Terrain/Materials.h>

// Terrain as an asset, from a short text and a picture of the heights:
//
//   Island.terrain:
//   {
//     "heights": "@Terrain/Island.png",       // .png and .pgm, or .r16 and .r32 with raw numbers
//     "lowest": -10, "highest": 180,          // meters, for black and white (not for .r32, which has meters)
//     "spacing": 2,                           // meters between samples
//     "origin": [-512, 0, -512],              // of the first sample; without it the terrain's middle is at 0, 0
//     "layers": [                             // by rules, as in MaterialLayer...
//       {"name": "Grass", "color": [0.2, 0.3, 0.1, 1]},
//       {"name": "Rock", "color": [0.3, 0.3, 0.3, 1], "minSlope": 0.6}
//     ],
//     "weights": "@Terrain/IslandLayers.png"  // ... or painted: red, green, blue and alpha are the first four layers
//   }
//
// The cooker makes binary files of them; loadTerrain reads both.
namespace nt::terrain {

struct TerrainData {
    Heightfield field;
    SplatMap splat; // empty without layers
    Array<MaterialLayer> layers;
    f32 lowest = 0.0f, highest = 0.0f; // that the heights may have when they are changed
};

bool loadTerrain(Span<const u8> file, FileLoader load, TerrainData& out, String* error = nullptr);
// Heights are rounded to a millimeter, if that saves space.
void encodeTerrain(const TerrainData& terrain, Array<u8>& out);

} // namespace nt::terrain
