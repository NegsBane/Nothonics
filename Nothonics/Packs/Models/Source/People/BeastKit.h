#pragma once

#include "Head.h"
#include "Making.h"

#include <Nothonics/Math/Color.h>
#include <Nothonics/Math/Scalar.h>

// Tools for all that only some people have: horns, tails, wings and the like are grids of points along curves, laid on
// the skin of whoever has them. All in the space that parts are modeled in, unless something else is said.
namespace nt::packs::models::beast {

using characters::Joint;

// A few values to go through: for (const f32 side : few(1.0f, -1.0f))
template <typename T, u32 N>
struct Few {
    T values[N];
    const T* begin() const { return values; }
    const T* end() const { return values + N; }
};
template <typename T, typename... More>
constexpr Few<T, 1 + sizeof...(More)> few(T first, More... more) { return {{first, static_cast<T>(more)...}}; }

// Which joints move a point
struct Tie {
    u16 joint[4] = {};
    f32 weight[4] = {1, 0, 0, 0};
};
inline Tie tied(u32 joint) { return Tie{{static_cast<u16>(joint)}, {1, 0, 0, 0}}; }
Tie between(const Tie& a, const Tie& b, f32 t);

// A place on somebody's skin, or on what they wear
struct Spot {
    Vec3 at{}, normal{0, 1, 0};
    Tie tie;
    f32 far = 0.0f; // from where one looked
    Vec3 color{1.0f}; // soft shadows in the mesh
};

// Triangles that one can look for a place on
class Surface {
public:
    void add(const geometry::Mesh& mesh);
    bool empty() const { return m_corners.empty(); }
    // From a point along a direction: the first place, or the last one. Faces that look the other way count too.
    bool look(Vec3 from, Vec3 along, f32 far, Spot& spot, bool last = false) const;
    const Aabb& box() const { return m_box; }
    Span<const Vec3> points() const { return m_points.span(); }
    Span<const Vec3> normals() const { return m_normals.span(); }
    Span<const u32> corners() const { return m_corners.span(); }
    const Tie& tie(u32 point) const { return m_ties[point]; }
    Vec2 uv(u32 point) const { return m_uvs[point]; }

private:
    void sort() const;
    static constexpr u32 kShelves = 48, kBins = 16;
    Array<Vec3> m_points, m_normals;
    Array<Tie> m_ties;
    Array<Vec2> m_uvs;
    Array<Vec3> m_colors;
    Array<u32> m_corners;
    Aabb m_box{Vec3{1e9f}, Vec3{-1e9f}};
    mutable Array<u32> m_shelves[kShelves * kBins]; // triangles by their height and, in that, from left to right
    mutable bool m_sorted = false;
};

// What somebody is made of so far. It is kept while they are put together: from joints() to finish()
struct Seen {
    Surface head, trunk, limbs, feet, ownFeet, under, over, hat; // ownFeet: in the shape of the person already; under: underclothes; over: clothes on the trunk and the legs
    bool clothed = false;
};
Seen& seen();
void forgetSeen();

// --- Shaping -------------------------------------------------------------------------------------------------------------

inline Vec3 colorOf(u32 srgb) { return colorFromHex(srgb).rgb(); }
inline Vec3 mix(Vec3 a, Vec3 b, f32 t) { return lerp(a, b, t); }
f32 chance(u32 seed, u32 of); // 0 to 1
f32 rough(Vec3 at);           // soft noise, -1 to 1
Vec3 turned(Vec3 v, Vec3 by); // by a rotation vector

struct Point {
    Vec3 at{};
    Vec3 color{1.0f};
    Vec2 uv{};
    Tie tie;
};
// A piece of a curve, with a frame: `side` × `up` = `along`
struct Ring {
    Vec3 at{}, along{0, 1, 0}, side{1, 0, 0}, up{0, 0, 1};
    f32 wide = 0.01f, high = 0.01f; // half, along `side` and `up`
    f32 t = 0.0f;                   // 0 to 1 along the curve
    Vec3 color{1.0f};
    Tie tie;
};

// Round shapes that melt together: whatever is laid on it has one skin
class Blob {
public:
    void cone(Vec3 a, Vec3 b, f32 ra, f32 rb, f32 soft = 0.012f, f32 flat = 1.0f) { m_cones.push(Cone{a, b, ra, rb, soft, flat}); } // flat: how high, of its width
    f32 operator()(Vec3 p) const;
    Vec3 slope(Vec3 p) const;
    // From inside along a direction to its skin, at most so far
    Vec3 skin(Vec3 from, Vec3 along, f32 far) const;

private:
    struct Cone {
        Vec3 a, b;
        f32 ra, rb, soft, flat;
    };
    Array<Cone> m_cones;
};

// Puts grids into a mesh. Everything can be made for the right side (x > 0) and be seen on the other, too.
class Shaper {
public:
    explicit Shaper(Grown& grown) : m_grown(grown) {}
    ~Shaper() { close(); }
    void use(render::MaterialId material); // of what comes next

    const Mat4* frame = nullptr; // from the space that all is made in, after mirroring
    const Blob* blob = nullptr;  // light falls on it as on this
    Span<const Vec3> own{};      // normals of the points of a sheet; where one is 0 it is found as for the others
    Vec3 origin{};      // added at last
    f32 side = 1.0f;    // -1: mirrored
    bool swaps = true;  // and moved by the joints of the other side
    f32 meters = 1.0f;  // how large the picture is laid: 2 makes it half as fine
    f32 turns = 0.0f;   // how much of the picture goes around a tube; 0: whole ones that fit
    Vec3 facing{};      // normals are bent this way, as far as `faces` says: tufts and feathers are lit as the skin under them
    f32 faces = 0.0f;

    // Rows of across + 1 points each. They face the way that columns × rows says. closed: the last column is the first again.
    // both: seen from behind, too
    void sheet(Span<const Point> points, u32 across, bool closed, bool both = false);
    // A tube around a curve. shape: how far out a place is, of wide and high, and it may change its color
    using Skin = FunctionRef<f32(u32 ring, f32 angle, Vec3& color)>;
    void tube(Span<const Ring> rings, u32 sides, Skin shape);
    void tube(Span<const Ring> rings, u32 sides);
    void ball(Vec3 at, Vec3 size, Vec3 color, const Tie& tie, u32 sides = 10);
    // A ring lying around `axis`
    void torus(Vec3 at, Vec3 axis, Vec3 out, f32 wide, f32 high, f32 thick, Vec3 color, const Tie& tie, u32 around = 20, u32 sides = 7);
    // From a to b, pointed or cut off
    void cone(Vec3 a, Vec3 b, f32 ra, f32 rb, Vec3 color, const Tie& tie, u32 sides = 10);
    void chain(Span<const Vec3> along, f32 link, Vec3 color, const Tie& from, const Tie& to);
    // Lies along `along`, with its upper side to `above`: long and wide so many meters, bent up or down on its way
    struct Plume {
        Vec3 at{}, along{0, -1, 0}, above{0, 0, 1};
        f32 length = 0.1f, width = 0.03f, bend = 0.0f, point = 0.5f; // point: 0 round, 1 sharp
        Vec3 color{1.0f}, tip{1.0f};
        Tie tie, end;
        bool fine = false; // seen from near and from behind
    };
    void feather(const Plume& plume);
    void lock(const Plume& plume, u32 rows = 3, u32 sides = 4); // a tuft of hair
    void triangle(const Point& a, const Point& b, const Point& c, Vec3 normal);
    void smooth(const Point (&corners)[3], Vec3 a, Vec3 b, Vec3 c); // with a normal for each
    // Single ones that several triangles share
    u32 corner(const Point& p, Vec3 normal) { return vertex(p, normal); }
    void join(u32 a, u32 b, u32 c) { m_grown.mesh.indices.pushAll(a, side < 0.0f ? c : b, side < 0.0f ? b : c); }

private:
    void close();
    u32 vertex(const Point& p, Vec3 normal, bool given = false);
    Grown& m_grown;
    u32 m_first = 0, m_material = 0;
};

// How a curve turns: at three places along it, radians that it would turn on its whole way around x, y and z
struct Bends {
    Vec3 first{}, middle{}, last{};
};
// Rings along a curve. `up` starts as near to `above` as it can.
void sweep(Vec3 from, Vec3 along, Vec3 above, f32 length, const Bends& bends, u32 count, Array<Ring>& rings);
void frames(Array<Ring>& rings, Vec3 above); // from their places alone
Ring at(Span<const Ring> rings, f32 t);
f32 lengthOf(Span<const Ring> rings);

// Those triangles that are in a box, in the shape of the person
void shaped(const Making& making, const Surface& from, const Aabb& where, Surface& to);
// Uses the shape of the person on what was made in the space of the parts. head: it moves with the head.
void settle(const Making& making, Grown& grown, bool head);
Spot settled(const Making& making, const Spot& spot, bool head = false);

// --- What things are made of -----------------------------------------------------------------------------------------------

render::MaterialId skinOf(const Making& making, const char* kind, bool belly = false); // as that of the body: the painters of skin say which
render::MaterialId stuffOf(const Making& making, const char* name);                   // of the library, white: colors are those of the points
Vec3 skinColor(const Making& making);
bool skinPainted(const Making& making); // there are painters of skin, and it is not the library's
// Puts the joints of a chain to where they belong: in the space of the person
void placeChain(characters::PersonKit& kit, u32 first, Span<const Vec3> places);
u32 findChain(const characters::PersonKit& kit, const char* name); // its first joint; animation::kNoJoint
void addChain(characters::PersonKit& kit, const char* name, u32 parent, u32 count, const characters::SwayChain& how);
Vec3 bindPlace(const characters::PersonKit& kit, u32 joint); // where a joint is in the mesh

// --- The pieces -----------------------------------------------------------------------------------------------------------------

void swellHead(const Making& making, geometry::Mesh& head); // skin that rises around horns
void growHorns(const Making& making, Array<Grown>& grown);
void forgetHorns();
bool hornAt(f32 side, f32 t, Spot& spot, f32& radius); // for jewelry, after growHorns
void tailJoints(const custom::Traits& traits, characters::PersonKit& kit);
void growTail(const Making& making, Array<Grown>& grown);
bool hasTail(const custom::Traits& traits);
bool tailAt(f32 t, Spot& spot, f32& radius); // in the space of the person, after growTail
void growLimbs(const Making& making, Array<Grown>& grown);
bool ownFeet(const custom::Traits& traits);
void cutLegs(const Making& making, const Part& part, geometry::Mesh& mesh);
void cutShoes(const Making& making, const Part& part, geometry::Mesh& mesh);
bool hasWings(const custom::Traits& traits);
void wingJoints(const custom::Traits& traits, characters::PersonKit& kit);
void growWings(const Making& making, Array<Grown>& grown);
void growCover(const Making& making, Array<Grown>& grown);
void growShell(const Making& making, Shaper& shaper);
void growJewels(const Making& making, Array<Grown>& grown);
void light(const Making& making); // auras and what else glows and moves

} // namespace nt::packs::models::beast
