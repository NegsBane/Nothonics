#pragma once

#include "EntityTable.h"

#include <Nothonics/Gameplay/SaveGames.h>
#include <Nothonics/Runtime/Engine.h>

namespace nt::runtime {

enum class Callback : u8 {
    Start, Update, FixedUpdate, LateUpdate, Stop, Loaded, Reloaded,
    OnHit, OnPart, OnEnter, OnExit, OnArrive, OnUnreachable, OnAnimation, OnClick, OnChange, OnLevel,
    Count,
};
inline constexpr u32 kCallbackCount = static_cast<u32>(Callback::Count);

struct Scripts::Impl final : script::Host {
    enum class FileState : u8 { Loading, Ready, Failed };
    struct File {
        String path;
        asset::AssetHandle<ScriptFile> handle;
        u32 version = 0;
        script::Program* program = nullptr;
        script::Module* shared = nullptr; // for those that import it
        Array<File*> imports;
        FileState state = FileState::Loading;
        u32 stamp = 0; // another one after changes, also of imports
        u64 checked = 0;
        bool making = false;
    };
    struct Record {
        Entity entity;
        File* file = nullptr;
        u32 stamp = 0;
        script::Module* module = nullptr;
        script::Value functions[kCallbackCount];
        script::Value tasks[3]; // updates that wait: there is no other one before they are over
        Array<script::Value> initial; // of the variables, when they are simple: to see what has changed since then
        bool started = false, always = false, active = true;
    };
    // What a Host value is: a component, or a group of members in it
    struct Part {
        const ComponentTypes::Type* type = nullptr;
        Array<String> groups;
    };

    explicit Impl(Scripts& scripts, Engine& engine);
    ~Impl() override;

    // --- script::Host
    bool get(script::Vm& vm, const script::Value& object, StringView name, script::Value& value) override;
    bool set(script::Vm& vm, const script::Value& object, StringView name, const script::Value& value) override;
    void describe(const script::Value& value, String& out) override;
    void print(StringView text) override;
    void error(script::Module* owner, StringView message) override;

    // --- Files and entities
    File& fileOf(StringView path);
    FileState check(File& file);
    script::Module* import(File& file);
    void attach(Entity entity, const Script& component);
    void applyState(Record& record, const Data& state);
    void release(Record& record);
    void preload(const script::Value& value);
    bool prefabReady(StringView path);
    bool soundReady(StringView path);

    // --- Calls
    bool canRun(const Record& record) const { return record.module && record.active && world.alive(record.entity); }
    void call(Entity entity, Callback which, Span<const script::Value> args);
    void callUpdates(Callback which, u32 task, f64 delta, bool onlyAlways);
    void destroyLater(Entity entity) { gone.push(entity); }
    bool isGone(Entity entity) const;
    void destroyNow();
    void sendTo(Entity entity, StringView function, const script::Value& value);
    static String functionOf(StringView event); // "doorOpened": onDoorOpened

    // --- For the functions (ScriptApi.cpp)
    void defineFunctions();
    void addComponents(script::Call& call, Entity entity, script::Map& components, bool onlyComponents);
    bool addComponent(script::Call& call, Entity entity, const ComponentTypes::Type& type, const script::Value& fields);
    void place(script::Call& call, Entity entity, const script::Value& how);
    script::Value list(Span<const Entity> entities);
    u32 partOf(const ComponentTypes::Type* type, Span<const String> groups, StringView group);
    gameplay::SaveGames& saveGames();
    void write(JsonWriter& json, const script::Value& value, u32 depth = 0);
    script::Value read(const JsonValue& json);

    Scripts& scripts;
    Engine& engine;
    ecs::World& world;
    script::Vm vm;
    ecs::Query query;
    EntityTable<Record> records;
    HashMap<String, UniquePtr<File>> files;
    HashMap<String, asset::AssetHandle<SceneData>> prefabs;
    HashMap<String, asset::AssetHandle<audio::Sound>> sounds;
    Array<Part> parts;
    script::Map* game = nullptr;
    Array<Entity> gone; // at the end of the calls
    Delegate<void(StringView event, const script::Value& value)> listener;
    gameplay::SaveGames* saves = nullptr;
    UniquePtr<gameplay::SaveGames> ownSaves;
    ecs::EventCursor<CollisionEvent> hits;
    ecs::EventCursor<CollisionEvent2D> hits2D;
    ecs::EventCursor<NavEvent> arrivals;
    ecs::EventCursor<AnimationEvent> animations;
    ecs::EventCursor<LevelEvent> levels;
    u64 round = 0;
    u32 late = 0; // scripts with lateUpdate
    bool quit = false;
};

} // namespace nt::runtime
