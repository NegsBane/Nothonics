#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Math/Vector.h>

// What a wall looks like where it ends: corners are worn, a stone stands proud and another has lost its edge, rock has no edges at all,
// and dirt lies in the joints near the ground and in the corners of a room. Only the look: bodies bump into plain boxes.
//
// A corner of two faces is made half by each of them, both from the same chance, which comes of its place: so they fit.
namespace nt::packs::places {

// What walls are made of, as far as their edges go
struct WallMake {
    enum class Kind : u8 {
        Plain,   // iron, glass: edges as they are
        Stone,   // laid in courses
        Rock,    // grown: it bulges, and its corners are round
        Timber   // clean edges, with a post at each corner
    };
    Kind kind = Kind::Plain;
    Span<const f32> courses; // of stones, from the ground up, over and over: how high each is, m
};
WallMake wallMake(u32 cell, u32 luck); // luck: chooses the version of its picture, as for PlaceKit::wall

struct WallFace {
    enum class End : u8 {
        On,    // the same wall goes on
        Stops, // something else goes on there, in the same plane
        Outer, // the wall turns away from whoever looks at it
        Inner  // it turns toward them
    };
    Vec3 from, to; // its lower edge
    Vec3 normal;
    f32 high;      // where it ends, m
    f32 ground;    // how high the ground before it lies, m
    End ends[2] = {End::On, End::On}; // at `from` and at `to`
    f32 feet[2] = {0.0f, 0.0f};       // and for an outer one: how high the highest ground around it is. It is worn only above that
    bool swept = false;               // a room: no dirt
};

struct WallSkin {
    struct Vertex {
        Vec3 at, normal;
        f32 dirt; // how much of what is not the wall itself lies there, 0 to 1
    };
    Array<Vertex> vertices;
    Array<u32> indices; // triangles, seen from the side of their normals
    void clear() { vertices.clear(), indices.clear(); }
};

// Adds a face. The skin lies at most kWallProud before the plane of the wall, and that only where nothing hangs on it
void wallFace(const WallFace& face, const WallMake& make, u32 seed, WallSkin& out);
inline constexpr f32 kWallProud = 0.13f; // m

} // namespace nt::packs::places
