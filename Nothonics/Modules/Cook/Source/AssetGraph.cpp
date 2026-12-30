#include "AssetGraph.h"

#include <Nothonics/Asset/AssetId.h>
#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Hash.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Script/Compiled.h>

namespace nt::cook {

using namespace asset;
using platform::FileError;

namespace {

bool endsWithAny(StringView text, Span<const StringView> endings) {
    for (const StringView ending : endings) {
        if (text.endsWith(ending)) return true;
    }
    return false;
}

TextureUse useByName(StringView path) {
    const String name = lowercase(platform::pathStem(path));
    const StringView normals[] = {"_n", "_nrm", "_normal"};
    const StringView numbers[] = {"_orm", "_mr", "_ao", "_rough", "_roughness", "_metal", "_metallic", "_mask", "_height", "_data"};
    if (lowercase(platform::pathExtension(path)) == ".hdr") return TextureUse::Light;
    if (endsWithAny(name.view(), normals)) return TextureUse::Normal;
    return endsWithAny(name.view(), numbers) ? TextureUse::Data : TextureUse::Color;
}

// By name, not by content: other files can look like an image.
CookedKind kindByName(StringView path) {
    struct Kind {
        const char* extension;
        CookedKind kind;
    };
    constexpr Kind kKinds[] = {
        {".png", CookedKind::Texture},   {".jpg", CookedKind::Texture},   {".jpeg", CookedKind::Texture},     {".tga", CookedKind::Texture},       {".bmp", CookedKind::Texture},
        {".hdr", CookedKind::Texture},   {".wav", CookedKind::Sound},     {".ogg", CookedKind::Sound},        {".mp3", CookedKind::Sound},         {".glb", CookedKind::Model},
        {".gltf", CookedKind::Model},    {".model", CookedKind::Model},   {".obj", CookedKind::Model}, {".3mf", CookedKind::Model},     {".font", CookedKind::Font},        {".material", CookedKind::Material}, {".shader", CookedKind::Shader},
        {".scene", CookedKind::Scene},   {".prefab", CookedKind::Scene}, {".cutscene", CookedKind::Scene},  {".collider", CookedKind::Collider}, {".skeleton", CookedKind::Skeleton}, {".clip", CookedKind::Clip},
        {".terrain", CookedKind::Terrain}, {".navmesh", CookedKind::NavMesh},     {".ui", CookedKind::Layout},  {".strings", CookedKind::Strings},
        {".effect", CookedKind::Effect}, {".script", CookedKind::Script}, {".settings", CookedKind::Scene}, // (of the project: names its first scene)
    };
    const String extension = lowercase(platform::pathExtension(path));
    for (const Kind& k : kKinds) {
        if (extension == k.extension) return k.kind;
    }
    return CookedKind::Other;
}

// Texts can name files beside them without the "@".
void findNames(const JsonValue& value, Array<StringView>& out) {
    if (const StringView text = value.asString(); !text.empty() && text[0] != '@' && text.find(".") != StringView::kNotFound) out.push(text);
    for (const JsonValue& item : value.items()) findNames(item, out);
    for (const JsonMember& member : value.members()) findNames(member.value, out);
}

} // namespace

String lowercase(StringView text) {
    String result(text);
    for (u32 i = 0; i < result.size(); ++i) {
        char& c = result.data()[i];
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return result;
}

CookTextures texturesOf(const CookSettings& settings) {
    if (settings.textures != CookTextures::ByTarget) return settings.textures;
    return settings.target == CookTarget::Web ? CookTextures::Images : CookTextures::BC;
}

void AssetGraph::find() {
    platform::walkDirectory(
        m_settings.source.cStr(), true,
        [](const char* path, const platform::DirectoryEntry& entry, void* user) {
            const String normal = assetPath(path);
            const bool hidden = normal.view().startsWith(".") || normal.view().find("/.") != StringView::kNotFound; // .git, .DS_Store
            if (entry.isDirectory || hidden || normal.empty()) return true;
            SourceFile file;
            file.path = normal;
            static_cast<Array<SourceFile>*>(user)->push(move(file));
            return true;
        },
        &m_files);
    // In a fixed order, so that the same files give the same package.
    sort(m_files.span(), [](const SourceFile& a, const SourceFile& b) { return a.path.view() < b.path.view(); });
    // The package and the cache can be inside the asset folder.
    const auto inside = [&](const String& path, const String& folder) {
        const String relative = platform::pathRelative(platform::pathJoin(m_settings.source, path), folder);
        return !folder.empty() && !assetPath(relative.view()).empty() && !platform::pathIsAbsolute(relative);
    };
    const String partFolder = platform::pathJoin(platform::pathParent(m_settings.package), String(platform::pathStem(m_settings.package)) + ".parts");
    for (u32 i = 0; i < m_files.size();) {
        const bool own = platform::pathEqual(platform::pathJoin(m_settings.source, m_files[i].path), m_settings.package) || inside(m_files[i].path, m_settings.cache) || inside(m_files[i].path, partFolder);
        if (own) m_files.removeAt(i);
        else ++i;
    }
    for (u32 i = 0; i < m_files.size(); ++i) {
        SourceFile& file = m_files[i];
        m_byPath.insert(assetId(file.path.view()).value, i);
        file.kind = kindByName(file.path.view());
        file.use = useByName(file.path.view());
        file.packed = !file.path.view().startsWith("_") && file.path.view().find("/_") == StringView::kNotFound;
    }
}

SourceFile* AssetGraph::at(StringView path) {
    const String normal = assetPath(path);
    const u32* index = normal.empty() ? nullptr : m_byPath.find(assetId(normal.view()).value);
    return index ? &m_files[*index] : nullptr;
}

bool AssetGraph::read(StringView path, Array<u8>& data) const {
    const String normal = assetPath(path);
    return !normal.empty() && m_byPath.find(assetId(normal.view()).value) && platform::readFile(platform::pathJoin(m_settings.source, normal).cStr(), data) == FileError::None;
}

AssetGraph::Files AssetGraph::filesFor(const SourceFile& file) const { return {*this, String(platform::pathParent(file.path))}; }

bool AssetGraph::Files::operator()(StringView path, Array<u8>& data) const {
    return path.startsWith("@") ? graph.read(path.substr(1), data) : graph.read(platform::pathJoin(folder, path).view(), data);
}

i32 AssetGraph::use(u32 user, StringView path, bool builtIn, Array<String>& problems) {
    const String full = path.startsWith("@") ? String(path.substr(1)) : platform::pathJoin(platform::pathParent(m_files[user].path), path);
    SourceFile* const found = at(full.view());
    if (!found) {
        problems.push(String::format("%s: '%.*s' is missing", m_files[user].path.cStr(), static_cast<int>(path.size()), path.data()));
        return -1;
    }
    const u32 index = static_cast<u32>(found - m_files.data());
    for (SourceFile::Use& known : m_files[user].uses) {
        if (known.file != index) continue;
        known.builtIn = known.builtIn && builtIn;
        return static_cast<i32>(index);
    }
    if (!builtIn && !found->packed && m_files[user].packed) {
        problems.push(String::format("%s: '%.*s' is not for the game, because of the \"_\" in front of its name or folder", m_files[user].path.cStr(), static_cast<int>(path.size()), path.data()));
    }
    m_files[user].uses.push({index, builtIn});
    ++found->usedBy;
    return static_cast<i32>(index);
}

void AssetGraph::note(StringView path, TextureUse use) {
    SourceFile* const found = at(path);
    if (!found) return;
    // Colors survive as data, but not the other way around; a texture used for both counts as a color.
    if (!found->used || use == TextureUse::Color) found->use = use;
    found->used = true;
}

// Learns from a model what its textures are for, and checks that the files it refers to are there.
void AssetGraph::connectModel(u32 index, Array<String>& problems) {
    Array<u8> bytes;
    if (!read(m_files[index].path.view(), bytes)) return; // reported later
    const usize before = problems.size();
    const auto load = [&](StringView uri, Array<u8>& data) {
        const i32 found = use(index, uri, true, problems);
        if (found < 0) return false;
        SourceFile& part = m_files[static_cast<u32>(found)];
        if (part.kind == CookedKind::Other) part.packed = false; // .bin and .mtl files are for this only
        return read(part.path.view(), data);
    };
    geometry::ModelData model;
    String error;
    if (!geometry::readModel(m_files[index].path.view(), bytes.span(), load, model, &error)) {
        if (problems.size() == before) problems.push(String::format("%s: %s", m_files[index].path.cStr(), error.cStr()));
        return;
    }
    const auto pathOf = [&](i32 texture) {
        if (texture < 0 || static_cast<u32>(texture) >= model.textures.size()) return String();
        const geometry::TextureInfo& info = model.textures[static_cast<u32>(texture)];
        if (!info.data.empty() || info.uri.empty()) return String();
        const i32 found = use(index, info.uri.view(), false, problems);
        return found < 0 ? String() : m_files[static_cast<u32>(found)].path;
    };
    const auto noteOne = [&](i32 texture, TextureUse use) {
        if (const String path = pathOf(texture); !path.empty()) note(path.view(), use);
    };
    for (const geometry::MaterialInfo& material : model.materials) {
        if (!material.file.empty()) (void)use(index, (String("@") + material.file.view()).view(), false, problems);
        noteOne(material.normalTexture, TextureUse::Normal);
        noteOne(material.metallicRoughnessTexture, TextureUse::Data);
        noteOne(material.occlusionTexture, TextureUse::Data);
        if (material.occlusionTexture >= 0 && material.occlusionTexture != material.metallicRoughnessTexture) {
            // The game makes one texture of the two, and needs all of them for that.
            const i32 both[] = {material.occlusionTexture, material.metallicRoughnessTexture};
            for (const i32 texture : both) {
                if (const String path = pathOf(texture); !path.empty()) at(path.view())->whole = true;
            }
        }
        noteOne(material.baseColorTexture, TextureUse::Color);
        noteOne(material.emissiveTexture, TextureUse::Color);
    }
}

// Pictures of sprites stay as they are: compression for the GPU shows at their edges.
void AssetGraph::noteTextures(const JsonValue& value, bool sprites) {
    for (const JsonValue& item : value.items()) noteTextures(item, sprites);
    for (const JsonMember& member : value.members()) {
        const StringView path = assetReference(member.value);
        if (!path.empty() && sprites && (member.key == "image" || member.key == "pixelArt")) {
            if (SourceFile* found = at(path)) found->keepImage = true;
        }
        noteTextures(member.value, sprites);
    }
}

// Its mistakes, and the files that it names.
void AssetGraph::connectScript(u32 index, Array<String>& problems) {
    const String path = m_files[index].path;
    Array<u8> data;
    if (!read(path.view(), data)) return; // reported later
    script::Compiled compiled;
    script::CompileError error;
    if (!script::compile({reinterpret_cast<const char*>(data.data()), data.size()}, path.view(), compiled, &error)) {
        problems.push(String::format("%s: line %u: %s", path.cStr(), error.line, error.message.cStr()));
        return;
    }
    for (const script::Compiled::Global& g : compiled.globals) {
        if (g.kind == script::Compiled::GlobalKind::Import) use(index, (String(g.path.view().startsWith("@") ? "" : "@") + g.path.view()).view(), false, problems);
    }
    for (const script::Compiled::Function& f : compiled.functions) {
        for (const script::Compiled::Constant& c : f.constants) {
            const bool file = c.isText && c.text.size() > 1 && c.text[0] == '@' && c.text.view().contains(".") && !c.text.view().endsWith("/");
            if (file) use(index, c.text.view(), false, problems);
        }
    }
}

void AssetGraph::connectText(u32 index, Array<String>& problems) {
    Array<u8> bytes;
    if (!read(m_files[index].path.view(), bytes) || !isAssetText(bytes.span())) return; // cooked already, or reported later
    JsonDocument document;
    String error;
    if (!parseAssetText(bytes.span(), document, &error)) {
        problems.push(String::format("%s: %s", m_files[index].path.cStr(), error.cStr()));
        return;
    }
    const JsonValue& root = document.root();
    const CookedKind kind = m_files[index].kind;
    if (kind == CookedKind::Strings) return; // sentences, not files
    const bool builtIn = kind != CookedKind::Scene && kind != CookedKind::Material && kind != CookedKind::Layout && kind != CookedKind::Effect;
    Array<String> references;
    findAssetReferences(root, references);
    const String folder(platform::pathParent(m_files[index].path));
    if (kind != CookedKind::Scene) {
        Array<StringView> names;
        findNames(root, names);
        for (const StringView name : names) {
            if (const SourceFile* file = at(platform::pathJoin(folder, name).view())) references.push(file->path);
            else if ((kind == CookedKind::Material || kind == CookedKind::Effect) && kindByName(name) != CookedKind::Other) problems.push(String::format("%s: '%.*s' is missing", m_files[index].path.cStr(), static_cast<int>(name.size()), name.data()));
        }
    }
    // Of terrain, the pictures of the ground become part of it; its textures, models, colliders and materials stay files.
    Array<StringView> ground;
    if (kind == CookedKind::Terrain) {
        const auto add = [&](const JsonValue& value) {
            if (const StringView path = assetReference(value); !path.empty()) ground.push(path);
        };
        add(root["heights"]);
        add(root["weights"]);
        add(root["holes"]);
        for (const JsonValue& plant : root["plants"].items()) add(plant["growth"]);
        for (const JsonValue& layer : root["layers"].items()) {
            if (const StringView path = assetReference(layer["colorTexture"]); !path.empty()) note(path, TextureUse::Color);
            if (const StringView path = assetReference(layer["normalTexture"]); !path.empty()) note(path, TextureUse::Normal);
        }
    }
    for (const String& reference : references) {
        bool partOf = builtIn;
        if (kind == CookedKind::Terrain) {
            partOf = false;
            for (const StringView path : ground) partOf = partOf || assetPath(path) == assetPath(reference.view());
        }
        const i32 found = use(index, (String("@") + reference.view()).view(), partOf, problems);
        if (found < 0) continue;
        SourceFile& file = m_files[static_cast<u32>(found)];
        if (kind == CookedKind::Shader) file.packed = false;                                              // the source
        if (((kind == CookedKind::Terrain && partOf) || kind == CookedKind::Layout || kind == CookedKind::Effect) && file.kind == CookedKind::Texture) file.keepImage = true; // heights and weights; pictures with sharp edges, and for particles
    }
    if (kind == CookedKind::Scene) noteTextures(root, true);
    if (kind != CookedKind::Material) return;
    const auto noteMember = [&](const JsonValue& value, TextureUse use) {
        if (const StringView path = assetReference(value); !path.empty()) note(path, use);
        else if (value.isString()) note(platform::pathJoin(folder, value.asString()).view(), use);
    };
    noteMember(root["normalTexture"], TextureUse::Normal);
    noteMember(root["metalRoughTexture"], TextureUse::Data);
    noteMember(root["tuftTexture"], TextureUse::Data);
    noteMember(root["baseColorTexture"], TextureUse::Color);
    noteMember(root["emissiveTexture"], TextureUse::Color);
    constexpr const char* kPictures[] = {"normalTexture", "metalRoughTexture", "baseColorTexture", "emissiveTexture", "tuftTexture"};
    for (const char* const picture : kPictures) {
        if (!root["_atlas"].asBool() || !root[picture].isString()) continue;
        const StringView path = assetReference(root[picture]);
        if (SourceFile* const found = at(path.empty() ? platform::pathJoin(folder, root[picture].asString()).view() : path)) found->atlas = true;
    }
    for (const JsonValue& item : root["customTextures"].items()) {
        if (item.isObject()) noteMember(item["texture"], item["data"].asBool() ? TextureUse::Data : TextureUse::Color);
        else noteMember(item, TextureUse::Color);
    }
}

void AssetGraph::connect(Array<String>& problems) {
    for (u32 i = 0; i < m_files.size(); ++i) {
        if (m_files[i].kind == CookedKind::Model) connectModel(i, problems);
        else if (m_files[i].kind == CookedKind::Script) connectScript(i, problems);
        else if (m_files[i].kind != CookedKind::Other && m_files[i].kind != CookedKind::Texture && m_files[i].kind != CookedKind::Sound) connectText(i, problems);
    }
    for (SourceFile& file : m_files) { // the parts of shaders that they include
        if (lowercase(platform::pathExtension(file.path)) == ".slang") file.packed = false;
    }
    findCycles(problems);
}

void AssetGraph::findCycles(Array<String>& problems) const {
    Array<u8> state; // 0: not seen, 1: on the way, 2: done
    state.resize(m_files.size());
    for (u8& s : state) s = 0;
    struct Step {
        u32 file, next;
    };
    Array<Step> way;
    for (u32 start = 0; start < m_files.size(); ++start) {
        if (state[start]) continue;
        way.push({start, 0});
        state[start] = 1;
        while (!way.empty()) {
            Step& step = way.back();
            // (A script does not contain what it names: it can make more of what has this script.)
            if (m_files[step.file].kind == CookedKind::Script || step.next >= m_files[step.file].uses.size()) {
                state[step.file] = 2;
                way.pop();
                continue;
            }
            const u32 next = m_files[step.file].uses[step.next++].file;
            if (state[next] == 0) {
                state[next] = 1;
                way.push({next, 0});
            } else if (state[next] == 1) {
                String circle;
                bool in = false;
                for (const Step& s : way) {
                    in = in || s.file == next;
                    if (in) circle += m_files[s.file].path, circle += " > ";
                }
                problems.push(String::format("%s%s: they contain each other", circle.cStr(), m_files[next].path.cStr()));
            }
        }
    }
}

u64 AssetGraph::keyOf(u32 index, Array<u8>& state) {
    SourceFile& file = m_files[index];
    if (state[index]) return file.key;
    state[index] = 1; // (no cycles: findCycles comes first)
    for (const SourceFile::Use& use : file.uses) {
        if (use.builtIn) file.key = hashCombine(file.key, keyOf(use.file, state));
    }
    return file.key;
}

void AssetGraph::computeKeys() {
    jobs::parallelFor(m_files.size(), 4, [&](u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) {
            Array<u8> data;
            SourceFile& file = m_files[i];
            if (!read(file.path.view(), data)) continue; // reported when it is converted
            file.sourceBytes = data.size();
            file.key = hashCombine(hash64(data.data(), data.size(), assetId(file.path.view()).value), data.size());
        }
    }, jobs::Priority::Low, "hash assets");
    Array<u8> state;
    state.resize(m_files.size());
    for (u8& s : state) s = 0;
    for (u32 i = 0; i < m_files.size(); ++i) keyOf(i, state);
}

} // namespace nt::cook
