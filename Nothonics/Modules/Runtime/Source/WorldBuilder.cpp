#include <Nothonics/Runtime/WorldBuilder.h>

#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::runtime {

using physics::Shape;

void WorldBuilder::start(Engine& engine) {
    stop();
    m_engine = &engine;
}

void WorldBuilder::stop() {
    m_meshes.clear();
    m_paints.clear();
    m_engine = nullptr;
}

render::MaterialId WorldBuilder::paint(u32 srgb, f32 roughness, f32 metallic) {
    for (const PaintKey& p : m_paints) {
        if (p.color == srgb && p.roughness == roughness && p.metallic == metallic && p.nits == 0.0f) return p.id;
    }
    render::MaterialDesc desc;
    desc.baseColor = colorFromHex(srgb);
    desc.roughness = roughness;
    desc.metallic = metallic;
    m_paints.push(PaintKey{srgb, roughness, metallic, 0.0f, m_engine->scene().addMaterial(desc)});
    return m_paints.back().id;
}

render::MaterialId WorldBuilder::glow(u32 srgb, f32 nits) {
    for (const PaintKey& p : m_paints) {
        if (p.color == srgb && p.nits == nits) return p.id;
    }
    render::MaterialDesc desc;
    desc.baseColor = {0, 0, 0, 1};
    desc.emissive = colorFromHex(srgb);
    desc.emissiveIntensity = nits;
    m_paints.push(PaintKey{srgb, 0.0f, 0.0f, nits, m_engine->scene().addMaterial(desc)});
    return m_paints.back().id;
}

render::MeshId WorldBuilder::mesh(u32 kind, Vec3 size) {
    for (const MeshKey& m : m_meshes) {
        if (m.kind == kind && m.size == size) return m.id;
    }
    const geometry::Mesh made = kind == 0   ? geometry::makeCube(size).toMesh(0.6f)
                                : kind == 1 ? geometry::makeUvSphere(size.x, 32, 16).toMesh()
                                : kind == 2 ? geometry::makeCapsule(size.x, (size.y + size.x) * 2.0f, 24, 8).toMesh()
                                            : geometry::makeCylinder(size.x, size.y, 32).toMesh(0.6f);
    m_meshes.push(MeshKey{kind, size, m_engine->scene().addMesh(made)});
    return m_meshes.back().id;
}

void WorldBuilder::dimSky(Vec3 above, Vec3 below) {
    asset::Image sky;
    sky.width = 64, sky.height = 32, sky.channels = 3, sky.type = asset::SampleType::F32;
    sky.pixels.resize(sky.width * sky.height * 12);
    for (u32 y = 0; y < sky.height; ++y) {
        const Vec3 color = lerp(above, below, static_cast<f32>(y) / 31.0f);
        for (u32 x = 0; x < sky.width; ++x) *reinterpret_cast<Vec3*>(sky.at(x, y)) = color;
    }
    m_engine->scene().setSkybox(sky);
}

Entity WorldBuilder::decor(Vec3 at, render::MeshId mesh, render::MaterialId material, Quat turned) {
    return m_engine->world().create(LocalTransform{Transform{at, turned, Vec3{1.0f}}}, MeshRenderer(mesh, material));
}

Entity WorldBuilder::beam(Vec3 from, Vec3 to, f32 radius, render::MaterialId material) {
    const f32 size = distance(from, to);
    return decor((from + to) * 0.5f, cylinder(radius, size), material, size > 1e-4f ? Quat::fromTo({0, 1, 0}, (to - from) / size) : Quat{});
}

Entity WorldBuilder::thing(Vec3 at, Shape shape, render::MeshId mesh, render::MaterialId material, f32 mass, Quat turned) {
    const Entity entity = decor(at, mesh, material, turned);
    m_engine->world().add(entity, Collider{move(shape), {}, {}, false});
    if (mass > 0.0f) {
        RigidBody body;
        body.mass = mass;
        m_engine->world().add(entity, move(body));
    }
    return entity;
}
Entity WorldBuilder::block(Vec3 at, Vec3 size, render::MaterialId material, f32 mass, Quat turned) { return thing(at, Shape::makeBox(size * 0.5f), cube(size), material, mass, turned); }
Entity WorldBuilder::ball(Vec3 at, f32 radius, render::MaterialId material, f32 mass) { return thing(at, Shape::makeSphere(radius), sphere(radius), material, mass); }
Entity WorldBuilder::pill(Vec3 at, f32 radius, f32 halfHeight, render::MaterialId material, f32 mass, Quat turned) {
    return thing(at, Shape::makeCapsule(halfHeight, radius), capsule(radius, halfHeight), material, mass, turned);
}

} // namespace nt::runtime
