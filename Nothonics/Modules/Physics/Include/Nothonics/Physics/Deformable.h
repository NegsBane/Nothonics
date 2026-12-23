#pragma once

#include <Nothonics/Physics/World.h>

// Cloth and soft bodies: particles held together by constraints (extended position-based dynamics).
//
//   Deformable flag;
//   makeClothGrid(flag, 20, 30, 0.05f, 0.4f, Pose{...});
//   flag.pin(0);
//   flag.settings.wind = Vec3{4, 0, 1};
//   flag.step(world, dt);                 // before or after World::step()
//   upload(flag.positions(), flag.normals(), flag.triangles());
namespace nt::physics {

struct DeformableSettings {
    u32 substeps = 10;        // more: stiffer
    f32 damping = 0.2f;       // fraction of the velocity lost per second
    f32 friction = 0.4f;
    f32 thickness = 0.02f;    // distance kept from bodies, and between parts of the same cloth
    bool collideWorld = true;
    bool selfCollision = false;
    Vec3 wind{};              // air velocity, m/s
    f32 airResistance = 0.1f; // force per area and air speed; 0: no wind
    f32 turbulence = 0.0f;    // of the air that goes past, as a share of its speed: cloth that flutters
    CollisionFilter filter;
    BodyId ignore;            // passes through this one: the body of who wears it
};

// A ball at each end and what is between: a limb.
struct RoundedCone {
    Vec3 a{}, b{};
    f32 radiusA = 0.1f, radiusB = 0.1f;
};
// Moves a point that is inside, or nearer than the margin, out of it. True if it was; `along`: how far from a to b.
bool pushOut(const RoundedCone& cone, f32 margin, Vec3& point, Vec3* normal = nullptr, f32* along = nullptr);

class Deformable {
public:
    DeformableSettings settings;

    // --- Building ---
    void clear();
    // mass 0: does not move by itself.
    u32 addParticle(Vec3 position, f32 mass);
    // Compliance: meters of stretch per newton (0: as stiff as the substeps allow).
    void addDistance(u32 a, u32 b, f32 compliance = 0.0f);
    // Keeps two apart, at least so far: cloth that does not stay folded over. It counts as a distance for setRest().
    void addStrut(u32 a, u32 b, f32 least, f32 compliance = 0.0f);
    // Keeps the volume of a tetrahedron.
    void addVolume(u32 a, u32 b, u32 c, u32 d, f32 compliance = 0.0f);
    // Surface triangles, for wind, normals and drawing.
    void addTriangle(u32 a, u32 b, u32 c) { m_triangles.pushAll(a, b, c); }
    // Call after building: sorts out which particles are neighbors.
    void finish();

    // --- Attachments ---
    void pin(u32 particle);                      // holds it in place
    void pinTo(u32 particle, Vec3 position);     // and moves it there during the next step
    void attach(u32 particle, const World& world, BodyId body); // follows the body, and pulls on it
    void release(u32 particle);
    // What the cloth stays out of, besides the bodies of the world: the limbs of who wears it. During the next step they
    // move from where they were to here. It is fast and holds on to nothing: they do not feel the cloth.
    void setLimbs(Span<const RoundedCone> limbs);
    // Another length for a distance, by its number in the order of addDistance: sails that are taken in, muscles.
    void setRest(u32 distanceConstraint, f32 length) { m_distances[distanceConstraint].rest = length; }
    // A hole: the triangles around a point go, and the wind blows through. Returns how many went.
    u32 tear(Vec3 point, f32 radius);
    // Where a line goes through the surface first: 0 to 1 of the way; more than 1 if it does not.
    f32 crossing(Vec3 from, Vec3 to) const;

    // --- Simulation ---
    void step(World& world, f32 dt);
    void applyImpulse(u32 particle, Vec3 impulse);
    void translate(Vec3 offset);
    void place(Span<const Vec3> positions); // all of them, at rest there; pinned ones too

    // --- Results ---
    u32 particleCount() const { return m_positions.size(); }
    Span<const Vec3> positions() const { return m_positions.span(); }
    Span<const Vec3> velocities() const { return m_velocities.span(); }
    Span<const u32> triangles() const { return m_triangles.span(); }
    u32 version() const { return m_version; } // another number when the triangles have changed
    // Smooth vertex normals of the surface.
    Span<const Vec3> normals();
    Aabb bounds() const;
    f32 volume() const;     // summed over the tetrahedra
    f32 restVolume() const; // when it was built
    f32 length(u32 distanceConstraint) const;

private:
    struct Distance {
        u32 a, b;
        f32 rest;
        f32 compliance;
        f32 lambda = 0.0f; // of this substep
        bool least = false; // may be longer
    };
    struct Tetrahedron {
        u32 v[4];
        f32 rest; // six times the volume
        f32 compliance;
        f32 lambda = 0.0f;
    };
    struct Attachment {
        u32 particle;
        BodyId body; // invalid: a point in the world
        Vec3 point;  // in the body's space, or the world
        f32 inverseMass; // to restore
    };
    struct Collision {
        u32 particle;
        Vec3 normal;
        f32 offset; // dot(normal, p) >= offset
        Vec3 surfaceVelocity;
        BodyId body; // dynamic ones feel the contact
    };

    void findCollisions(const World& world, f32 dt);
    void findSelfCollisions(f32 dt);
    void findLimbs(f32 dt);

    Array<Vec3> m_positions, m_previous, m_velocities, m_rest;
    Array<f32> m_inverseMass;
    Array<Distance> m_distances;
    Array<Tetrahedron> m_tetrahedra;
    Array<u32> m_triangles;
    u32 m_version = 0;
    Array<Attachment> m_attachments;
    Array<Vec3> m_normals;
    Array<Collision> m_collisions;
    struct NearPair {
        u32 a, b;
    };
    Array<NearPair> m_nearPairs;
    Array<RoundedCone> m_limbs, m_limbsBefore;
    struct NearLimb {
        u32 particle, limb;
    };
    Array<NearLimb> m_nearLimbs;
    f32 m_time = 0.0f; // of the whirls
};

// A rectangular cloth of columns x rows particles in the pose's XY plane, hanging down (-y) from its
// top left corner; particle i = row * columns + column. massPerArea in kg/m^2 (cotton: 0.15).
void makeClothGrid(Deformable& out, u32 columns, u32 rows, f32 spacing, f32 massPerArea, const Pose& pose, f32 bendCompliance = 1e-3f);
// Cloth from any triangle mesh (a dress): the vertices become particles.
void makeClothMesh(Deformable& out, Span<const Vec3> positions, Span<const u32> indices, f32 massPerArea, f32 bendCompliance = 1e-3f);

// A soft block of cells x cells x cells elements.
void makeSoftBox(Deformable& out, Vec3 halfExtents, u32 cells, f32 mass, const Pose& pose, f32 compliance = 1e-4f);
// Fills a closed mesh with a lattice of about `resolution` cells along its longest side. The surface
// of the lattice is drawn and collides; `binding`, when given, ties each mesh vertex to it, so that
// deformMesh() can bend the original mesh along.
struct SoftBinding {
    u32 particles[4];
    f32 weights[4];
};
bool makeSoftMesh(Deformable& out, Span<const Vec3> positions, Span<const u32> indices, u32 resolution, f32 mass, f32 compliance = 1e-4f, Array<SoftBinding>* binding = nullptr);
void deformMesh(const Deformable& body, Span<const SoftBinding> binding, Span<Vec3> positions);

} // namespace nt::physics
