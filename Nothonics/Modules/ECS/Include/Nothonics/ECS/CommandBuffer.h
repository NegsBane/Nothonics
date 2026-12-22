#pragma once

#include <Nothonics/ECS/World.h>

// Deferred structural changes. Record them while iterating or from parallel systems, then
// World::apply performs them in order. Safe to record into from several threads (the order
// between threads is then whatever happened first).
//
//   CommandBuffer commands(world);
//   query.each<const Health>([&](Entity e, const Health& h) { if (h.value <= 0) commands.destroy(e); });
//   Entity spark = commands.create();     // usable at once: add components to it below
//   commands.add(spark, Lifetime{0.5f});
//   world.apply(commands);
namespace nt::ecs {

class CommandBuffer {
public:
    explicit CommandBuffer(World& world) : m_world(&world) {}
    ~CommandBuffer();
    CommandBuffer(const CommandBuffer&) = delete;
    CommandBuffer& operator=(const CommandBuffer&) = delete;

    // Reserves the entity now (the id is valid immediately); it is created when applied.
    Entity create();
    void destroy(Entity entity);
    void destroyRecursive(Entity entity);
    template <typename T>
    void add(Entity entity, T value = T()) {
        addRaw(entity, componentId<T>(), &value);
    }
    template <typename T>
    void remove(Entity entity) {
        record(Type::Remove, entity, Entity::null(), componentId<T>(), nullptr);
    }
    void setParent(Entity child, Entity parent);
    void removeParent(Entity child);
    // Instantiates a prefab when applied; returns the (reserved) root of the copy.
    Entity instantiate(Entity prefab);
    // Moves a copy of `value` (moved from) into the buffer.
    void addRaw(Entity entity, ComponentId id, void* value);

    bool empty() const { return m_commands.empty(); }
    u32 size() const { return m_commands.size(); }
    World& world() const { return *m_world; }
    // Discards every recorded command (destroying stored values).
    void clear();

private:
    friend class World;
    enum class Type : u8 { Create, Destroy, DestroyRecursive, Add, Remove, SetParent, RemoveParent, Instantiate };
    struct Command {
        Type type;
        Entity entity;
        Entity other;
        ComponentId component;
        void* value; // Add: the component, stored in the arena
    };
    void record(Type type, Entity entity, Entity other, ComponentId component, void* value);
    void* allocate(usize size, usize alignment);
    void apply(); // called by World::apply

    World* m_world;
    SpinLock m_lock;
    Array<Command> m_commands;
    // Component values live in arena blocks that never move (some types are not safe to memcpy).
    struct Block {
        Block* next;
        usize used;
        usize capacity;
    };
    Block* m_blocks = nullptr;
};

} // namespace nt::ecs
