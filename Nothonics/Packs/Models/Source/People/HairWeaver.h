#pragma once

#include "Hair.h"
#include "HairSkull.h"

#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/Json.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Color.h>

// Hair as locks: curved ribbons that grow out of the scalp and lie over each other. A hairstyle is a list of pieces (Piece), and is
// written as data: "hair" of an option of hair.style, hair.bangs or hair.beard in Customization/hair.json, where a game adds its own.
// Length, volume, waves and all the rest change the locks while they grow, so that every style has them.
//
// Everything here is in the space that all parts are modeled in: 1.8 m high, looking to -z, their right at +x. Angles in the data are
// degrees around the head: 0 in front, 180 behind. Heights on the head go from 0, the hairline, to 1, the crown; below 0 is the nape.
namespace nt::packs::models::hair {

struct Piece {
    enum class What : u8 {
        Locks,    // grow from rows around the head
        Part,     // grow from both sides of the parting
        Tail,     // a bundle that hangs from one point
        Braid,    // the same, plaited
        Bun,      // wound up
        Ring,     // a braid around the head
        Rows,     // braids along the scalp
        Shell,    // a round mass of hair below the locks
        Beard,    // grow from the chin and the jaws
        Mustache, // grow from the middle of the upper lip
        Patch,    // a layer on the skin of the jaw
    } what = What::Locks;
    f32 from = 0.0f, to = 180.0f;     // around the head, on both sides of it; of a beard: from the middle of the chin to the ears
    f32 rows[6] = {0.04f, 0.3f, 0.6f};
    u32 rowCount = 3;
    u32 count = 14;                   // locks of each row
    f32 length[2] = {0.1f, 0.1f};     // of the first and of the last row, meters
    f32 bottom = 0.0f;                // instead of a length: how high above the ground it is cut
    f32 width[2] = {0.024f, 0.024f};
    f32 lift[2] = {0.005f, 0.011f};   // how far off the skin
    f32 root = 0.8f, tip = 0.12f;     // width there
    f32 puff = 0.0f;                  // more lift halfway
    f32 part = 0.0f, back = 0.0f, down = 0.0f, up = 0.0f, out = 0.0f, side = 0.0f, swirl = 0.0f; // which way they grow: a mixture
    f32 fall = 0.0f;                  // 1: they soon hang straight down
    f32 mess = 0.0f, uneven = 0.12f;  // of directions; of lengths
    f32 wave = 0.0f, waves = 9.0f;    // how far a wave goes to the side, meters; waves in a meter
    f32 curl = 0.0f, turns = 22.0f;   // radius of a curl, meters; turns in a meter
    Vec2 to_{}, at{180.0f, 0.5f};     // around and up on the head: where locks are gathered, and where a tail or a bun is
    i32 slides = 0;                   // which side of a shoulder it hangs on: -1 behind, 1 in front, 0: where it is nearer
    f32 reach = 1.0f;                 // how much of the way there they go
    bool gathered = false, twin = false; // twin: the same on the other side
    f32 off = 0.0f;                   // of a tail or a bun: from the skin
    f32 radius = 0.02f, taper = 0.4f; // of a tail, a braid or a bun; how much thinner it ends
    Vec2 away{0.5f, 0.3f};            // how a tail begins: away from the head, and up
    u32 deep = 0;                     // 0: outside, 7: in the dark
    i32 only = 0;                     // -1: left, 1: right
    f32 narrow = 0.0f, fork = 0.0f;   // of a beard: how much it draws together; meters between its two points
    f32 rise = 0.0f;                  // of a mustache: how much its ends turn up
    bool chin = false;                // `at` is on the jaw: around, and 0 below the lip to 1 under the chin
    bool shorn = false;               // of a patch: stubble
    bool tight = false;               // keeps its size when there is more or less hair: braids along the scalp
    f32 spike = 0.0f;                 // 1: thick, and thinner from near the root on, as a horn is
    bool loose = false;               // single hairs instead of a whole lock
    f32 guard = 52.0f;                // degrees from the middle of the face that it keeps free
    bool over = false;                // may hang over the face
    bool rope = false;                // round, as locs are
    bool sways = true;
    bool rings = false;               // jewelry goes here

    bool read(const JsonValue& json);
};

struct Style {
    Array<Piece> pieces;
    f32 parting = 0.0f;               // meters to their right
    bool parted = true;
    f32 scalp = 0.003f;               // how thick the layer on the scalp is; 0: none
    f32 wisps = 1.0f;                 // how much hair comes loose around the face and everywhere
    f32 cover = 0.0f;                 // the scalp shows between the locks as this much hair less
    f32 shorn = 0.0f;                 // 1: cut to stubble all over; below 1: up to this height on the sides
    f32 bare = 9.0f;                  // above this height there is none: a tonsure
    bool open = false;                // hair hangs over the shoulders and swings there
    f32 clears = 0.0f;                // of bangs: how far up the parting the locks of the style leave the forehead to them
    bool covers = false;              // round ears lie below it. Usual for open hair
    u32 dark = 6;                     // how little light the scalp gets, up to 7
    void read(const JsonValue& json); // adds to what is there
};

// What sliders and choices make of it
struct Wish {
    f32 length = 1.0f, volume = 1.0f, width = 1.0f, count = 1.0f; // times those of the style
    f32 wave = 0.0f, curl = 0.0f, straight = 0.0f;
    f32 detail = 1.0f;                // 1: for the hero; below 0.75: for somebody in a crowd
    f32 budget = 1.0f; // share of the triangles that hair may have: who has a beard needs some for that
    f32 flat = 0.0f;                  // 1: under a hat
    f32 under = 9.0f;                 // meters above the ground: nothing is seen above that
    f32 ears = 0.0f;                  // meters that round ears stand off: loose hair covers them
    Vec3 ear{0.070f, 1.684f, 0.016f}; // where the right one is
    bool front = false;               // below a hood: only what comes out of it in front
    f32 broad = 1.0f;                 // of a beard
    bool zigzag = false;
};

// The edge of the hair, and what it is changed to
struct Hairline {
    f32 up[73];                       // of each 5 degrees from -180: radians above level, seen from the middle of the head
    void make(const Skull& skull, const custom::Traits* traits);
    f32 at(f32 around) const;         // radians
};

// Joints that hair hangs on (Characters/Sway.h): where they are, and which place in the skeleton the first has
struct Swing {
    Vec3 at[6];
    u32 count = 0, first = 0;
    f32 around = 0.0f;                // radians: open hair goes to those that are nearest
    bool open = true, beard = false;
};

struct Lock {
    static constexpr u32 kMost = 72;
    Vec3 p[kMost], n[kMost];
    u32 count = 0;
    f32 width = 0.02f, root = 0.8f, tip = 0.12f, chance = 0.0f, around = 0.0f, up = 0.0f;
    u32 deep = 0;
    f32 spike = 0.0f;
    bool loose = false, turned = false; // turned: seen from the side, where the first one is only a line
    Vec3 stands{1, 0, 0}; // where the flat side looks when it grows straight out of the skin
    i32 swing = -1; // one of its own; -1: the nearest of the open ones
};

struct Shade {
    f32 along;  // 0 at the root, 1 at the tip
    f32 chance; // of the lock
    f32 around, up; // where it grows
    bool scalp;
    f32 beside = 0.0f; // 1 at the edges of the lock
};

class Weaver {
public:
    Weaver(const Skull& skull, const Hairline& line, const Wish& wish, Span<const Room> rooms, Span<const Swing> swings, FunctionRef<Vec3(const Shade&)> color, u32 seed)
        : m_skull(skull), m_line(line), m_wish(wish), m_rooms(rooms), m_swings(swings), m_color(color), m_random(seed * 7919ull + 17u), m_lean(seed % 2 ? 1.0f : -1.0f) {}

    void weave(const Style& style);
    geometry::Mesh hair, metal, ties; // three materials

    // Tools, for who builds something else out of hair
    bool tucked(Vec3 begins) const;
    void ribbon(Lock& lock);
    void rope(const Lock& way, Span<const f32> radii, u32 sides, f32 dark = 1.0f);
    void jewel(const Lock& way, f32 radius, f32 taper);
    void plait(const Lock& way, f32 radius, f32 taper, f32 turns);
    void ring(Vec3 at, Vec3 axis, f32 radius, f32 height, bool bead, geometry::Mesh& into);
    Vec3 hairDirection(f32 around, f32 up) const; // of a height between hairline and crown

    void path(const Piece& piece, f32 side, f32 length, Span<Vec3> joints) const; // where a tail or a braid would hang

    u32 jewelry = 0; // 0: none, 1: rings, 2: beads, 3: clasps, 4: bones

private:
    f32 weight(const Style& style) const;
    f32 braided(const Style& style) const; // triangles of braids, which are not fewer when there is much hair
    void scalp(const Style& style);
    void shell(const Piece& piece);
    void locks(const Style& style, const Piece& piece);
    void grow(const Style& style, const Piece& piece, Vec3 direction, f32 row, f32 length, i32 side);
    void gather(const Piece& piece, Vec3 direction, f32 row);
    void tail(const Piece& piece, f32 side);
    void bun(const Piece& piece, f32 side);
    void around(const Piece& piece);
    void rows(const Style& style, const Piece& piece);
    void beard(const Piece& piece);
    void mustache(const Piece& piece);
    void patch(const Piece& piece);
    Vec3 jaw(f32 around, f32 down) const; // the direction of a place on the jaw: 0 the upper edge of a beard, 1 the lower one
    bool inRoom(Vec3 p) const;
    bool inEar(Vec3 p) const;
    void keepOut(Vec3& p, Vec3 normal, bool covers) const;
    Vec3 frontal(const Style& style, f32 along, f32 side) const;
    void wind(const Piece& piece, Lock& lock, f32 meters);
    void finish(Lock& lock, u32 points, f32 lift, bool covers);
    void hang(Lock& way, Vec3 from, Vec3 direction, f32 length, f32 stiff, f32 lift, i32 slides) const;
    Vec3 begin(const Piece& piece, f32 side, Vec3& direction) const;
    u32 pointsFor(const Piece& piece, f32 meters) const;
    u32 vertex(geometry::Mesh& mesh, Vec3 p, Vec3 n, Vec3 along, Vec2 uv, Vec3 color, const Lock& lock);
    f32 chance(f32 low = 0.0f, f32 high = 1.0f) { return m_random.nextFloat(low, high); }

    const Skull& m_skull;
    const Hairline& m_line;
    Wish m_wish;
    Span<const Room> m_rooms;
    Span<const Swing> m_swings;
    FunctionRef<Vec3(const Shade&)> m_color;
    SplitMix64 m_random;
    f32 m_lean; // the side where more hair falls before the shoulder
    u32 m_number = 0;
};

} // namespace nt::packs::models::hair
