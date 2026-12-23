#include "WorldState.h"

#include <Nothonics/Runtime/ComponentText.h>
#include "PhysicsSync.h"

#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/ECS/Hierarchy.h>
#include <Nothonics/Runtime/Engine.h>

namespace nt::runtime {

namespace {

u64 keyOf(Name scene, Name id) { return static_cast<u64>(scene.id()) << 32 | id.id(); }

StringView nameOf(const ecs::World& world, Entity entity) {
    const EntityName* name = world.get<EntityName>(entity);
    return name ? name->name.view() : StringView();
}

String stepText(StringView name, u32 number) { return number == 0 ? String(name) : String(name) + String::format("[%u]", number).view(); }

// Its name among its siblings: "Hand[1]"
String stepOf(const ecs::World& world, Entity entity) {
    const StringView name = nameOf(world, entity);
    u32 number = 0;
    for (const Entity other : ecs::childrenOf(world, ecs::parentOf(world, entity))) {
        if (other == entity) break;
        number += nameOf(world, other) == name;
    }
    return stepText(name, number);
}

// The part of `way` after `step`, if it starts with it
bool startsWith(StringView way, StringView step, StringView& rest) {
    if (way.size() < step.size() || way.substr(0, step.size()) != step) return false;
    if (way.size() == step.size()) {
        rest = {};
        return true;
    }
    if (way[step.size()] != '/') return false;
    rest = way.substr(step.size() + 1);
    return true;
}

} // namespace

// Entities by what the text calls them
struct WorldState::Finder {
    WorldState& state;
    HashMap<u64, Entity> saved;

    Entity find(StringView text) const {
        usize second = text.size();
        while (second > 0 && text[second - 1] != '|') --second;
        if (second == 0) return {};
        usize first = second - 1;
        while (first > 0 && text[first - 1] != '|') --first;
        if (first == 0) return {};
        const StringView scene = text.substr(0, first - 1), id = text.substr(first, second - 1 - first);
        StringView way = text.substr(second);
        const ecs::World& world = *state.m_world;
        Entity at;
        if (id.empty()) {
            at = state.findRoot(way, way);
        } else if (const Entity* found = saved.find(keyOf(Name(scene), Name(id)))) {
            at = *found;
        }
        while (!way.empty() && !at.isNull()) {
            Entity next;
            for (const Entity child : ecs::childrenOf(world, at)) {
                StringView rest;
                if (!startsWith(way, stepOf(world, child).view(), rest)) continue;
                next = child;
                way = rest;
                break;
            }
            at = next;
        }
        return at;
    }
};

WorldState::WorldState(ecs::World& world, const ComponentTypes& types, asset::AssetManager& assets, PhysicsSync& bodies, physics::World& physics, physics::World2D& physics2D, const WorldPosition& origin)
    : m_world(&world), m_types(types), m_assets(assets), m_bodies(bodies), m_physics(physics), m_physics2D(physics2D), m_origin(origin) {
    m_saved = world.query(ecs::QueryDesc().read<Saved>());
    m_tops = world.query(ecs::QueryDesc().read<EntityName>().without<ecs::Parent>());
}

void WorldState::stop() {
    m_saved = m_tops = ecs::Query();
    m_scenes.clear();
    m_world = nullptr;
}

// --- Names ------------------------------------------------------------------------------------------------------------

void WorldState::noteId(StringView id) {
    if (id.size() < 2 || id[0] != '#') return;
    u32 number = 0;
    for (const char c : id.substr(1)) {
        if (c < '0' || c > '9' || number > 100'000'000) return;
        number = number * 10 + static_cast<u32>(c - '0');
    }
    m_lastId = max(m_lastId, number);
}

void WorldState::giveId(Entity entity) {
    if (const Saved* saved = m_world->get<Saved>(entity); saved && saved->id.isEmpty()) m_world->getMut<Saved>(entity)->id = Name(String::format("#%u", ++m_lastId).view());
}

void WorldState::collect(Array<Entity>& out) {
    struct Found {
        Entity entity;
        u32 depth;
    };
    Array<Found> all;
    m_saved.each<const Saved>([&](Entity entity, const Saved&) { all.push({entity, 0}); });
    for (Found& found : all) {
        for (Entity at = ecs::parentOf(*m_world, found.entity); !at.isNull(); at = ecs::parentOf(*m_world, at)) ++found.depth;
    }
    sort(all.span(), [](const Found& a, const Found& b) { return a.depth != b.depth ? a.depth < b.depth : a.entity.index < b.entity.index; });
    for (const Found& found : all) {
        giveId(found.entity);
        out.push(found.entity);
    }
}

String WorldState::referTo(Entity entity) {
    String way;
    for (Entity at = entity; m_world->alive(at);) {
        if (m_world->has<Saved>(at)) {
            giveId(at);
            const Saved& saved = *m_world->get<Saved>(at);
            return String(saved.scene.view()) + "|" + saved.id.view() + "|" + way.view();
        }
        const Entity parent = ecs::parentOf(*m_world, at);
        String step = parent.isNull() ? String(nameOf(*m_world, at)) : stepOf(*m_world, at);
        if (parent.isNull() && step.empty()) return {};
        way = way.empty() ? move(step) : step + "/" + way.view();
        if (parent.isNull()) return String("||") + way.view();
        at = parent;
    }
    return {};
}

Entity WorldState::findRoot(StringView way, StringView& rest) {
    Entity found;
    usize length = 0; // the longest name wins: names can have a '/' in them
    StringView after;
    m_tops.each<const EntityName>([&](Entity entity, const EntityName& name) {
        StringView left;
        const StringView text = name.name.view();
        if (text.empty() || text.size() <= length || !startsWith(way, text, left)) return;
        found = entity;
        length = text.size();
        after = left;
    });
    rest = after;
    return found;
}

const WorldState::Scene* WorldState::liveScene(Name key) const {
    for (const Scene& scene : m_scenes) {
        if (scene.key == key && m_world->alive(scene.root)) return &scene;
    }
    return nullptr;
}

void WorldState::sceneMade(Entity owner, Entity root) {
    for (u32 i = m_scenes.size(); i-- > 0;) {
        if (!m_world->alive(m_scenes[i].root)) m_scenes.removeAt(i);
    }
    Scene scene;
    scene.root = root;
    struct Level {
        Entity entity;
        String way;
    };
    Array<Level> open;
    open.push({root, String()});
    HashMap<u64, u32> known;
    Array<Entity> saved;
    Array<String> ways;
    while (!open.empty()) {
        const Level level = move(open.back());
        open.pop();
        if (m_world->has<Saved>(level.entity)) {
            saved.push(level.entity);
            ways.push(level.way.empty() ? String(".") : level.way);
        }
        HashMap<u64, u32> numbers;
        const u32 first = open.size();
        for (const Entity child : ecs::childrenOf(*m_world, level.entity)) {
            const StringView name = nameOf(*m_world, child);
            const u64 hash = hash64(name.data(), name.size());
            u32* const number = numbers.find(hash);
            const String step = stepText(name, number ? ++*number : 0);
            if (!number) numbers.set(hash, 0);
            open.push({child, level.way.empty() ? step : level.way + "/" + step.view()});
        }
        for (u32 a = first, b = open.size(); a + 1 < b; ++a) swap(open[a], open[--b]); // in their order
    }
    if (saved.empty()) return;
    scene.key = Name(referTo(owner).view());
    if (scene.key.isEmpty()) {
        NT_LOG_WARNING("Runtime", "Entities with Saved in a scene whose entity has no name, nor one above it: they cannot be saved");
        scene.key = Name("?");
    }
    for (u32 i = 0; i < saved.size(); ++i) {
        Saved& s = *m_world->getMut<Saved>(saved[i]);
        s.scene = scene.key;
        // Prefabs with an id of their own can be there several times.
        if (s.id.isEmpty() || known.find(s.id.id())) s.id = Name(ways[i].view());
        known.set(s.id.id(), 1);
        scene.ids.push(s.id);
    }
    const Name key = scene.key;
    m_scenes.push(move(scene));
    for (u32 i = 0; i < m_records.size(); ++i) {
        if (!(m_records[i].key == key)) continue;
        const Record record = move(m_records[i]);
        m_records.removeAt(i);
        JsonDocument document;
        if (!document.parse(record.text)) return;
        const Part part{key, &document.root()};
        apply({&part, 1}, false, nullptr);
        return;
    }
}

// --- Writing ----------------------------------------------------------------------------------------------------------

void WorldState::writeEntity(JsonWriter& json, Entity entity, bool top, bool inScene, Array<String>* warnings) {
    json.beginObject();
    const Saved* saved = m_world->get<Saved>(entity);
    const Entity parent = ecs::parentOf(*m_world, entity);
    const bool made = saved && saved->scene.isEmpty(); // by the game
    if (top) {
        json.key("id").string(saved->id.view());
        if (made && inScene) json.key("spawned").boolean(true);
        if (!parent.isNull() && !m_world->has<SceneInstance>(entity)) json.key("parent").string(referTo(parent).view());
    }
    const StringView name = nameOf(*m_world, entity);
    if (!name.empty()) json.key("name").string(name);
    if (const LocalTransform* local = m_world->get<LocalTransform>(entity)) {
        if (parent.isNull() && (m_origin.x != 0.0 || m_origin.y != 0.0 || m_origin.z != 0.0)) json.key("origin").beginArray(true).number(m_origin.x).number(m_origin.y).number(m_origin.z).endArray();
        ComponentText::writePlace(json, local->value);
    }
    Array<const ComponentTypes::Type*> types;
    for (const UniquePtr<ComponentTypes::Type>& type : m_types.all()) {
        if (type->id != ecs::componentId<Saved>() && m_world->hasComponent(entity, type->id) && !ComponentText::isMade(*m_world, entity, *type)) types.push(type.get());
    }
    bool versions = false;
    for (const ComponentTypes::Type* type : types) {
        if (type->version == 1) continue;
        if (!versions) json.key("versions").beginObject();
        versions = true;
        json.key(type->name.view()).integer(type->version);
    }
    if (versions) json.endObject();
    if (!types.empty()) json.key("components").beginObject();
    for (const ComponentTypes::Type* type : types) {
        void* component = const_cast<void*>(m_world->getComponent(entity, type->id));
        // Bodies have moved on since they were made.
        RigidBody body;
        RigidBody2D flat;
        if (const RigidBody* rigid = m_world->get<RigidBody>(entity); rigid && type->id == ecs::componentId<RigidBody>()) {
            body = *rigid;
            if (const physics::BodyId id = m_bodies.bodyOf(entity); m_physics.alive(id)) body.velocity = m_physics.velocity(id), body.angularVelocity = m_physics.angularVelocity(id);
            component = &body;
        }
        if (const RigidBody2D* rigid = m_world->get<RigidBody2D>(entity); rigid && type->id == ecs::componentId<RigidBody2D>()) {
            flat = *rigid;
            if (const physics::BodyId id = m_bodies.body2DOf(entity); m_physics2D.alive(id)) flat.desc.velocity = m_physics2D.velocity(id), flat.desc.angularVelocity = m_physics2D.angularVelocity(id);
            component = &flat;
        }
        Script script;
        if (const Script* running = m_world->get<Script>(entity); running && scriptState && type->id == ecs::componentId<Script>()) {
            script = *running;
            scriptState(entity, script.state);
            component = &script;
        }
        json.key(type->name.view());
        ComponentText::write(json, *type, component, [&](Entity& other, String& id) { id = referTo(other); },
                             [&](const String& message) {
                                 if (warnings) warnings->push(String::format("'%s': %s: %s", String(name).cStr(), type->name.cStr(), message.cStr()));
                             });
    }
    if (!types.empty()) json.endObject();
    // Those of scenes are there again when their scene is.
    bool children = false;
    for (const Entity child : ecs::childrenOf(*m_world, entity)) {
        if ((top && !made) || ComponentText::isMade(*m_world, child) || m_world->has<Saved>(child)) continue;
        if (!children) json.key("children").beginArray();
        children = true;
        writeEntity(json, child, false, false, warnings);
    }
    if (children) json.endArray();
    json.endObject();
}

void WorldState::writeScene(JsonWriter& json, const Scene& scene, Span<const Entity> all, Entity under, Array<String>* warnings) {
    HashMap<u64, u32> there;
    for (const Entity entity : all) {
        if (m_world->get<Saved>(entity)->scene == scene.key) there.set(m_world->get<Saved>(entity)->id.id(), 1);
    }
    json.beginObject().key("scene").string(scene.key.view());
    json.key("gone").beginArray();
    for (const Name id : scene.ids) {
        if (!there.find(id.id())) json.string(id.view());
    }
    json.endArray().key("entities").beginArray();
    for (const Entity entity : all) {
        const Name of = m_world->get<Saved>(entity)->scene;
        if (of == scene.key || (of.isEmpty() && !under.isNull() && ecs::isDescendant(*m_world, entity, under))) writeEntity(json, entity, true, true, warnings);
    }
    json.endArray().endObject();
}

void WorldState::write(JsonWriter& json, Array<String>* warnings) {
    Array<Entity> all;
    collect(all);
    json.beginObject().key("scenes").beginArray();
    for (const Scene& scene : m_scenes) {
        if (m_world->alive(scene.root)) writeScene(json, scene, all.span(), {}, warnings);
    }
    for (const Record& record : m_records) {
        JsonDocument document;
        if (!liveScene(record.key) && document.parse(record.text)) writeJson(json, document.root());
    }
    json.endArray().key("entities").beginArray();
    for (const Entity entity : all) {
        if (m_world->get<Saved>(entity)->scene.isEmpty()) writeEntity(json, entity, true, false, warnings);
    }
    json.endArray();
    if (shared) {
        json.key("shared");
        ComponentText::write(json, shared, [&](Entity& other, String& id) { id = referTo(other); },
                             [&](const String& message) {
                                 if (warnings) warnings->push(message);
                             });
    }
    json.endObject();
}

void WorldState::leave(Entity root, bool remember) {
    Array<Entity> all;
    collect(all);
    Entity under = root; // what the game has put there goes with the first one
    for (const Scene& scene : m_scenes) {
        if (!m_world->alive(scene.root) || !(scene.root == root || ecs::isDescendant(*m_world, scene.root, root))) continue;
        for (const Entity entity : all) {
            if (!(m_world->get<Saved>(entity)->scene == scene.key) || entity == root || ecs::isDescendant(*m_world, entity, root)) continue;
            *m_world->getMut<Saved>(entity) = {};
            giveId(entity);
        }
        if (!remember) continue;
        String text;
        JsonWriter json(text);
        writeScene(json, scene, all.span(), under, nullptr);
        under = {};
        for (u32 i = m_records.size(); i-- > 0;) {
            if (m_records[i].key == scene.key) m_records.removeAt(i);
        }
        m_records.push({scene.key, move(text)});
    }
}

// --- Reading ----------------------------------------------------------------------------------------------------------

void WorldState::read(const JsonValue& json, Array<String>* warnings) {
    m_records.clear();
    Array<Part> parts;
    for (const JsonValue& scene : json["scenes"].items()) {
        const Name key(scene["scene"].asString());
        for (const JsonValue& entity : scene["entities"].items()) noteId(entity["id"].asString());
        if (liveScene(key)) {
            parts.push({key, &scene});
            continue;
        }
        String text; // for later
        JsonWriter writer(text);
        writeJson(writer, scene);
        m_records.push({key, move(text)});
    }
    parts.push({Name(), &json});
    apply(parts.span(), true, warnings);
}

void WorldState::addChildren(Entity parent, const JsonValue& list, Array<Work>& work) {
    Array<Entity> there;
    for (const Entity child : ecs::childrenOf(*m_world, parent)) {
        if (!ComponentText::isMade(*m_world, child) && !m_world->has<Saved>(child)) there.push(child);
    }
    for (const JsonValue& json : list.items()) {
        const StringView name = json["name"].asString();
        Entity entity;
        for (u32 i = 0; i < there.size() && entity.isNull(); ++i) {
            if (nameOf(*m_world, there[i]) != name) continue;
            entity = there[i];
            there.removeAt(i);
        }
        if (entity.isNull()) {
            entity = m_world->create(LocalTransform{});
            if (!name.empty()) m_world->add(entity, EntityName{Name(name)});
            ecs::setParent(*m_world, entity, parent);
        }
        work.push({entity, &json, false});
        addChildren(entity, json["children"], work);
    }
}

void WorldState::apply(Span<const Part> parts, bool everything, Array<String>* warnings) {
    Finder finder{*this, {}};
    m_saved.each<const Saved>([&](Entity entity, const Saved& saved) {
        if (!saved.id.isEmpty()) finder.saved.set(keyOf(saved.scene, saved.id), entity);
    });
    // First all entities, so that they can refer to each other.
    Array<Work> work;
    HashMap<u64, u32> kept;
    for (const Part& part : parts) {
        for (const JsonValue& json : (*part.json)["entities"].items()) {
            const StringView text = json["id"].asString();
            if (text.empty()) continue;
            noteId(text);
            const Saved saved{Name(text), json["spawned"].asBool() ? Name() : part.key};
            const u64 key = keyOf(saved.scene, saved.id);
            Entity entity;
            if (const Entity* found = finder.saved.find(key)) entity = *found;
            if (entity.isNull()) {
                entity = m_world->create(LocalTransform{}, Saved{saved});
                finder.saved.set(key, entity);
            }
            if (const StringView name = json["name"].asString(); !name.empty() && nameOf(*m_world, entity) != name) m_world->add(entity, EntityName{Name(name)});
            kept.set(entity.bits(), 1);
            work.push({entity, &json, true});
            addChildren(entity, json["children"], work);
        }
    }
    for (const Work& w : work) {
        if (!w.top || m_world->has<SceneInstance>(w.entity)) continue;
        const StringView text = (*w.json)["parent"].asString();
        const Entity parent = text.empty() ? Entity{} : finder.find(text), now = ecs::parentOf(*m_world, w.entity);
        if (!text.empty() && parent.isNull() && warnings) warnings->push(String::format("'%s' was below '%s', which is not there", String((*w.json)["id"].asString()).cStr(), String(text).cStr()));
        if (parent == now) continue;
        if (parent.isNull()) ecs::removeParent(*m_world, w.entity);
        else ecs::setParent(*m_world, w.entity, parent);
    }
    // Then what is no more
    for (const Part& part : parts) {
        for (const JsonValue& id : (*part.json)["gone"].items()) {
            const Entity* found = finder.saved.find(keyOf(part.key, Name(id.asString())));
            if (found && m_world->alive(*found) && !kept.find(found->bits())) m_world->destroyRecursive(*found);
        }
    }
    if (everything) {
        Array<Entity> later; // made by the game since then
        m_saved.each<const Saved>([&](Entity entity, const Saved& saved) {
            if (saved.scene.isEmpty() && !kept.find(entity.bits())) later.push(entity);
        });
        for (const Entity entity : later) {
            if (m_world->alive(entity)) m_world->destroyRecursive(entity);
        }
    }
    for (const Work& w : work) {
        if (m_world->alive(w.entity)) applyEntity(w, finder, warnings);
    }
    if (everything && shared) {
        ComponentText::read((*parts.back().json)["shared"], shared, &m_assets, [&](Entity& entity, String& id) { entity = finder.find(id.view()); },
                            [&](const String& message) {
                                if (warnings) warnings->push(message);
                            });
    }
    for (const Work& w : work) {
        if (m_world->alive(w.entity)) m_bodies.teleport(w.entity);
    }
}

void WorldState::applyEntity(const Work& w, Finder& finder, Array<String>* warnings) {
    const JsonValue& json = *w.json;
    const auto warn = [&](const char* component, const String& message) {
        if (warnings) warnings->push(String::format("'%s': %s%s%s", String(nameOf(*m_world, w.entity)).cStr(), component, *component ? ": " : "", message.cStr()));
    };
    Transform place;
    ComponentText::readPlace(json, place, [&](const String& message) { warn("", message); });
    if (ecs::parentOf(*m_world, w.entity).isNull()) {
        const JsonValue& origin = json["origin"];
        place.translation.x = static_cast<f32>(static_cast<f64>(place.translation.x) + origin[0u].asNumber() - m_origin.x);
        place.translation.y = static_cast<f32>(static_cast<f64>(place.translation.y) + origin[1u].asNumber() - m_origin.y);
        place.translation.z = static_cast<f32>(static_cast<f64>(place.translation.z) + origin[2u].asNumber() - m_origin.z);
    }
    m_world->add(w.entity, LocalTransform{place});

    Array<ecs::ComponentId> had;
    for (const JsonMember& member : json["components"].members()) {
        const ComponentTypes::Type* type = m_types.find(member.key);
        if (!type || type->id == ecs::componentId<Saved>()) {
            if (!type) warn("", String::format("there is no component '%s' any more", String(member.key).cStr()));
            continue;
        }
        const ecs::ComponentInfo& info = type->info();
        void* const component = ComponentText::allocate(info);
        info.construct(component);
        const u32 version = static_cast<u32>(clamp<i64>(json["versions"][member.key].asInt(1), 1, 0x7FFFFFFF));
        ComponentText::read(member.value, *type, version, component, nullptr, &m_assets, [&](Entity& entity, String& id) { entity = finder.find(id.view()); },
                            [&](const String& message) { warn(type->name.cStr(), message); });
        m_world->addComponent(w.entity, type->id, component);
        ComponentText::free(info, component);
        had.push(type->id);
    }
    for (const UniquePtr<ComponentTypes::Type>& type : m_types.all()) {
        bool keep = type->id == ecs::componentId<Saved>() || !m_world->hasComponent(w.entity, type->id) || ComponentText::isMade(*m_world, w.entity, *type);
        for (const ecs::ComponentId id : had) keep = keep || id == type->id;
        if (!keep) m_world->removeComponent(w.entity, type->id);
    }
    if (const RigidBody* rigid = m_world->get<RigidBody>(w.entity)) {
        if (const physics::BodyId id = m_bodies.bodyOf(w.entity); m_physics.alive(id)) {
            m_physics.setVelocity(id, rigid->velocity);
            m_physics.setAngularVelocity(id, rigid->angularVelocity);
        }
    }
    if (const RigidBody2D* rigid = m_world->get<RigidBody2D>(w.entity)) {
        if (const physics::BodyId id = m_bodies.body2DOf(w.entity); m_physics2D.alive(id)) m_physics2D.setVelocity(id, rigid->desc.velocity, rigid->desc.angularVelocity);
    }
}

} // namespace nt::runtime
