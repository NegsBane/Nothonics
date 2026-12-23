#pragma once

// Breaks a closed mesh into pieces that fit together: the cells of a Voronoi diagram, cut out of the solid.
//
//   Fracture broken;
//   fractureMesh(vase, {.pieces = 30, .seed = 7, ...}, broken);
//   physics::DestructibleData data;  data.build(broken);    // see Physics/Destructible.h
//
// Or puts together what was built of parts, which come off as such: the planks of a crate, the staves and hoops of a
// barrel, the bricks of a wall.
//
//   Array<FracturePart> parts;  parts.push({&plank, Mat4::translation(...)}); ...
//   assembleFracture(parts, {}, 0.004f, broken);

#include <Nothonics/Geometry/Mesh.h>

namespace nt::geometry {

struct FractureSettings {
    u32 pieces = 24;            // about: narrow or hollow shapes give more
    u64 seed = 1;
    Span<const Vec3> centers;   // of the cells, instead of random ones: many small pieces where it was hit, say
    Vec3 stretch{1, 1, 1};      // cells are longer along these axes: {1, 6, 1} makes splinters of an upright beam
    u32 insideMaterial = 1;     // of the cracks' faces
    f32 insideUvScale = 1.0f;   // texture repeats per meter there
    f32 smoothingAngle = 0.6f;  // radians, for the outside's normals
};

struct FracturePiece {
    Mesh mesh;      // around its center
    Vec3 center{};  // of mass, in the whole mesh
    f32 volume = 0.0f;
    u32 cell = 0;
    u32 part = 0;   // of assembleFracture
};
// Where two pieces touch.
struct FractureBond {
    u32 a = 0, b = 0;
    Vec3 center{};
    Vec3 normal{}; // from a toward b
    f32 area = 0.0f;
    f32 strength = 1.0f; // per area, compared with others
};
struct Fracture {
    Array<FracturePiece> pieces;
    Array<FractureBond> bonds;
};

// False if the mesh is not closed.
bool fractureMesh(const Mesh& mesh, const FractureSettings& settings, Fracture& out);

struct FracturePart {
    const Mesh* mesh = nullptr; // closed
    Mat4 place = Mat4::identity(); // in the whole
    u32 pieces = 1;           // that it breaks into itself
    Vec3 stretch{1, 1, 1};    // of those, as in FractureSettings
    f32 strength = 1.0f;      // of its bonds; between two parts the weaker one counts
};
// Bonds are where faces of two parts lie against each other, not more than `gap` apart, or where the parts reach into each
// other. The settings' pieces, centers and stretch are not used. `whole`: all parts in one mesh. False if a part is not closed.
bool assembleFracture(Span<const FracturePart> parts, const FractureSettings& settings, f32 gap, Fracture& out, Mesh* whole = nullptr);

} // namespace nt::geometry
