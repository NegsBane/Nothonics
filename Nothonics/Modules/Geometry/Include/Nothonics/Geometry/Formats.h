#pragma once

// Model file formats.
//   glTF 2.0 import: .gltf (JSON with external or data-URI buffers) and .glb (binary). Meshes
//     (triangles, strips, fans; every standard attribute; quantized and normalized accessors),
//     metal/roughness materials, textures (embedded or by URI), the node hierarchy and skins.
//     Sparse accessors, morph targets, animations and extensions are not read.
//   glTF 2.0 export: .glb, or .gltf with the buffer embedded as a data URI.
//   OBJ import: positions (with optional vertex colors), UVs, normals, polygons (triangulated),
//     groups and materials from MTL libraries.
//   3MF import, as programs for 3D printing and CAD write it: parts with their names, places and colors. Turned to have y
//     up, in meters, with normals made for it.

#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/StringView.h>
#include <Nothonics/Geometry/Model.h>

namespace nt::geometry {

bool importGltf(Span<const u8> data, ResourceLoader load, ModelData& out, String* error = nullptr);
bool importObj(StringView text, ResourceLoader load, ModelData& out, String* error = nullptr);

bool import3mf(Span<const u8> data, ModelData& out, String* error = nullptr);

enum class GltfFormat : u8 { Binary, Embedded };
// Writes every mesh, material, embedded texture, node and skin; models without nodes get one
// node per mesh.
bool exportGltf(const ModelData& model, GltfFormat format, Array<u8>& out);

// Base64 (RFC 4648), used by data URIs.
void encodeBase64(Span<const u8> data, String& out);
bool decodeBase64(StringView text, Array<u8>& out);

} // namespace nt::geometry
