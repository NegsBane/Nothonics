#include <Nothonics/ECS/Hierarchy.h>

namespace nt::ecs {

namespace {
void removeFromChildren(World& world, Entity parent, Entity child) {
    Children* children = world.getMut<Children>(parent);
    if (!children) return;
    for (u32 i = 0; i < children->entities.size(); ++i) {
        if (children->entities[i] == child) {
            for (u32 j = i + 1; j < children->entities.size(); ++j) children->entities[j - 1] = children->entities[j];
            children->entities.pop();
            break;
        }
    }
    if (children->entities.empty()) world.remove<Children>(parent);
}
} // namespace

Entity parentOf(const World& world, Entity entity) {
    const Parent* parent = world.get<Parent>(entity);
    return parent ? parent->entity : Entity::null();
}

Span<const Entity> childrenOf(const World& world, Entity entity) {
    const Children* children = world.get<Children>(entity);
    return children ? Span<const Entity>(children->entities.data(), children->entities.size()) : Span<const Entity>();
}

bool isDescendant(const World& world, Entity entity, Entity ancestor) {
    Entity current = parentOf(world, entity);
    for (u32 depth = 0; !current.isNull() && depth < 100000; ++depth) {
        if (current == ancestor) return true;
        current = parentOf(world, current);
    }
    return false;
}

bool setParent(World& world, Entity child, Entity parent) {
    if (parent.isNull() && world.alive(child)) return removeParent(world, child), true;
    if (!world.alive(child) || !world.alive(parent) || child == parent || isDescendant(world, parent, child)) {
        return false;
    }
    const Entity previous = parentOf(world, child);
    if (previous == parent) return true;
    if (!previous.isNull()) removeFromChildren(world, previous, child);
    world.add(child, Parent{parent});
    Children* children = world.getMut<Children>(parent);
    if (!children) children = &world.add(parent, Children());
    children->entities.push(child);
    return true;
}

void removeParent(World& world, Entity child) {
    const Entity parent = parentOf(world, child);
    if (parent.isNull()) return;
    if (world.alive(parent)) removeFromChildren(world, parent, child);
    world.remove<Parent>(child);
}

void rebuildChildren(World& world) {
    Array<Entity> withChildren;
    world.query(QueryDesc().with<Children>()).each<>([&](Entity e) { withChildren.push(e); });
    for (Entity e : withChildren) world.remove<Children>(e);
    // In entity index order: for a loaded world that is the saved order (parents before children,
    // siblings in order), so sibling order survives a save and load.
    Array<Entity> ordered;
    world.allEntities(ordered);
    for (u32 i = 1; i < ordered.size(); ++i) {
        const Entity value = ordered[i];
        u32 j = i;
        while (j > 0 && ordered[j - 1].index > value.index) {
            ordered[j] = ordered[j - 1];
            --j;
        }
        ordered[j] = value;
    }
    for (Entity e : ordered) {
        const Parent* parent = world.get<Parent>(e);
        if (!parent) continue;
        if (!world.alive(parent->entity)) {
            world.remove<Parent>(e);
            continue;
        }
        Children* children = world.getMut<Children>(parent->entity);
        if (!children) children = &world.add(parent->entity, Children());
        children->entities.push(e);
    }
}

} // namespace nt::ecs
