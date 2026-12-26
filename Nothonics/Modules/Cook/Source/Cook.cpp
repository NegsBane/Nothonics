#include "AssetGraph.h"

#include <Nothonics/Animation/AnimationFile.h>
#include <Nothonics/Asset/Package.h>
#include <Nothonics/Asset/Texture.h>
#include <Nothonics/Audio/Sound.h>
#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Navigation/NavMeshFile.h>
#include <Nothonics/Physics/ShapeFile.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/RHI/ShaderFile.h>
#include <Nothonics/Terrain/TerrainFile.h>
#include <Nothonics/UI/FontFile.h>

namespace nt::cook {

using namespace asset;
using platform::FileError;

namespace {

// Part of every cache key: raise it when the same input gives another result.
constexpr u64 kCookVersion = 4;

struct CacheHeader {
    u64 key;
    u64 hash;
};

bool readCache(const String& path, u64 key, Array<u8>& out) {
    Array<u8> file;
    CacheHeader header;
    if (platform::readFile(path.cStr(), file) != FileError::None || file.size() < sizeof(header)) return false;
    copyMemory(&header, file.data(), sizeof(header));
    const u32 size = file.size() - static_cast<u32>(sizeof(header));
    if (header.key != key || header.hash != hash64(file.data() + sizeof(header), size)) return false;
    out.resize(size);
    if (size) copyMemory(out.data(), file.data() + sizeof(header), size);
    return true;
}

void writeCache(const String& path, u64 key, const Array<u8>& data) {
    const CacheHeader header{key, hash64(data.data(), data.size())};
    Array<u8> file;
    file.resize(data.size() + static_cast<u32>(sizeof(header)));
    copyMemory(file.data(), &header, sizeof(header));
    if (!data.empty()) copyMemory(file.data() + sizeof(header), data.data(), data.size());
    platform::writeFileAtomic(path.cStr(), file.data(), file.size()); // if it fails, the file is converted again next time
}

// Halves it until it fits. False: it fits already
bool shrink(Image& image, TextureUse use, u32 most) {
    if (max(image.width, image.height) <= most) return false;
    while (max(image.width, image.height) > most) {
        Array<Image> mips;
        buildMips(image, use, mips);
        image = move(mips[1]);
    }
    return true;
}

// For the Web: smaller, but still a picture
bool convertImageFile(TextureUse use, u32 most, Span<const u8> data, Array<u8>& out, String& problem) {
    Image image;
    if (!decodeImage(data, image, &problem)) return false;
    const bool isFloat = image.type == SampleType::F32;
    if (!isFloat) convertImage(image, 4);
    if (isFloat || !shrink(image, use, most)) {
        out.resize(static_cast<u32>(data.size()));
        copyMemory(out.data(), data.data(), data.size());
        return true;
    }
    bool clear = false;
    for (u32 i = 3; i < image.pixels.size() && !clear; i += 4) clear = image.pixels[i] < 255;
    if (clear) encodePng(image, out, CompressionLevel::Best);
    else encodeJpeg(image, use == TextureUse::Color ? 88 : 90, use == TextureUse::Color, out);
    return true;
}

bool convertTexture(const CookSettings& settings, TextureUse use, bool split, u32 most, Span<const u8> data, Array<u8>& out, Array<Array<u8>>& levels, String& problem) {
    Image image;
    if (!decodeImage(data, image, &problem)) return false;
    const bool isFloat = image.type == SampleType::F32;
    if (use == TextureUse::Light && !isFloat) use = TextureUse::Color;
    if (isFloat) use = TextureUse::Light;
    else convertImage(image, 4);
    shrink(image, use, most);
    const CookTextures kind = texturesOf(settings);
    const TextureFamily family = kind == CookTextures::ASTC ? TextureFamily::ASTC : kind == CookTextures::ETC2 ? TextureFamily::ETC2 : TextureFamily::BC;
    Texture texture;
    buildTexture(image, {.use = use, .mips = true, .compress = true, .family = family, .quality = settings.quality}, texture);
    if (split) splitLevels(texture, settings.streamedTextureSize, levels);
    encodeDds(texture, out);
    return true;
}

// A converted file and its levels as one, for the cache: how many, their sizes, and all of them.
void packLevels(const Array<u8>& file, const Array<Array<u8>>& levels, Array<u8>& out) {
    Array<u32> sizes;
    sizes.push(levels.size() + 1);
    sizes.push(file.size());
    u32 total = file.size();
    for (const Array<u8>& level : levels) sizes.push(level.size()), total += level.size();
    out.resize(sizes.size() * 4 + total);
    copyMemory(out.data(), sizes.data(), sizes.size() * 4);
    u8* at = out.data() + sizes.size() * 4;
    if (!file.empty()) copyMemory(at, file.data(), file.size());
    at += file.size();
    for (const Array<u8>& level : levels) {
        copyMemory(at, level.data(), level.size());
        at += level.size();
    }
}

bool unpackLevels(Array<u8>& file, Array<Array<u8>>& levels) {
    const Array<u8> packed = move(file);
    file = Array<u8>();
    levels.clear();
    u32 count = 0;
    if (packed.size() < 8) return false;
    copyMemory(&count, packed.data(), 4);
    if (count == 0 || count > 32 || packed.size() < (count + 1) * 4) return false;
    usize at = (static_cast<usize>(count) + 1) * 4;
    for (u32 i = 0; i < count; ++i) {
        u32 size = 0;
        copyMemory(&size, packed.data() + (i + 1) * 4, 4);
        if (size > packed.size() - at) return false;
        Array<u8>& out = i == 0 ? file : levels.emplace();
        out.resize(size);
        if (size) copyMemory(out.data(), packed.data() + at, size);
        at += size;
    }
    return at == packed.size();
}

bool convertSound(Span<const u8> data, Array<u8>& out, String& problem) {
    audio::Sound sound;
    return audio::Sound::load(data, sound, &problem) && audio::compressSound(sound, out);
}

// Pictures inside a model become textures too, by what its materials use them for.
void convertPictures(const CookSettings& settings, geometry::ModelData& model) {
    if (texturesOf(settings) == CookTextures::Images) return;
    Array<TextureUse> uses;
    for (u32 i = 0; i < model.textures.size(); ++i) uses.push(TextureUse::Data);
    const auto note = [&](i32 texture, TextureUse use) {
        if (texture >= 0 && static_cast<u32>(texture) < uses.size()) uses[static_cast<u32>(texture)] = use;
    };
    for (const geometry::MaterialInfo& m : model.materials) note(m.normalTexture, TextureUse::Normal);
    for (const geometry::MaterialInfo& m : model.materials) note(m.metallicRoughnessTexture, TextureUse::Data), note(m.occlusionTexture, TextureUse::Data);
    for (const geometry::MaterialInfo& m : model.materials) note(m.baseColorTexture, TextureUse::Color), note(m.emissiveTexture, TextureUse::Color);
    for (u32 i = 0; i < model.textures.size(); ++i) {
        Array<u8>& data = model.textures[i].data;
        Array<u8> converted;
        Array<Array<u8>> levels;
        String problem;
        if (data.empty() || isTextureFile(data.span())) continue;
        if (convertTexture(settings, uses[i], false, settings.maxTextureSize, data.span(), converted, levels, problem)) data = move(converted); // else the game says what is wrong
    }
}

template <typename T, bool (*Load)(Span<const u8>, FileLoader, T&, String*), void (*Encode)(const T&, Array<u8>&)>
bool convertWith(Span<const u8> data, const AssetGraph::Files& load, Array<u8>& out, String& problem) {
    T asset;
    if (!Load(data, load, asset, &problem)) return false;
    Encode(asset, out);
    return true;
}

bool convert(const CookSettings& settings, const AssetGraph& graph, SourceFile& file, bool split, Span<const u8> data) {
    const AssetGraph::Files load = graph.filesFor(file);
    Array<u8>& out = file.result;
    String& problem = file.problem;
    switch (file.kind) {
    case CookedKind::Texture: {
        const u32 most = settings.maxTextureSize * (file.atlas ? 2 : 1);
        return texturesOf(settings) == CookTextures::Images ? convertImageFile(file.use, most, data, out, problem) : convertTexture(settings, file.use, split, most, data, out, file.levels, problem);
    }
    case CookedKind::Sound: return convertSound(data, out, problem);
    case CookedKind::Model: {
        geometry::ModelData model;
        if (!geometry::readModel(file.path.view(), data, load, model, &problem)) return false;
        geometry::optimizeModel(model);
        convertPictures(settings, model);
        geometry::encodeModel(model, out, {.small = settings.target == CookTarget::Web});
        return true;
    }
    case CookedKind::Font: return ui::makeFontFile(data, load, out, &problem);
    case CookedKind::Collider: return convertWith<physics::ShapeData, &physics::loadShape, &physics::encodeShape>(data, load, out, problem);
    case CookedKind::Skeleton: return convertWith<animation::Skeleton, &animation::loadSkeleton, &animation::encodeSkeleton>(data, load, out, problem);
    case CookedKind::Clip: return convertWith<animation::CompressedClip, &animation::loadClip, &animation::encodeClip>(data, load, out, problem);
    case CookedKind::Terrain: return convertWith<terrain::TerrainData, &terrain::loadTerrain, &terrain::encodeTerrain>(data, load, out, problem);
    case CookedKind::NavMesh: return convertWith<navigation::NavMesh, &navigation::loadNavMesh, &navigation::encodeNavMesh>(data, load, out, problem);
    case CookedKind::Shader: {
        rhi::ShaderCompilerSettings compiler;
        compiler.folder = settings.source;
        compiler.compiler = settings.shaderCompiler;
        compiler.include = settings.shaderInclude;
        compiler.targets = settings.target == CookTarget::Web ? rhi::ShaderTargets::Wgsl : rhi::ShaderTargets::SpirV;
        rhi::ShaderLibrary shaders;
        if (!rhi::compileShaders(data, compiler, shaders, &problem)) return false;
        rhi::encodeShaders(shaders, out, compiler.targets);
        return true;
    }
    case CookedKind::Material:
    case CookedKind::Layout:
    case CookedKind::Effect:
    case CookedKind::Strings:
    case CookedKind::Scene: {
        JsonDocument document;
        if (!parseAssetText(data, document, &problem)) return false;
        String text;
        JsonWriter writer(text);
        writeJson(writer, document.root());
        out.resize(text.size());
        copyMemory(out.data(), text.data(), text.size());
        return true;
    }
    case CookedKind::Script: // is translated when it is loaded, which is faster than reading anything else
    case CookedKind::Other: break;
    }
    return false;
}

void cookFile(const CookSettings& settings, const AssetGraph& graph, u64 shaderKey, SourceFile& file) {
    Array<u8> data;
    if (!graph.read(file.path.view(), data)) {
        file.problem = "the file cannot be read";
        return;
    }
    bool plain = file.kind == CookedKind::Other || (file.kind == CookedKind::Texture && file.keepImage);
    // Files that are in the engine's own formats already
    if (file.kind == CookedKind::Model) plain = geometry::isModelFile(data.span());
    else if (file.kind > CookedKind::Model) plain = !isAssetText(data.span());
    if (plain) {
        file.kind = file.kind == CookedKind::Texture ? file.kind : CookedKind::Other;
        file.result = move(data);
        file.plain = true;
        return;
    }
    // The key covers all that the result depends on.
    const bool split = file.kind == CookedKind::Texture && !file.whole && settings.streamedTextureSize > 0 && settings.target != CookTarget::Web; // browsers load whole textures
    u64 key = hashCombine(file.key, kCookVersion);
    const u64 parts[] = {static_cast<u64>(file.kind), static_cast<u64>(file.use), static_cast<u64>(settings.quality), settings.maxTextureSize, static_cast<u64>(texturesOf(settings)), split ? settings.streamedTextureSize : 0, file.atlas ? 1ull : 0ull};
    for (const u64 part : parts) key = hashCombine(key, part);
    if (file.kind == CookedKind::Shader) key = hashCombine(key, shaderKey);
    if (file.kind == CookedKind::Shader || file.kind == CookedKind::Model) key = hashCombine(key, static_cast<u64>(settings.target));
    const String cached = settings.cache.empty() ? String() : platform::pathJoin(settings.cache, String::format("%016llx.cooked", static_cast<unsigned long long>(key)));
    if (!cached.empty() && readCache(cached, key, file.result) && unpackLevels(file.result, file.levels)) {
        file.cached = true;
        if (file.kind == CookedKind::Texture) file.plain = file.result.size() == data.size();
        return;
    }
    if (!convert(settings, graph, file, split, data.span())) {
        if (file.problem.empty()) file.problem = "it cannot be converted";
        return;
    }
    if (file.kind == CookedKind::Texture) file.plain = file.result.size() == data.size(); // small enough: as it was
    if (cached.empty()) return;
    Array<u8> packed;
    packLevels(file.result, file.levels, packed);
    writeCache(cached, key, packed);
}

// Shaders include others: any change of those here makes all of them anew.
u64 hashShaders(const CookSettings& settings, const Array<SourceFile>& files) {
    u64 key = hash64(settings.shaderCompiler.cStr(), settings.shaderCompiler.size());
    for (const SourceFile& file : files) {
        if (lowercase(platform::pathExtension(file.path)) == ".slang") key = hashCombine(key, file.key);
    }
    const String folder = settings.shaderInclude.empty() ? String(rhi::engineShaderFolder()) : settings.shaderInclude;
    struct Walk {
        const String& folder;
        u64 sum = 0;
    } walk{folder};
    if (folder.empty()) return key;
    platform::walkDirectory(
        folder.cStr(), true,
        [](const char* path, const platform::DirectoryEntry& entry, void* user) {
            Walk& w = *static_cast<Walk*>(user);
            Array<u8> data;
            if (!entry.isDirectory && platform::readFile(platform::pathJoin(w.folder, path).cStr(), data) == FileError::None) w.sum += hash64(data.data(), data.size(), hash64(path, StringView(path).size()));
            return true;
        },
        &walk);
    return hashCombine(key, walk.sum);
}

} // namespace

StringView cookedKindName(CookedKind kind) {
    constexpr const char* kNames[] = {"Other", "Texture", "Sound", "Model", "Material", "Shader", "Font", "Scene", "Collider", "Skeleton", "Clip", "Terrain", "NavMesh", "Layout", "Strings", "Script", "Effect"};
    return kNames[static_cast<u32>(kind)];
}

bool cookAssets(const CookSettings& settings, CookReport& report) {
    report = CookReport{};
    const auto problem = [&](const char* message, const String& path) {
        report.problems.push(String::format("%s: %s", path.cStr(), message));
        return false;
    };
    if (!platform::directoryExists(settings.source.cStr())) return problem("there is no such folder", settings.source);
    if (!settings.cache.empty() && platform::createDirectory(settings.cache.cStr()) != FileError::None) return problem("the cache folder cannot be created", settings.cache);

    AssetGraph graph(settings);
    graph.find();
    graph.connect(report.problems);
    if (!report.problems.empty()) return false;
    graph.computeKeys();
    Array<SourceFile>& files = graph.files();
    u64 shaderKey = 0;
    for (const SourceFile& file : files) {
        if (file.kind == CookedKind::Shader && shaderKey == 0) shaderKey = hashShaders(settings, files);
    }
    Array<u32> packed;
    for (u32 i = 0; i < files.size(); ++i) {
        CookedAsset& asset = report.assets.emplace();
        asset.path = files[i].path;
        asset.kind = files[i].kind;
        for (const SourceFile::Use& use : files[i].uses) asset.uses.push(use.file);
        asset.usedBy = files[i].usedBy;
        asset.packed = files[i].packed;
        asset.sourceBytes = files[i].sourceBytes;
        if (files[i].packed) packed.push(i);
    }

    PackageWriter writer;
    if (!writer.open(settings.package.cStr(), settings.partSize)) return problem("the package cannot be written", settings.package);
    // A few files at a time: all of them would not fit into memory. Encoding a texture uses all cores by itself.
    constexpr u32 kTogether = 16;
    for (u32 first = 0; first < packed.size(); first += kTogether) {
        const u32 count = min(kTogether, packed.size() - first);
        jobs::parallelFor(count, 1, [&](u32 begin, u32 end) {
            for (u32 i = begin; i < end; ++i) cookFile(settings, graph, shaderKey, files[packed[first + i]]);
        }, jobs::Priority::Low, "cook");
        for (u32 i = first; i < first + count; ++i) {
            SourceFile& file = files[packed[i]];
            if (!file.problem.empty()) {
                problem(file.problem.cStr(), file.path);
                continue;
            }
            ++report.files;
            report.converted += !file.plain;
            report.cached += file.cached;
            report.sourceBytes += file.sourceBytes;
            u64& bytes = report.assets[packed[i]].packedBytes;
            bytes = file.result.size();
            if (!writer.add(file.path.view(), file.result.span(), settings.compression)) problem("cannot be added to the package", file.path);
            for (u32 mip = 0; mip < file.levels.size(); ++mip) {
                bytes += file.levels[mip].size();
                if (!writer.add(String::format("%s.mip%u", file.path.cStr(), mip).view(), file.levels[mip].span(), settings.compression)) problem("cannot be added to the package", file.path);
            }
            file.levels = Array<Array<u8>>();
            file.result = Array<u8>();
        }
    }
    if (!report.problems.empty()) return false; // the writer leaves the older package alone
    if (!writer.finish()) return problem("the package cannot be written", settings.package);
    platform::FileInfo info;
    if (platform::fileInfo(settings.package.cStr(), info) == FileError::None) report.packageBytes = info.size;
    if (settings.partSize > 0) {
        const String partFolder = platform::pathJoin(platform::pathParent(settings.package), String(platform::pathStem(settings.package)) + ".parts");
        platform::walkDirectory(
            partFolder.cStr(), false,
            [](const char*, const platform::DirectoryEntry& entry, void* user) {
                if (!entry.isDirectory) *static_cast<u64*>(user) += entry.size;
                return true;
            },
            &report.packageBytes);
    }
    return true;
}

} // namespace nt::cook
