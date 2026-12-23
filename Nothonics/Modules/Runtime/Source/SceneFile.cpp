#include "SceneSync.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Runtime/Assets.h>
#include <Nothonics/Runtime/SceneFile.h>

#include <Nothonics/Runtime/ComponentText.h>
#include "LoadHelpers.h"

namespace nt::runtime {

namespace {

constexpr u32 kMaxEntities = 1u << 20;
constexpr u32 kMaxDepth = 64;

String idOf(const JsonValue& id) { return id.isNumber() ? String::format("%lld", static_cast<long long>(id.asInt())) : String(id.asString()); }

} // namespace

// --- Components as text -----------------------------------------------------------------------------------------------

void* ComponentText::allocate(const ecs::ComponentInfo& info) { return heapAllocator().allocate(max(info.size, 1u), info.alignment); }
void ComponentText::free(const ecs::ComponentInfo& info, void* component) {
    info.destruct(component);
    heapAllocator().deallocate(component, max(info.size, 1u), info.alignment);
}

void ComponentText::describe(const ComponentTypes::Type& type, Fields& f, void* component) {
    if (type.describe) {
        if (type.function) type.describe(type.function, f, component);
        return;
    }
    for (const FieldInfo& field : type.info().reflection->fields) f.reflected(field.name.data(), field.pointer(component), *field.type, &field);
}

void ComponentText::read(const JsonValue& json, const ComponentTypes::Type& type, u32 version, void* component, asset::LoadContext* context, asset::AssetManager* assets, EntityIds entities, Problem problem) {
    Fields f;
    f.m_version = version;
    f.m_warn = &problem;
    f.m_entities = &entities;
    f.m_context = context;
    f.m_assets = assets;
    if (version > type.version) problem("the file is from a newer program");
    f.enterItem(json);
    describe(type, f, component);
    f.leave();
}

void ComponentText::write(JsonWriter& json, const ComponentTypes::Type& type, void* component, EntityIds ids, Problem problem, bool all, const void* usual) {
    json.beginObject();
    const ecs::ComponentInfo& info = type.info();
    if (component && info.size > 0) {
        void* const fresh = allocate(info);
        info.construct(fresh);
        Fields f;
        f.m_mode = Fields::Mode::Write;
        f.m_version = type.version;
        f.m_writer = &json;
        f.m_warn = &problem;
        f.m_entities = &ids;
        Fields::Level& level = f.m_levels.emplace();
        if (!all) {
            level.object = static_cast<const u8*>(component);
            level.fresh = static_cast<const u8*>(usual ? usual : fresh);
            level.size = info.size;
        }
        level.begun = true;
        describe(type, f, component);
        free(info, fresh);
    }
    json.endObject();
}

void ComponentText::read(const JsonValue& json, Description describe, asset::AssetManager* assets, EntityIds entities, Problem problem) {
    Fields f;
    f.m_warn = &problem;
    f.m_entities = &entities;
    f.m_assets = assets;
    f.enterItem(json);
    describe(f);
    f.leave();
}

void ComponentText::write(JsonWriter& json, Description describe, EntityIds ids, Problem problem) {
    json.beginObject();
    Fields f;
    f.m_mode = Fields::Mode::Write;
    f.m_writer = &json;
    f.m_warn = &problem;
    f.m_entities = &ids;
    f.m_levels.emplace().begun = true;
    describe(f);
    json.endObject();
}

void ComponentText::visit(const ComponentTypes::Type& type, void* component, FieldVisitor& visitor, bool changes, asset::AssetManager* assets, Problem problem) {
    Fields f;
    f.m_mode = Fields::Mode::Visit;
    f.m_changes = changes;
    f.m_visitor = &visitor;
    f.m_version = type.version;
    f.m_assets = assets;
    f.m_warn = &problem;
    f.m_levels.emplace();
    describe(type, f, component);
}

void ComponentText::eachEntity(const ComponentTypes::Type& type, void* component, EntityIds entities) {
    Fields f;
    f.m_mode = Fields::Mode::Entities;
    f.m_entities = &entities;
    f.enterItem(component, component, type.info().size);
    describe(type, f, component);
    f.leave();
}

void ComponentText::writePlace(JsonWriter& json, const Transform& t) {
    const Transform none;
    const auto list = [&](const char* key, const f32* values, u32 count) {
        json.key(key).beginArray(true);
        for (u32 i = 0; i < count; ++i) json.number(values[i]);
        json.endArray();
    };
    if (__builtin_memcmp(&t.translation, &none.translation, sizeof(Vec3)) != 0) list("position", &t.translation.x, 3);
    if (__builtin_memcmp(&t.rotation, &none.rotation, sizeof(Quat)) != 0) list("rotation", &t.rotation.x, 4);
    if (t.scale.x == t.scale.y && t.scale.y == t.scale.z) {
        if (t.scale.x != 1.0f) json.key("scale").number(t.scale.x);
    } else {
        list("scale", &t.scale.x, 3);
    }
}

void ComponentText::readPlace(const JsonValue& json, Transform& place, Problem problem) {
    Fields f;
    f.m_warn = &problem;
    f.enterItem(json);
    f("position", place.translation);
    f("rotation", place.rotation);
    if (json["scale"].isNumber()) place.scale = Vec3{static_cast<f32>(json["scale"].asNumber())};
    else f("scale", place.scale);
}

bool ComponentText::isMade(const ecs::World& world, Entity entity, const ComponentTypes::Type& type) {
    return type.id == ecs::componentId<Collider>() && world.has<ColliderAsset>(entity);
}

// --- Reading ----------------------------------------------------------------------------------------------------------

struct SceneReader {
    struct Scope { // of a file: its ids, and its versions
        struct Id {
            String id;
            u32 item;
        };
        Array<Id> ids;
        const JsonValue* root = nullptr;
        String file;
    };
    struct Pending { // components to read when all entities are known
        u32 item;
        const JsonValue* entity;
        const Scope* scope;
    };
    struct File {
        String path;
        JsonDocument document;
        bool ok = false;
    };

    const ComponentTypes& types;
    FileLoader load;
    SceneData& out;
    asset::LoadContext* context;
    asset::AssetManager* assets;
    Array<String>* warnings;
    String error;
    bool missing = false; // a prefab is not there (yet)
    Array<UniquePtr<File>> files;
    Array<UniquePtr<Scope>> scopes;
    Array<Pending> pending;
    Array<const JsonValue*> open; // prefabs around the one being read

    bool fail(String message) {
        if (error.empty()) error = move(message);
        return false;
    }
    void warn(const Scope& scope, String message) {
        if (warnings) warnings->push(scope.file.empty() ? move(message) : scope.file + ": " + message.view());
    }

    const JsonValue* fileAt(StringView path) {
        for (const UniquePtr<File>& file : files) {
            if (file->path == path) return file->ok ? &file->document.root() : nullptr;
        }
        files.push(makeUnique<File>());
        File& file = *files.back();
        file.path = path;
        Array<u8> data;
        if (!load(path, data)) {
            missing = true;
            return nullptr;
        }
        String problem;
        file.ok = parseAssetText(data.span(), file.document, &problem);
        if (!file.ok) fail(file.path + ": " + problem.view());
        return file.ok ? &file.document.root() : nullptr;
    }

    bool addEntities(const JsonValue& list, i32 parent, Scope& scope, u32 depth) {
        if (!list.isArray() && !list.isNull()) return fail("\"entities\" and \"children\" must be lists");
        for (const JsonValue& item : list.items()) {
            if (!addEntity(item, parent, scope, depth)) return false;
        }
        return true;
    }

    bool addEntity(const JsonValue& json, i32 parent, Scope& scope, u32 depth) {
        if (depth > kMaxDepth) return fail("entities are too deep below others");
        if (out.m_items.size() >= kMaxEntities) return fail("too many entities");
        if (!json.isObject()) return fail("an entity must be an object: {...}");
        const u32 index = out.m_items.size();
        const JsonValue& prefab = json["prefab"];
        if (prefab.isNull()) {
            out.m_items.emplace().parent = parent;
        } else {
            const StringView path = prefab.asString();
            if (assetReference(prefab).empty()) return fail("\"prefab\" must be the path of a scene: \"@Prefabs/Lamp.prefab\"");
            const JsonValue* root = fileAt(path);
            if (!root) {
                if (missing && error.empty()) return true; // ask for the others too
                return false;
            }
            for (const JsonValue* around : open) {
                if (around == root) return fail(String::format("'%.*s' contains itself", static_cast<int>(path.size()), path.data()));
            }
            open.push(root);
            scopes.push(makeUnique<Scope>());
            Scope& inner = *scopes.back();
            inner.root = root;
            inner.file = String(path);
            const JsonValue& entities = (*root)["entities"];
            bool ok = true;
            if (entities.size() == 1) {
                ok = addEntity(entities[0u], parent, inner, depth + 1);
            } else {
                out.m_items.emplace().parent = parent;
                ok = addEntities(entities, static_cast<i32>(index), inner, depth + 1);
            }
            open.pop();
            if (!ok) return false;
            if (index >= out.m_items.size()) return true; // its file is not there yet
        }
        if (const JsonValue& id = json["id"]; !id.isNull()) {
            const String text = idOf(id);
            for (const Scope::Id& known : scope.ids) {
                if (known.id == text) return fail(String::format("two entities have the id '%s'", text.cStr()));
            }
            scope.ids.push({text, index});
        }
        if (!change(index, json, scope)) return false;
        const JsonValue& changes = json["changes"];
        for (const JsonMember& member : changes.members()) {
            const i32 found = below(static_cast<i32>(index), member.key);
            if (found < 0) warn(scope, String::format("'%s' has no '%.*s' below it to change", out.m_items[index].name.cStr(), static_cast<int>(member.key.size()), member.key.data()));
            else if (!change(static_cast<u32>(found), member.value, scope)) return false;
        }
        return addEntities(json["children"], static_cast<i32>(index), scope, depth + 1);
    }

    // What an entity in a file, or a change of a prefab, says about an entity itself
    bool change(u32 index, const JsonValue& json, const Scope& scope) {
        SceneData::Item& item = out.m_items[index];
        if (const JsonValue& name = json["name"]; name.isString()) item.name = Name(name.asString());
        const auto problem = [&](const String& message) { warn(scope, String::format("'%s': %s", item.name.cStr(), message.cStr())); };
        ComponentText::readPlace(json, item.local, problem);
        for (const JsonMember& member : json.members()) {
            const char* const known[] = {"name", "position", "rotation", "scale", "components", "remove", "id", "prefab", "changes", "children"};
            bool found = member.key.startsWith("_");
            for (const char* k : known) found = found || member.key == k;
            if (!found) problem(String::format("entities have no \"%.*s\"", static_cast<int>(member.key.size()), member.key.data()));
        }
        pending.push({index, &json, &scope});
        return true;
    }

    // "Arm/Hand"; -1: none
    i32 below(i32 index, StringView path) const {
        while (!path.empty()) {
            const usize slash = path.find("/");
            const StringView name = path.substr(0, slash == StringView::kNotFound ? path.size() : slash);
            path = slash == StringView::kNotFound ? StringView() : path.substr(slash + 1);
            i32 found = -1;
            for (u32 i = static_cast<u32>(index) + 1; i < out.m_items.size() && found < 0; ++i) { // those below come after it
                if (out.m_items[i].parent == index && out.m_items[i].name.view() == name) found = static_cast<i32>(i);
            }
            if (found < 0) return -1;
            index = found;
        }
        return index;
    }

    i32 resolve(const Scope& scope, StringView id) const { // "7", or "7/Arm/Hand"
        for (const Scope::Id& known : scope.ids) {
            if (known.id == id) return static_cast<i32>(known.item);
        }
        const usize slash = id.find("/");
        if (slash == StringView::kNotFound) return -1;
        const i32 start = resolve(scope, id.substr(0, slash));
        return start < 0 ? -1 : below(start, id.substr(slash + 1));
    }

    void readComponents(const Pending& p) {
        SceneData::Item& item = out.m_items[p.item];
        for (const JsonValue& name : (*p.entity)["remove"].items()) {
            const ComponentTypes::Type* type = types.find(name.asString());
            for (u32 i = 0; type && i < item.components.size(); ++i) {
                if (item.components[i].type != type) continue;
                SceneData::destroy(item.components[i]);
                item.components.removeAt(i);
                break;
            }
        }
        for (const JsonMember& member : (*p.entity)["components"].members()) {
            const ComponentTypes::Type* type = types.find(member.key);
            if (!type) {
                if (!member.key.startsWith("_")) warn(*p.scope, String::format("'%s': there is no component '%.*s'", item.name.cStr(), static_cast<int>(member.key.size()), member.key.data()));
                continue;
            }
            SceneData::Component* component = nullptr;
            for (SceneData::Component& c : item.components) {
                if (c.type == type) component = &c;
            }
            if (!component) {
                component = &item.components.emplace();
                component->type = type;
                component->data = ComponentText::allocate(type->info());
                type->info().construct(component->data);
            }
            const auto problem = [&](const String& message) { warn(*p.scope, String::format("'%s': %s: %s", item.name.cStr(), type->name.cStr(), message.cStr())); };
            const auto resolved = [&](Entity& entity, String& id) {
                const i32 found = resolve(*p.scope, id.view());
                entity = found < 0 ? Entity{} : Entity{static_cast<u32>(found), 0};
            };
            const u32 version = static_cast<u32>(clamp<i64>((*p.scope->root)["versions"][member.key].asInt(type->version), 1, 0x7FFFFFFF));
            ComponentText::read(member.value, *type, version, component->data, context, assets, resolved, problem);
        }
    }
};

void SceneData::destroy(Component& component) {
    if (component.data) ComponentText::free(component.type->info(), component.data);
    component.data = nullptr;
}

void SceneData::clear() {
    for (Item& item : m_items) {
        for (Component& component : item.components) destroy(component);
    }
    m_items.clear();
}

bool SceneData::read(Span<const u8> text, const ComponentTypes& types, FileLoader load, asset::AssetManager* assets, String* error, Array<String>* warnings) {
    return read(text, types, load, nullptr, assets, error, warnings);
}

bool SceneData::read(Span<const u8> text, const ComponentTypes& types, FileLoader load, asset::LoadContext* context, asset::AssetManager* assets, String* error, Array<String>* warnings) {
    clear();
    JsonDocument document;
    if (!parseAssetText(text, document, error)) return false;
    SceneReader reader{types, load, *this, context, assets, warnings, {}, false, {}, {}, {}, {}};
    reader.scopes.push(makeUnique<SceneReader::Scope>());
    reader.scopes[0]->root = &document.root();
    bool ok = reader.addEntities(document.root()["entities"], -1, *reader.scopes[0], 0) && reader.error.empty();
    if (ok && reader.missing) {
        for (const UniquePtr<SceneReader::File>& file : reader.files) {
            if (!file->ok) reader.fail(String::format("'%s' cannot be read", file->path.cStr()));
        }
        ok = false;
    }
    if (ok) {
        for (const SceneReader::Pending& p : reader.pending) reader.readComponents(p);
        return true;
    }
    clear();
    if (error) *error = move(reader.error);
    return false;
}

Entity SceneData::spawn(ecs::World& world, const Transform& at, Array<Entity>* made) const {
    u32 roots = 0;
    for (const Item& item : m_items) roots += item.parent < 0;
    Entity top;
    Array<Entity> entities;
    if (roots != 1) {
        top = world.create(LocalTransform{at});
        if (made) made->push(top);
    }
    for (const Item& item : m_items) {
        const Entity entity = world.create(LocalTransform{item.parent < 0 && roots == 1 ? at * item.local : item.local});
        if (!item.name.isEmpty()) world.add(entity, EntityName{item.name});
        entities.push(entity);
        if (made) made->push(entity);
        if (item.parent >= 0) ecs::setParent(world, entity, entities[static_cast<u32>(item.parent)]);
        else if (roots != 1) ecs::setParent(world, entity, top);
        else top = entity;
    }
    const auto remap = [&](Entity& entity, String&) { entity = entity.index < entities.size() ? entities[entity.index] : Entity{}; };
    for (u32 i = 0; i < m_items.size(); ++i) {
        for (const Component& component : m_items[i].components) {
            const ecs::ComponentInfo& info = component.type->info();
            void* const copy = ComponentText::allocate(info);
            info.copy(copy, component.data);
            ComponentText::eachEntity(*component.type, copy, remap);
            world.addComponent(entities[i], info.id, copy);
            ComponentText::free(info, copy);
        }
    }
    return top;
}

// --- Writing ----------------------------------------------------------------------------------------------------------

struct SceneWriter {
    const ecs::World& world;
    const ComponentTypes& types;
    Array<String>* warnings;
    String& text;
    JsonWriter json;
    HashMap<u64, u32> ids; // of entities that others refer to
    Array<const ComponentTypes::Type*> used;

    template <typename F>
    void eachComponent(Entity entity, const F& f) {
        for (const UniquePtr<ComponentTypes::Type>& type : types.all()) {
            if (world.hasComponent(entity, type->id) && !ComponentText::isMade(world, entity, *type)) f(*type, const_cast<void*>(world.getComponent(entity, type->id)));
        }
    }

    void look(Entity entity) {
        eachComponent(entity, [&](const ComponentTypes::Type& type, void* component) {
            bool known = false;
            for (const ComponentTypes::Type* u : used) known = known || u == &type;
            if (!known) used.push(&type);
            if (!component) return;
            ComponentText::eachEntity(type, component, [&](Entity& other, String&) {
                if (!ids.find(other.bits())) ids.insert(other.bits(), ids.size() + 1);
            });
        });
        for (const Entity child : ecs::childrenOf(world, entity)) {
            if (!ComponentText::isMade(world, child)) look(child);
        }
    }
    void collect(Entity entity, HashMap<u64, u32>& present) {
        present.insert(entity.bits(), 1);
        for (const Entity child : ecs::childrenOf(world, entity)) {
            if (!ComponentText::isMade(world, child)) collect(child, present);
        }
    }

    void write(Entity entity, const HashMap<u64, u32>& present) {
        json.beginObject();
        if (const u32* id = ids.find(entity.bits())) json.key("id").integer(*id);
        const EntityName* name = world.get<EntityName>(entity);
        if (name) json.key("name").string(name->name.view());
        if (const LocalTransform* local = world.get<LocalTransform>(entity)) ComponentText::writePlace(json, local->value);
        bool any = false;
        eachComponent(entity, [&](const ComponentTypes::Type& type, void* component) {
            if (!any) json.key("components").beginObject();
            any = true;
            json.key(type.name.view());
            ComponentText::write(json, type, component, [&](Entity& other, String& id) {
                if (present.find(other.bits())) id = String::format("%u", *ids.find(other.bits()));
            }, [&](const String& message) {
                if (warnings) warnings->push(String::format("'%s': %s: %s", name ? name->name.cStr() : "", type.name.cStr(), message.cStr()));
            });
        });
        if (any) json.endObject();
        bool children = false;
        for (const Entity child : ecs::childrenOf(world, entity)) {
            if (ComponentText::isMade(world, child)) continue;
            if (!children) json.key("children").beginArray();
            children = true;
            write(child, present);
        }
        if (children) json.endArray();
        json.endObject();
    }
};

String writeScene(const ecs::World& world, Span<const Entity> roots, const ComponentTypes& types, Array<String>* warnings) {
    String text;
    SceneWriter writer{world, types, warnings, text, JsonWriter(text, true), {}, {}};
    HashMap<u64, u32> present;
    for (const Entity root : roots) {
        writer.look(root);
        writer.collect(root, present);
    }
    writer.json.beginObject();
    writer.json.key("versions").beginObject();
    for (const ComponentTypes::Type* type : writer.used) writer.json.key(type->name.view()).integer(type->version);
    writer.json.endObject();
    writer.json.key("entities").beginArray();
    for (const Entity root : roots) writer.write(root, present);
    writer.json.endArray();
    writer.json.endObject();
    text += "\n";
    return text;
}

// --- In the world -----------------------------------------------------------------------------------------------------

SceneSync::SceneSync(ecs::World& world, const ComponentTypes& types) : m_world(&world), m_types(types) { m_assets = world.query(ecs::QueryDesc().read<SceneAsset>()); }

void SceneSync::stop() {
    m_assets = ecs::Query();
    m_records.clear();
    m_world = nullptr;
}

Entity SceneSync::rootOf(Entity entity) const {
    const Record* record = m_records.find(entity);
    return record ? record->root : Entity{};
}

void SceneSync::update() {
    // A scene that appears can have others in it: they appear at once too, but not without end.
    for (u32 pass = 0; pass < 16; ++pass) {
        bool changed = false;
        Array<Entity> entities;
        m_assets.each<const SceneAsset>([&](Entity entity, const SceneAsset&) { entities.push(entity); });
        for (const Entity entity : entities) {
            if (!m_world->alive(entity)) continue; // it was in a scene that has just gone
            const asset::AssetHandle<SceneData> handle = m_world->get<SceneAsset>(entity)->scene;
            const SceneData* const scene = handle.get();
            if (!scene && handle.state() != asset::AssetState::Empty) continue; // what there was stays until then
            Record& record = m_records.at(entity);
            if (record.scene == scene && record.version == handle.version()) continue;
            const Entity old = record.root;
            record.scene = scene;
            record.version = handle.version();
            record.root = {};
            if (!old.isNull() && m_world->alive(old)) m_world->destroyRecursive(old);
            if (!scene) continue;
            const Entity root = scene->spawn(*m_world);
            m_world->add(root, SceneInstance{});
            ecs::setParent(*m_world, root, entity);
            m_records.at(entity).root = root;
            if (made) made(entity, root);
            changed = true;
        }
        m_records.sweep<SceneAsset>(*m_world, m_assets, [&](Record& record) {
            if (!record.root.isNull() && m_world->alive(record.root)) m_world->destroyRecursive(record.root);
        });
        if (!changed) return;
    }
    NT_LOG_ERROR("Runtime", "Scenes that contain each other: use \"prefab\", which finds them");
}

struct SceneLoader {
    static bool load(SceneData& scene, asset::LoadContext& context) {
        String error;
        Array<String> warnings;
        const bool ok = scene.read(context.data(), static_cast<const SceneSync*>(context.user())->types(), LoadFiles{context}, &context, nullptr, &error, &warnings);
        if (context.waiting()) return false;
        for (const String& w : warnings) NT_LOG_WARNING("Runtime", "'%s': %s", String(context.path()).cStr(), w.cStr());
        return ok || context.fail("%s", error.cStr());
    }
};

void registerLoaders(asset::AssetManager& assets, SceneSync& scenes) {
    asset::AssetLoader<SceneData> loader;
    loader.load = &SceneLoader::load;
    loader.user = &scenes;
    assets.registerLoader<SceneData>(loader);
}

} // namespace nt::runtime
