#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Math/Noise.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Terrain/Voxel.h>

namespace nt::terrain {

VoxelVolume::VoxelVolume(u32 sizeX, u32 sizeY, u32 sizeZ, f32 voxelSize, Vec3 origin) { resize(sizeX, sizeY, sizeZ, voxelSize, origin); }

void VoxelVolume::resize(u32 sizeX, u32 sizeY, u32 sizeZ, f32 voxelSize, Vec3 origin) {
    m_size[0] = max(sizeX, 2u);
    m_size[1] = max(sizeY, 2u);
    m_size[2] = max(sizeZ, 2u);
    m_voxel = voxelSize > 0.0f ? voxelSize : 1.0f;
    m_origin = origin;
    m_density.resize(m_size[0] * m_size[1] * m_size[2]);
    for (f32& d : m_density) d = -m_voxel;
}

f32 VoxelVolume::sample(Vec3 world) const {
    const Vec3 g = (world - m_origin) / m_voxel;
    if (g.x < 0.0f || g.y < 0.0f || g.z < 0.0f || g.x > static_cast<f32>(m_size[0] - 1) || g.y > static_cast<f32>(m_size[1] - 1) ||
        g.z > static_cast<f32>(m_size[2] - 1)) {
        return -m_voxel;
    }
    const u32 x = min(static_cast<u32>(g.x), m_size[0] - 2), y = min(static_cast<u32>(g.y), m_size[1] - 2), z = min(static_cast<u32>(g.z), m_size[2] - 2);
    const f32 fx = g.x - static_cast<f32>(x), fy = g.y - static_cast<f32>(y), fz = g.z - static_cast<f32>(z);
    auto d = [&](u32 i, u32 j, u32 k) { return density(x + i, y + j, z + k); };
    const f32 c00 = lerp(d(0, 0, 0), d(1, 0, 0), fx), c10 = lerp(d(0, 1, 0), d(1, 1, 0), fx);
    const f32 c01 = lerp(d(0, 0, 1), d(1, 0, 1), fx), c11 = lerp(d(0, 1, 1), d(1, 1, 1), fx);
    return lerp(lerp(c00, c10, fy), lerp(c01, c11, fy), fz);
}

void VoxelVolume::fromHeightfield(const Heightfield& field) {
    for (u32 z = 0; z < m_size[2]; ++z) {
        for (u32 x = 0; x < m_size[0]; ++x) {
            const Vec3 p = position(x, 0, z);
            const f32 surface = field.sample(p.x, p.z);
            for (u32 y = 0; y < m_size[1]; ++y) m_density[index(x, y, z)] = surface - position(x, y, z).y;
        }
    }
}

namespace {
f32 boxDistance(Vec3 p, Vec3 lo, Vec3 hi) {
    const Vec3 c = (lo + hi) * 0.5f, e = (hi - lo) * 0.5f;
    const Vec3 q = abs(p - c) - e;
    return length(max(q, Vec3{})) + min(max(q.x, max(q.y, q.z)), 0.0f);
}
} // namespace

void VoxelVolume::addSphere(Vec3 center, f32 radius) {
    for (u32 z = 0; z < m_size[2]; ++z) {
        for (u32 y = 0; y < m_size[1]; ++y) {
            for (u32 x = 0; x < m_size[0]; ++x) {
                f32& d = m_density[index(x, y, z)];
                d = max(d, radius - distance(position(x, y, z), center));
            }
        }
    }
}

void VoxelVolume::subtractSphere(Vec3 center, f32 radius) {
    for (u32 z = 0; z < m_size[2]; ++z) {
        for (u32 y = 0; y < m_size[1]; ++y) {
            for (u32 x = 0; x < m_size[0]; ++x) {
                f32& d = m_density[index(x, y, z)];
                d = min(d, distance(position(x, y, z), center) - radius);
            }
        }
    }
}

void VoxelVolume::addBox(Vec3 lo, Vec3 hi) {
    for (u32 z = 0; z < m_size[2]; ++z) {
        for (u32 y = 0; y < m_size[1]; ++y) {
            for (u32 x = 0; x < m_size[0]; ++x) {
                f32& d = m_density[index(x, y, z)];
                d = max(d, -boxDistance(position(x, y, z), lo, hi));
            }
        }
    }
}

void VoxelVolume::subtractBox(Vec3 lo, Vec3 hi) {
    for (u32 z = 0; z < m_size[2]; ++z) {
        for (u32 y = 0; y < m_size[1]; ++y) {
            for (u32 x = 0; x < m_size[0]; ++x) {
                f32& d = m_density[index(x, y, z)];
                d = min(d, boxDistance(position(x, y, z), lo, hi));
            }
        }
    }
}

void VoxelVolume::carveCaves(u64 seed, f32 frequency, f32 threshold, f32 cover) {
    const Noise noise(seed);
    for (u32 z = 0; z < m_size[2]; ++z) {
        for (u32 y = 0; y < m_size[1]; ++y) {
            for (u32 x = 0; x < m_size[0]; ++x) {
                f32& d = m_density[index(x, y, z)];
                if (d <= cover) continue; // keep a roof over the caves
                const f32 n = abs(noise.simplex(position(x, y, z) * frequency));
                if (n < threshold) d = min(d, (n - threshold) / max(threshold, 1e-6f) * m_voxel * 2.0f);
            }
        }
    }
}

geometry::Mesh VoxelVolume::extract(u32 minX, u32 minY, u32 minZ, u32 maxX, u32 maxY, u32 maxZ) const {
    geometry::Mesh mesh;
    if (maxX == 0 && maxY == 0 && maxZ == 0) {
        maxX = m_size[0];
        maxY = m_size[1];
        maxZ = m_size[2];
    }
    maxX = min(maxX, m_size[0]);
    maxY = min(maxY, m_size[1]);
    maxZ = min(maxZ, m_size[2]);
    // Points outside the volume are empty, so the surface closes at the volume's bounds.
    auto d = [&](i32 x, i32 y, i32 z) {
        if (x < 0 || y < 0 || z < 0 || x >= static_cast<i32>(m_size[0]) || y >= static_cast<i32>(m_size[1]) || z >= static_cast<i32>(m_size[2])) {
            return -m_voxel;
        }
        return m_density[index(static_cast<u32>(x), static_cast<u32>(y), static_cast<u32>(z))];
    };
    auto point = [&](i32 x, i32 y, i32 z) { return m_origin + Vec3{static_cast<f32>(x), static_cast<f32>(y), static_cast<f32>(z)} * m_voxel; };
    // Cells by their minimum corner; the range extends one cell outward at the volume's bounds.
    const i32 cx0 = static_cast<i32>(minX) - (minX == 0 ? 1 : 0), cy0 = static_cast<i32>(minY) - (minY == 0 ? 1 : 0),
              cz0 = static_cast<i32>(minZ) - (minZ == 0 ? 1 : 0);
    const i32 cx1 = static_cast<i32>(maxX) - (maxX == m_size[0] ? 0 : 1), cy1 = static_cast<i32>(maxY) - (maxY == m_size[1] ? 0 : 1),
              cz1 = static_cast<i32>(maxZ) - (maxZ == m_size[2] ? 0 : 1);
    HashMap<u64, u32> cellVertex;
    auto cellKey = [](i32 x, i32 y, i32 z) {
        return (static_cast<u64>(static_cast<u32>(x + 1) & 0x1FFFFF) << 42) | (static_cast<u64>(static_cast<u32>(y + 1) & 0x1FFFFF) << 21) |
               static_cast<u64>(static_cast<u32>(z + 1) & 0x1FFFFF);
    };
    const i32 corner[8][3] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}, {0, 0, 1}, {1, 0, 1}, {0, 1, 1}, {1, 1, 1}};
    const u32 edges[12][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (i32 z = cz0; z < cz1; ++z) {
        for (i32 y = cy0; y < cy1; ++y) {
            for (i32 x = cx0; x < cx1; ++x) {
                f32 v[8];
                u32 solid = 0;
                for (u32 c = 0; c < 8; ++c) {
                    v[c] = d(x + corner[c][0], y + corner[c][1], z + corner[c][2]);
                    solid += v[c] > 0.0f ? 1 : 0;
                }
                if (solid == 0 || solid == 8) continue;
                Vec3 sum{};
                u32 count = 0;
                for (const auto& e : edges) {
                    const f32 a = v[e[0]], b = v[e[1]];
                    if ((a > 0.0f) == (b > 0.0f)) continue;
                    const f32 t = a / (a - b);
                    const Vec3 pa = point(x + corner[e[0]][0], y + corner[e[0]][1], z + corner[e[0]][2]);
                    const Vec3 pb = point(x + corner[e[1]][0], y + corner[e[1]][1], z + corner[e[1]][2]);
                    sum += lerp(pa, pb, t);
                    ++count;
                }
                const Vec3 p = sum / static_cast<f32>(count);
                // Outward normal: density falls off away from the solid.
                const f32 h = m_voxel * 0.5f;
                const Vec3 gradient{sample(p + Vec3{h, 0, 0}) - sample(p - Vec3{h, 0, 0}), sample(p + Vec3{0, h, 0}) - sample(p - Vec3{0, h, 0}),
                                    sample(p + Vec3{0, 0, h}) - sample(p - Vec3{0, 0, h})};
                const f32 len = length(gradient);
                cellVertex.set(cellKey(x, y, z), mesh.positions.size());
                mesh.positions.push(p);
                mesh.normals.push(len > 1e-12f ? -gradient / len : Vec3{0, 1, 0});
                mesh.uvs.push(Vec2{p.x, p.z} / (m_voxel * 8.0f));
            }
        }
    }
    // A quad around every grid edge crossing the surface, from the four cells sharing it.
    auto quad = [&](const i32 (&cells)[4][3], bool flip) {
        u32 ids[4];
        for (u32 k = 0; k < 4; ++k) {
            const u32* found = cellVertex.find(cellKey(cells[k][0], cells[k][1], cells[k][2]));
            if (!found) return;
            ids[k] = *found;
        }
        if (flip) mesh.indices.pushAll(ids[0], ids[2], ids[1], ids[0], ids[3], ids[2]);
        else mesh.indices.pushAll(ids[0], ids[1], ids[2], ids[0], ids[2], ids[3]);
    };
    for (i32 z = cz0; z <= cz1; ++z) {
        for (i32 y = cy0; y <= cy1; ++y) {
            for (i32 x = cx0; x <= cx1; ++x) {
                const f32 here = d(x, y, z);
                if (x < cx1) {
                    const f32 next = d(x + 1, y, z);
                    if ((here > 0.0f) != (next > 0.0f)) {
                        const i32 cells[4][3] = {{x, y - 1, z - 1}, {x, y, z - 1}, {x, y, z}, {x, y - 1, z}};
                        quad(cells, here <= 0.0f);
                    }
                }
                if (y < cy1) {
                    const f32 next = d(x, y + 1, z);
                    if ((here > 0.0f) != (next > 0.0f)) {
                        const i32 cells[4][3] = {{x - 1, y, z - 1}, {x - 1, y, z}, {x, y, z}, {x, y, z - 1}};
                        quad(cells, here <= 0.0f);
                    }
                }
                if (z < cz1) {
                    const f32 next = d(x, y, z + 1);
                    if ((here > 0.0f) != (next > 0.0f)) {
                        const i32 cells[4][3] = {{x - 1, y - 1, z}, {x, y - 1, z}, {x, y, z}, {x - 1, y, z}};
                        quad(cells, here <= 0.0f);
                    }
                }
            }
        }
    }
    geometry::generateTangents(mesh);
    return mesh;
}

} // namespace nt::terrain
