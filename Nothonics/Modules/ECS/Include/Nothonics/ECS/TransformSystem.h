#pragma once

#include <Nothonics/ECS/Hierarchy.h>
#include <Nothonics/Math/MathReflection.h>
#include <Nothonics/Math/Matrix.h>
#include <Nothonics/Math/Transform.h>

// Transform propagation: LocalTransform is relative to the parent (or the world, for roots);
// WorldTransform is computed from it each frame by propagateTransforms.
namespace nt::ecs {

struct LocalTransform {
    Transform value;
};

struct WorldTransform {
    Mat3x4 matrix; // local-to-world (affine, so non-uniform scale under rotation stays exact)
};

// Computes WorldTransform for every entity with a LocalTransform: roots directly, children as
// parent world * local, depth first. Entities without a WorldTransform get one. Subtrees are
// processed in parallel on the job system when `parallel`. Only transforms that move are marked changed.
void propagateTransforms(World& world, bool parallel = true);

} // namespace nt::ecs

NT_REFLECT_STRUCT_BEGIN(nt::ecs::LocalTransform)
NT_REFLECT_FIELD(value)
NT_REFLECT_STRUCT_END()
