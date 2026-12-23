#include <Nothonics/Packs/Nature/Plants.h>

#include <Nothonics/Geometry/Primitives.h>

namespace nt::packs::nature {

geometry::Mesh makeTree(Tree kind) {
    const bool pine = kind == Tree::Pine;
    geometry::Mesh tree;
    geometry::Mesh trunk = geometry::makeCone(pine ? 0.22f : 0.32f, pine ? 7.0f : 4.5f, 8).toMesh();
    trunk.submeshes.push(geometry::Submesh{0, trunk.indices.size(), 0});
    tree.append(trunk, Mat4::translation({0, pine ? 3.4f : 2.1f, 0}));
    const auto leaves = [&](geometry::Mesh part, Vec3 at, Vec3 scale) {
        part.submeshes.clear();
        part.submeshes.push(geometry::Submesh{0, part.indices.size(), 1});
        tree.append(part, Mat4::translation(at) * Mat4::scale(scale));
    };
    if (pine) {
        for (u32 i = 0; i < 4; ++i) leaves(geometry::makeCone(1.0f, 1.0f, 9).toMesh(), {0, 2.4f + 1.45f * static_cast<f32>(i), 0}, Vec3{1.75f - 0.38f * static_cast<f32>(i), 2.4f, 1.75f - 0.38f * static_cast<f32>(i)});
    } else {
        const Vec3 at[] = {{0, 4.4f, 0}, {1.1f, 3.7f, 0.4f}, {-0.9f, 3.8f, 0.8f}, {-0.2f, 3.6f, -1.2f}};
        const f32 size[] = {1.7f, 1.2f, 1.25f, 1.2f};
        for (u32 i = 0; i < 4; ++i) leaves(geometry::makeUvSphere(1.0f, 10, 7).toMesh(), at[i], Vec3{size[i], size[i] * 0.8f, size[i]});
    }
    return tree;
}

} // namespace nt::packs::nature
