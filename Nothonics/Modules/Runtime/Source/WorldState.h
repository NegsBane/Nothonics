#pragma once

#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Runtime/SceneFile.h>

namespace nt::runtime {

class PhysicsSync;
struct WorldPosition;

// What has become of the entities with Saved: as a text for saved games, and for parts of the world while they are gone.
//
//   {"scenes": [{"scene": "||Levels/Harbor.scene", "gone": ["Crate[1]"], "entities": [
//        {"id": "Door", "parent": "||Levels/Harbor.scene", "rotation": [...], "components": {...}}]}],
//    "entities": [{"id": "player", ...}]}                                   // made by the game
//
// Entities refer to others with "scene|id|way": the way leads down from one with that id by names, "Arm/Hand[1]": the second
// Hand below Arm. Without a scene and id it starts at the name of one that has no parent.
class WorldState {
public:
    WorldState(ecs::World& world, const ComponentTypes& types, asset::AssetManager& assets, PhysicsSync& bodies, physics::World& physics, physics::World2D& physics2D, const WorldPosition& origin);

    void write(JsonWriter& json, Array<String>* warnings);
    void read(const JsonValue& json, Array<String>* warnings);
    // Before scenes at or below `root` go. What has been carried out of them stays, and belongs to the game from now on. With
    // `remember`, they are as they were when they come back.
    void leave(Entity root, bool remember);
    void forget() { m_records.clear(); }
    // From SceneSync: `root` has just been made for `owner`.
    void sceneMade(Entity owner, Entity root);
    void stop();
    Delegate<void(Entity entity, Data& state)> scriptState;
    Delegate<void(Fields& fields)> shared; // what belongs to no entity

private:
    struct Scene {
        Name key;
        Entity root;
        Array<Name> ids; // of all Saved that it had at first
    };
    struct Record {
        Name key;
        String text;
    };
    struct Part {
        Name key; // empty: made by the game
        const JsonValue* json;
    };
    struct Work {
        Entity entity;
        const JsonValue* json;
        bool top; // has a Saved
    };
    struct Finder;

    void collect(Array<Entity>& out); // all with Saved, those above others first
    void giveId(Entity entity);
    void noteId(StringView id);
    String referTo(Entity entity);
    Entity findRoot(StringView way, StringView& rest);
    void writeScene(JsonWriter& json, const Scene& scene, Span<const Entity> all, Entity under, Array<String>* warnings);
    void writeEntity(JsonWriter& json, Entity entity, bool top, bool inScene, Array<String>* warnings);
    void addChildren(Entity parent, const JsonValue& list, Array<Work>& work);
    void apply(Span<const Part> parts, bool everything, Array<String>* warnings);
    void applyEntity(const Work& work, Finder& finder, Array<String>* warnings);
    const Scene* liveScene(Name key) const;

    ecs::World* m_world;
    const ComponentTypes& m_types;
    asset::AssetManager& m_assets;
    PhysicsSync& m_bodies;
    physics::World& m_physics;
    physics::World2D& m_physics2D;
    const WorldPosition& m_origin;
    ecs::Query m_saved, m_tops;
    Array<Scene> m_scenes;
    Array<Record> m_records; // of scenes that are not there
    u32 m_lastId = 0;
};

} // namespace nt::runtime
