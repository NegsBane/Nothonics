#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/ECS/World.h>

// World serialization: entities with their reflected (or custom-serialized) components, and
// resources, in a compact binary form.
//
// Each component type is stored with a schema (field names and kinds), so a saved world still
// loads after types change: fields are matched by name, new fields keep their defaults, removed
// fields and unknown component types are skipped. Entity references inside components (such as
// Parent) are remapped to the loaded entities. Children lists are rebuilt from Parent.
// Non-reflected components without custom save functions are not saved.
namespace nt::ecs {

// Appends the world to `out`.
void saveWorld(const World& world, Array<u8>& out);
// Adds the saved entities and resources to `world` (existing entities stay). Returns false if
// the data is not a saved world or is damaged (the world may then hold part of it).
bool loadWorld(World& world, Span<const u8> data);

} // namespace nt::ecs
