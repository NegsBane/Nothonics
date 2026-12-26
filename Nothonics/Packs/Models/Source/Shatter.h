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
};

// The slow part: BreakableModel::show has to follow. `shards`: what it breaks into, if not into its own nodes.
bool shatter(const geometry::ModelData& data, const geometry::ModelData* shards, BreakableShape& out, String* error = nullptr);

} // namespace nt::packs::models
