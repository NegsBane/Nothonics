#pragma once

#include <Nothonics/Core/AssetText.h>
#include <Nothonics/Navigation/NavMeshBuilder.h>

// Navigation meshes as assets. A text makes one from a model that was drawn for it, or from the ground of a level:
//
//   Level.navmesh:
//   {
//     "model": "@Levels/Harbor.glb",
//     "node": "Walkable",                   // only this part and what hangs on it
//     "maxSlope": 45,                       // degrees; steeper triangles are left out
//     "areas": [                            // triangles whose material has this name belong to it
//       {"name": "Ground"},                 // all others belong to the first one
//       {"name": "Water", "cost": 4}
//     ],
//     "generate": {"agentRadius": 0.4},     // optional: see below
//     "zones": [{"center": [4, 0, 2], "size": [6, 2, 3], "turn": 30, "area": "Water"}], // with "generate": boxes
//     "links": [{"from": [0, 2, 1], "to": [3, 0, 1], "radius": 0.5, "area": "Ground", "twoWay": false}]
//   }
//
// Without "generate", the triangles of the model are the ground, exactly. With it, the model is a level with everything
// that stands around, and the ground is found by NavMeshBuilder. All values of NavMeshSettings can be in it: "cellSize",
// "agentRadius", "agentHeight", "climb", "maxSlope", "borderError", "heightError", "smallestArea", "solid". An area with
// "blocked": true cannot be walked on.
//
// The ground of a scene is found by the editor, which keeps it in a file of its own: "scene" says where it is from (the
// editor needs to know), and "mesh" is that file. "areas" and "links" are as above.
//
// The cooker makes binary files of them; loadNavMesh reads both.
namespace nt::navigation {

bool loadNavMesh(Span<const u8> file, FileLoader load, NavMesh& out, String* error = nullptr);
void encodeNavMesh(const NavMesh& mesh, Array<u8>& out);

// The text as something to edit
struct NavMeshSource {
    struct Area {
        String name;
        f32 cost = 1.0f;
        bool blocked = false;
    };
    struct Link {
        Vec3 from{}, to{};
        f32 radius = 0.5f;
        String area; // empty: the first one
        bool twoWay = true;
    };
    struct Zone {
        Vec3 center{}, size{4, 2, 4};
        f32 turn = 0.0f; // degrees, around y
        String area;
    };
    String model, node; // "@Levels/Harbor.glb"
    String scene;       // "Levels/Harbor.scene"
    String mesh;        // "@Levels/_Harbor.navmesh"
    f32 maxSlope = 45.0f;
    bool generate = false;
    NavMeshSettings settings;
    Array<Area> areas;
    Array<Zone> zones; // boxes whose ground has another area
    Array<Link> links;

    void nameAreas(NavMesh& out) const; // and says what they cost
    // For NavMeshBuilder: the zones of the ground that is found
    void addZones(NavGeometry& level) const;
    u8 areaNamed(StringView name) const; // the first one if there is none with this name; NavGeometry::kBlocked if one cannot walk there
};
bool readNavMeshSource(Span<const u8> file, NavMeshSource& source, String* error = nullptr);
void writeNavMeshSource(const NavMeshSource& source, String& text);
// The ground without the links, and those: false if one of them does not begin and end on the ground (the others are there).
bool buildNavGround(const NavMeshSource& source, FileLoader load, NavMesh& out, String* error = nullptr);
bool setNavLinks(const NavMeshSource& source, NavMesh& out, String* error = nullptr);

} // namespace nt::navigation
