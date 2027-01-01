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
// Legs of animals: from the hip to the knee, from there to the heel, and from the heel to the ball of the foot, which is just above the ground
inline constexpr Vec3 kAnimalThigh{0.0f, -0.385f, -0.125f}, kAnimalShin{0.0f, -0.300f, 0.195f}, kAnimalFoot{0.0f, -0.225f, -0.110f};
inline constexpr f32 kAnimalHeel = 0.25f; // above the ground
inline constexpr Vec3 kGrip{0.0f, -0.085f, 0.0f}; // of a fist, in the wrist's space; .x of 0.02 towards the palm

// How somebody is put together, as shares of the grown human above: 1 is that one. The joints are turned as those are, so what moves
// people moves these too: it takes its lengths from the skeleton (Lengths).
struct Proportions {
    f32 torso = 1.0f, neck = 1.0f;     // from the hips to the neck, and from there to the head
    f32 shoulders = 1.0f, hips = 1.0f; // how far the joints of the arms and those of the legs are apart
    f32 lowered = 0.0f;                // meters that the shoulders hang lower
    f32 upperArm = 1.0f, forearm = 1.0f, thigh = 1.0f, shin = 1.0f;
    f32 foot = 1.0f;                   // how large the feet are: the ankles are that much higher
    f32 animal = 0.0f;                 // 1: legs of an animal, which stands on its toes: the ankle is a heel high above the ground
    // How large and thick parts are, for what has to be as thick as the body: ragdolls, cloth, hands around something
    f32 head = 1.0f, hand = 1.0f, chest = 1.0f, waist = 1.0f, arm = 1.0f, leg = 1.0f, belly = 0.0f;
    bool operator==(const Proportions&) const = default;
};

// The lengths of a skeleton that moving needs, in meters
struct Lengths {
    f32 thigh = 0.42f, shin = 0.415f, ankle = kAnkleHeight; // the last: how high it is when the foot stands flat
    f32 high = 0.835f;                                      // how far the ankle is below the beginning of the leg when they stand upright
    f32 aside = 0.095f, below = 0.04f;                      // where the legs begin, from the hips
    f32 ball = 0.1f;                                        // how far the ball of the foot is before the ankle
    f32 upperArm = 0.285f, forearm = 0.255f, shoulder = 0.185f, raised = 0.165f; // the last two: where the arms begin, from the chest
    f32 torso = 1.0f, hand = 1.0f, head = 1.0f, deep = 0.0f, belly = 0.0f; // how large they are, and how far chest and belly come out farther than usual, in meters
    bool usual = true;                                      // exactly the grown human

    f32 arm() const { return upperArm + forearm; }
    f32 legs() const { return usual ? 1.0f : high / 0.835f; } // against those of the grown human
    f32 arms() const { return usual ? 1.0f : arm() / 0.54f; }
    // Steps are thought of with the legs of the grown human, who is legs() times as large. From there to these: where an ankle is when
    // the foot is turned so, and looks that way (for its place under the body), and where the hips are.
    Vec3 ankleFrom(Vec3 ankle, Quat turn, Quat facing) const;
    Vec3 hipsFrom(Vec3 hips, Quat turn) const;
    Vec3 grip() const { return kGrip * hand; } // of a fist, in the wrist's space
    f32 shoulders() const { return ankle + high + below + 0.3f * torso + raised; } // how high they are
    f32 apart() const { return usual ? 0.095f : aside / legs(); } // the beginning of the leg from the middle, for those legs
    // Where a hand goes that would be at `fromChest` on the grown human: as far from its shoulder as this arm is long
    Vec3 reach(Vec3 fromChest) const;
};
Lengths lengthsOf(const animation::Skeleton& skeleton, const Proportions& built = {});

animation::Skeleton makeHumanSkeleton();
animation::Skeleton makeHumanSkeleton(const Proportions& built);
// The mesh is grown from round shapes around the bones. Takes a moment.
void makeHumanMesh(const animation::Skeleton& skeleton, const HumanoidLook& look, geometry::Mesh& mesh);
// Bones for a ragdoll, and the joints that they belong to. size: of the whole person, as of Person::create
void makeHumanBones(const animation::Skeleton& skeleton, Array<physics::RagdollBone>& bones, Array<physics::Pose>& poses, Array<u32>& joints, const Proportions& built = {}, f32 size = 1.0f);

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
    void scale(f32 by); // the character has become 1 / by as large: the feet stay where they stand
    void use(const Lengths& lengths); // of other legs than those of a grown human. The feet stay where they stand
    // The ground has moved: the feet go with it.
    void carry(const Transform& before, const Transform& after);
    // Writes all joints, relative to a character that stands at the place given to update().
    void pose(const animation::Skeleton& skeleton, animation::Pose& pose, Span<Transform> model) const;
    // Only the legs, for a pose whose hips are where they should be.
    void poseLegs(const animation::Skeleton& skeleton, animation::Pose& pose, Span<Transform> model) const;

    u32 steps() const { return m_steps; }            // so far, for sounds
    Vec3 foot(u32 side) const { return m_feet[side].at * m_lengths.legs(); }
    f32 period() const;                              // of two steps at the present speed
    f32 phase() const { return m_phase; }
    f32 hipDrop() const { return m_drop * m_lengths.legs(); }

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

    Lengths m_lengths;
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
