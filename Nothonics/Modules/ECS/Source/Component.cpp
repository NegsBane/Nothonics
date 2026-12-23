#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/ECS/Component.h>

namespace nt::ecs {
namespace {
// Constant-initialized, so registration works from static constructors in any order.
constinit ComponentInfo g_components[kMaxComponentTypes] = {};
constinit u32 g_count = 0;
constinit SpinLock g_lock;
constinit ComponentId (*g_hook)(ComponentId, const ComponentInfo&) = nullptr;

ComponentId addType(const ComponentInfo& info) { // with the lock
    NT_ASSERT(g_count < kMaxComponentTypes, "too many component types");
    const ComponentId id = g_count++;
    g_components[id] = info;
    g_components[id].id = id;
    return id;
}
} // namespace

namespace detail {

ComponentId registerComponentType(const ComponentInfo& info) {
    ComponentId known = kInvalidComponent;
    {
        SpinLockGuard guard(g_lock);
        for (u32 i = 0; i < g_count && known == kInvalidComponent; ++i) {
            if (g_components[i].typeId == info.typeId) known = i; // for example by another thread
        }
        if (known == kInvalidComponent) return addType(info);
    }
    if (g_hook) return g_hook(known, info);
    // Types are known by their names: those of unnamed namespaces in two files can be the same.
    const bool same = g_components[known].size == info.size && g_components[known].alignment == info.alignment;
    if (!same) NT_LOG_ERROR("ECS", "Two component types are called '%.*s': give one of them another name", static_cast<int>(info.name.size()), info.name.data());
    NT_ASSERT(same, "two component types have the same name");
    return known;
}

void setKnownTypeHook(ComponentId (*hook)(ComponentId, const ComponentInfo&)) { g_hook = hook; }

ComponentId replaceComponentType(ComponentId known, const ComponentInfo& info) {
    SpinLockGuard guard(g_lock);
    ComponentInfo& before = g_components[known];
    if (before.size == info.size && before.alignment == info.alignment) {
        before = info;
        before.id = known;
        return known;
    }
    before.typeId = {}; // is not found any more
    before.name = {};
    return addType(info);
}

void setComponentSerialization(ComponentId id, void (*save)(BinaryWriter&, const void*), bool (*load)(BinaryReader&, void*),
                               bool serialized) {
    SpinLockGuard guard(g_lock);
    g_components[id].save = save;
    g_components[id].load = load;
    g_components[id].serialized = serialized;
}

} // namespace detail

const ComponentInfo& componentInfo(ComponentId id) { return g_components[id]; }

u32 componentTypeCount() { return g_count; }

ComponentId findComponent(StringView name) {
    for (u32 i = 0; i < g_count; ++i) {
        if (g_components[i].name == name) return i;
    }
    return kInvalidComponent;
}

} // namespace nt::ecs
