#pragma once

// Scenes and prefabs: entities with their components in a text, for levels, and for things that are used many times.
//
//   Street.scene:
//   {
//     "entities": [
//       {"name": "Ground", "scale": [50, 1, 50], "position": [0, -0.5, 0],
//        "components": {"Primitive": {"material": "@Materials/Stone.material"}, "Collider": {"shape": "Box", "halfExtents": [25, 0.5, 25]}}},
//       {"name": "Lamp", "prefab": "@Prefabs/Lamp.prefab", "position": [3, 0, 0], "rotation": [0, 90, 0],
//        "changes": {"Bulb": {"components": {"Light": {"intensity": 500}}, "remove": ["Sound"]}}},
//       {"id": 1, "name": "Car", "components": {"Model": {"model": "@Models/Car.glb"}, "RigidBody": {"mass": 900}},
//        "children": [{"name": "Radio", "position": [0, 1, 0], "components": {"Sound": {"sound": "@Sounds/Song.ogg"}}}]},
//       {"name": "Follower", "components": {"Follow": {"target": 1}}}
//     ]
//   }
//
//   engine.world().create(LocalTransform{}, SceneAsset{engine.assets().load<SceneData>("Street.scene")});
//
// - A prefab is a scene; both are SceneData. "prefab" puts one in the place of an entity: if it has one entity at the top, that
//   one is it, otherwise its entities are the children. "components" then changes or adds components, "remove" takes some
//   away, "changes" does both for the entities below, by their names: "Arm/Hand" is Hand below Arm.
// - "position", "rotation" (four numbers, or three angles in degrees) and "scale" (three numbers or one) are relative to the parent.
// - "id" is only needed for entities that others refer to: a number or a text. From outside a prefab, the entities in it
//   are "id/Arm/Hand".
// - Components and their members: ComponentTypes.cpp and Fields.h. What is not known is left out with a warning.
// - Saved scenes have "versions", those of their components, so that newer programs can read them.

#include <Nothonics/Runtime/Components.h>
#include <Nothonics/Runtime/Fields.h>

namespace nt::runtime {

class SceneData {
public:
    SceneData() = default;
    ~SceneData() { clear(); }
    SceneData(const SceneData&) = delete;
    SceneData& operator=(const SceneData&) = delete;

    // `load` reads prefabs. `assets`: where components get theirs from. Problems that do not stop it are added to `warnings`.
    bool read(Span<const u8> text, const ComponentTypes& types, FileLoader load, asset::AssetManager* assets, String* error = nullptr, Array<String>* warnings = nullptr);
    void clear();
    u32 entityCount() const { return m_items.size(); }

    // Makes its entities, any number of times. Returns the one at the top; if the scene has several, a new one above them.
    // `at` comes on top of its own place. `made`: all of them, parents first.
    ecs::Entity spawn(ecs::World& world, const Transform& at = {}, Array<ecs::Entity>* made = nullptr) const;

private:
    friend struct SceneReader;
    friend struct SceneLoader;
    struct Component {
        const ComponentTypes::Type* type = nullptr;
        void* data = nullptr;
    };
    struct Item {
        Name name;
        i32 parent = -1; // before this one in the list
        Transform local;
        Array<Component> components; // Entity members have the number of an item as their index
    };
    bool read(Span<const u8> text, const ComponentTypes& types, FileLoader load, asset::LoadContext* context, asset::AssetManager* assets, String* error, Array<String>* warnings);
    static void destroy(Component& component);
    Array<Item> m_items;
};

// Shows a scene or prefab: its entities appear below this one when it is ready, and are made anew when its file changes.
struct SceneAsset {
    asset::AssetHandle<SceneData> scene;
};
// On what SceneAsset has made: the entity at the top.
struct SceneInstance {};

// The text of a scene with these entities and those below them. What Models, SceneAssets and other components with assets have
// made is left out: they make it again. Entities from "prefab" are written as what they have become.
String writeScene(const ecs::World& world, Span<const ecs::Entity> roots, const ComponentTypes& types, Array<String>* warnings = nullptr);

} // namespace nt::runtime
