#pragma once

// Simple things to build with in a few lines: for prototypes, tests, and levels made by code.
//
//   WorldBuilder build(engine);
//   build.block({0, 5, 0}, {1, 1, 1}, build.paint(0xD08C4A), 20.0f);   // a crate of 20 kg
//
// Materials and meshes that are the same are made once. Colors are sRGB, sizes are whole ones, in meters.

#include <Nothonics/Runtime/Engine.h>

namespace nt::runtime {

class WorldBuilder {
public:
    WorldBuilder() = default;
    explicit WorldBuilder(Engine& engine) { start(engine); }
    void start(Engine& engine); // needs a GPU
    void stop(); // before the engine goes

    render::MaterialId paint(u32 srgb, f32 roughness = 0.6f, f32 metallic = 0.0f);
    render::MaterialId glow(u32 srgb, f32 nits);
    render::MeshId cube(Vec3 size) { return mesh(0, size); }
    render::MeshId sphere(f32 radius) { return mesh(1, {radius, 0, 0}); }
    render::MeshId capsule(f32 radius, f32 halfHeight) { return mesh(2, {radius, halfHeight, 0}); }
    render::MeshId cylinder(f32 radius, f32 height) { return mesh(3, {radius, height, 0}); }

    // Mass 0: does not move.
    Entity block(Vec3 at, Vec3 size, render::MaterialId material, f32 mass = 0.0f, Quat turned = {});
    Entity ball(Vec3 at, f32 radius, render::MaterialId material, f32 mass = 0.0f);
    Entity pill(Vec3 at, f32 radius, f32 halfHeight, render::MaterialId material, f32 mass = 0.0f, Quat turned = {});
    Entity thing(Vec3 at, physics::Shape shape, render::MeshId mesh, render::MaterialId material, f32 mass, Quat turned = {});
    Entity decor(Vec3 at, render::MeshId mesh, render::MaterialId material, Quat turned = {}); // only to see
    Entity beam(Vec3 from, Vec3 to, f32 radius, render::MaterialId material); // a round one, only to see: ropes, axles, poles
    // Instead of a sky: light of these strengths from above and below, in cd/m^2. For rooms.
    void dimSky(Vec3 above, Vec3 below);

private:
    render::MeshId mesh(u32 kind, Vec3 size);
    struct MeshKey {
        u32 kind;
        Vec3 size;
        render::MeshId id;
    };
    struct PaintKey {
        u32 color;
        f32 roughness, metallic, nits;
        render::MaterialId id;
    };
    Engine* m_engine = nullptr;
    Array<MeshKey> m_meshes;
    Array<PaintKey> m_paints;
};

} // namespace nt::runtime
