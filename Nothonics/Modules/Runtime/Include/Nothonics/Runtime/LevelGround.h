#pragma once

// The ground of a level for navigation: what its colliders and terrain are made of, as triangles. For the editor, and for
// games whose levels are made while they run:
//
//   navigation::NavGeometry level;
//   collectGround(engine.world(), level);
//   navigation::NavMesh ground;
//   if (navigation::NavMeshBuilder(settings, level).build(ground)) world.create(NavSurface{&ground});

#include <Nothonics/Navigation/NavMeshBuilder.h>
#include <Nothonics/Runtime/Components.h>

namespace nt::runtime {

inline u8 oneArea(StringView) { return 0; }

struct GroundOptions {
    f32 detail = 0.5f; // meters between the points that are taken from terrain, at least
    // The area of what a Primitive's material stands for: "Materials/Water.material" is "Water". Empty name: it has none
    FunctionRef<u8(StringView material)> areaOf = &oneArea;
};
// Of all entities with a Collider that nothing moves: no RigidBody, or a static one. Also terrain, with the plants on it that
// have colliders. Triggers are no ground.
void collectGround(ecs::World& world, navigation::NavGeometry& out, const GroundOptions& options = {});

} // namespace nt::runtime
