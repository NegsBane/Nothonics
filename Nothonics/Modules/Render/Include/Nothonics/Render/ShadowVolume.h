#pragma once

// Who can throw a shadow into a part of the world, when the light comes from far away: only what is in that part, or
// between it and the light. The renderer leaves everything else out of the shadow map of a cascade, which is a square
// around the part of the picture it serves, and much larger than that part.

#include <Nothonics/Math/Vector.h>

namespace nt::render {

inline constexpr u32 kShadowVolumePlanes = 10; // a box against the light has no more

struct ShadowVolume {
    // Normals point inside: a sphere is outside when dot(normal, center) + w < -radius for one of them.
    // Unused ones are 0, 0, 0, 1.
    Vec4 planes[kShadowVolumePlanes];

    bool mayCast(Vec3 center, f32 radius) const {
        for (const Vec4& p : planes) {
            if (p.x * center.x + p.y * center.y + p.z * center.z + p.w < -radius) return false;
        }
        return true;
    }
};

// `corners`: of a part shaped like a box or a piece of a frustum. Bit 0 of the index is the side in its first
// direction, bit 1 in the second, bit 2 in the third. `towardsLight` has length 1. `margin` moves all planes
// outwards, for shadows with soft edges.
ShadowVolume shadowVolume(const Vec3 corners[8], Vec3 towardsLight, f32 margin = 0.0f);

} // namespace nt::render
