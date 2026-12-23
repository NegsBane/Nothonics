#pragma once

// Imported and exported models: meshes (one per source mesh, a submesh per material), materials
// (metal/roughness), textures (image bytes or a URI), a node hierarchy and skins.
//
// Import reads from memory; files a model refers to (glTF buffers and images, OBJ material
// libraries) come through a ResourceLoader, so the caller decides where they live.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Geometry/Mesh.h>
#include <Nothonics/Geometry/Simplify.h>
#include <Nothonics/Math/Color.h>

namespace nt::geometry {

enum class AlphaMode : u8 { Opaque, Mask, Blend };

struct MaterialInfo {
    String name;
    String file; // of the engine's own: "Materials/Wood.material". Then the rest is only for programs without it
    LinearColor baseColor{1, 1, 1, 1};
    f32 metallic = 1.0f;
    f32 roughness = 1.0f;
    LinearColor emissive{0, 0, 0, 1};
    f32 normalScale = 1.0f;
    f32 occlusionStrength = 1.0f;
    // Indices into ModelData::textures, -1 for none.
    i32 baseColorTexture = -1;
    i32 metallicRoughnessTexture = -1; // occlusion r (optional), roughness g, metallic b
    i32 normalTexture = -1;
    i32 occlusionTexture = -1;
    i32 emissiveTexture = -1;
    AlphaMode alphaMode = AlphaMode::Opaque;
    f32 alphaCutoff = 0.5f;
    bool doubleSided = false;
};

struct TextureInfo {
    String name;
    String uri;      // external file (relative to the model), when not embedded
    String mimeType; // image/png, image/jpeg, ...
    Array<u8> data;  // embedded image bytes
};

struct NodeInfo {
    String name;
    i32 parent = -1;
    Mat4 local = Mat4::identity();
    i32 mesh = -1;
    i32 skin = -1;
    Array<i32> children;
};

struct SkinInfo {
    String name;
    Array<i32> joints;              // node indices
    Array<Mat4> inverseBindMatrices; // one per joint
    i32 skeleton = -1;
};

// Morph targets (blend shapes) of a mesh: offsets from its vertices.
struct MorphShape {
    String name;
    Array<Vec3> positions;
    Array<Vec3> normals;  // empty: positions only
    Array<Vec3> tangents;
};
struct MeshMorphs {
    Array<MorphShape> shapes;
    Array<f32> weights; // initial, one per shape
};

// Keyframes for one property of a node.
struct AnimationChannel {
    enum class Path : u8 { Translation, Rotation, Scale, Weights };
    enum class Interpolation : u8 { Step, Linear, Cubic };
    i32 node = -1;
    Path path = Path::Translation;
    Interpolation interpolation = Interpolation::Linear;
    Array<f32> times;  // seconds, increasing
    // Per key: 3 (translation, scale), 4 (rotation, xyzw) or one value per morph target. Cubic: in-tangent,
    // value and out-tangent for each key.
    Array<f32> values;
};
struct AnimationInfo {
    String name;
    Array<AnimationChannel> channels;
};

struct ModelData {
    Array<Mesh> meshes;
    Array<MeshMorphs> morphs; // one per mesh, or empty when no mesh has any
    Array<MaterialInfo> materials;
    Array<TextureInfo> textures;
    Array<NodeInfo> nodes;
    Array<i32> roots; // the scene's root nodes
    Array<SkinInfo> skins;
    Array<AnimationInfo> animations;
    Array<Array<MeshLod>> lods; // coarser versions of each mesh; empty: not made yet (cooked models have them)

    // World matrix of a node (its ancestors' transforms applied).
    Mat4 worldMatrix(i32 node) const;
    // Every mesh instance of the scene in world space, as one mesh (materials kept per submesh).
    Mesh flatten() const;
};

// Loads a file referenced by a model (URI relative to the model). False if it cannot.
using ResourceLoader = FunctionRef<bool(StringView uri, Array<u8>& data)>;
bool noResources(StringView uri, Array<u8>& data);

} // namespace nt::geometry
