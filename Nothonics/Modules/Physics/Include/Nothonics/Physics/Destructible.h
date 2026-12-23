#pragma once

#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Physics/World.h>

// Things that break: a wall, a vase, a house. The pieces are made beforehand (geometry::fractureMesh); bonds hold
// them together until hits break them. What still hangs together moves as one body; what is anchored stands still
// until its last connection to the anchor is gone.
//
//   geometry::Fracture broken;  geometry::fractureMesh(wallMesh, {}, broken);
//   DestructibleData data;      data.build(broken);
//   DestructibleDesc desc;      desc.pose = ...;  desc.anchors = Aabb{{-9, -0.1f, -9}, {9, 0.1f, 9}};  // its foot
//   Destructible wall(world, data, desc);
//   each step:  world.step(dt);  wall.update(dt);
//   draw piece i's mesh at wall.piecePose(i)
//
// A sword or a hammer that is no body itself: wall.strike({.point = where, .impulse = direction * 80.0f, .pieces = 3});
namespace nt::geometry {
struct Fracture;
}

namespace nt::physics {

// Shared by all things of one kind, and must outlive them.
class DestructibleData {
public:
    struct Piece {
        ConvexHullData hull; // around its center
        Vec3 center;
        f32 volume = 0.0f;
        Aabb bounds; // in the whole
        u32 part = 0; // of geometry::assembleFracture
    };
    struct Bond {
        u32 a, b;
        Vec3 center;
        f32 area;
        f32 strength;
    };

    // Pieces without volume are left out of the collision, but keep their number. False if nothing is left.
    bool build(const geometry::Fracture& fracture, u32 maxHullVertices = 20);

    Span<const Piece> pieces() const { return m_pieces.span(); }
    Span<const Bond> bonds() const { return m_bonds.span(); }
    f32 volume() const { return m_volume; }
    const Aabb& bounds() const { return m_bounds; } // of the whole

private:
    Array<Piece> m_pieces;
    Array<Bond> m_bonds;
    f32 m_smallestBond = 0.0f, m_volume = 0.0f;
    Aabb m_bounds = Aabb::empty();
    friend class Destructible;
};

struct DestructibleDesc {
    Pose pose;
    Vec3 velocity{}, angularVelocity{};
    f32 density = 2000.0f;      // kg/m^3: brick and concrete 2000, wood 600, glass 2500
    f32 toughness = 600.0f;     // impulse that breaks a square meter of bond, N s: glass 30, wood 1500
    f32 crackRadius = 0.6f;     // how far a hit is felt, m
    Aabb anchors = Aabb::empty(); // pieces that touch this box (in the thing's space) are fixed to the world
    Material material;
    CollisionFilter filter;
    f32 debrisSeconds = 0.0f;   // single loose pieces vanish after this time; 0: never
    f32 debrisMass = 0.0f;      // what comes loose and is lighter than this, kg, gets the other filter: so that shards do
    CollisionFilter debrisFilter; // not stop anybody
    u64 userData = 0;           // of the bodies
};

// A blow. What comes loose flies off along the impulse, and away from where it was hit.
struct StrikeDesc {
    Vec3 point{};
    Vec3 impulse{};        // N s: a sword 40 to 80, a sledgehammer 150
    f32 radius = 0.5f;     // how far it is felt, m
    u32 pieces = 0;        // so many of the nearest come off in any case, however tough it is
    f32 scatter = 0.5f;    // speed away from the point, as a part of that along the impulse
    f32 maxSpeed = 7.0f;   // that pieces can get, m/s
};
struct StrikeResult {
    u32 bonds = 0;  // broken
    u32 pieces = 0; // that came off what they belonged to
};

class Destructible {
public:
    static constexpr u32 kGone = 0xFFFFFFFFu;

    Destructible(World& world, const DestructibleData& data, const DestructibleDesc& desc);
    ~Destructible();
    Destructible(const Destructible&) = delete;
    Destructible& operator=(const Destructible&) = delete;

    // After World::step(): hits do their damage. True if something broke, also by the functions below since the last time.
    bool update(f32 dt);
    // Damage at a place in the world, as by an impulse (N s) that hits there.
    void damage(Vec3 point, f32 impulse, f32 radius);
    StrikeResult strike(const StrikeDesc& strike);
    // Breaks every bond.
    void shatter();
    // Lets go of the anchors: what hung there falls.
    void release();
    // Puts pieces back where they were in the first group, the one that stays when parts come off, wherever they are now.
    // They hold on to what is there, as strong as new. Pieces that would touch nothing stay away; returns how many came back.
    u32 mend(Span<const u32> pieces);

    struct Group { // pieces that hang together
        BodyId body;
        Array<u32> pieces;
        bool anchored = false;
        f32 age = 0.0f; // seconds since it broke off
    };
    u32 groupCount() const { return m_groups.size(); }
    const Group& group(u32 index) const { return m_groups[index]; }
    u32 groupOf(u32 piece) const { return m_groupOf[piece]; } // kGone: vanished
    Pose piecePose(u32 piece) const;
    BodyId body(u32 piece) const { return m_groupOf[piece] == kGone ? BodyId{} : m_groups[m_groupOf[piece]].body; }
    bool intact() const { return m_brokenBonds == 0; }
    u32 brokenBonds() const { return m_brokenBonds; }
    u32 version() const { return m_version; } // another number when pieces have come off or back
    f32 largestPart() const; // of what hangs together: its share of the whole, 0 to 1
    const DestructibleData& data() const { return m_data; }

private:
    struct Hit {
        Vec3 point, impulse;
        BodyId body, other;
    };
    void harm(u32 group, Vec3 localPoint, f32 impulse, f32 radius);
    void separate();
    void breakBond(u32 bond);
    CollisionFilter filterOf(const Group& group, f32 mass) const;
    Shape shapeOf(const Array<u32>& pieces, UniquePtr<CompoundData>& out) const;
    void reshape(u32 group); // after its pieces have changed

    World& m_world;
    const DestructibleData& m_data;
    DestructibleDesc m_desc;
    Array<Group> m_groups;
    Array<UniquePtr<CompoundData>> m_compounds; // per group
    Array<u32> m_groupOf;
    Array<f32> m_damage; // per bond, of its strength; 1: broken
    Array<Hit> m_hits;   // of the last step
    u32 m_brokenBonds = 0, m_version = 0;
    bool m_changed = false; // bonds have broken since separate()
    bool m_broke = false;   // and since update()
};

} // namespace nt::physics
