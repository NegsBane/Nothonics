#pragma once

// Makes navigation meshes from the triangles of a level: from its models or its colliders.
//
//   NavGeometry level;
//   level.add(house, houseTransform);
//   NavMeshBuilder builder({.agentRadius = 0.5f}, level);
//   NavMesh mesh;
//   builder.build(mesh);                              // everything, or tile by tile, in any number of threads:
//   builder.buildTile(x, z, mesh);
//
// The triangles become a grid of columns with the ground and the free space above it. What a character can stand on, and
// reach with steps that are not too high, is kept, less a margin of its radius. Pieces that are flat enough become polygons.

#include <Nothonics/Geometry/Mesh.h>
#include <Nothonics/Math/IntVector.h>
#include <Nothonics/Navigation/NavMesh.h>

namespace nt::navigation {

struct NavMeshSettings {
    f32 cellSize = 0.2f;      // of the grid: half the radius of the characters is a good size
    f32 agentRadius = 0.4f;
    f32 agentHeight = 1.8f;
    f32 climb = 0.4f;         // the highest step
    f32 maxSlope = 45.0f;     // degrees
    f32 tileSize = 32.0f;     // meters; becomes a whole number of cells
    f32 borderError = 0.2f;   // how far borders may be from where they are in the grid
    f32 heightError = 0.2f;   // how far polygons may be above or below the ground
    f32 smallestArea = 1.0f;  // square meters; smaller places that lead nowhere are left out
    u32 maxCorners = 8;       // of a polygon
    // Triangles face outwards, so that below the front of one is the inside of something. False: levels in which one can walk
    // below bridges or roofs that only have a top.
    bool solid = true;
};

struct NavGeometry {
    static constexpr u8 kBlocked = 255; // cannot be walked on, but is in the way

    Array<Vec3> positions;
    Array<u32> indices;
    Array<u8> areas; // of each triangle
    Array<NavArea> areaNames;
    // The ground inside of a box has another area, or cannot be walked on. Later ones win.
    struct Zone {
        Vec3 center{}, size{1, 1, 1};
        f32 turn = 0.0f; // radians, around y
        u8 area = 0;
        bool contains(Vec3 point) const;
    };
    Array<Zone> zones;

    void add(Span<const Vec3> corners, Span<const u32> triangles, const Mat4& place = Mat4::identity(), u8 area = 0);
    void add(const geometry::Mesh& mesh, const Mat4& place = Mat4::identity(), u8 area = 0) { add(mesh.positions.span(), mesh.indices.span(), place, area); }
};

class NavMeshBuilder {
public:
    // The geometry must live as long as this, and not change.
    NavMeshBuilder(const NavMeshSettings& settings, const NavGeometry& geometry);

    const NavMeshSettings& settings() const { return m_settings; } // as they are used
    // Tiles are squares of the world: tile (0, 0) begins at x = 0 and z = 0.
    Vec2i firstTile() const { return m_first; }
    Vec2i lastTile() const { return m_last; } // the first one minus 1 if there is nothing
    Vec2i tileAt(Vec3 position) const;

    // False if there is no ground. Tiles fit together when they are added to a NavWorld.
    bool buildTile(i32 x, i32 z, NavMesh& out) const;
    bool build(NavMesh& out) const; // all in one mesh

private:
    NavMeshSettings m_settings;
    const NavGeometry& m_geometry;
    geometry::Bvh m_bvh;
    Vec2i m_first{0, 0}, m_last{-1, -1};
    i32 m_cells = 0; // along a tile
};

} // namespace nt::navigation
