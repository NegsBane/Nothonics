#pragma once

#include <Nothonics/Geometry/Model.h>
#include <Nothonics/Packs/Models/ModelLibrary.h>
#include <Nothonics/Runtime/Breakable.h>

namespace nt::packs::models {

// A model that breaks into its nodes. An asset of its own, made from the same file as a runtime::Model.
struct BreakableShape {
    runtime::BreakableModel model;
    Array<String> materials; // names
    Array<Vec3> fires;

    // What has a lid can be opened (ModelLibrary::open): a node `lid` with its origin on the line it turns about, which runs
    // along x; its front goes up. A chest is one. What lies in it, a node `loot`, is gone when it is open.
    bool opens = false;
    runtime::BreakableModel open; // the same thing with its lid up, as it breaks then. Shown whole, it has no lid:
    render::MeshId lid = render::kInvalidMesh; // the lid is drawn alone, around its hinge, so that it can turn
    Vec3 hinge{}, axis{1, 0, 0};  // of the lid, in the thing
    f32 lifts = 0.0f;             // radians about the axis until it is open
    u32 lidPiece = 0, lootPiece = 0xFFFFFFFFu; // which of the pieces of `model` they are; the loot: or none
    geometry::Mesh lidShape;      // until show()

    // What fills it and has no shape of its own (fillingOf) is no piece: it is seen while the thing is one, and is gone when
    // it breaks, so that no lump of the barrel's shape stays behind. ModelLibrary lets it splash or fly up then.
    bool holds = false;
    Aabb liquid = Aabb::empty(), straw = Aabb::empty(); // where they are, in the thing; empty: it has none
    Array<u32> rests; // pieces of `model` that lie on it, apples on straw: they fall when it goes

    // After the slow part, with the GPU: as BreakableModel::show. Without a scene nothing is drawn.
    void show(render::Scene* scene);
};

// What a thing holds and does not keep when it breaks. Liquid: a node that is called `liquid…` or `water…`, or a part
// all of a material that is a liquid (`Water`, `Works_Water`). Straw: a node that is called `straw…` or `hay…`, the bed
// that apples and jars lie on. Apples, jars and gold are pieces like any other.
enum class Filling : u8 { None, Liquid, Straw };
Filling fillingOf(StringView node, Span<const StringView> materials);

// The slow part: BreakableShape::show has to follow. `shards`: what it breaks into, if not into its own nodes.
bool shatter(const geometry::ModelData& data, const geometry::ModelData* shards, BreakableShape& out, String* error = nullptr);

} // namespace nt::packs::models
