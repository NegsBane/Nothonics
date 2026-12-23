#pragma once

#include <Nothonics/Core/AssetText.h>
#include <Nothonics/Terrain/TerrainData.h>

// Terrain as an asset, from a short text and a picture of the heights:
//
//   Island.terrain:
//   {
//     "heights": "@Terrain/Island.png",       // .png and .pgm, or .r16 and .r32 with raw numbers. Or without a file, flat:
//                                             // "samples": 513, along each side
//     "lowest": -10, "highest": 180,          // meters, for black and white (not for .r32, which has meters)
//     "spacing": 2,                           // meters between samples
//     "origin": [-512, 0, -512],              // of the first sample; without it the terrain's middle is at 0, 0
//     "layers": [                             // by rules, as in MaterialLayer...
//       {"name": "Grass", "color": [0.2, 0.3, 0.1, 1], "colorTexture": "@Textures/Grass.png", "tiling": 3},
//       {"name": "Rock", "color": [0.3, 0.3, 0.3, 1], "minSlope": 0.6}
//     ],
//     "weights": "@Terrain/IslandLayers.png", // ... or painted: red, green, blue and alpha are the first four layers
//     "holes": "@Terrain/IslandHoles.png",    // white where there is no ground, one pixel for each square of samples
//     "plants": [                             // as in TerrainPlant; "growth" is a gray picture
//       {"name": "Pine", "model": "@Models/Pine.glb", "rule": {"density": 0.01, "minSpacing": 4, "layer": 0}, "growth": "@Terrain/Pines.png"},
//       {"name": "Grass", "rule": {"density": 8, "layer": 0}, "grass": {"height": 0.3}}
//     ],
//     "paths": [                              // as in TerrainPath; from the first sample, before the ground is changed for them
//       {"kind": "Road", "width": 5, "layer": 2, "points": [[20, 0, 40], [80, 0, 60], [140, 0, 50]]}
//     ]
//   }
//
// The cooker makes binary files of them, with the paths laid; loadTerrain reads both.
namespace nt::terrain {

bool loadTerrain(Span<const u8> file, FileLoader load, TerrainData& out, String* error = nullptr);
// Only texts, as they are: the paths are not laid yet, and weights by rules not made. For tools.
bool readTerrainText(const JsonValue& text, FileLoader load, TerrainData& out, String* error = nullptr);
// The members of such a text, into an object that has begun; pictures are written by the caller. Names of files that there
// are not are empty; `growth` has one for each plant.
struct TerrainFiles {
    StringView heights, weights, holes;
    Span<const String> growth;
};
void writeTerrainText(JsonWriter& writer, const TerrainData& terrain, const TerrainFiles& files);
// Heights are rounded to a millimeter, if that saves space.
void encodeTerrain(const TerrainData& terrain, Array<u8>& out);

} // namespace nt::terrain
