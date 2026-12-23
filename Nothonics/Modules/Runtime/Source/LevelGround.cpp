#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Physics/ShapeFile.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Runtime/Assets.h>
#include <Nothonics/Runtime/LevelGround.h>
#include <Nothonics/Terrain/TerrainData.h>

#include "EntityTable.h"

namespace nt::runtime {

namespace {

void addShape(navigation::NavGeometry& out, const physics::Shape& shape, const Mat4& place, u8 area) {
    using Type = physics::Shape::Type;
    switch (shape.type) {
    case Type::Sphere: out.add(primitiveMesh(PrimitiveShape::Sphere, Vec3{shape.sphere.radius * 2.0f}), place, area); break;
    case Type::Box: out.add(primitiveMesh(PrimitiveShape::Box, shape.box.halfExtents * 2.0f), place, area); break;
    case Type::Capsule: out.add(primitiveMesh(PrimitiveShape::Capsule, {shape.capsule.radius * 2.0f, (shape.capsule.halfHeight + shape.capsule.radius) * 2.0f, shape.capsule.radius * 2.0f}), place, area); break;
    case Type::ConvexHull: {
        Array<u32> indices;
        for (const physics::HullFace& face : shape.hull->faces()) {
            const u8* const corners = shape.hull->indices().data() + face.firstIndex;
            for (u32 i = 2; i < face.count; ++i) indices.pushAll(static_cast<u32>(corners[0]), static_cast<u32>(corners[i - 1]), static_cast<u32>(corners[i]));
        }
        out.add(shape.hull->vertices(), indices.span(), place, area);
        break;
    }
    case Type::TriangleMesh: {
        Array<Vec3> positions;
        Array<u32> indices;
        positions.reserve(shape.mesh->triangleCount() * 3);
        for (u32 i = 0; i < shape.mesh->triangleCount(); ++i) {
            Vec3 corners[3];
            shape.mesh->triangle(i, corners);
            for (const Vec3& corner : corners) {
                indices.push(positions.size());
                positions.push(corner);
            }
        }
        out.add(positions.span(), indices.span(), place, area);
        break;
    }
    case Type::Heightfield: break; // terrain has its own
    case Type::Compound:
        for (const physics::CompoundData::Child& child : shape.compound->children()) addShape(out, child.shape, place * Transform{child.pose.position, child.pose.rotation}.toMat4(), area);
        break;
    }
}

void addTerrain(navigation::NavGeometry& out, const terrain::Heightfield& field, f32 detail) {
    // Not finer than asked for, but always up to the edge
    const u32 step = max(static_cast<u32>(detail / field.spacing()), 1u);
    Array<u32> columns, rows;
    for (u32 x = 0; x + 1 < field.columns(); x += step) columns.push(x);
    for (u32 z = 0; z + 1 < field.rows(); z += step) rows.push(z);
    columns.push(field.columns() - 1);
    rows.push(field.rows() - 1);
    Array<Vec3> positions;
    Array<u32> indices;
    positions.reserve(columns.size() * rows.size());
    for (const u32 z : rows) {
        for (const u32 x : columns) positions.push(field.samplePosition(x, z));
    }
    const u32 across = columns.size();
    for (u32 r = 0; r + 1 < rows.size(); ++r) {
        for (u32 c = 0; c + 1 < across; ++c) {
            bool hole = false;
            for (u32 z = rows[r]; z < rows[r + 1] && field.hasHoles(); ++z) {
                for (u32 x = columns[c]; x < columns[c + 1]; ++x) hole = hole || field.hole(x, z);
            }
            if (hole) continue;
            const u32 a = r * across + c, b = a + 1, below = a + across, other = below + 1;
            indices.pushAll(a, below, other);
            indices.pushAll(a, other, b);
        }
    }
    out.add(positions.span(), indices.span());
}

} // namespace

void collectGround(ecs::World& world, navigation::NavGeometry& out, const GroundOptions& options) {
    world.query(ecs::QueryDesc().read<Collider>()).each<const Collider>([&](Entity entity, const Collider& collider) {
        if (collider.trigger) return;
        if (const RigidBody* const body = world.get<RigidBody>(entity); body && body->type != physics::BodyType::Static) return;
        const Primitive* const seen = world.get<Primitive>(entity);
        const u8 area = options.areaOf(seen ? platform::pathStem(seen->material.path()) : StringView());
        // As in physics: a collider does not grow with its entity.
        const Transform at = currentWorldTransform(world, entity);
        addShape(out, collider.shape, Transform{at.translation, at.rotation}.toMat4(), area);
    });
    world.query(ecs::QueryDesc().read<TerrainSurface>()).each<const TerrainSurface>([&](Entity entity, const TerrainSurface& surface) {
        if (!surface.collides || !surface.field || !surface.field->valid()) return;
        addTerrain(out, *surface.field, options.detail);
        const TerrainDetails* const details = world.get<TerrainDetails>(entity);
        if (!details || !details->collides || !details->ground) return;
        const GroundAsset& ground = *details->ground;
        Array<terrain::ScatterInstance> grown;
        for (u32 p = 0; p < ground.land.plants.size() && p < ground.plants.size(); ++p) {
            const physics::ShapeData* const shape = ground.plants[p].collider.get();
            if (!shape) continue;
            grown.clear();
            terrain::growPlants(ground.land, p, {0, 0}, ground.land.field.extent(), grown);
            for (const terrain::ScatterInstance& at : grown) addShape(out, shape->shape(), Transform{surface.field->origin() + at.position, at.rotation}.toMat4(), 0);
        }
    });
}

} // namespace nt::runtime
