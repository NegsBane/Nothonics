#pragma once

#include <Nothonics/Core/BinaryStream.h>
#include <Nothonics/Core/New.h>
#include <Nothonics/Core/Reflection.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Core/TypeId.h>
#include <Nothonics/Core/TypeTraits.h>
#include <Nothonics/Core/Utility.h>

// Entities and component types.
namespace nt::ecs {

// An entity: an index into the world's entity table plus a generation that changes each time
// the index is reused, so a stale handle never refers to a newer entity.
struct Entity {
    u32 index = kMaxU32;
    u32 generation = 0;

    static constexpr Entity null() { return {}; }
    constexpr bool isNull() const { return index == kMaxU32; }
    constexpr u64 bits() const { return (static_cast<u64>(generation) << 32) | index; }
    friend constexpr bool operator==(Entity, Entity) = default;
};

using ComponentId = u32;
inline constexpr u32 kMaxComponentTypes = 1024;
inline constexpr ComponentId kInvalidComponent = kMaxU32;

// A set of component ids.
struct ComponentMask {
    u64 words[kMaxComponentTypes / 64] = {};

    constexpr void set(ComponentId id) { words[id >> 6] |= 1ull << (id & 63); }
    constexpr void reset(ComponentId id) { words[id >> 6] &= ~(1ull << (id & 63)); }
    constexpr bool test(ComponentId id) const { return (words[id >> 6] >> (id & 63)) & 1u; }
    constexpr bool containsAll(const ComponentMask& other) const {
        for (u32 i = 0; i < kMaxComponentTypes / 64; ++i) {
            if ((words[i] & other.words[i]) != other.words[i]) return false;
        }
        return true;
    }
    constexpr bool intersects(const ComponentMask& other) const {
        for (u32 i = 0; i < kMaxComponentTypes / 64; ++i) {
            if (words[i] & other.words[i]) return true;
        }
        return false;
    }
    constexpr bool empty() const {
        for (u64 word : words) {
            if (word) return false;
        }
        return true;
    }
    constexpr void merge(const ComponentMask& other) {
        for (u32 i = 0; i < kMaxComponentTypes / 64; ++i) words[i] |= other.words[i];
    }
    friend constexpr bool operator==(const ComponentMask&, const ComponentMask&) = default;
};

// Everything the world needs to store, move, copy and save a component type, without templates.
struct ComponentInfo {
    ComponentId id = kInvalidComponent;
    TypeId typeId;
    StringView name;
    u32 size = 0; // 0 for tags (empty types): they have no storage
    u32 alignment = 1;
    bool trivial = false; // memcpy can move and copy it; no destructor
    void (*construct)(void* destination) = nullptr; // default construction (null if not default-constructible)
    void (*destruct)(void* object) = nullptr;
    // Move-constructs `destination` from `source`, then destroys `source` (relocation).
    void (*relocate)(void* destination, void* source) = nullptr;
    // Move-constructs `destination` from `source`, leaving `source` to its owner.
    void (*move)(void* destination, void* source) = nullptr;
    void (*copy)(void* destination, const void* source) = nullptr; // null if not copyable
    const TypeInfo* reflection = nullptr; // set for reflected types: they are saved with the world
    // Optional custom serialization (for types reflection cannot describe).
    void (*save)(BinaryWriter& writer, const void* object) = nullptr;
    bool (*load)(BinaryReader& reader, void* object) = nullptr;
    bool serialized = true; // false: never written by world serialization
};

namespace detail {
ComponentId registerComponentType(const ComponentInfo& info);
// For code that is loaded again while the program runs. The hook is asked for the id when a known type is registered.
void setKnownTypeHook(ComponentId (*hook)(ComponentId known, const ComponentInfo& info));
// From now on the type is that of `info`: under the same id if its values have the same size and alignment, or a new one.
ComponentId replaceComponentType(ComponentId known, const ComponentInfo& info);

template <typename T>
ComponentInfo makeComponentInfo() {
    ComponentInfo info;
    info.typeId = typeIdOf<T>();
    info.name = typeName<T>();
    constexpr bool tag = __is_empty(T);
    info.size = tag ? 0 : sizeof(T);
    info.alignment = alignof(T);
    info.trivial = kIsTriviallyCopyable<T> && kIsTriviallyDestructible<T>;
    if constexpr (requires { T(); }) {
        info.construct = [](void* destination) { NT_PLACEMENT_NEW(destination) T(); };
    }
    info.destruct = [](void* object) { static_cast<T*>(object)->~T(); };
    info.move = [](void* destination, void* source) { NT_PLACEMENT_NEW(destination) T(nt::move(*static_cast<T*>(source))); };
    info.relocate = [](void* destination, void* source) {
        NT_PLACEMENT_NEW(destination) T(nt::move(*static_cast<T*>(source)));
        static_cast<T*>(source)->~T();
    };
    if constexpr (requires(const T& value) { T(value); }) {
        info.copy = [](void* destination, const void* source) { NT_PLACEMENT_NEW(destination) T(*static_cast<const T*>(source)); };
    }
    if constexpr (Reflected<T>) {
        info.reflection = &typeOf<T>();
    }
    return info;
}
} // namespace detail

// The id of component type T, registered on first use (ids are shared by every world).
template <typename T>
ComponentId componentId() {
    static const ComponentId id = detail::registerComponentType(detail::makeComponentInfo<RemoveCVRefT<T>>());
    return id;
}

const ComponentInfo& componentInfo(ComponentId id);
u32 componentTypeCount();
// The registered component with this name (as typeName gives it), or kInvalidComponent.
ComponentId findComponent(StringView name);

namespace detail {
void setComponentSerialization(ComponentId id, void (*save)(BinaryWriter&, const void*), bool (*load)(BinaryReader&, void*),
                               bool serialized);

template <typename T>
struct SerializationHooks {
    static inline void (*save)(BinaryWriter&, const T&) = nullptr;
    static inline bool (*load)(BinaryReader&, T&) = nullptr;
    static void saveThunk(BinaryWriter& writer, const void* object) { save(writer, *static_cast<const T*>(object)); }
    static bool loadThunk(BinaryReader& reader, void* object) { return load(reader, *static_cast<T*>(object)); }
};
} // namespace detail

// Gives a component type custom save/load functions (for types reflection cannot describe, such
// as ones holding arrays).
template <typename T>
void setComponentSerialization(void (*save)(BinaryWriter&, const T&), bool (*load)(BinaryReader&, T&)) {
    detail::SerializationHooks<T>::save = save;
    detail::SerializationHooks<T>::load = load;
    detail::setComponentSerialization(componentId<T>(), &detail::SerializationHooks<T>::saveThunk,
                                      &detail::SerializationHooks<T>::loadThunk, true);
}

// Leaves a component type out of world serialization (derived or runtime-only data).
template <typename T>
void excludeFromSerialization() {
    detail::setComponentSerialization(componentId<T>(), nullptr, nullptr, false);
}

// Marks an entity as a prefab: queries skip it (unless asked), and World::instantiate clones it.
struct Prefab {};

} // namespace nt::ecs

// Entity is reflected so that components holding entity references can be saved (the world
// serializer remaps them to the loaded entities).
NT_REFLECT_STRUCT_BEGIN(nt::ecs::Entity)
NT_REFLECT_FIELD(index)
NT_REFLECT_FIELD(generation)
NT_REFLECT_STRUCT_END()
