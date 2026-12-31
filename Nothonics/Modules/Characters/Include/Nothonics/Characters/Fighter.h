#pragma once

#include <Nothonics/Animation/RagdollBinding.h>
#include <Nothonics/Characters/Person.h>
#include <Nothonics/Math/Geometry.h>

namespace nt::characters {

// What the upper body of a fighter does: relative to the middle of the chest and to where the fighter faces (right, up,
// back), so that it goes along with everything that the legs do.
struct Stance {
    Vec3 hand;      // the right fist, around the sword's grip
    Vec3 blade;     // from there to the tip
    Vec3 edge{};    // the side that the wrist comes from: the sharp edge is on the other one. 0: as the arm wants
    Vec3 shield;    // its middle
    Vec3 normal;    // the way that it faces
    f32 twist = 0;  // of the torso, more is left
    f32 bend = 0;   // forward
    f32 side = 0;   // to the right
    f32 sink = 0;   // meters, into the knees
};

// The parts that can be hit, each with a shape of its own around the bones.
enum class BodyPart : u8 { Head, Neck, Chest, Belly, UpperArmL, UpperArmR, ForearmL, ForearmR, ThighL, ThighR, ShinL, ShinR, FootL, FootR, Count };
inline constexpr u32 kBodyParts = static_cast<u32>(BodyPart::Count);
const char* partName(BodyPart part);
f32 partDamage(BodyPart part);

struct HitBox {
    bool box = false;
    Capsule capsule; // of a limb
    Obb obb;         // of the torso
};

struct Shield { // a round one, in the world
    Vec3 at{}, normal{0, 0, -1};
    static constexpr f32 kRadius = 0.31f, kThickness = 0.05f;
};

// Everything that can touch something else, at one moment.
struct FighterShape {
    HitBox parts[kBodyParts];
    Segment blade; // from the guard to the tip
    Shield shield;
};
// Of moments one after the other: between them things move in straight lines.
FighterShape lerp(const FighterShape& a, const FighterShape& b, f32 t);

inline constexpr f32 kBladeRadius = 0.014f;
bool touches(const Segment& blade, const HitBox& part, Vec3& at);
bool touches(const Segment& blade, const Shield& shield, Vec3& at);

enum class Attack : u8 { Slash, Backhand, Overhead, Thrust, Count };

// What somebody fights with: any weapon, whose grip is at the origin and which goes along -z with its edges up and down.
struct Arms {
    render::MeshId weapon = render::kInvalidMesh; // none: fists
    Array<render::MaterialId> materials;
    render::MeshId other = render::kInvalidMesh; // in the left hand: a shield, or something that is held as the weapon is
    Array<render::MaterialId> otherMaterials;
    bool shield = false;     // `other` is a round shield that faces -z
    bool upright = false;    // and one with a top: that stays up while the arm hangs, and leans away from the shoulder
    f32 lean = 0.26f, away = 0.0f; // so much, and so far from the leg, m
    f32 from = 0.1f;         // where what hurts begins, along the weapon, and how far it goes from there. The grip is at 0
    f32 reach = 0.78f;
    f32 thick = 0.03f;
    f32 point = 0.0f;        // of a pole: where its point begins, along the weapon. What is nearer meets the shaft, and that is half a blow
    f32 pace = 1.0f;         // of its attacks: daggers are faster than hammers
    bool twoHanded = false;
    f32 second = -0.16f;     // where the left hand holds it, along the weapon
    bool thrusts = false;    // spears
    bool bow = false;        // `other`, whose limbs go along z: a cast draws it
    u32 model = 0, otherModel = 0; // for whoever made them: which files they come from, when those have not arrived yet
    f32 power = 1.0f;
};

// What a player or the computer wants a fighter to do.
struct Command {
    Vec3 move{}; // along the ground, up to 1 long
    bool run = false, sprint = false, crouch = false;
    bool block = false;          // as long as it is set; the first moment of it parries, and takes back a blow that has not set out
    bool attack = false, thrust = false, dodge = false; // once. Asked a moment too early, it is done as soon as it can be
    bool heavy = false;          // once: over the head and down
    bool jump = false;           // once
    f32 aim = 0.0f;          // -1 legs, 0 chest, 1 head
    Vec3 face{};             // not 0: attacks go this way, when there is no opponent
};

// What a blade meets first on its way.
struct Contact {
    enum class Kind : u8 { None, Shield, Blade, Body } kind = Kind::None;
    BodyPart part = BodyPart::Chest;
    Vec3 at{};        // in the world
    Vec3 velocity{};  // of the blade there
    f32 when = 1.0f;  // 0 to 1, of this frame
    bool shaft = false; // before the point of a pole
};

// Something else than a fighter in the way of the blade: a body of the physics.
struct BladeHit {
    physics::BodyId body;
    Vec3 at{};
    Vec3 velocity{}; // of the blade there
    bool first = false;  // it was there already when the blade set out
    bool shaft = false;  // met by the shaft of a pole, and not by its point
};
enum class BladePasses : u8 { Through, Stops };

// Somebody with a sword and a shield. Legs carry the body, the torso swings the arms, and the hands follow a path to
// which the joints are solved, so all of it blends from any moment into any other. With recorded motion (PersonKit::motions)
// legs and hips step into a blow and back, and the whole body flinches, reels and rolls.
//
// A fight flows: blows follow each other from where the one before has ended; a blow or a dodge that is asked for a moment
// too early is done as soon as it can be; the step into a blow is as long as it takes to reach whoever it is meant for
// (up to 0.9 m more than usual), and turns to them while the arm goes back; the guard, raised in that time, takes the blow
// back. Blows carry weight: a blade that bites holds both for a moment (stop), a heavy blow drives them back on their heels,
// and a parry throws the blade aside with the shield.
class Fighter {
public:
    enum class Act : u8 { Ready, Attack, Rebound, Dodge, Hurt, Stagger, Fallen, Cast };

    // Meshes and materials that all fighters share. The grip of the sword is at the origin and its blade goes along -z, with the
    // edges up and down; the shield faces -z. The Medieval pack has some: makeSwordAndShield.
    struct Gear {
        render::MeshId sword, shield;
        render::MaterialId steel, grip, wood, iron;
    };

    void create(runtime::Engine& engine, const PersonKit& kit, const Gear& gear, render::MaterialId colors, Vec3 feet, f32 yaw);
    void create(runtime::Engine& engine, const PersonKit& kit, const Arms& arms, Vec3 feet, f32 yaw, f32 size = 1.0f);
    void equip(const Arms& arms); // others, at any time
    const Arms& arms() const { return m_arms; }
    void destroy();

    void update(f32 dt, const Command& command, Vec3 opponent, bool opponentStands); // each frame, before the engine
    void step(f32 dt);                                             // each fixed step
    void place(const Fighter* other);                                  // after the engine: where everything is now
    void bonePoses(const animation::RagdollBinding& binding, Span<physics::Pose> bones) const; // in the world
    void fall(Vec3 push);   // stays there; what it held lies beside it
    void rise(f32 withHealth); // and gets up again
    void fallDown(); // takes the body and the gear away: something else shows them

    // What happens to it
    void blocked(bool parried);                 // its blade has met a shield or another blade
    void strikes();                             // its blade has met somebody
    void defends(f32 power, bool parry);    // its shield has stopped a blade
    void hurt(BodyPart part, f32 damage, Vec3 at, Vec3 push);
    bool cast(bool arrow = false);              // a gesture: true when it begins. What comes of it is let go when released() says so
    bool looses() const { return m_arrow; }     // it is an arrow that was meant by the last cast, and no spell
    bool released();                            // once, for each cast
    Vec3 castsFrom() const;                     // the hand that casts, or the tip of a staff
    // Work that the whole body does as it was recorded, with what the hands hold: felling, digging, picking something up.
    // clip: one of the motions of the kit, by name. One that goes round is done `times` times, another one once. They turn
    // to toYaw for it. It ends by itself, and at once when they go somewhere, strike, guard or are hurt. grip: how what the
    // right hand holds is turned in it meanwhile, for a tool that lies in the hand another way than a sword. False: there
    // is no such clip, or they cannot now.
    bool work(StringView clip, f32 toYaw, f32 times = 1.0f, f32 speed = 1.0f, Quat grip = {});
    bool works() const { return m_works; }
    void rest();                                // ends it
    void push(Vec3 velocity) { m_push += velocity; }
    void stop(f32 seconds) { m_stop = m_stop > seconds ? m_stop : seconds; } // holds still for a moment: a blade that bites
    bool stopped() const { return m_stop > 0.0f; }
    bool reels() const { return m_act == Act::Hurt && m_reels; } // from a heavy blow
    void meet(Fighter* other) { m_rival = other; } // whom the blade can hit; null: nobody
    Contact take();                                // what the blade has met in this frame, once
    // Called while the blade is on its way, for every body in it, once per attack. Not the place to change the physics.
    void (*meets)(void* user, const BladeHit& hit, BladePasses& passes) = nullptr;
    void* meetsUser = nullptr;

    Act act() const { return m_act; }
    Attack attack() const { return m_attack; }
    u32 attacks() const { return m_attacks; } // so far
    f32 clock() const { return m_clock; }
    bool striking() const;                  // the blade is on its way
    bool halfway() const;                   // and half of the way is behind it
    f32 untilStrike() const;            // seconds
    bool open() const { return m_act == Act::Stagger; }
    bool blocks() const { return m_block && (m_act == Act::Ready); }
    bool dodges() const { return m_act == Act::Dodge && m_clock < 0.34f; }
    bool stopsFrom(Vec3 place) const; // blocks, and faces it
    bool parries() const { return blocks() && m_raised < 0.24f; }
    f32 power() const;                  // damage of this attack
    Vec3 facing() const { return person.facing(); }
    Vec3 chest() const;
    static constexpr f32 kBlade = 0.8f;

    struct Speeds {
        f32 walk = 2.35f, back = 1.9f, block = 1.35f, run = 4.6f, sprint = 6.4f, crouch = 1.5f;
        f32 runCost = 5.0f, sprintCost = 13.0f; // stamina each second
    } speeds;
    f32 opponentRadius = Person::kRadius; // bodies keep apart

    Person person;
    // Also in the runtime::Health of person.entity, for a runtime::HealthBar.
    f32 health = 100.0f, stamina = 100.0f, shownHealth = 100.0f;
    FighterShape now, before;    // shapes at this frame and the last one
    Vec3 tipVelocity{};
    ecs::Entity sword, shield;
    bool landed = false;         // this attack has hit something already
    f32 struck[kBodyParts] = {}; // seconds since each part was hit, for drawing
    f32 spent = 0.0f;        // seconds without strength

private:
    f32 pace() const { return m_act == Act::Attack ? m_arms.pace : 1.0f; }
    f32 apart() const { return 0.39f + person.radius() + opponentRadius; }
    void hold();
    static void adjust(Person& person, animation::Pose& pose, Span<Transform> model, f32 dt, void* user);
    void solve(animation::Pose& pose, Span<Transform> model, f32 dt);
    void compose(animation::Pose& pose, Span<Transform> model);
    Contact sweep(const FighterShape& next, f32 dt) const;
    f32 sweepWorld(const FighterShape& next, f32 dt); // 0 to 1: where it stops
    Stance faded() const; // what the act wants, with the rest of what was before
    void begin(Act act);
    void beginAttack(Attack attack);
    Stance wanted() const;
    void fill(FighterShape& shape) const;

    runtime::Engine* m_engine = nullptr;
    const PersonKit* m_kit = nullptr;
    Arms m_arms;
    bool m_sprint = false, m_crouch = false, m_jump = false, m_released = false, m_arrow = false;
    Act m_act = Act::Ready;
    Attack m_attack = Attack::Slash, m_next = Attack::Slash;
    u32 m_attacks = 0;
    bool m_queued = false, m_block = false, m_run = false, m_fresh = true;
    f32 m_clock = 0.0f, m_since = 0.0f, m_raised = 1.0f, m_rest = 0.0f, m_blend = 0.2f, m_aim = 0.0f, m_guard = 0.0f, m_limp = 0.0f;
    Stance m_shown{}, m_offset{};
    Vec3 m_move{}, m_dodge{}, m_push{}, m_opponent{}, m_threat{}, m_gaze{}; // m_gaze: where the eyes are, which take a moment to follow
    f32 m_attention = 0.0f;         // of the head to it
    f32 m_loose = 0.0f, m_calm = 0.0f; // how much of the upper body recorded motion has, 0 to 1, and seconds with nobody to fight
    bool m_hitHigh = false;
    f32 dodgeTime() const { return person.walks() ? 0.72f : 0.44f; } // a roll takes longer than a hop
    void show(Act next);
    bool m_threatened = false, m_opponentStands = true;
    f32 m_threatPart = 0.0f;
    Vec3 m_shake{}, m_shakeSpeed{}; // of the torso when it is hit: forward, twist, side
    Vec3 m_avoid{};                 // the hand moves out of the way of others
    Transform m_model[kJointCount];
    animation::Pose m_base; // of the legs alone
    Fighter* m_rival = nullptr;
    Contact m_contact;
    Array<physics::BodyId> m_met; // by this attack
    bool m_setsOut = false;
    Vec3 m_face{};
    f32 m_clockBefore = 0.0f;
    void stride(f32 dt);
    f32 strikesFrom() const;
    bool withShaft(Vec3 at, Vec3 hilt, Vec3 tip) const; // whether the shaft has met it, of a blade from there to there          // how far from the middle of somebody a blow lands well
    f32 m_stop = 0.0f;                // seconds that are left of holding still
    f32 m_asked = 0.0f, m_askedDodge = 0.0f; // seconds for which a blow or a dodge that was asked for is remembered
    bool m_askedThrust = false, m_askedHeavy = false, m_reels = false;
    Vec3 m_askedWay{};
    f32 m_lunge = 0.0f, m_went = 0.0f; // meters that this blow steps forward, and those that it has
    f32 m_parried = 9.0f;             // seconds since it has parried
    bool m_works = false;             // does work that was recorded
    f32 m_workLeft = 0.0f, m_workYaw = 0.0f, m_gripped = 0.0f; // seconds of it; where they look; how much of m_grip is shown
    Quat m_grip{};                    // of what the right hand holds, while they work
    u32 m_strideClip = 0xFFFFFFFEu;   // what the legs do in a blow, with recorded motion
    f32 m_stride = 0.0f, m_strideTime = 0.0f; // how much of it, and where in it
};

} // namespace nt::characters
