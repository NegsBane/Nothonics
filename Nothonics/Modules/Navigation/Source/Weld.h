#pragma once

#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Math/Vector.h>

namespace nt::navigation {

// Gives corners at the same place the same number: triangles of models have corners of their own where normals differ.
class Welder {
public:
    static constexpr f32 kDistance = 0.001f;

    u32 add(Vec3 p) {
        const Vec3 scaled = p / kDistance, cell{floor(scaled.x), floor(scaled.y), floor(scaled.z)};
        for (i32 z = -1; z <= 1; ++z) {
            for (i32 y = -1; y <= 1; ++y) {
                for (i32 x = -1; x <= 1; ++x) {
                    const u32* first = m_cells.find(key(cell + Vec3{static_cast<f32>(x), static_cast<f32>(y), static_cast<f32>(z)}));
                    for (u32 i = first ? *first : ~0u; i != ~0u; i = m_next[i]) {
                        if (length(positions[i] - p) <= kDistance) return i;
                    }
                }
            }
        }
        const u32 index = positions.size();
        const u32* first = m_cells.find(key(cell));
        m_next.push(first ? *first : ~0u);
        m_cells[key(cell)] = index;
        positions.push(p);
        return index;
    }
    Array<Vec3> positions;

private:
    static u64 key(Vec3 cell) {
        const auto part = [](f32 v) { return static_cast<u64>(static_cast<i64>(clamp(v, -1e9f, 1e9f))); };
        return part(cell.x) * 0x9E3779B97F4A7C15ull ^ part(cell.y) * 0xC2B2AE3D27D4EB4Full ^ part(cell.z) * 0x165667B19E3779F9ull;
    }
    HashMap<u64, u32> m_cells;
    Array<u32> m_next;
};

} // namespace nt::navigation
