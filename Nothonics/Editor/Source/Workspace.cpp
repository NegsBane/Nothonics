#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Editor/Workspace.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>

namespace nt::editor {

static bool lessText(StringView a, StringView b) {
    const usize shared = min(a.size(), b.size());
    for (usize i = 0; i < shared; ++i) {
        const auto small = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c == '/' ? '\1' : c; };
        if (small(a[i]) != small(b[i])) return small(a[i]) < small(b[i]);
    }
    return a.size() < b.size();
}
static char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }
static bool sameLetters(StringView a, StringView b) {
    if (a.size() != b.size()) return false;
    for (usize i = 0; i < a.size(); ++i) {
        if (lower(a[i]) != lower(b[i])) return false;
    }
    return true;
}
static bool containsLetters(StringView text, StringView part) {
    for (usize at = 0; at + part.size() <= text.size(); ++at) {
        if (sameLetters(text.substr(at, part.size()), part)) return true;
    }
    return false;
}
// " .png .jpg": is the file's ending there?
static bool endsWithOne(StringView path, StringView endings) {
    if (endings.empty()) return true;
    const StringView ending = platform::pathExtension(path);
    for (usize at = 0; at < endings.size() && !ending.empty();) {
        const usize end = endings.substr(at).find(" ");
        const usize count = end == StringView::kNotFound ? endings.size() - at : end;
        if (sameLetters(endings.substr(at, count), ending)) return true;
        at += count + 1;
    }
    return false;
}

static constexpr StringView kPictures = ".png .jpg .jpeg .tga .bmp .hdr .dds .ktx2";
static constexpr StringView kModels = ".glb .gltf .obj .3mf .model";
static constexpr StringView kSounds = ".wav .ogg .mp3 .flac .opus";

StringView endingsOf(StringView assetType) {
    struct Known {
        StringView type, endings;
    };
    static constexpr Known known[] = {
        {"nt::runtime::Model", kModels},
        {"nt::runtime::RenderMaterial", ".material"},
        {"nt::runtime::ColorTexture", kPictures},
        {"nt::runtime::DataTexture", kPictures},
        {"nt::runtime::SpriteImage", kPictures},
        {"nt::runtime::PixelImage", kPictures},
        {"nt::runtime::UiLayout", ".ui"},
        {"nt::runtime::ScriptFile", ".script"},
        {"nt::runtime::SceneData", ".scene .prefab"},
        {"nt::physics::ShapeData", ".collider"},
        {"nt::animation::Skeleton", ".skeleton"},
        {"nt::animation::CompressedClip", ".clip"},
        {"nt::runtime::GroundAsset", ".terrain"},
        {"nt::runtime::EffectData", ".effect"},
        {"nt::runtime::CutsceneData", ".cutscene"},
        {"nt::navigation::NavMesh", ".navmesh"},
        {"nt::audio::Sound", kSounds},
    };
    for (const Known& k : known) {
        if (k.type == assetType) return k.endings;
    }
    return {};
}

// --- Files ------------------------------------------------------------------------------------------------------------

void AssetFiles::read(StringView folder) {
    m_files.clear();
    platform::walkDirectory(String(folder).cStr(), true, [](const char* path, const platform::DirectoryEntry& entry, void* user) {
        static_cast<AssetFiles*>(user)->m_files.push({String(path), entry.isDirectory, entry.size});
        return true;
    }, this);
    sort(m_files.span(), [](const File& a, const File& b) { return lessText(a.path, b.path); });
}

bool AssetFiles::has(StringView path) const {
    for (const File& f : m_files) {
        if (!f.folder && f.path == path) return true;
    }
    return false;
}

void AssetFiles::find(StringView endings, StringView part, Array<StringView>& paths) const {
    for (const File& f : m_files) {
        if (!f.folder && endsWithOne(f.path, endings) && containsLetters(f.path, part)) paths.push(f.path);
    }
}

// --- Scenes -----------------------------------------------------------------------------------------------------------

Workspace::Workspace(runtime::Engine& engine, StringView assetFolder) : view(engine, document, assetFolder), m_engine(engine), m_folder(assetFolder) { files.read(m_folder); }

String Workspace::fullPath(StringView path) const { return platform::pathJoin(m_folder, path); }

void Workspace::update() {
    const u32 before = m_selection.size();
    m_selection.removeIf([&](NodeId node) { return document.find(node) == nullptr; });
    if (m_selection.size() != before) selectionChanged();
    view.update();
}

void Workspace::fileChanged(StringView path) { view.prefabChanged(path); }

void Workspace::newScene() {
    static constexpr StringView kNew = R"({"entities": [
        {"name": "Sun", "rotation": [-50, 35, 0], "components": {"Sun": {}}},
        {"name": "Ground", "position": [0, -0.5, 0], "components": {"Primitive": {"size": [40, 1, 40]}, "Collider": {"shape": "Box", "halfExtents": [20, 0.5, 20]}}},
        {"name": "Camera", "position": [0, 3, 9], "rotation": [-12, 0, 0], "components": {"Camera": {}, "Listener": {}}}]})";
    String error;
    if (!document.read(kNew, types(), &error)) NT_ASSERT(false, "the new scene is damaged");
    m_path.clear();
    m_selection.clear();
    selectionChanged();
}

bool Workspace::open(StringView path, String* error) {
    String text;
    if (platform::readTextFile(fullPath(path).cStr(), text) != platform::FileError::None) {
        if (error) *error = "The file cannot be read";
        return false;
    }
    if (!document.read(text, types(), error)) return false;
    m_path = path;
    m_selection.clear();
    selectionChanged();
    return true;
}

bool Workspace::save(StringView path, String* error) {
    const String full = fullPath(path), text = document.write(types());
    platform::createDirectory(String(platform::pathParent(full)).cStr());
    const platform::FileError written = platform::writeFileAtomic(full.cStr(), text.cStr(), text.size());
    if (written != platform::FileError::None) {
        if (error) *error = String::format("The file cannot be written: %s", platform::fileErrorName(written));
        return false;
    }
    const bool fresh = !files.has(path);
    m_path = path;
    document.markSaved();
    if (fresh) files.read(m_folder);
    return true;
}

// --- Selection --------------------------------------------------------------------------------------------------------

bool Workspace::selected(NodeId node) const {
    for (const NodeId s : m_selection) {
        if (s == node) return true;
    }
    return false;
}

void Workspace::select(NodeId node, bool add) {
    if (!add) {
        if (m_selection.size() == 1 && m_selection[0] == node) return;
        m_selection.clear();
    } else if (selected(node)) {
        m_selection.removeIf([&](NodeId s) { return s == node; });
        return selectionChanged();
    }
    if (document.find(node)) m_selection.push(node);
    selectionChanged();
}

void Workspace::select(Span<const NodeId> nodes) {
    m_selection.clear();
    for (const NodeId node : nodes) {
        if (document.find(node) && !selected(node)) m_selection.push(node);
    }
    selectionChanged();
}

void Workspace::selectAll() {
    Array<NodeId> all;
    for (const NodeId node : document.children()) {
        if (!document.find(node)->locked) all.push(node);
    }
    select(all);
}

Transform Workspace::pivot(bool turned) const {
    Transform result;
    if (m_selection.empty()) return result;
    Vec3 sum{};
    for (const NodeId node : m_selection) sum += document.worldPlace(node).translation;
    result.translation = sum / static_cast<f32>(m_selection.size());
    if (turned) result.rotation = document.worldPlace(primary()).rotation;
    return result;
}

void Workspace::movedBySelection(Array<Moved>& nodes) const {
    Array<NodeId> top;
    document.topmost(m_selection, top);
    for (const NodeId node : top) nodes.push({node, document.worldPlace(node)});
}

void Workspace::setWorldPlace(NodeId node, const Transform& place) {
    const Node* n = document.find(node);
    if (!n) return;
    const Transform local = n->parent == kNoNode ? place : inverse(document.worldPlace(n->parent)) * place;
    Node& changed = document.edit(node);
    changed.place = local;
    changed.placed = true;
}

// --- Changes ------------------------------------------------------------------------------------------------------------

NodeId Workspace::create(StringView name, StringView components, const Transform& place, NodeId parent) {
    JsonDocument json;
    const bool read = json.parse(components);
    NT_ASSERT(read, "components that are no JSON");
    if (!read) return kNoNode;
    const NodeId node = document.create(document.uniqueName(name, parent), parent, place);
    for (const JsonMember& member : json.root().members()) {
        String text;
        JsonWriter writer(text);
        writeJson(writer, member.value);
        document.edit(node).setComponent(member.key, move(text));
    }
    document.commit(String::format("Create %s", String(name).cStr()));
    select(node);
    return node;
}

NodeId Workspace::place(StringView file, const Transform& place, NodeId parent) {
    const String name(platform::pathStem(file));
    const String path = String::format("\"@%s\"", String(file).cStr());
    const auto with = [&](const char* format) {
        String components;
        for (const char* c = format; *c; ++c) *c == '$' ? components.append(path) : components.append(*c);
        return create(name, components, place, parent);
    };
    if (endsWithOne(file, ".prefab")) {
        const NodeId node = document.create(document.uniqueName(name, parent), parent, place);
        Node& made = document.edit(node);
        made.prefab = file;
        made.placed = true;
        document.commit(String::format("Place %s", name.cStr()));
        select(node);
        return node;
    }
    if (endsWithOne(file, kModels)) return with(R"({"Model": {"model": $}})");
    if (endsWithOne(file, ".scene")) return with(R"({"Scene": {"scene": $}})");
    if (endsWithOne(file, kSounds)) return with(R"({"Sound": {"sound": $}})");
    if (endsWithOne(file, ".terrain")) return with(R"({"Terrain": {"terrain": $}})");
    if (endsWithOne(file, ".effect")) return with(R"({"Effect": {"effect": $}})");
    if (endsWithOne(file, ".cutscene")) return with(R"({"Cutscene": {"cutscene": $}})");
    if (endsWithOne(file, ".navmesh")) return with(R"({"NavMesh": {"mesh": $}})");
    if (endsWithOne(file, ".ui")) return with(R"({"Layout": {"layout": $}})");
    if (endsWithOne(file, ".script")) return with(R"({"Script": {"script": $}})");
    if (endsWithOne(file, ".collider")) return with(R"({"ColliderAsset": {"collider": $}})");
    if (endsWithOne(file, kPictures)) return with(R"({"Sprite": {"image": $}})");
    return kNoNode;
}

bool Workspace::attach(StringView file, NodeId node) {
    const Node* n = document.find(node);
    if (!n) return false;
    struct Member {
        StringView endings, component, member;
        bool onlyIfThere;
    };
    static constexpr Member members[] = {
        {".material", "Primitive", "material", true}, {".script", "Script", "script", false},        {kSounds, "Sound", "sound", false},
        {".collider", "ColliderAsset", "collider", false}, {kModels, "Model", "model", true},        {kPictures, "Sprite", "image", true},
        {".ui", "Layout", "layout", false},           {".skeleton", "Animation", "skeleton", false}, {".clip", "Animation", "clip", false},
    };
    const auto has = [&](StringView type) { return n->component(type) != nullptr || !view.usualComponent(node, type).empty(); };
    // Sets one member and leaves the others
    const auto set = [&](StringView component, auto&& write) {
        const NodeComponent* before = n->component(component);
        JsonDocument json;
        const bool known = before && json.parse(before->json);
        String text;
        JsonWriter writer(text);
        writer.beginObject();
        write(writer, known ? &json.root() : nullptr);
        writer.endObject();
        const NodeId nodes[] = {node};
        setComponent(nodes, component, text, String::format("Set %s", String(component).cStr()));
        return true;
    };
    const String reference = String("@") + file;
    if (endsWithOne(file, ".material") && has("Model")) {
        return set("Model", [&](JsonWriter& writer, const JsonValue* before) {
            if (before) {
                for (const JsonMember& m : before->members()) {
                    if (m.key != "materials") writeJson(writer.key(m.key), m.value);
                }
            }
            writer.key("materials").beginArray().string(reference).endArray();
        });
    }
    for (const Member& m : members) {
        if (!endsWithOne(file, m.endings) || (m.onlyIfThere && !has(m.component))) continue;
        return set(m.component, [&](JsonWriter& writer, const JsonValue* before) {
            if (before) {
                for (const JsonMember& other : before->members()) {
                    if (other.key != m.member) writeJson(writer.key(other.key), other.value);
                }
            }
            writer.key(m.member).string(reference);
        });
    }
    return false;
}

void Workspace::removeSelection() {
    Array<NodeId> top;
    document.topmost(m_selection, top);
    if (top.empty()) return;
    const String label = top.size() == 1 ? String::format("Delete %s", document.find(top[0])->name.cStr()) : String::format("Delete %u objects", top.size());
    for (const NodeId node : top) document.remove(node);
    document.commit(label);
    m_selection.clear();
    selectionChanged();
}

void Workspace::copy(String& text) const {
    Array<NodeId> top;
    document.topmost(m_selection, top);
    text = top.empty() ? String() : document.write(m_engine.components(), top);
}

bool Workspace::paste(StringView text, NodeId parent) {
    Array<NodeId> added;
    if (!document.paste(text, types(), parent, added) || added.empty()) {
        document.cancel();
        return false;
    }
    document.commit("Paste");
    select(added);
    return true;
}

void Workspace::duplicate() {
    Array<NodeId> top, made;
    document.topmost(m_selection, top);
    for (const NodeId node : top) {
        const NodeId one[] = {node};
        const NodeId parent = document.find(node)->parent;
        const String text = document.write(types(), one);
        const u32 before = made.size();
        document.paste(text, types(), parent, made);
        for (u32 i = before; i < made.size(); ++i) document.move(made[i], parent, document.find(node)->index + 1);
    }
    if (made.empty()) return;
    document.commit(made.size() == 1 ? String("Duplicate") : String::format("Duplicate %u objects", made.size()));
    select(made);
}

void Workspace::group() {
    Array<NodeId> top;
    document.topmost(m_selection, top);
    if (top.empty()) return;
    const NodeId parent = document.find(top[0])->parent;
    Transform place = Transform::fromTranslation(pivot(false).translation);
    if (parent != kNoNode) place = inverse(document.worldPlace(parent)) * place;
    const NodeId made = document.create(document.uniqueName("Group", parent), parent, place);
    document.move(made, parent, document.find(top[0])->index, false);
    for (const NodeId node : top) document.move(node, made, document.children(made).size());
    document.commit("Group");
    select(made);
}

bool Workspace::makePrefab(NodeId node, StringView file, String* error) {
    const Node* n = document.find(node);
    if (!n) return false;
    const NodeId one[] = {node};
    const String text = document.write(types(), one, true), full = fullPath(file);
    platform::createDirectory(String(platform::pathParent(full)).cStr());
    const platform::FileError written = platform::writeFileAtomic(full.cStr(), text.cStr(), text.size());
    if (written != platform::FileError::None) {
        if (error) *error = String::format("The file cannot be written: %s", platform::fileErrorName(written));
        return false;
    }
    // Others keep finding it by its reference
    const Array<NodeId> below = document.children(node);
    for (const NodeId child : below) document.remove(child);
    Node& changed = document.edit(node);
    changed.prefab = file;
    changed.placed = true;
    changed.components.clear();
    changed.removed.clear();
    changed.changes.clear();
    document.commit("Make prefab");
    files.read(m_folder);
    return true;
}

bool Workspace::unpackPrefab(NodeId node, String* error) {
    const Node* n = document.find(node);
    const Entity entity = view.entityOf(node);
    if (!n || n->prefab.empty() || entity.isNull()) return false;
    // As it is in the world, with the changes of this scene
    const Entity roots[] = {entity};
    const String text = runtime::writeScene(m_engine.world(), roots, types());
    Document parts;
    if (!parts.read(text, types(), error) || parts.children().size() != 1) return false;
    const NodeId top = parts.children()[0];
    // What refers to others in this scene keeps its own text
    const Array<NodeComponent> own = n->components;
    Array<NodeId> added;
    if (!parts.children(top).empty() && !document.paste(parts.write(types(), parts.children(top)), types(), node, added, error)) {
        document.cancel();
        return false;
    }
    Node& changed = document.edit(node);
    changed.prefab.clear();
    changed.removed.clear();
    changed.changes.clear();
    changed.components = parts.find(top)->components;
    for (const NodeComponent& c : own) {
        if (!types().find(c.type)) changed.setComponent(c.type, c.json);
    }
    document.commit("Unpack prefab");
    return true;
}

void Workspace::setComponent(Span<const NodeId> nodes, StringView type, StringView json, StringView label, u64 merge) {
    for (const NodeId node : nodes) {
        const Node* n = document.find(node);
        if (!n) continue;
        const bool inPrefab = !view.usualComponent(node, type).empty();
        Node& changed = document.edit(node);
        changed.removed.removeIf([&](const String& removed) { return removed == type; });
        // As in the prefab: no difference to keep
        if (inPrefab && (json == "{}" || json.empty())) changed.removeComponent(type);
        else changed.setComponent(type, String(json.empty() ? StringView("{}") : json));
    }
    document.commit(label, merge);
}

void Workspace::removeComponent(Span<const NodeId> nodes, StringView type) {
    for (const NodeId node : nodes) {
        if (!document.find(node)) continue;
        const bool inPrefab = !view.usualComponent(node, type).empty();
        Node& changed = document.edit(node);
        changed.removeComponent(type);
        if (inPrefab) changed.removed.push(String(type));
    }
    document.commit(String::format("Remove %s", String(type).cStr()));
}

bool Workspace::addFittingCollider(NodeId node) {
    const Entity entity = view.entityOf(node);
    if (entity.isNull()) return false;
    const Vec3 scale = document.worldPlace(node).scale; // which shapes do not follow
    const Vec3 by{abs(scale.x), abs(scale.y), abs(scale.z)};
    String json;
    if (const auto* p = m_engine.world().get<runtime::Primitive>(entity)) {
        const Vec3 half = p->size * by * 0.5f;
        const f32 radius = max(half.x, half.z);
        switch (p->shape) {
        case runtime::PrimitiveShape::Sphere: json = String::format("{\"shape\":\"Sphere\",\"radius\":%g}", static_cast<f64>(max(radius, half.y))); break;
        case runtime::PrimitiveShape::Capsule: json = String::format("{\"shape\":\"Capsule\",\"radius\":%g,\"halfHeight\":%g}", static_cast<f64>(radius), static_cast<f64>(max(half.y - radius, 0.0f))); break;
        case runtime::PrimitiveShape::Plane: json = String::format("{\"shape\":\"Box\",\"halfExtents\":[%g,0.01,%g]}", static_cast<f64>(half.x), static_cast<f64>(half.z)); break;
        case runtime::PrimitiveShape::Box:
        case runtime::PrimitiveShape::Cylinder:
        case runtime::PrimitiveShape::Cone:
        case runtime::PrimitiveShape::Torus: json = String::format("{\"shape\":\"Box\",\"halfExtents\":[%g,%g,%g]}", static_cast<f64>(half.x), static_cast<f64>(half.y), static_cast<f64>(half.z)); break;
        }
    } else if (const auto* m = m_engine.world().get<runtime::ModelAsset>(entity); m && m->model) {
        // The hull around the model, as a file that others with this model can use too
        const String file = platform::pathReplaceExtension(m->model.path(), ".collider");
        if (!files.has(file)) {
            const String text = String::format("{\"shape\": \"hull\", \"model\": \"@%s\"}\n", String(m->model.path()).cStr());
            if (platform::writeFileAtomic(fullPath(file).cStr(), text.cStr(), text.size()) != platform::FileError::None) return false;
            files.read(m_folder);
        }
        return attach(file, node);
    } else {
        return false;
    }
    const NodeId nodes[] = {node};
    setComponent(nodes, "Collider", json, "Add Collider");
    return true;
}

} // namespace nt::editor
