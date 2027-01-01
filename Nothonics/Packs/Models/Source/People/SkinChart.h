#pragma once

#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Geometry/Mesh.h>
#include <Nothonics/Jobs/Jobs.h>

// Where each bit of somebody's skin lies in the pictures that are painted for them. Every body part is modeled for one body in
// one rest pose, so a place on the skin has a place in the picture by its position alone, whatever part of which model it
// belongs to: the neck of a tunic is that of the body. Marks are painted in that rest pose, in meters, and follow every shape.
//
// The skin of the body has a chart for each limb, unrolled around its bone: the seam is at the back of the trunk and on the inner
// side of arms and legs. A head brings a chart of its own (its texture coordinates), or gets one if it has none.
//
// Beside it goes the "tile": around the body and down it, as large everywhere as the limb is thick, so that a pattern of scales
// or pores closes behind the arm. The unit is kAround once around the trunk, and half
// of it around an arm or a leg (PersonSkin.slang has the same number).
namespace nt::packs::models::skin {

inline constexpr f32 kAround = 0.62831853f;

enum class Region : u8 { Trunk, ArmL, ArmR, LegL, LegR, HandL, HandR, FootL, FootR, EarL, EarR, Head, Other };
constexpr u32 bit(Region region) { return 1u << static_cast<u32>(region); }
inline constexpr u32 kEverywhere = 0xFFFF;

// The bones of the rest pose, as makeHumanSkeleton() has them, for the right side; the left one is its mirror image
struct Limb {
    Vec3 from, along, out; // along: towards hand or foot; out: away from the body
};
inline constexpr Limb kArm{{0.185f, 1.425f, 0.010f}, {0.7834f, -0.6215f, 0.0f}, {0.6215f, 0.7834f, 0.0f}};
inline constexpr Limb kLeg{{0.095f, 0.920f, 0.0f}, {0.1194f, -0.9928f, 0.0f}, {0.9928f, 0.1194f, 0.0f}};
inline constexpr f32 kWrist = 0.522f, kAnkle = 0.803f; // where hands and feet begin, along arm and leg
constexpr Vec3 mirrored(Vec3 v, bool left) { return {left ? -v.x : v.x, v.y, v.z}; }

// Which pictures something is painted in
enum class Sheet : u8 { None, Body, Head };

// A part of a model, cut open along the seams of its charts
struct Layout {
    Array<u32> from;       // for each of its vertices, which one of the model
    Array<Vec3> places, normals;
    Array<Vec2> charts;    // 0 to 1; the same as `first` or `second`
    Array<Vec2> first, second; // both sets of texture coordinates
    Array<Vec2> tiles;     // around the limb and down it, whether the part uses it or not
    Array<Region> regions; // of each triangle; Other: it is not painted
    Array<u32> indices;
    Sheet sheet = Sheet::None;
    f32 bare = 0.0f;       // square meters of trunk, arms and legs: what clothes usually hide
    u64 rank = 0;          // the same for the same shape: who is first where two parts meet
    u32 ownChart = 0;      // of a head with a chart of its own: how it lies in the shared picture (custom0.w), 0: it has none

    // Which triangle each point of a picture belongs to, some points around it included; made when it is asked for, on any
    // thread
    struct Points {
        u32 size = 0;          // of the whole picture
        u32 x = 0, y = 0, wide = 0, high = 0;
        Array<u16> owner;      // number of the triangle + 1, and kMargin where it only reaches there
        static constexpr u16 kMargin = 0x8000;
    };
    const Points& points(u32 size) const;

private:
    mutable jobs::JobMutex m_lock;
    mutable Array<UniquePtr<Points>> m_points;
    void find(Points& points) const;
};

// Which part each point of a picture belongs to, when several parts share it: jobs that paint one part each never touch the same point
struct Claims {
    u32 size = 0;
    Array<const Layout*> parts; // in the order of their rank
    Array<u8> who;              // number of the part + 1
    // Only these rows, for who paints a picture bit by bit: the first `share` of `shares` bits
    u32 from = 0, to = 0xFFFFFFFFu, share = 0, shares = 1;
    void only(u32 bit, u32 bits) { share = bit, shares = bits, from = size * bit / bits, to = size * (bit + 1) / bits; }

    Claims(Span<const Layout* const> all, u32 size);
    u8 of(const Layout& part) const {
        for (u32 i = 0; i < parts.size(); ++i) {
            if (parts[i] == &part) return static_cast<u8>(i + 1);
        }
        return 0xFF;
    }
};

// What a material of a model is to the skin
enum class Stuff : u8 { None, Skin, OwnChart, Tiled, Eye }; // OwnChart: a head with pictures of its own; Tiled: scales in meters
Stuff stuffOf(StringView named, bool head);

// stuff: of each submesh
void lay(const geometry::Mesh& mesh, Span<const Stuff> stuff, bool head, Layout& layout);
// Shoulders are no barrel: what is measured around the body and down it would be three times as large there as beside it. So the
// tile of trunk and arms, between waist, neck and elbow, is moved until all of it is as little distorted as can be: on each triangle
// "down" is to be at a right angle to "around", and as long (least squares, by conjugate gradients). One for a whole body, whose
// parts share their borders.
struct Evened {
    static constexpr u32 kNone = 0xFFFFFFFFu;
    Array<Vec3> places;
    Array<u8> heaps; // trunk, left arm, right arm: each has a map of its own; and 3: what is covered by cloth
    Array<Vec2> moved;
    Array<u32> first, next; // by the hash of a place

    void even(Span<const Layout* const> parts);
    void apply(Layout& layout) const;
    // Underclothes lie so close that skin comes through where a body has other shapes than the one that they were made for. So skin
    // that is well below them is not drawn. `cloth`: three corners of each triangle
    void cover(Span<const Layout* const> parts, Span<const Vec3> cloth);
    bool covered(Vec3 place) const { return find(place, 3) != kNone; }

private:
    u32 put(Vec3 place, u32 heap);
    u32 find(Vec3 place, u32 heap) const;
};
// The mesh with the vertices and coordinates of its layout; streams beside them stay with their vertices
void relay(const Layout& layout, geometry::Mesh& mesh);

Region regionOf(Vec3 place, Vec3 normal);
// Down the body, in radians of what is there: what the tile is made of
f32 downTrunk(f32 y);

} // namespace nt::packs::models::skin
