#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/Atomic.h>
#include <Nothonics/ECS/Component.h>

namespace nt::ecs {
namespace {
// Constant-initialized, so registration works from static constructors in any order.
constinit ComponentInfo g_components[kMaxComponentTypes] = {};
constinit u32 g_count = 0;
constinit SpinLock g_lock;
} // namespace

namespace detail {

ComponentId registerComponentType(const ComponentInfo& info) {
    SpinLockGuard guard(g_lock);
    for (u32 i = 0; i < g_count; ++i) {
        if (g_components[i].typeId == info.typeId) {
            return i; // registered already (for example by another thread)
        }
    }
    NT_ASSERT(g_count < kMaxComponentTypes, "too many component types");
    const ComponentId id = g_count++;
    g_components[id] = info;
    g_components[id].id = id;
    return id;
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
