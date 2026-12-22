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
    };
    struct Bond {
        u32 a, b;
        Vec3 center;
        f32 area;
    };

    // Pieces without volume are left out of the collision, but keep their number. False if nothing is left.
    bool build(const geometry::Fracture& fracture, u32 maxHullVertices = 20);

    Span<const Piece> pieces() const { return m_pieces.span(); }
    Span<const Bond> bonds() const { return m_bonds.span(); }

private:
    Array<Piece> m_pieces;
    Array<Bond> m_bonds;
    f32 m_smallestBond = 0.0f;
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
    u64 userData = 0;           // of the bodies
};

class Destructible {
public:
    static constexpr u32 kGone = 0xFFFFFFFFu;

    Destructible(World& world, const DestructibleData& data, const DestructibleDesc& desc);
    ~Destructible();
    Destructible(const Destructible&) = delete;
    Destructible& operator=(const Destructible&) = delete;

    // After World::step(): hits do their damage. True if something broke.
    bool update(f32 dt);
    // Damage at a place in the world, as by an impulse (N s) that hits there.
    void damage(Vec3 point, f32 impulse, f32 radius);
    // Breaks every bond.
    void shatter();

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
    const DestructibleData& data() const { return m_data; }

private:
    struct Hit {
        Vec3 point, impulse;
        BodyId body, other;
    };
    void harm(u32 group, Vec3 localPoint, f32 impulse, f32 radius);
    void separate();
    Shape shapeOf(const Array<u32>& pieces, UniquePtr<CompoundData>& out) const;

    World& m_world;
    const DestructibleData& m_data;
    DestructibleDesc m_desc;
    Array<Group> m_groups;
    Array<UniquePtr<CompoundData>> m_compounds; // per group
    Array<u32> m_groupOf;
    Array<f32> m_damage; // per bond, of its strength; 1: broken
    Array<Hit> m_hits;   // of the last step
    u32 m_brokenBonds = 0;
    bool m_changed = false;
};

} // namespace nt::physics
