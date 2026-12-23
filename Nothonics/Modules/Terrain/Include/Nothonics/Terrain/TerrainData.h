#pragma once

// All of a piece of land: its ground, what is painted on it, what grows on it, and the roads and rivers across it.
//
// Plants are not stored one by one: each kind has rules (how many, on which ground, how steep), and may be painted. The same
// rules give the same plants everywhere, so growPlants() can be asked for a small part at any time, such as what is around
// the camera. Positions are relative to the first sample of the field, so that they stay right when the land moves.
//
// Roads and rivers change the ground they cross: layPaths() does this to land as it was sculpted.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Geometry/Mesh.h>
#include <Nothonics/Terrain/Heightfield.h>
#include <Nothonics/Terrain/Materials.h>
#include <Nothonics/Terrain/Scatter.h>

namespace nt::terrain {

// Blades of grass, for plants without a model.
struct GrassLook {
    f32 height = 0.4f; // meters
    f32 width = 0.04f;
    f32 bend = 0.25f;
    LinearColor baseColor{0.05f, 0.12f, 0.02f, 1};
    LinearColor tipColor{0.25f, 0.45f, 0.08f, 1};
    f32 wind = 0.25f;
};

struct TerrainPlant {
    String name;
    String model;    // "@Models/Pine.glb"; empty: grass
    String collider; // "@Models/Pine.collider": what one runs into. Not scaled with the plant
    ScatterRule rule; // heights are meters above the field's 0; `density` up to 64, and grass does not mind `minSpacing`
    f32 distance = 0.0f; // meters from the camera up to which it is drawn. 0: 60 for grass, 300 for models
    bool castShadows = true; // models
    GrassLook grass;
    Array<u8> growth; // painted: the share of the plants that grow, per sample. Empty: all of them
    f32 viewDistance() const { return distance > 0.0f ? distance : model.empty() ? 60.0f : 300.0f; }
};

struct TerrainPath {
    enum class Kind : u8 { Road, River };
    Kind kind = Kind::Road;
    String name;
    Array<Vec3> points; // relative to the field's first sample. Rivers flow from the first to the last
    bool closed = false;
    f32 width = 6.0f;
    f32 side = 6.0f;      // meters over which the ground beside it blends into the land
    f32 depth = 2.0f;     // rivers: of the bed below the water
    bool level = false;   // roads: at the height of the points, not on the ground
    f32 smoothing = 20.0f; // roads: meters over which their slope is evened out
    i32 layer = -1;       // the painted layer that it gets; -1: stays as it is
    String material;      // "@Materials/Road.material" for a ribbon on the ground, or for the water. Roads without: only painted
    f32 repeat = 4.0f;    // meters along it until the material begins anew
};

struct TerrainData {
    static constexpr u32 kMaxPlants = 64, kMaxPaths = 1024, kMaxPathPoints = 4096;

    Heightfield field;
    SplatMap splat; // empty without layers
    Array<MaterialLayer> layers;
    f32 lowest = 0.0f, highest = 0.0f; // that the heights may have when they are changed
    bool painted = false; // the weights are painted, not made by the rules of the layers
    Array<TerrainPlant> plants;
    Array<TerrainPath> paths;
    Array<u8> bare; // per sample: nothing grows there because of a path. Empty: no paths. See markPaths
};

// Lays the roads and rivers: levels or digs the ground, makes the weights by the rules of the layers (if they are not
// painted), and paints the paths' layers. Returns the samples that changed because of paths. `only`: the rest of the ground has
// its weights already, except where the paths change it, and `bare` stays as it is. Without any: all is made.
Rect layPaths(TerrainData& land, Span<const Rect> only = {});
// The squares of samples that these touch, each once: for work on parts that lie apart.
void tilesOf(const Heightfield& field, Span<const Rect> parts, Array<Rect>& tiles);
// Those that the paths may change
void pathTiles(const TerrainData& land, Array<Rect>& tiles);
// Finds the samples below paths: after changes of `paths`. (layPaths without `only` and loadTerrain do it.)
void markPaths(TerrainData& land);
// The surface of a road, or a river's water, on ground whose paths are laid. Relative to the field's first sample.
geometry::Mesh pathMesh(const TerrainData& land, u32 path);

// Adds the plants of a kind between `min` and `max` (x and z, meters from the first sample). Plants next to each other are
// at least the rule's spacing apart, also where two parts meet. Positions are relative to the first sample.
void growPlants(const TerrainData& land, u32 plant, Vec2 min, Vec2 max, Array<ScatterInstance>& out);

} // namespace nt::terrain
