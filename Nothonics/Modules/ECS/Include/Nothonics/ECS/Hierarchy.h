#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/ECS/World.h>

// Parent / child relationships. A child has a Parent component; a parent has a Children
// component listing its children in order. Use these functions (or the CommandBuffer versions)
// rather than editing the components, so both sides stay consistent.
namespace nt::ecs {

struct Parent {
    Entity entity;
};

struct Children {
    Array<Entity> entities;
};

// Makes `child` a child of `parent` (appended last), detaching it from any previous parent.
// Refuses (returns false) if that would create a cycle or either entity is dead. Without a parent (null) it is one no more.
bool setParent(World& world, Entity child, Entity parent);
void removeParent(World& world, Entity child);
Entity parentOf(const World& world, Entity entity);
Span<const Entity> childrenOf(const World& world, Entity entity);
// True if `ancestor` is `entity`'s parent, grandparent, ...
bool isDescendant(const World& world, Entity entity, Entity ancestor);
// Recreates every Children component from the Parent components (after loading a world).
void rebuildChildren(World& world);

} // namespace nt::ecs

NT_REFLECT_STRUCT_BEGIN(nt::ecs::Parent)
NT_REFLECT_FIELD(entity)
NT_REFLECT_STRUCT_END()
