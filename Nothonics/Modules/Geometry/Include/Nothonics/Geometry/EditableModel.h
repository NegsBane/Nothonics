#pragma once

// Models that are made in the editor, as files that keep what they were made of: polygons with their texture coordinates,
// and a list of materials. "Models/Table.model" is a text; readModel turns it into a ModelData like those from other programs,
// so scenes, collision shapes, navigation meshes and the cooker take it too.
//
//   {"smoothing": 40, "subdivisions": 1,
//    "materials": [{"name": "Wood", "file": "@Materials/Wood.material"}, {"name": "Iron", "color": [0.3, 0.3, 0.3], "metallic": 1}],
//    "points": [x, y, z, ...],
//    "faces": [4, 4, 3, ...],            // how many corners each has
//    "corners": [0, 1, 2, 3, ...],       // the points of all faces, one after the other, counter-clockwise from the front
//    "uvs": [u, v, ...],                 // one for each corner; may be missing
//    "faceMaterials": [0, 0, 1, ...],    // one for each face, or one for all
//    "smooth": [true, false, ...]}       // the same

#include <Nothonics/Geometry/EditableMesh.h>
#include <Nothonics/Geometry/Model.h>

namespace nt::geometry {

struct EditableModel {
    struct Material {
        String name;
        String file;                      // "Materials/Wood.material"; then the rest is only for tools without it
        LinearColor color{0.8f, 0.8f, 0.8f, 1};
        f32 metallic = 0.0f;
        f32 roughness = 0.6f;
    };
    EditableMesh mesh;
    Array<Material> materials;            // by EditableMesh::faceMaterial
    f32 smoothing = 40.0f;                // degrees: smooth faces with a sharper edge between them still show it
    u32 subdivisions = 0;                 // of the model that games see; the file has what it is made from

    static constexpr u32 kMaxSubdivisions = 5;
    static constexpr u32 kMaxFaces = 4000000; // also after subdividing
};

String writeEditableModel(const EditableModel& model);
bool isEditableModel(Span<const u8> file);
bool readEditableModel(Span<const u8> file, EditableModel& out, String* error = nullptr);

// What games see: one node with one mesh, with a submesh for each material.
void makeModelData(const EditableModel& model, ModelData& out);

} // namespace nt::geometry
