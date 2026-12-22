#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/ECS/CommandBuffer.h>
#include <Nothonics/ECS/Hierarchy.h>

namespace nt::ecs {

namespace {
constexpr usize kBlockBytes = 16 * 1024;
}

CommandBuffer::~CommandBuffer() {
    clear();
    while (m_blocks) {
        Block* next = m_blocks->next;
        heapAllocator().deallocate(m_blocks, alignUp(sizeof(Block), 64) + m_blocks->capacity, 64);
        m_blocks = next;
    }
}

void* CommandBuffer::allocate(usize size, usize alignment) {
    // (called with m_lock held)
    const usize alignedHeader = alignUp(sizeof(Block), 64);
    if (m_blocks) {
        u8* base = reinterpret_cast<u8*>(m_blocks) + alignedHeader;
        const usize start = alignUp(reinterpret_cast<uptr>(base + m_blocks->used), alignment) - reinterpret_cast<uptr>(base);
        if (start + size <= m_blocks->capacity) {
            m_blocks->used = start + size;
            return base + start;
        }
    }
    const usize capacity = size + alignment > kBlockBytes ? size + alignment : kBlockBytes;
    Block* block = static_cast<Block*>(heapAllocator().allocate(alignedHeader + capacity, 64));
    block->next = m_blocks;
    block->used = 0;
    block->capacity = capacity;
    m_blocks = block;
    u8* base = reinterpret_cast<u8*>(block) + alignedHeader;
    const usize start = alignUp(reinterpret_cast<uptr>(base), alignment) - reinterpret_cast<uptr>(base);
    block->used = start + size;
    return base + start;
}

void CommandBuffer::record(Type type, Entity entity, Entity other, ComponentId component, void* value) {
    SpinLockGuard guard(m_lock);
    m_commands.push(Command{type, entity, other, component, value});
}

Entity CommandBuffer::create() {
    const Entity entity = m_world->reserve();
    record(Type::Create, entity, Entity::null(), kInvalidComponent, nullptr);
    return entity;
}

void CommandBuffer::destroy(Entity entity) { record(Type::Destroy, entity, Entity::null(), kInvalidComponent, nullptr); }
void CommandBuffer::destroyRecursive(Entity entity) {
    record(Type::DestroyRecursive, entity, Entity::null(), kInvalidComponent, nullptr);
}
void CommandBuffer::setParent(Entity child, Entity parent) { record(Type::SetParent, child, parent, kInvalidComponent, nullptr); }
void CommandBuffer::removeParent(Entity child) { record(Type::RemoveParent, child, Entity::null(), kInvalidComponent, nullptr); }

Entity CommandBuffer::instantiate(Entity prefab) {
    const Entity root = m_world->reserve();
    record(Type::Instantiate, root, prefab, kInvalidComponent, nullptr);
    return root;
}

void CommandBuffer::addRaw(Entity entity, ComponentId id, void* value) {
    const ComponentInfo& info = componentInfo(id);
    void* stored = nullptr;
    {
        SpinLockGuard guard(m_lock);
        if (info.size > 0) {
            stored = allocate(info.size, info.alignment);
            info.move(stored, value);
        }
        m_commands.push(Command{Type::Add, entity, Entity::null(), id, stored});
    }
}

void CommandBuffer::apply() {
    // Commands may record more commands into this buffer (through callbacks), so take the list.
    Array<Command> commands;
    {
        SpinLockGuard guard(m_lock);
        commands = nt::move(m_commands);
        m_commands = Array<Command>();
    }
    World& world = *m_world;
    for (Command& command : commands) {
        switch (command.type) {
        case Type::Create: world.createReserved(command.entity); break;
        case Type::Destroy: world.destroy(command.entity); break;
        case Type::DestroyRecursive: world.destroyRecursive(command.entity); break;
        case Type::Add:
            world.addComponent(command.entity, command.component, command.value);
            if (command.value) componentInfo(command.component).destruct(command.value);
            command.value = nullptr;
            break;
        case Type::Remove: world.removeComponent(command.entity, command.component); break;
        case Type::SetParent: nt::ecs::setParent(world, command.entity, command.other); break;
        case Type::RemoveParent: nt::ecs::removeParent(world, command.entity); break;
        case Type::Instantiate: world.instantiate(command.other, command.entity); break;
        }
    }
    // Reset the arena (values were consumed above); keep one block for reuse.
    SpinLockGuard guard(m_lock);
    if (m_commands.empty() && m_blocks) {
        while (Block* doomed = m_blocks->next) {
            m_blocks->next = doomed->next;
            heapAllocator().deallocate(doomed, alignUp(sizeof(Block), 64) + doomed->capacity, 64);
        }
        m_blocks->used = 0;
    }
}

void CommandBuffer::clear() {
    SpinLockGuard guard(m_lock);
    for (const Command& command : m_commands) {
        if (command.type == Type::Add && command.value) componentInfo(command.component).destruct(command.value);
        if ((command.type == Type::Create || command.type == Type::Instantiate) && m_world->alive(command.entity)) {
            // A reserved entity that will never be created: release its id.
            m_world->destroy(command.entity);
        }
    }
    m_commands.clear();
    if (m_blocks) m_blocks->used = 0;
}

} // namespace nt::ecs
