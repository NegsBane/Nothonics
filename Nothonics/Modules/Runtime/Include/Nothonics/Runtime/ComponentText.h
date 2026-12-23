#pragma once

#include <Nothonics/Runtime/Assets.h>
#include <Nothonics/Runtime/SceneFile.h>

namespace nt::runtime {

// One component as a JSON object: for scenes and saved games, and for editors.
struct ComponentText {
    using Problem = FunctionRef<void(String message)>;
    using EntityIds = FunctionRef<void(Entity& entity, String& id)>; // from one to the other

    static void* allocate(const ecs::ComponentInfo& info);
    static void free(const ecs::ComponentInfo& info, void* component);
    static void describe(const ComponentTypes::Type& type, Fields& f, void* component);
    // `component` keeps what the text does not have. `context` or `assets`: where assets come from.
    static void read(const JsonValue& json, const ComponentTypes::Type& type, u32 version, void* component, asset::LoadContext* context, asset::AssetManager* assets, EntityIds entities, Problem problem);
    // `all`: also members that have their default values. `usual`: what to compare with instead of a fresh component.
    static void write(JsonWriter& json, const ComponentTypes::Type& type, void* component, EntityIds ids, Problem problem, bool all = false, const void* usual = nullptr);
    // The same for anything that is described by a function
    using Description = FunctionRef<void(Fields& f)>;
    static void read(const JsonValue& json, Description describe, asset::AssetManager* assets, EntityIds entities, Problem problem);
    static void write(JsonWriter& json, Description describe, EntityIds ids, Problem problem);
    // For what changes members, `changes` is true.
    static void visit(const ComponentTypes::Type& type, void* component, FieldVisitor& visitor, bool changes, asset::AssetManager* assets, Problem problem);
    static void eachEntity(const ComponentTypes::Type& type, void* component, EntityIds entities);

    // An entity's place: "position", "rotation" and "scale", where they are not the usual ones
    static void writePlace(JsonWriter& json, const Transform& place);
    static void readPlace(const JsonValue& json, Transform& place, Problem problem);
    // Another component of the entity makes it.
    static bool isMade(const ecs::World& world, Entity entity, const ComponentTypes::Type& type);
    // By the assets of the entity above it.
    static bool isMade(const ecs::World& world, Entity entity) { return world.has<ModelInstance>(entity) || world.has<SceneInstance>(entity); }
};

} // namespace nt::runtime
