#pragma once

#include <Nothonics/Animation/Clip.h>
#include <Nothonics/Animation/Skeleton.h>
#include <Nothonics/Core/Function.h>
#include <Nothonics/Geometry/Mesh.h>
#include <Nothonics/Physics/Ragdoll.h>

namespace nt::characters {

// Joints of the people that the engine can make by itself. In the rest pose they stand at the origin with their arms down and face -z, and all
// joints are turned like the character: +x turns a limb forward, -x bends a knee, +z moves an arm to the right.
// The left side is at -x.
enum Joint : u32 {
    kHips, kSpine, kChest, kNeck, kHead,
    kShoulderL, kElbowL, kWristL, kShoulderR, kElbowR, kWristR,
    kThighL, kKneeL, kAnkleL, kThighR, kKneeR, kAnkleR,
    kJointCount
};

// Materials of the mesh.
enum class Part : u32 { Skin, Hair, Eyes, Shirt, Trousers, Leather, Metal, Cloth, Trim, Sash, Count };

struct HumanoidLook {
    bool armor = false;  // cuirass, pauldrons, bracers, greaves and a helmet
    bool fists = false;  // hands closed around something, along -z of the wrist
    f32 build = 1.0f; // how broad
    bool coat = false;   // a long one of Cloth, open in front, with cuffs and buttons of Trim, a Sash and high boots
    bool beard = false;
    bool longHair = false;
};

inline constexpr f32 kHumanHeight = 1.8f;
inline constexpr f32 kAnkleHeight = 0.085f;
inline constexpr Vec3 kGrip{0.0f, -0.085f, 0.0f}; // of a fist, in the wrist's space; .x of 0.02 towards the palm

animation::Skeleton makeHumanSkeleton();
// The mesh is grown from round shapes around the bones. Takes a moment.
void makeHumanMesh(const animation::Skeleton& skeleton, const HumanoidLook& look, geometry::Mesh& mesh);
// Bones for a ragdoll, and the joints that they belong to.
void makeHumanBones(const animation::Skeleton& skeleton, Array<physics::RagdollBone>& bones, Array<physics::Pose>& poses, Array<u32>& joints);

// Legs that carry a body wherever it goes. Feet stand still on the ground while they carry it, and step to where the body
// will be, so nothing slides, whatever the speed and direction. The rest of the body moves along.
class Gait {
public:
    using Ground = FunctionRef<f32(Vec3 at)>; // height of the ground there

    struct Settings {
        f32 spread = 0.1f;    // of the feet to the sides
        f32 stagger = 0.0f;   // how far the left foot stands in front of the right one, for fighters
        f32 turnOut = 0.12f;  // radians
        f32 crouch = 0.0f;    // meters
        f32 armSwing = 1.0f;
        f32 lean = 1.0f;
    } settings;

    void reset(Vec3 feet, f32 yaw);
    // Where the body is: the point on the ground below it, and the way it faces (0: -z, more is left).
    void update(f32 dt, Vec3 feet, f32 yaw, Vec3 velocity, Ground ground, bool grounded = true);
    // Both feet leave the ground, and land that many seconds later.
    void leap(f32 seconds, f32 height = 0.12f);
    void translate(Vec3 offset);
    // The ground has moved: the feet go with it.
    void carry(const Transform& before, const Transform& after);
    // Writes all joints, relative to a character that stands at the place given to update().
    void pose(const animation::Skeleton& skeleton, animation::Pose& pose, Span<Transform> model) const;
    // Only the legs, for a pose whose hips are where they should be.
    void poseLegs(const animation::Skeleton& skeleton, animation::Pose& pose, Span<Transform> model) const;

    u32 steps() const { return m_steps; }            // so far, for sounds
    Vec3 foot(u32 side) const { return m_feet[side].at; }
    f32 period() const;                              // of two steps at the present speed
    f32 phase() const { return m_phase; }
    f32 hipDrop() const { return m_drop; }

private:
    struct Foot {
        Vec3 at{};       // of the sole below the ankle, in the world
        f32 yaw = 0.0f;
        f32 pitch = 0.0f; // heel up
        f32 lift = 0.0f;
        bool swings = false;
        f32 t = 0.0f, seconds = 0.3f, height = 0.1f;
        Vec3 from{}, to{};
        f32 fromYaw = 0.0f, fromPitch = 0.0f;
        f32 late = 0.0f; // how far the body has gone past it, 0 to 1
    };
    Vec3 home(u32 side) const;
    void begin(u32 side, f32 seconds, f32 height);

    Foot m_feet[2];
    Vec3 m_body{}, m_velocity{}, m_slow{}, m_lean{};
    f32 m_yaw = 0.0f, m_phase = 0.0f, m_time = 0.0f;
    f32 m_height = 0.0f;             // of the ground, smoothed for stairs
    f32 m_drop = 0.0f, m_bounce = 0.0f, m_bounceSpeed = 0.0f;
    f32 m_air = 0.0f;                // 0 to 1
    f32 m_fall = 0.0f;
    u32 m_steps = 0;
    bool m_walks = false, m_grounded = true;
};

// One round of walking on the spot at this velocity, as a clip: 0 is standing. All begin with the left foot.
void bakeGait(const animation::Skeleton& skeleton, Vec3 velocity, animation::KeyframeClip& clip);

} // namespace nt::characters
