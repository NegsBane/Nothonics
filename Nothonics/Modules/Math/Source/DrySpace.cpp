#include <Nothonics/Math/DrySpace.h>

#include <Nothonics/Math/Scalar.h>

namespace nt {

f32 DrySpace::halfAt(f32 y, f32 z) const {
    if (!(y >= heights[0] && y <= heights[kUp - 1] && z >= front && z <= back) || back <= front) return 0.0f;
    u32 row = 0;
    while (row < kUp - 2 && y >= heights[row + 1]) ++row;
    const f32 v = (y - heights[row]) / max(heights[row + 1] - heights[row], 1e-6f);
    const f32 u = (z - front) / (back - front) * static_cast<f32>(kAlong - 1);
    const u32 i = min(static_cast<u32>(u), kAlong - 2);
    const f32 t = u - static_cast<f32>(i);
    return lerp(lerp(half[row][i], half[row][i + 1], t), lerp(half[row + 1][i], half[row + 1][i + 1], t), v);
}

bool DrySpace::contains(Vec3 p) const { return abs(p.x) < halfAt(p.y, p.z); }

bool DryPlace::contains(Vec3 p) const { return p.y > level && space.contains(conjugate(rotation).rotate(p - position)); }

} // namespace nt
