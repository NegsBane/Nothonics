#pragma once

#include <Game/Person.h>

#include <Nothonics/Animation/RagdollBinding.h>
#include <Nothonics/Math/Geometry.h>

namespace sandbox {

// What the upper body of a fighter does: relative to the middle of the chest and to where the fighter faces (right, up,
// back), so that it goes along with everything that the legs do.
struct Stance {
    nt::Vec3 hand;      // the right fist, around the sword's grip
    nt::Vec3 blade;     // from there to the tip
    nt::Vec3 edge{};    // the side that the wrist comes from: the sharp edge is on the other one. 0: as the arm wants
    nt::Vec3 shield;    // its middle
    nt::Vec3 normal;    // the way that it faces
    nt::f32 twist = 0;  // of the torso, more is left
    nt::f32 bend = 0;   // forward
    nt::f32 side = 0;   // to the right
    nt::f32 sink = 0;   // meters, into the knees
};

// The parts that can be hit, each with a shape of its own around the bones.
enum class BodyPart : nt::u8 { Head, Neck, Chest, Belly, UpperArmL, UpperArmR, ForearmL, ForearmR, ThighL, ThighR, ShinL, ShinR, FootL, FootR, Count };
inline constexpr nt::u32 kBodyParts = static_cast<nt::u32>(BodyPart::Count);
const char* partName(BodyPart part);
nt::f32 partDamage(BodyPart part);

struct HitBox {
    bool box = false;
    nt::Capsule capsule; // of a limb
    nt::Obb obb;         // of the torso
};

struct Shield { // a round one, in the world
    nt::Vec3 at{}, normal{0, 0, -1};
    static constexpr nt::f32 kRadius = 0.31f, kThickness = 0.05f;
};

// Everything that can touch something else, at one moment.
struct FighterShape {
    HitBox parts[kBodyParts];
    nt::Segment blade; // from the guard to the tip
    Shield shield;
};
// Of moments one after the other: between them things move in straight lines.
FighterShape lerp(const FighterShape& a, const FighterShape& b, nt::f32 t);

inline constexpr nt::f32 kBladeRadius = 0.014f;
bool touches(const nt::Segment& blade, const HitBox& part, nt::Vec3& at);
bool touches(const nt::Segment& blade, const Shield& shield, nt::Vec3& at);

enum class Attack : nt::u8 { Slash, Backhand, Overhead, Thrust, Count };

// What a player or the computer wants a fighter to do.
struct Command {
    nt::Vec3 move{}; // along the ground, up to 1 long
    bool run = false;
    bool block = false;          // as long as it is set; the first moment of it parries
    bool attack = false, thrust = false, dodge = false; // once
    bool heavy = false;          // once: over the head and down
    nt::f32 aim = 0.0f;          // -1 legs, 0 chest, 1 head
    nt::Vec3 face{};             // not 0: attacks go this way, when there is no opponent
};

// What a blade meets first on its way.
struct Contact {
    enum class Kind : nt::u8 { None, Shield, Blade, Body } kind = Kind::None;
    BodyPart part = BodyPart::Chest;
    nt::Vec3 at{};        // in the world
    nt::Vec3 velocity{};  // of the blade there
    nt::f32 when = 1.0f;  // 0 to 1, of this frame
};

// Something else than a fighter in the way of the blade: a body of the physics.
struct BladeHit {
    nt::physics::BodyId body;
    nt::Vec3 at{};
    nt::Vec3 velocity{}; // of the blade there
    bool first = false;  // it was there already when the blade set out
};
enum class BladePasses : nt::u8 { Through, Stops };

// Somebody with a sword and a shield. Legs carry the body, the torso swings the arms, and the hands follow a path to
// which the joints are solved, so all of it blends from any moment into any other.
class Fighter {
public:
    enum class Act : nt::u8 { Ready, Attack, Rebound, Dodge, Hurt, Stagger, Fallen };

    // Meshes and materials that all fighters share.
    struct Gear {
        nt::render::MeshId sword, shield;
        nt::render::MaterialId steel, grip, wood, iron;
    };
    static Gear makeGear(nt::runtime::Engine& engine);

    void create(nt::runtime::Engine& engine, const PersonKit& kit, const Gear& gear, nt::render::MaterialId colors, nt::Vec3 feet, nt::f32 yaw);
    void destroy();

    void update(nt::f32 dt, const Command& command, nt::Vec3 opponent, bool opponentStands); // each frame, before the engine
    void step(nt::f32 dt);                                             // each fixed step
    void place(const Fighter* other);                                  // after the engine: where everything is now
    void bonePoses(const nt::animation::RagdollBinding& binding, nt::Span<nt::physics::Pose> bones) const; // in the world
    void fallDown(); // takes the body and the gear away: something else shows them

    // What happens to it
    void blocked(bool parried);                 // its blade has met a shield or another blade
    void strikes();                             // its blade has met somebody
    void defends(nt::f32 power, bool parry);    // its shield has stopped a blade
    void hurt(BodyPart part, nt::f32 damage, nt::Vec3 at, nt::Vec3 push);
    void push(nt::Vec3 velocity) { m_push += velocity; }
    void meet(Fighter* other) { m_rival = other; } // whom the blade can hit; null: nobody
    Contact take();                                // what the blade has met in this frame, once
    // Called while the blade is on its way, for every body in it, once per attack. Not the place to change the physics.
    void (*meets)(void* user, const BladeHit& hit, BladePasses& passes) = nullptr;
    void* meetsUser = nullptr;

    Act act() const { return m_act; }
    Attack attack() const { return m_attack; }
    nt::u32 attacks() const { return m_attacks; } // so far
    nt::f32 clock() const { return m_clock; }
    bool striking() const;                  // the blade is on its way
    nt::f32 untilStrike() const;            // seconds
    bool open() const { return m_act == Act::Stagger; }
    bool blocks() const { return m_block && (m_act == Act::Ready); }
    bool parries() const { return blocks() && m_raised < 0.24f; }
    nt::f32 power() const;                  // damage of this attack
    nt::Vec3 facing() const { return person.facing(); }
    nt::Vec3 chest() const;
    static constexpr nt::f32 kBlade = 0.8f;

    Person person;
    nt::f32 health = 100.0f, stamina = 100.0f, shownHealth = 100.0f;
    FighterShape now, before;    // shapes at this frame and the last one
    nt::Vec3 tipVelocity{};
    nt::ecs::Entity sword, shield;
    bool landed = false;         // this attack has hit something already
    nt::f32 struck[kBodyParts] = {}; // seconds since each part was hit, for drawing
    nt::f32 spent = 0.0f;        // seconds without strength

private:
    static void adjust(Person& person, nt::animation::Pose& pose, nt::Span<nt::Transform> model, nt::f32 dt, void* user);
    void solve(nt::animation::Pose& pose, nt::Span<nt::Transform> model, nt::f32 dt);
    void compose(nt::animation::Pose& pose, nt::Span<nt::Transform> model);
    Contact sweep(const FighterShape& next, nt::f32 dt) const;
    nt::f32 sweepWorld(const FighterShape& next, nt::f32 dt); // 0 to 1: where it stops
    Stance faded() const; // what the act wants, with the rest of what was before
    void begin(Act act);
    void beginAttack(Attack attack);
    Stance wanted() const;
    void fill(FighterShape& shape) const;

    nt::runtime::Engine* m_engine = nullptr;
    const PersonKit* m_kit = nullptr;
    Act m_act = Act::Ready;
    Attack m_attack = Attack::Slash, m_next = Attack::Slash;
    nt::u32 m_attacks = 0;
    bool m_queued = false, m_block = false, m_run = false, m_fresh = true;
    nt::f32 m_clock = 0.0f, m_since = 0.0f, m_raised = 1.0f, m_rest = 0.0f, m_blend = 0.2f, m_aim = 0.0f, m_guard = 0.0f, m_limp = 0.0f;
    Stance m_shown{}, m_offset{};
    nt::Vec3 m_move{}, m_dodge{}, m_push{}, m_opponent{}, m_threat{}, m_gaze{}; // m_gaze: where the eyes are, which take a moment to follow
    nt::f32 m_attention = 0.0f;         // of the head to it
    bool m_threatened = false, m_opponentStands = true;
    nt::f32 m_threatPart = 0.0f;
    nt::Vec3 m_shake{}, m_shakeSpeed{}; // of the torso when it is hit: forward, twist, side
    nt::Vec3 m_avoid{};                 // the hand moves out of the way of others
    nt::Transform m_model[kJointCount];
    nt::animation::Pose m_base; // of the legs alone
    Fighter* m_rival = nullptr;
    Contact m_contact;
    nt::Array<nt::physics::BodyId> m_met; // by this attack
    bool m_setsOut = false;
    nt::Vec3 m_face{};
    nt::f32 m_clockBefore = 0.0f;
};

} // namespace sandbox
