#pragma once

#include <Nothonics/Animation/RagdollBinding.h>
#include <Nothonics/Characters/Auras.h>
#include <Nothonics/Characters/Climber.h>
#include <Nothonics/Characters/Rower.h>
#include <Nothonics/Characters/Humanoid.h>
#include <Nothonics/Characters/Motions.h>
#include <Nothonics/Characters/Sway.h>
#include <Nothonics/Runtime/Engine.h>
#include <Nothonics/Runtime/Model.h>

namespace nt::characters {

// How somebody carries themselves whatever they do: turns that are added to all motion, in radians. + leans forward
struct Carriage {
    f32 hips = 0.0f, spine = 0.0f, chest = 0.0f, neck = 0.0f, head = 0.0f;
    f32 shoulders = 0.0f; // rounded: the arms hang farther forward
    f32 armsOut = 0.0f;   // the arms are held away from a broad body, and thick arms from any
    f32 knees = 0.0f;     // meters that they stand lower
    bool any() const { return hips != 0.0f || spine != 0.0f || chest != 0.0f || neck != 0.0f || head != 0.0f || shoulders != 0.0f || armsOut != 0.0f || knees != 0.0f; }
};

// What people look like: shared by all that look the same. Must outlive them.
struct PersonKit {
    animation::Skeleton skeleton;
    geometry::Mesh mesh;
    Array<render::MaterialId> materials;
    HumanoidLook look;
    Proportions built;  // what the skeleton was made from
    Carriage carriage;
    // What they wear besides, each at a joint: hats, belts with weapons.
    struct Extra {
        Joint joint = kHead;
        render::MeshId mesh = render::kInvalidMesh;
        Array<render::MaterialId> materials;
        Transform offset;
    };
    Array<Extra> extras;
    // makes them, below the entity with the animation. made: gets their entities
    void dress(ecs::World& world, ecs::Entity body, Array<ecs::Entity>* made = nullptr) const;

    // For ragdolls: LimpBody.h
    Array<physics::RagdollBone> bones;
    Array<physics::Pose> restBones;
    animation::RagdollBinding binding;

    // Colors by part, sRGB; 0: the usual one.
    void make(runtime::Engine& engine, const HumanoidLook& how, Span<const u32> colors = {});

    // Instead of a grown body: a figure that somebody has modeled and NtModel --rig has tied to the skeleton (Figure.h). The model
    // must outlive the people. finish: the material of each part, by its name; `own` is the one in the file. False: it is
    // tied to something else.
    bool wear(const runtime::Model& figure, FunctionRef<render::MaterialId(StringView part, render::MaterialId own)> finish);
    const geometry::Mesh* figure = nullptr;

    // What burns, glows or flies around them
    Array<Aura> auras;

    // What swings: the skeleton has their joints after those of the body
    Array<SwayChain> chains;

    // How far the chest goes forward with all that is worn, seen from its joint: below, in the middle and above. A beard lies on
    // that. 0: as limbsOf says
    Vec3 front[3];

    f32 size = 0.0f;  // how tall these people are, as Person::create wants it; 0: whoever creates them knows
    u32 revision = 0; // counts how often it has become another body
    f32 clear = 0.0f, spirit = 0.0f; // see-through, and as spirits are (render::Scene::setGhostly)

    // Recorded motion to walk with, if there is some: it may come later, and must outlive the people. Without it the legs
    // take their steps by a formula (Gait).
    const MotionSet* motions = nullptr;
};

// Somebody who walks around: a Character with a body that moves its legs. Not to be moved in memory.
class Person {
public:
    static constexpr f32 kRadius = 0.28f;

    Person() = default;
    Person(const Person&) = delete;
    Person& operator=(const Person&) = delete;

    // size: 1 is a grown human, 0.6 a halfling, 2 an ogre.
    void create(runtime::Engine& engine, const PersonKit& kit, Vec3 feet, f32 yaw, f32 size = 1.0f);
    void destroy();
    bool exists() const { return m_engine != nullptr; }

    // Each fixed step: the velocity that is wanted, along the ground. Speeds up and slows down as people can.
    void walk(Vec3 wanted, f32 dt);
    void turn(f32 toYaw, f32 radiansPerSecond, f32 dt);
    void jump(f32 speed = 4.6f);
    bool crouch(bool down); // false: no room to get up
    bool crouches() const { return m_crouches; }
    void teleport(Vec3 feet, f32 yaw);

    // On a horse, or at the oars: sits astride at a joint of something else, and goes along with it, without colliding.
    void sitOn(ecs::Entity animated, u32 joint, Vec3 seat, f32 theirSize = 1.0f); // seat: where the hips are, from the joint
    // On a bench of something that has no joints, a boat: turned so far to the left of where it looks. `rower` says what the hands do.
    void sitIn(ecs::Entity boat, Vec3 seat, f32 turned);
    bool inBoat() const { return m_sits && m_bench; }
    void standUp(Vec3 feet, f32 yaw);
    bool sits() const { return m_sits; }
    // Falls to the ground and stays there, or gets up again. Nothing collides with those who lie.
    void lie(bool down, bool forward = false);
    bool lies() const { return m_lies; }
    Vec3 wind{};                        // where they are, m/s: for hair, tails and all else that swings
    f32 saddle = 0.3f;                  // how broad the back is that they ride on, meters from its middle
    f32 astride = 0.62f;                // how far the knees are apart, radians to each side
    // In water that is deep enough they swim: flat along their way with strokes and kicks, or treading it where they stay
    bool swims() const { return m_swims > 0.5f; }
    f32 afloat() const { return m_swims; } // 0 to 1, as it comes and goes
    // On a ladder both hands are on it, so what they held is put away: how much of that, 0 to 1, as it comes and goes
    bool onLadder() const;
    // The same at the oars.
    f32 climbs() const { return inBoat() ? rower.holds() : climber.climbs() ? climber.hands() : m_climbs; }
    // The hands and feet on the rungs or at the oars again, after others have changed the pose
    void holdOn(const animation::Skeleton& skeleton, animation::Pose& pose, Span<Transform> model) const {
        if (inBoat()) rower.holdOn(skeleton, pose, model);
        else climber.holdOn(skeleton, pose, model);
    }
    f32 swimShare = 0.45f;              // of the speed that is wanted: nobody swims as fast as they run

    Vec3 feet() const;      // after the last step
    Vec3 shownFeet() const; // as drawn
    Transform shownPlace() const; // the feet and which way they face, as drawn
    Vec3 velocity() const { return m_velocity; }
    Vec3 facing() const { return Quat::fromAxisAngle({0, 1, 0}, yaw).rotate({0, 0, -1}); }
    bool grounded() const;
    physics::CharacterController* controller() const { return m_engine->characterOf(entity); }
    Span<const Transform> joints() const { return m_model.span(); } // of the last frame, from the feet: by Joint
    const HumanoidLook& look() const { return m_kit->look; }
    const PersonKit& kit() const { return *m_kit; }
    const Lengths& lengths() const { return m_lengths; } // of arms and legs
    f32 height() const { return m_halfHeight + m_radius; }         // of the entity above the feet
    f32 size() const { return m_size; }
    f32 radius() const { return m_radius; }

    ecs::Entity entity; // the Character
    ecs::Entity body;   // the mesh, below it
    Gait gait;
    Walker motion;          // takes the place of the gait when the kit has motions
    Climber climber;
    Rower rower;
    bool walks() const { return motion.ready(); }
    // Only the legs again, after the hips of a pose have changed: the feet stay where they stand
    void poseLegs(const animation::Skeleton& skeleton, animation::Pose& pose, Span<Transform> model) const;
    u32 steps() const { return motion.ready() ? motion.steps() : gait.steps(); } // so far, for sounds
    f32 yaw = 0.0f;
    f32 agility = 22.0f; // m/s^2
    bool atEase = false;     // when they stand they stand calmly: the feet below the hips and the arms at their sides, as in a character creator
    bool led = false;        // something else moves and turns the Character, such as a NavAgent
    // Changes the pose after the walking: local transforms of the joints, which adjust() may read and write.
    void (*adjust)(Person& person, animation::Pose& pose, Span<Transform> model, f32 dt, void* user) = nullptr;
    void* user = nullptr;

private:
    static void posed(ecs::World& world, ecs::Entity entity, const animation::Skeleton& skeleton, Span<Transform> local, void* user);

    runtime::Engine* m_engine = nullptr;
    const PersonKit* m_kit = nullptr;
    animation::Pose m_pose;
    Array<Transform> m_model;
    Vec3 m_velocity{};
    void swimming(f32 dt, bool swims, const animation::Skeleton& skeleton);
    void climbing(f32 dt, bool climbs, const animation::Skeleton& skeleton);
    f32 standing() const;
    f32 m_size = 1.0f, m_radius = kRadius;
    bool m_sits = false, m_bench = false, m_lies = false, m_forward = false;
    f32 m_lift = 0.0f; // of somebody who sits: how far the middle of the body is above the hips
    f32 m_lying = 0.0f, m_lieSpeed = 0.0f;
    void lying(f32 dt, const animation::Skeleton& skeleton);
    void refit(); // the lengths of the kit
    void redress(); // the kit has become another body
    void sway(f32 dt, const animation::Skeleton& skeleton, Span<Transform> local);
    Array<ecs::Entity> m_extras;
    Sway m_sway;
    Array<physics::RoundedCone> m_limbs;
    u32 m_revision = 0;
    f32 m_seen = 0.0f;       // seconds until it is looked again whether somebody is near enough to see what swings
    bool m_ownSize = false;  // as tall as the kit says
    bool m_near = true;
    void carried(const animation::Skeleton& skeleton, f32 legs);
    void easing(f32 dt, const animation::Skeleton& skeleton);
    void easeLegs(const animation::Skeleton& skeleton, animation::Pose& pose, Span<Transform> model) const;
    Lengths m_lengths;
    f32 m_ease = 0.0f, m_calm = 0.0f; // how much of the calm stand there is, and the time in it
    Vec3 m_ankles[2] = {};
    Quat m_soles[2] = {};
    f32 m_halfHeight = 0.0f, m_crouch = 0.0f, m_swims = 0.0f, m_stroke = 0.0f, m_ahead = 0.0f, m_climbs = 0.0f, m_rung = 0.0f;
    bool m_crouches = false;
    AuraPlayer m_auras;
    ecs::Entity m_ladder;
    ecs::Entity m_ground; // that it stood on in the last frame, and where that was
    Transform m_groundPlace;
};

} // namespace nt::characters
