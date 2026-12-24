#pragma once

#include <Nothonics/Characters/Humanoid.h>
#include <Nothonics/Characters/Sculpt.h>
#include <Nothonics/Math/Scalar.h>

// Shapes of people, for whoever grows them.
namespace nt::characters::shapes {

using Layer = Sculptor::Layer;
inline f32 mirrored(u32 side) { return side ? 1.0f : -1.0f; } // 0: left, at -x

void addArm(Layer& layer, u32 side, bool upper, bool lower);
void addHand(Layer& layer, u32 side, bool fist);
void addTorso(Layer& layer, f32 build);
void addLeg(Layer& layer, u32 side);
void addHead(Layer& layer);
// For Sculptor: `user` is the Skeleton.
void weighBody(const void* user, Vec3 at, geometry::JointIndices& joints, Vec4& weights);

} // namespace nt::characters::shapes
