#pragma once

// The engine's own model file: all of a ModelData, small and quick to read. The cooker turns glTF and OBJ files into it.
//
//   optimizeModel(model);
//   encodeModel(model, file);
//   ...
//   if (isModelFile(file)) decodeModel(file, model, &error);

#include <Nothonics/Geometry/Model.h>

namespace nt::geometry {

struct ModelOptimization {
    bool levelsOfDetail = true;    // makes ModelData::lods for meshes without a skin
    f32 keyTolerance = 0.0001f;    // leaves out keys of animations that the ones around them say as well; 0: keeps all
};
// Orders triangles and vertices as GPUs like them, drops vertices that nothing uses, and makes levels of detail.
void optimizeModel(ModelData& model, const ModelOptimization& settings = {});

// Coarser versions of a mesh for the distance, as optimizeModel makes them.
void makeModelLods(const Mesh& mesh, Array<MeshLod>& out);

struct ModelFileSettings {
    // Positions are rounded to a grid, the same for all models, so that parts that fit together still do: to an
    // eighth of a millimeter, or finer for meshes below half a meter, and for closed ones that would not be closed any more. Normals, colors and weights get 16 bits, texture coordinates 1/16384.
    bool rounded = true;
    // For downloads: positions to half a millimeter (finer for small meshes), texture coordinates 1/4096, normals 10 bits,
    // colors and weights 8 bits.
    bool small = false;
};
void encodeModel(const ModelData& model, Array<u8>& out, const ModelFileSettings& settings = {});
bool isModelFile(Span<const u8> file);
bool decodeModel(Span<const u8> file, ModelData& out, String* error = nullptr);

// A model of any kind that the engine reads: this, those of the editor (EditableModel.h), glTF or OBJ. `load` reads files that it refers to.
bool readModel(StringView path, Span<const u8> file, ResourceLoader load, ModelData& out, String* error = nullptr);
// The same, and reads the file itself with `load` too; files it refers to are looked for in its folder.
bool loadModel(StringView path, ResourceLoader load, ModelData& out, String* error = nullptr);


} // namespace nt::geometry
