#pragma once

#include <Nothonics/Core/AssetText.h>
#include <Nothonics/Navigation/NavMesh.h>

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
//     "links": [{"from": [0, 2, 1], "to": [3, 0, 1], "radius": 0.5, "area": "Ground", "twoWay": false}]
//   }
//
// Without "generate", the triangles of the model are the ground, exactly. With it, the model is a level with everything
// that stands around, and the ground is found by NavMeshBuilder. All values of NavMeshSettings can be in it: "cellSize",
// "agentRadius", "agentHeight", "climb", "maxSlope", "borderError", "heightError", "smallestArea", "solid". An area with
// "blocked": true cannot be walked on.
//
// The cooker makes binary files of them; loadNavMesh reads both.
namespace nt::navigation {

bool loadNavMesh(Span<const u8> file, FileLoader load, NavMesh& out, String* error = nullptr);
void encodeNavMesh(const NavMesh& mesh, Array<u8>& out);

} // namespace nt::navigation
