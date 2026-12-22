#include <Nothonics/ECS/TransformSystem.h>

namespace nt::ecs {

namespace {
// Depth first through one subtree (one job per root when parallel: subtrees do not share entities).
void propagateChildren(World& world, Entity entity, const Mat3x4& parentWorld) {
    for (Entity child : childrenOf(world, entity)) {
        Mat3x4 childWorld = parentWorld;
        if (const LocalTransform* local = world.get<LocalTransform>(child)) {
            childWorld = parentWorld * local->value.toMat3x4();
        }
        const WorldTransform* current = world.get<WorldTransform>(child);
        if (current && !(current->matrix == childWorld)) world.getMut<WorldTransform>(child)->matrix = childWorld;
        propagateChildren(world, child, childWorld);
    }
}
} // namespace

void propagateTransforms(World& world, bool parallel) {
    // Entities that need a WorldTransform but lack one get it first (a structural change).
    Array<Entity> missing;
    world.query(QueryDesc().with<LocalTransform>().without<WorldTransform>()).each<>([&](Entity e) { missing.push(e); });
    for (Entity e : missing) world.add(e, WorldTransform{});

    // Only transforms that differ count as changed, so that others can tell what moved.
    Query roots = world.query(QueryDesc().read<LocalTransform>().write<WorldTransform>().without<Parent>());
    auto chunkFn = [&](ChunkView& chunk) {
        const LocalTransform* locals = chunk.read<LocalTransform>();
        const WorldTransform* worlds = chunk.read<WorldTransform>();
        const bool children = chunk.has<Children>();
        for (u32 row = 0; row < chunk.count(); ++row) {
            const Mat3x4 matrix = locals[row].value.toMat3x4();
            if (!(worlds[row].matrix == matrix)) chunk.writeRow<WorldTransform>(row)->matrix = matrix;
            if (children) propagateChildren(world, chunk.entity(row), matrix);
        }
    };
    if (parallel) {
        roots.parallelEachChunk(chunkFn);
    } else {
        roots.eachChunk(chunkFn);
    }
}

} // namespace nt::ecs
