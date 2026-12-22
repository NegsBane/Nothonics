#pragma once

#include <Nothonics/Animation/Clip.h>
#include <Nothonics/Geometry/Model.h>

// Skeletons and clips from imported models (glTF).
namespace nt::animation {

// The skeleton of one of the model's skins, or with skin = -1 of all its nodes (moving machines,
// doors, cameras). jointOfSkin maps the skin's joint numbers, which the mesh's vertices use, to the
// skeleton's: they differ when the file does not list parents first. With skin = -1 it maps node numbers.
bool importSkeleton(const geometry::ModelData& model, i32 skin, Skeleton& out, Array<u32>* jointOfSkin = nullptr);

// Renumbers the vertices' joints to the skeleton's.
void remapJoints(geometry::Mesh& mesh, Span<const u32> jointOfSkin);

// One of the model's animations for that skeleton. Morph weights are those of `morphNode`'s channel
// (-1: the first node that has one).
bool importClip(const geometry::ModelData& model, u32 animation, i32 skin, const Skeleton& skeleton, KeyframeClip& out, i32 morphNode = -1);

} // namespace nt::animation
