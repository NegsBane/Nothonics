#pragma once

#include <Nothonics/Runtime/Engine.h>

namespace nt::runtime {

// Whether a camera counts: in a world that is edited, only those of the editor.
inline bool draws(const ecs::World& world, Entity camera) {
    const EngineResource* resource = world.resource<EngineResource>();
    return !resource || !resource->engine || !resource->engine->editing() || world.has<EditorCamera>(camera);
}

} // namespace nt::runtime
