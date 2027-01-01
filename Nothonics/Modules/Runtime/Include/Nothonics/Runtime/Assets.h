#pragma once

// What Engine::assets() can load besides the types in Asset/Loaders.h, and components that show what was loaded:
//
//   engine.assets().mountDirectory("Assets");
//   world.create(LocalTransform{}, ModelAsset{engine.assets().load<Model>("Robot.glb"), Name("Walk")});
//
//   Model               .glb .gltf .obj .3mf .model  ModelAsset
//   RenderMaterial      .material                 Primitive, ModelAsset
//   ColorTexture, DataTexture  images .dds .ktx2  (materials)
//   SpriteImage, PixelImage    images             SpriteAsset
//   physics::ShapeData  .collider                 ColliderAsset      (Physics/ShapeFile.h)
//   animation::Skeleton, CompressedClip  .skeleton .clip  AnimationAsset  (Animation/AnimationFile.h)
//   GroundAsset         .terrain                  TerrainAsset       (Terrain/TerrainFile.h)
//   EffectData          .effect                   EffectAsset        (Render/EffectFile.h)
//   EffectImage                images             (effects)
//   navigation::NavMesh        .navmesh           NavMeshAsset       (Navigation/NavMeshFile.h)
//   UiLayout                   .ui                UiLayoutAsset      (UI/View.h)
//   UiImage, UiPixelImage      images             (layouts)
//   ui::Font                   .ttf .otf .font                       (UI/FontFile.h)
//   ShaderAsset                .shader            (materials)        (RHI/ShaderFile.h)
//   gameplay::StringTable      .strings                              (Gameplay/Localization.h, Engine::addTexts)
//   CutsceneData               .cutscene          CutsceneAsset      (Runtime/CutsceneFile.h)
//   ScriptFile                 .script            Script             (Runtime/Scripts.h)
//   SceneData                  .scene .prefab     SceneAsset         (Runtime/SceneFile.h)
//
// The components do nothing until their assets have arrived, and follow when files are loaded again.

#include <Nothonics/Asset/AssetManager.h>
#include <Nothonics/Animation/Clip.h>
#include <Nothonics/Asset/Texture.h>
#include <Nothonics/Navigation/NavMesh.h>
#include <Nothonics/Physics/ShapeFile.h>
#include <Nothonics/RHI/ShaderFile.h>
#include <Nothonics/Render/EffectFile.h>
#include <Nothonics/Runtime/Model.h>
#include <Nothonics/Terrain/TerrainFile.h>
#include <Nothonics/UI/DrawList.h>
#include <Nothonics/UI/Font.h>

namespace nt::runtime {

struct RenderMaterial;


// Shows a model: .glb, .gltf, .obj or .3mf. Its entities appear below this one when it is ready, and are made anew when it
// is loaded again.
struct ModelAsset {
    asset::AssetHandle<Model> model;
    Name animation; // empty: the rest pose
    bool loops = true;
    f32 speed = 1.0f;
    // Instead of the materials in the file, by their numbers there. Empty handles leave them.
    Array<asset::AssetHandle<RenderMaterial>> materials;
    // Instead of both: materials that the program made (Scene::addMaterial) and keeps. kInvalidId leaves what there is.
    Array<render::MaterialId> looks;
    bool castShadows = true;
    bool yields = false; // MeshRenderer::yields, of all of it

    ModelAsset() = default;
    explicit ModelAsset(asset::AssetHandle<Model> handle, Name plays = {}) : model(move(handle)), animation(plays) {}
};

// Textures for materials, by what their numbers mean: from images, or from .dds and .ktx2 files, which are smaller and
// load faster. Loading one again gives it a new id.
struct TextureAsset {
    render::TextureId id = render::kNoTexture; // none when headless
    u32 width = 0;
    u32 height = 0;
    asset::Image image; // while loading, one of these
    asset::Texture texture;
};
struct ColorTexture : TextureAsset {}; // sRGB: base color, emissive
struct DataTexture : TextureAsset {};  // linear: normals, roughness and metal

// --- Materials --------------------------------------------------------------------------------------------------------

// Compiled shaders. With "material": true they are a material shader.
struct ShaderAsset {
    rhi::ShaderLibrary shaders;
    render::MaterialShaderId material = render::kStandardShader;
    bool isMaterial = false;
};

// A text with the members of render::MaterialDesc that differ from its defaults:
//   {"baseColor": [1, 0.5, 0.2, 1], "roughness": 0.8, "baseColorTexture": "@Textures/Wall.png",
//    "shader": "@Shaders/Lava.shader", "custom": [[1, 0, 0, 0]], "customTextures": ["@Textures/Noise.png"]}
// Custom textures hold colors; for others: {"texture": "@Textures/Noise.png", "data": true}.
struct RenderMaterial {
    render::MaterialDesc desc;
    render::MaterialId id = render::kInvalidId; // none when headless
    asset::AssetHandle<ColorTexture> baseColor, emissive;
    asset::AssetHandle<DataTexture> normal, metalRough, tufts;
    asset::AssetHandle<ColorTexture> customColors[4];
    asset::AssetHandle<DataTexture> customData[4];
    asset::AssetHandle<ShaderAsset> shader;
};

// A simple body to see: for prototypes, floors, walls. Makes a MeshRenderer. Without a material it is gray.
enum class PrimitiveShape : u8 { Box, Sphere, Cylinder, Cone, Capsule, Torus, Plane };
struct Primitive {
    PrimitiveShape shape = PrimitiveShape::Box;
    Vec3 size{1, 1, 1}; // of the box around it. Torus: y is the thickness of its tube
    asset::AssetHandle<RenderMaterial> material;
    u32 layers = 1;
    bool castShadows = true;
    bool visible = true;
};
geometry::Mesh primitiveMesh(PrimitiveShape shape, Vec3 size);

// --- Particle effects ---------------------------------------------------------------------------------------------------

struct EffectImage {
    render::EffectTexture id = render::kSoftDot; // that too when headless
    asset::Image image; // while loading
};

// An effect with what it needs from other files
struct EffectData {
    render::EffectFile file;
    render::EffectDesc desc; // ready to play; without a GPU, only to be simulated
    struct Emitter {
        asset::AssetHandle<EffectImage> texture;
        asset::AssetHandle<Model> mesh; // its first part
        asset::AssetHandle<RenderMaterial> material;
    };
    Array<Emitter> emitters;
};
// The description from the file and what has arrived
void completeEffect(EffectData& effect);

// Makes an EffectPlayer. Effects that do not loop play once: when they appear, and when `playing` becomes true again.
struct EffectAsset {
    asset::AssetHandle<EffectData> effect;
    bool playing = true;
};

// --- 2D ---------------------------------------------------------------------------------------------------------------

struct SpriteImage {
    render::SpriteTexture id = render::kInvalidSpriteTexture; // none when headless
    u32 width = 0, height = 0;
    asset::Image image; // while loading
};
struct PixelImage : SpriteImage {}; // keeps its hard pixels when it is enlarged

// Makes a SpriteRenderer, which is what to change while the game runs.
struct SpriteAsset {
    asset::AssetHandle<SpriteImage> image; // or:
    asset::AssetHandle<PixelImage> pixels;
    render::Sprite sprite;
    bool visible = true;
    bool unlit = false;
};

// --- User interface -----------------------------------------------------------------------------------------------------

struct UiImage {
    ui::ImageId id = 0; // none when headless
    u32 width = 0, height = 0;
    asset::Image image; // while loading
    rhi::Texture* texture = nullptr;
};
struct UiPixelImage : UiImage {}; // keeps its hard pixels

// The text of a ui::View, whose pictures are files:
//   {"images": {"logo": "@Interface/Logo.png", "heart": {"image": "@Interface/Heart.png", "pixelArt": true}},
//    "root": {"children": [{"image": "logo"}, {"id": "health", "text": "100"}]}}
struct UiLayout {
    struct Picture {
        String name;
        asset::AssetHandle<UiImage> image; // or:
        asset::AssetHandle<UiPixelImage> pixels;
    };
    String text;
    Array<Picture> pictures;
};

// Makes a UiScreen, or fills the UiPanel of the entity. Engine::layoutOf is what to change while the game runs.
struct UiLayoutAsset {
    asset::AssetHandle<UiLayout> layout;
    i32 order = 0; // these are as in UiScreen
    f32 scale = 0.0f;
    bool visible = true;
    bool takesInput = true;
};

// --- Others -----------------------------------------------------------------------------------------------------------

// Makes a Collider.
struct ColliderAsset {
    asset::AssetHandle<physics::ShapeData> collider;
    physics::Material material;
    physics::CollisionFilter filter;
    bool trigger = false;
};

// Makes a NavSurface.
struct NavMeshAsset {
    asset::AssetHandle<navigation::NavMesh> mesh;
};

// Makes an AnimationPlayer. Models bring their own animations: this is for clips in files of their own.
struct AnimationAsset {
    asset::AssetHandle<animation::Skeleton> skeleton;
    asset::AssetHandle<animation::CompressedClip> clip;
    f32 speed = 1.0f;
    bool playing = true;
};

// Terrain with what it needs from other files
struct GroundAsset {
    struct Layer {
        asset::AssetHandle<ColorTexture> color;
        asset::AssetHandle<DataTexture> normal;
    };
    struct Plant {
        asset::AssetHandle<Model> model;
        asset::AssetHandle<physics::ShapeData> collider;
    };
    terrain::TerrainData land;
    Array<Layer> layers;                               // as in land.layers
    Array<Plant> plants;                               // as in land.plants
    Array<asset::AssetHandle<RenderMaterial>> paths;   // as in land.paths
};
// How the layers look: for TerrainSurface::look.
void groundLayers(const GroundAsset& ground, render::TerrainMaterial (&layers)[render::kTerrainLayers]);

// Makes a TerrainSurface and TerrainDetails, with a copy of the terrain that can be changed.
struct TerrainAsset {
    asset::AssetHandle<GroundAsset> terrain;
    f32 lodDistance = 24.0f; // see render::TerrainDesc
    bool castShadows = true;
    bool collides = true;
    physics::Material material;
    physics::CollisionFilter filter;
};

} // namespace nt::runtime
