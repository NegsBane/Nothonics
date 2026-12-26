#pragma once

#include <Nothonics/Asset/BlockCompression.h>
#include <Nothonics/Core/Compression.h>
#include <Nothonics/Core/String.h>

// Prepares a folder of assets for shipping: converts each file into what the target loads fastest, and
// packs them all. Files keep their names, so a game loads "Textures/Rock.png" from the folder and from the
// package alike, although the package holds a compressed texture there.
//
//   CookSettings settings;
//   settings.source = "Assets";
//   settings.package = "Game.ntpak";
//   settings.cache = "Build/Cooked";
//   CookReport report;
//   if (!cookAssets(settings, report)) for (const String& m : report.problems) print(m);
//
// - Sounds (.wav, .ogg, .mp3) become QOA files, a fifth of the size of the first.
// - Models (.gltf, .glb, .obj, .3mf) become the engine's own files: ordered for the GPU, with levels of detail, half the size.
// - Texts that describe how to make something from other files become the result: .collider, .skeleton, .clip, .terrain,
//   .navmesh, .font, and .shader, for which the compiler of the Vulkan SDK is needed.
// - Scenes, prefabs, materials, layouts (.ui) and particle effects are checked and lose their blanks.
// - Files whose name, or folder, begins with "_" are only there to make others from them: they are not packed. Neither are
//   shader sources (.slang), and the .bin and .mtl files of models.
//
// What refers to what is checked first: files that are missing, and those that contain each other. When a file changes,
// everything that was made from it is made again.
//
// What a texture is for decides how it is compressed. The models and materials that use it say so. Pictures of sprites,
// particles, layouts and of terrain stay as they are. For others the name does: "_n", "_nrm" or "_normal" at its end means normals, and "_orm", "_mr", "_ao", "_rough", "_roughness",
// "_metal", "_metallic", "_mask", "_height" or "_data" numbers. All others are colors, and .hdr files light.

namespace nt::cook {

enum class CookTarget : u8 {
    Windows, // textures in BC formats, with their mips
    Web,     // images: smaller to download, and good for every browser. Those that are too large become JPEG, or PNG with alpha
};

// In which form textures are packed
enum class CookTextures : u8 {
    ByTarget, // as said above
    Images,
    BC,   // for computers
    ASTC, // for phones and tablets (see asset::TextureFamily)
    ETC2,
};

struct CookSettings {
    String source;
    String package;
    String cache; // keeps results, so that only changed files are converted again; empty: no cache
    CookTarget target = CookTarget::Windows;
    CookTextures textures = CookTextures::ByTarget;
    asset::BlockQuality quality = asset::BlockQuality::Normal;
    CompressionLevel compression = CompressionLevel::Best;
    u32 maxTextureSize = 4096; // larger ones are halved until they fit
    // The levels of Windows textures that are larger than this get files of their own ("Rock.png.mip0"), so that the game
    // loads them when they are needed (render::TexturePool). 0: textures stay whole.
    u32 streamedTextureSize = 256;
    // Splits the package into parts of about this many bytes, for the Web (see asset/Package.h). 0: one file.
    u32 partSize = 0;
    // For .shader files; empty: where they were when the engine was built (see RHI/ShaderFile.h).
    String shaderCompiler, shaderInclude;
};

enum class CookedKind : u8 { Other, Texture, Sound, Model, Material, Shader, Font, Scene, Collider, Skeleton, Clip, Terrain, NavMesh, Layout, Strings, Script, Effect };
StringView cookedKindName(CookedKind kind);

// What a file is, and needs
struct CookedAsset {
    String path;
    CookedKind kind = CookedKind::Other;
    Array<u32> uses; // other ones, by their number in CookReport::assets
    u32 usedBy = 0;  // how many: 0 for levels, for what the program loads by its name, and for what nobody needs anymore
    bool packed = true;
    u64 sourceBytes = 0;
    u64 packedBytes = 0; // before compression
};

struct CookReport {
    u32 files = 0;
    u32 converted = 0;
    u32 cached = 0; // of those converted, how many came from the cache
    u64 sourceBytes = 0;
    u64 packageBytes = 0;
    Array<String> problems;
    Array<CookedAsset> assets; // also those that are not packed
};

// False if there are problems: files that cannot be read, or that models refer to but are not there. Then no
// package is written, and an older one stays.
bool cookAssets(const CookSettings& settings, CookReport& report);

// A Windows icon (.ico) in all usual sizes from a picture, best a square of 256 pixels or more.
bool cookIcon(Span<const u8> picture, Array<u8>& file, String& problem);

// Head data (see audio::HeadData) from a folder of .wav files, two channels each, for the left and the right ear. Their
// names say the direction in degrees: "H-10e045a.wav" is 10 below the horizon and 45 to the right, as in the measurements
// of the MIT Media Lab with a KEMAR head. If all are on the right, the left becomes their mirror image.
bool cookHeadData(const char* folder, Array<u8>& file, String& problem);

} // namespace nt::cook
