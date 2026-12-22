#pragma once

#include <Nothonics/ECS/CommandBuffer.h>

// Systems and their schedule.
//
// A system is a function plus the components and resources it reads and writes (its query and
// resource declarations). A Schedule runs its systems once per call, in parallel on the job system
// wherever their access does not conflict: two systems conflict if one writes something the other
// reads or writes. Conflicting systems keep their registration order. Each system gets its own
// command buffer, applied (in registration order) after all systems have run, so structural
// changes are deterministic.
//
//   Schedule schedule;
//   schedule.add(SystemDesc{"move", &moveSystem}.query(QueryDesc().write<Position>().read<Velocity>()));
//   schedule.add(SystemDesc{"damage", &damageSystem}.query(QueryDesc().write<Health>()).readsResource<Rules>());
//   every frame: schedule.run(world, dt); world.update();
namespace nt::ecs {

struct SystemContext {
    World& world;
    Query& query;            // the system's query (empty if it declared none)
    CommandBuffer& commands; // deferred structural changes
    f64 deltaSeconds;
    u32 lastRunTick;         // the tick the system last ran at (its query's change filters use it)
    void* user;
};

using SystemFunction = void (*)(SystemContext& context);

struct SystemDesc {
    SystemDesc() = default;
    SystemDesc(const char* systemName, SystemFunction systemFunction, void* userData = nullptr)
        : name(systemName), function(systemFunction), user(userData) {}

    const char* name = "system";
    SystemFunction function = nullptr;
    void* user = nullptr;
    QueryDesc access;               // the system's query and component access
    ComponentMask resourceReads;
    ComponentMask resourceWrites;
    bool exclusive = false;         // runs alone, with direct world access (structural changes allowed)
    bool mainThreadOnly = false;

    SystemDesc& query(const QueryDesc& desc) { access = desc; return *this; }
    template <typename T> SystemDesc& readsResource() { resourceReads.set(componentId<T>()); return *this; }
    template <typename T> SystemDesc& writesResource() { resourceWrites.set(componentId<T>()); return *this; }
    // Extra component access beyond the query (for example get<T> on other entities).
    template <typename T> SystemDesc& reads() { access.read<T>(); return *this; }
    template <typename T> SystemDesc& writes() { access.optionalWrite<T>(); return *this; }
    SystemDesc& setExclusive() { exclusive = true; return *this; }
    SystemDesc& onMainThread() { mainThreadOnly = true; return *this; }
};

// Whether two systems may not run at the same time.
bool systemsConflict(const SystemDesc& a, const SystemDesc& b);

class Schedule {
public:
    Schedule() = default;
    ~Schedule();
    Schedule(const Schedule&) = delete;
    Schedule& operator=(const Schedule&) = delete;

    void add(const SystemDesc& system);
    void clear(); // removes every system; the schedule can then be used with another world
    u32 systemCount() const { return m_systems.size(); }
    const SystemDesc& system(u32 index) const { return m_systems[index]->desc; }

    // Runs every system once; parallel unless `parallel` is false (then strictly in order).
    void run(World& world, f64 deltaSeconds = 0.0, bool parallel = true);

private:
    struct Entry {
        SystemDesc desc;
        Query query;
        CommandBuffer* commands = nullptr;
        u32 lastRunTick = 0;
        Schedule* schedule = nullptr;
        World* world = nullptr;
        f64 deltaSeconds = 0.0;
    };
    static void runEntry(void* data);
    void bind(World& world);

    Array<Entry*> m_systems;
    World* m_world = nullptr;
    void* m_graph = nullptr; // jobs::TaskGraph, rebuilt when systems change
    bool m_graphDirty = true;
};

} // namespace nt::ecs
