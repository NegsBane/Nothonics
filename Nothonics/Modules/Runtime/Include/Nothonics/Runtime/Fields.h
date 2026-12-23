#pragma once

// How components are read from and written to texts (SceneFile.h). One function describes a component for both:
//
//   struct Door { f32 angle = 0.0f; String key; Entity frame; asset::AssetHandle<audio::Sound> creak; };
//   engine.components().add<Door>("Door", [](Fields& f, Door& door) {
//       f("angle", door.angle);
//       f("key", door.key);
//       f("frame", door.frame);
//       f("creak", door.creak);
//   });
//
// Types with reflection (NT_REFLECT_STRUCT_BEGIN) need no function. Members that a file does not have keep their defaults,
// and those that have them are not written.
//
// When a component changes, older files stay readable:
//   f.renamed("degrees", "angle");                                  // a member was called "degrees" before
//   if (f.reading() && f.version() < 2) door.angle *= kDegreesToRadians;   // add<Door>("Door", describe, 2)
//   engine.components().rename("Gate", "Door");                     // the component itself was called "Gate"

#include <Nothonics/Asset/AssetManager.h>
#include <Nothonics/Core/AssetText.h>
#include <Nothonics/Core/Json.h>
#include <Nothonics/Core/Name.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/ECS/ECS.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Math/Quaternion.h>
#include <Nothonics/Math/Vector.h>
#include <Nothonics/Runtime/Data.h>

namespace nt::runtime {

// A member of a component while the game runs, for scripts and editors: see FieldVisitor.
struct FieldRef {
    enum class Kind : u8 {
        Bool, Int, UInt, Number, // 32 bits
        Text, Name,
        Numbers,   // `count` f32
        Color,     // LinearColor
        Rotation,  // Quat
        Entity,
        Choice,    // u32: which one of `names`
        Asset,     // const String: its path. Change it with `load`
        Data,
        Reflected, // of `type`
        List,      // of things that are not visited: only in texts
    };
    const char* name;
    Kind kind;
    void* value = nullptr;
    u32 count = 0;
    const char* const* names = nullptr;
    const TypeInfo* type = nullptr;
    const FunctionRef<void(StringView path)>* load = nullptr;
    StringView asset = {}; // of an Asset: the name of its type, "nt::runtime::Model"
    const FieldInfo* info = nullptr; // of types with reflection: its attributes, such as the range
};
// Sees every member that a component's function describes, one after the other. What it writes to them counts, if it says so.
class FieldVisitor {
public:
    virtual void field(const FieldRef& field) = 0;
    // Members in an object of their own. False: not interested.
    virtual bool enter(const char* group) = 0;
    virtual void leave() {}

protected:
    ~FieldVisitor() = default;
};

class Fields {
public:
    bool reading() const { return m_mode == Mode::Read || m_changes; }
    // Of the data that is read; when writing, the current one.
    u32 version() const { return m_version; }

    // Numbers, texts and flags. A list with one number for each part stands for a vector or color.
    void operator()(const char* name, bool& value);
    void operator()(const char* name, i32& value);
    void operator()(const char* name, u32& value);
    void operator()(const char* name, f32& value);
    void operator()(const char* name, String& value);
    void operator()(const char* name, Name& value);
    void operator()(const char* name, Vec2& value) { numbers(name, &value.x, 2, 2); }
    void operator()(const char* name, Vec3& value) { numbers(name, &value.x, 3, 3); }
    void operator()(const char* name, Vec4& value) { numbers(name, &value.x, 4, 4); }
    void operator()(const char* name, LinearColor& value) { numbers(name, &value.r, 4, 3); } // without alpha: 1
    // Four numbers, or three: degrees about x, y and z (first z, then x, then y: roll, pitch, yaw).
    void operator()(const char* name, Quat& value);
    // Another entity of the same scene, by its "id".
    void operator()(const char* name, ecs::Entity& value);
    void operator()(const char* name, Data& value);
    // The path of an asset: "@Sounds/Creak.wav". Scenes are ready when their assets are.
    template <typename T>
    void operator()(const char* name, asset::AssetHandle<T>& value) {
        String path(m_mode == Mode::Write || m_mode == Mode::Visit ? value.path() : StringView());
        const AnyHandle handle{[](void* handle, StringView path, asset::LoadContext* context, asset::AssetManager* assets) {
                                   auto& h = *static_cast<asset::AssetHandle<T>*>(handle);
                                   if (path.empty()) h.reset();
                                   else if (context) h = context->require<T>(path, false);
                                   else if (assets) h = assets->load<T>(path);
                               }, &value, typeName<T>()};
        asset(name, path, handle);
    }
    // Lists: of points, and of assets, where null stands for none.
    void operator()(const char* name, Array<Vec2>& points);
    template <typename T>
    void operator()(const char* name, Array<asset::AssetHandle<T>>& values) {
        if (m_mode == Mode::Read) {
            const JsonValue* json = member(name);
            if (!json) return;
            if (!json->isArray()) return wrong(name, "a list");
            values.clear();
            for (const JsonValue& item : json->items()) {
                asset::AssetHandle<T>& handle = values.emplace();
                const StringView path = assetReference(item);
                if (path.empty()) {
                    if (!item.isNull()) wrong(name, "a list of paths of assets, or null");
                } else if (m_context) {
                    handle = m_context->require<T>(path, false);
                } else if (m_assets) {
                    handle = m_assets->load<T>(path);
                }
            }
        } else if (m_mode == Mode::Visit) {
            visit({name, FieldRef::Kind::List});
        } else if (m_mode == Mode::Write && !values.empty()) {
            beginList(name);
            for (const asset::AssetHandle<T>& handle : values) listItem(handle.path());
            endList();
        }
    }
    // Enumerations and structures with reflection.
    template <typename T>
        requires Reflected<T>
    void operator()(const char* name, T& value) {
        reflected(name, &value, typeOf<T>());
    }
    // An enumeration without reflection: the names of its values from 0 on.
    template <typename T, u32 N>
    void choice(const char* name, T& value, const char* const (&names)[N]) {
        u32 number = static_cast<u32>(value);
        choose(name, number, names, N, &value);
        value = static_cast<T>(number);
    }
    // Members in an object of their own.
    template <typename F>
    void group(const char* name, F&& inside) {
        if (!enter(name)) return;
        inside(*this);
        leave();
    }
    // A list of objects.
    template <typename T, typename F>
    void list(const char* name, Array<T>& values, F&& each) {
        if (m_mode == Mode::Read) {
            const JsonValue* json = member(name);
            if (!json) return;
            if (!json->isArray()) return wrong(name, "a list");
            values.clear();
            for (u32 i = 0; i < json->size(); ++i) {
                enterItem((*json)[i]);
                each(*this, values.emplace());
                leave();
            }
            return;
        }
        if (m_mode == Mode::Visit) return visit({name, FieldRef::Kind::List});
        if (values.empty()) return;
        if (m_mode == Mode::Write) beginList(name);
        for (T& value : values) {
            const T fresh{};
            enterItem(&value, &fresh, sizeof(T));
            each(*this, value);
            leave();
        }
        if (m_mode == Mode::Write) endList();
    }

    // What to compare with from here on, for members of `object`, if that is not a default constructed component.
    template <typename T>
    void defaults(const T& fresh, T& object) {
        m_levels.back().object = reinterpret_cast<const u8*>(&object);
        m_levels.back().fresh = reinterpret_cast<const u8*>(&fresh);
        m_levels.back().size = sizeof(T);
    }

    void renamed(const char* before, const char* now);
    // For the log: the component is still made.
    void warn(String message);

private:
    friend struct ComponentText;
    enum class Mode : u8 { Read, Write, Entities, Visit };
    struct AnyHandle {
        void (*load)(void* handle, StringView path, asset::LoadContext* context, asset::AssetManager* assets);
        void* handle;
        StringView type;
    };
    struct Level {
        // Reading
        const JsonValue* json = nullptr;
        Array<bool> used;
        // Writing
        const u8* object = nullptr; // members in here have their default at the same place in `fresh`
        const u8* fresh = nullptr;
        usize size = 0;
        const char* name = nullptr; // of an object that is only begun when something is in it
        bool begun = false;
    };
    struct Rename {
        const char *before, *now;
    };

    const JsonValue* member(StringView name);
    Data dataOf(const JsonValue& json, const char* name);
    void write(const char* name, const Data& data);
    void eachEntity(Data& data);
    bool isDefault(const void* value, usize size) const;
    void begin(); // the objects around
    void key(const char* name);
    void numbers(const char* name, f32* values, u32 count, u32 least);
    void asset(const char* name, const String& path, const AnyHandle& handle);
    void reflected(const char* name, void* value, const TypeInfo& type, const FieldInfo* info = nullptr);
    void visit(FieldRef field);
    void choose(const char* name, u32& value, const char* const* names, u32 count, const void* where);
    bool enter(const char* name);
    void enterItem(const JsonValue& json);
    void enterItem(const void* object, const void* fresh, usize size);
    void leave();
    void beginList(const char* name);
    void endList();
    void listItem(StringView path);
    void wrong(const char* name, const char* expected);

    Mode m_mode = Mode::Read;
    bool m_changes = false; // while visiting
    FieldVisitor* m_visitor = nullptr;
    const FieldInfo* m_info = nullptr; // of the member being visited
    u32 m_version = 1;
    Array<Level> m_levels;
    Array<Rename> m_renames;
    JsonWriter* m_writer = nullptr;
    asset::LoadContext* m_context = nullptr;
    asset::AssetManager* m_assets = nullptr;
    FunctionRef<void(ecs::Entity& entity, String& id)>* m_entities = nullptr; // from one to the other
    FunctionRef<void(String message)>* m_warn = nullptr;
};

// The components that scenes can have. Engine::components() knows those of the engine; see ComponentTypes.cpp for their
// names and members. Add the game's before the first scene is loaded.
class ComponentTypes {
public:
    template <typename T>
    void add(StringView name, void (*describe)(Fields&, T&), u32 version = 1) {
        Type type;
        type.describe = [](void (*function)(), Fields& fields, void* component) { reinterpret_cast<void (*)(Fields&, T&)>(function)(fields, *static_cast<T*>(component)); };
        type.function = reinterpret_cast<void (*)()>(describe);
        add<T>(name, move(type), version);
    }
    template <typename T>
        requires Reflected<T>
    void add(StringView name, u32 version = 1) {
        add<T>(name, Type(), version);
    }
    void rename(StringView before, StringView now) { m_renames.push({String(before), String(now)}); }

    struct Type {
        String name;
        u32 version = 1;
        ecs::ComponentId id = ecs::kInvalidComponent;
        void (*describe)(void (*function)(), Fields& fields, void* component) = nullptr; // null: by reflection
        void (*function)() = nullptr;

        const ecs::ComponentInfo& info() const { return ecs::componentInfo(id); }
    };
    const Type* find(StringView name) const; // or an earlier name
    const Type* find(ecs::ComponentId id) const;
    const Array<UniquePtr<Type>>& all() const { return m_types; }

private:
    template <typename T>
    void add(StringView name, Type&& type, u32 version) {
        static_assert(requires(const T& t) { T(t); T(); }, "Components in scenes are copied for each entity");
        type.name = name;
        type.version = version;
        type.id = ecs::componentId<T>();
        addType(move(type));
    }
    void addType(Type&& type);
    struct Rename {
        String before, now;
    };
    Array<UniquePtr<Type>> m_types;
    Array<Rename> m_renames;
};

// Adds those of the engine.
void addEngineComponents(ComponentTypes& types);

} // namespace nt::runtime
