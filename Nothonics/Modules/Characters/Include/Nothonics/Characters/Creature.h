#pragma once

#include <Nothonics/Animation/Skeleton.h>
#include <Nothonics/Geometry/Mesh.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Runtime/Engine.h>

namespace nt { class JsonValue; }

// Animals and monsters of all kinds, grown from a few words, that walk, slither and fly by themselves: wolves, spiders, a
// snake with nine heads, a swarm of rats, a tree that is angry.
//
//   CreatureLook look;
//   look.head = CreatureLook::Head::Wolf, look.coat = 0x6B6F78;
//   CreatureKit kit;
//   makeCreature(engine, look, kit);
//   creature.create(engine, kit, feet, yaw, 1.0f);
namespace nt::characters {

struct CreatureLook {
    enum class Plan : u8 { Beast, Spider, Floater, Swarm, Serpent, Kraken, Bloom, Bird, Mound, Tree, Scorpion, Crab, Insect, Centipede, Worm, Slug, Jelly, Fish, Spook };
    enum class Head : u8 { Wolf, Bear, Boar, Rat, Cat, Owl, Lion, Eagle, Lizard, Toad, Bug, Centaur, Horse, Croc, Stag, Elephant, Rhino, Fox, Ape, Tortoise, Hare, Seal, Man };
    enum class Tail : u8 { None, Bushy, Thin, Stub, Tuft, Lizard, Spiked, Feathers, Hand, Serpent, Sting, Flipper };
    enum class Pattern : u8 { None, Stripes, Spots, Scales, Blaze, Dorsal, Mask, Shag };
    // Of floaters, swarms, insects, fish and spooks
    enum class Form : u8 { Usual, Wisp, Bell, Flame, Wave, Cloud, Rat, Bat, Bug, Crow, Fish, Snake, Weasel, Firefly, Ant, Beetle, Mantis, Hornet, Shark, Catfish, Angler, Whale, Dolphin, Ray, Makara, Umbrella, Lantern, Head, Monk, Cloth };

    Plan plan = Plan::Beast;
    Head head = Head::Wolf;
    Tail tail = Tail::Bushy;
    Pattern pattern = Pattern::None;
    Form form = Form::Usual;
    // sRGB; 0: does not have one
    u32 coat = 0x6B6F78, light = 0, eyes = 0xF2C14E, accent = 0x2B2B30; // accent: of the pattern
    u32 horns = 0, mane = 0, wings = 0, spines = 0, shell = 0, antlers = 0, tusks = 0, hood = 0, saddle = 0, growth = 0, horn = 0; // horn: a single one
    u32 heads = 1, tails = 1;
    bool glowingEyes = false, glows = false, squat = false, longNeck = false, sabres = false, flies = false;
    f32 detail = 1.0f; // see Sculptor
    // Of beasts: how this one is built, in meters, instead of as its head says. Models say it for themselves, so that a sheep need not have the bones of a wolf.
    struct Proportions {
        f32 leg = 0.0f, body = 0.0f, chest = 0.0f, length = 0.0f, neck = 0.0f, rise = 0.0f, skull = 0.0f, muzzle = 0.0f, limb = 0.0f;
        f32 tail = 0.0f, sprawl = 0.0f, span = 0.0f, drop = 0.0f, sinks = 0.0f; // tail and span in trunks; sprawl: the feet beside the hips; drop: how steeply the tail goes; sinks: how far its end hangs below that
        bool hoofs = false;
        f32 seat = 0.0f, dock = 0.0f; // how much higher than usual a rider sits, and the tail begins
        f32 hang = 0.0f, ahead = 0.0f; // how far folded wings turn about their length, so that the feathers hang down beside the body (radians), and how much further ahead they grow
        f32 fan = 0.0f, apart = 0.0f, lift = 0.0f; // of several heads: how far the outer ones look apart (radians; 0: as usual), how much further out their necks begin, how much more every second one rises (radians)
        f32 tiers = 0.0f; // of many tails: 1: they spread up and down as well, 0: all in one fan
        f32 raised = 0.0f, wrist = 0.8f, turns = 1.15f; // folded wings that hang: how much steeper the arm rises, how far the hand bends down from it, how far the arm turns back (radians)
        f32 out = 0.0f, low = 0.0f; // how much further out and lower than usual wings grow
    };
    const Proportions* proportions = nullptr; // has to stay; squat and longNeck change nothing in it
    // Of the others: where the joints of this one lie, in the order in which they are made, instead of where its plan puts them. As with proportions: models say it, and it has to stay.
    const Vec3* places = nullptr;
    u32 placeCount = 0;
    bool tucks = false; // of birds: folded wings are a shape of their own on two joints more, which is there when the spread ones are not
    Name model;        // where bodies come from models: this one, "Phoenix", whatever the other words say
};
// As readFolk().
void readCreature(const JsonValue& json, CreatureLook& look);

enum class CreaturePart : u32 { Coat, Light, Accent, Eyes, Claws, Mouth, Mane, Wings, Horns, Shell, Leather, Glow, Dark, Count };

// Which joints are what.
struct CreatureRig {
    struct Chain {
        Array<u32> joints; // from the body outward
        f32 phase = 0.0f;
    };
    struct Leg {
        u32 hip, knee, foot;
        Vec3 stands, knees; // where the foot is, and what the knee points at
        f32 phase, lifts;
        bool front;
        f32 side;
    };
    struct Wing {
        u32 inner, outer;
        f32 side, phase;
        f32 hang = 0.0f, raised = 0.0f, wrist = 0.8f, turns = 1.15f; // see CreatureLook::Proportions
        i32 tucked = -1; // the joint of the folded wing, if that is a shape of its own
    };
    struct Neck {
        Array<u32> joints; // the last one is the head
        i32 jaw = -1;
        Vec3 mouth; // from the head
        f32 aside = 0.0f;
    };
    Array<Neck> necks;
    Array<Chain> tails, arms;
    Array<Leg> legs;
    Array<Wing> wings;
    Array<u32> bits; // of a swarm
    f32 height = 1.0f, radius = 0.3f, reach = 0.8f; // of a grown one: reach is from the middle to where it bites
    f32 hover = 0.0f;       // how high the body is above the ground besides
    f32 stride = 0.8f;
    f32 lies = 0.25f;       // the middle, when it is dead
    Vec3 saddle{};          // from the body
    bool slithers = false;
    bool upright = false;   // does not topple: melts or shrinks away
};

struct CreatureKit {
    animation::Skeleton skeleton;
    geometry::Mesh mesh;
    Array<render::MaterialId> materials;
    CreatureRig rig;
    CreatureLook look;
};
void makeCreatureRig(const CreatureLook& look, CreatureKit& kit);  // only skeleton and rig, for a body that comes from somewhere else
void makeCreatureMesh(const CreatureLook& look, CreatureKit& kit); // skeleton, rig and mesh
void makeCreature(runtime::Engine& engine, const CreatureLook& look, CreatureKit& kit);

// One of them, with a Character that walks. Not to be moved in memory.
class Creature {
public:
    enum class Act : u8 { Ready, Bite, Claw, Slam, Sting, Breath, Cast, Charge, Hurt, Dead };

    Creature() = default;
    Creature(const Creature&) = delete;
    Creature& operator=(const Creature&) = delete;

    void create(runtime::Engine& engine, const CreatureKit& kit, Vec3 feet, f32 yaw, f32 size = 1.0f);
    void destroy();
    bool exists() const { return m_engine != nullptr; }

    // Each fixed step: the velocity that is wanted, and which way it faces.
    void walk(Vec3 wanted, f32 toYaw, f32 dt);
    void jump(f32 speed);
    void push(Vec3 velocity) { m_push += velocity; }
    void lookAt(Vec3 at) { m_look = at, m_looks = 1.0f; }

    // Each frame
    void update(f32 dt);
    // An attack is shown as its body would do it: a wolf lunges and snaps, a bear rears and swipes, a spider stabs with its
    // front legs, a snake cracks like a whip, a bird dives with its claws first, a swarm pours forward. It gathers itself,
    // lands at `untilStrike() == 0` and comes back. Large bodies take longer for all of it.
    bool act(Act what, f32 pace = 1.0f); // true when it begins
    bool strikes();                      // once per attack: now it hurts what is in front of it
    Act favorite(u32 which) const;       // attacks that suit its body
    Vec3 striker() const;                // what the attack that runs, or ran last, strikes with, in the world: a mouth, a paw, the end of a tail
    void hurt(Vec3 push, bool flinches);
    void die();
    f32 deadFor() const { return m_act == Act::Dead ? m_clock : 0.0f; }

    Act doing() const { return m_act; }
    bool busy() const { return m_act != Act::Ready; }
    f32 untilStrike() const;
    Vec3 feet() const;
    Vec3 shownFeet() const;
    Vec3 middle() const { return shownFeet() + Vec3{0, 0.55f * height(), 0}; }
    Vec3 mouth(u32 head = 0) const;  // in the world
    Transform saddle() const;            // where somebody sits, as drawn
    Vec3 facing() const { return Quat::fromAxisAngle({0, 1, 0}, yaw).rotate({0, 0, -1}); }
    Vec3 velocity() const { return m_velocity; }
    f32 height() const { return m_kit->rig.height * m_size; }
    f32 radius() const { return m_radius; }
    f32 reach() const { return m_kit->rig.reach * m_size; }
    f32 size() const { return m_size; }
    const CreatureKit& kit() const { return *m_kit; }
    runtime::Engine* engine() const { return m_engine; }
    u32 steps() const { return m_steps; } // so far, for sounds

    ecs::Entity entity, body;
    f32 yaw = 0.0f, agility = 14.0f;
    f32 turns = 4.0f; // radians per second

private:
    static void posed(ecs::World& world, ecs::Entity entity, const animation::Skeleton& skeleton, Span<Transform> local, void* user);
    void pose(Span<Transform> local, f32 dt);

    runtime::Engine* m_engine = nullptr;
    const CreatureKit* m_kit = nullptr;
    animation::Pose m_pose;
    Array<Transform> m_model;
    f32 m_size = 1.0f, m_radius = 0.3f, m_halfHeight = 0.1f;
    Act m_act = Act::Ready;
    f32 m_clock = 0.0f, m_pace = 1.0f, m_time = 0.0f, m_phase = 0.0f, m_looks = 0.0f, m_looking = 0.0f, m_flinch = 0.0f, m_speed = 0.0f, m_turned = 0.0f, m_shownYaw = 0.0f;
    f32 m_strikeAt = 0.0f, m_ends = 0.0f, m_lunge = 0.0f; // of the act: seconds at pace 1, m/s
    u8 m_manner = 0;
    bool m_struck = false, m_other = false;
    Vec3 m_velocity{}, m_push{}, m_look{}, m_lookLocal{0, 0, -1};
    u32 m_steps = 0;
};

} // namespace nt::characters
