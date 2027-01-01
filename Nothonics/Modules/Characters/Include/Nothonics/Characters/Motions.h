#pragma once

#include <Nothonics/Characters/Humanoid.h>
#include <Nothonics/Core/Name.h>

namespace nt::characters {

// Motion that was captured from people or drawn by hand, for the people of Humanoid.h: walks, runs, rolls, blows. The pack
// Models has a file of it (Motions/Human.motions), which its tools make from libraries that are free to use.
struct MotionClip {
    Name name;
    u32 first = 0, count = 0; // frames
    bool loops = false;
    bool moves = false; // the character goes along with it
    Vec2 speed{};       // of a body that walks like this on the spot, m/s: x to the right, y forward
};

class MotionSet {
public:
    static constexpr u32 kNone = 0xFFFFFFFFu;

    bool load(Span<const u8> file);
    bool empty() const { return m_clips.empty(); }
    u32 count() const { return m_clips.size(); }
    u32 find(StringView name) const; // kNone: there is none
    const MotionClip& clip(u32 index) const { return m_clips[index]; }
    f32 rate() const { return m_rate; }         // frames per second
    f32 seconds(u32 clip) const;                // of one pass
    // The joints at a time in seconds, each relative to its parent; the hips from the place on the ground where the character
    // stands. Loops go round, others hold their ends.
    void sample(u32 clip, f32 time, Span<Transform> joints) const;
    // The feet then. Bits 0 and 1: the left and the right one stand flat on the ground. Bits 2 and 3: they touch it at all,
    // as those of somebody who runs on the balls of their feet do
    u32 stands(u32 clip, f32 time) const;
    // For clips that move: how far the character has gone between two times, along its own axes, and in .y how far it has turned
    Vec3 moved(u32 clip, f32 from, f32 to) const;

private:
    struct Frame {
        Vec3 hips;
        i16 turns[kJointCount][4];
        Vec3 root; // x, z, turn since the frame before
        u8 stands;
        u8 unused[3];
    };
    void place(u32 clip, f32 time, u32& a, u32& b, f32& t) const;

    Array<MotionClip> m_clips;
    Array<Frame> m_frames;
    f32 m_rate = 30.0f;
};

// With the elbows off the body the hands would swing out beside it. This turn of a forearm brings them before the hips, as those
// of people who walk at ease are: it points inward a little, more so the farther it reaches forward, past the thigh. One
// that does so already stays. forearm: from the elbow to the wrist, for somebody who faces -z. side: 1 the right one, -1 the left one
Quat forearmInward(Vec3 forearm, f32 side, f32 weight = 1.0f);

// Legs and body of somebody who goes wherever they are moved, from recorded walks: the one that fits speed and direction best,
// mixed with its neighbors, at the pace at which its feet do not slide. A foot that stands stays where it stands, on uneven
// ground too, and takes a step when the body has turned or moved away from it. Lengths are those of a grown human, as in Gait.
class Walker {
public:
    using Ground = FunctionRef<f32(Vec3 at)>; // height of the ground there
    struct Settings {
        f32 sink = 0.0f;     // meters, into the knees
        bool crouch = false; // goes bent low
        f32 swim = 0.0f;     // 0 to 1: how much of it is swimming. Lies in the water and kicks when it goes somewhere, treads it when not
        f32 afloat = 0.34f;  // meters that the hips of somebody who lies in the water are above those of somebody who treads it
        f32 arms = 0.24f;    // radians that the arms of somebody who runs are held farther from the body than recorded: people are wider
                             // in their clothes than those who were recorded. About half of it for a walk, nothing for standing
        f32 inward = 1.0f;   // 0 to 1: how much of forearmInward() is done to those who go somewhere
    } settings;

    void use(const MotionSet& set); // which must outlive it
    // Other legs than those of a grown human. quick: how much of their speed they make by quicker steps instead of longer ones, 1 or
    // less: short legs do not run where long ones walk. The feet stay where they stand
    void use(const Lengths& lengths, f32 quick = 1.0f);
    void scale(f32 by); // the character has become 1 / by as large: the feet stay where they stand
    bool ready() const { return m_set != nullptr; }
    bool swims() const { return m_set && m_swim != MotionSet::kNone && m_tread != MotionSet::kNone; } // there is motion for it
    f32 lies() const { return m_lies; } // 0 to 1: how far a swimmer lies in the water, and goes somewhere
    f32 inward() const { return m_inward; } // how much of forearmInward() is in the pose now, for whoever changes the elbows after it
    void reset(Vec3 feet, f32 yaw);
    // Where the body is: the point on the ground below it, and the way it faces (0: -z, more is left).
    void update(f32 dt, Vec3 feet, f32 yaw, Vec3 velocity, Ground ground, bool grounded = true);
    // The ground has moved: the feet go with it.
    void carry(const Transform& before, const Transform& after);
    // Something that the whole body does once, over the walking: a roll, a blow that is taken. kNone ends it.
    void act(u32 clip, f32 fadeIn = 0.1f, f32 fadeOut = 0.2f, f32 speed = 1.0f);
    bool acts() const { return m_act != MotionSet::kNone; }
    void end(f32 fadeOut = 0.25f); // lets what it does go over that time: for clips that go round, and for what is broken off
    // A moment of a clip over the walking, for whoever keeps the time themselves, as a blow does: it stays until weight 0
    // is given. Legs, hips and arms take `weight` of it, spine and chest `upper` of that, the head nothing. Jumps in the
    // time are taken over a moment.
    void hold(u32 clip, f32 time, f32 weight, f32 upper = 1.0f);
    // Writes all joints, relative to a character that stands at the place given to update().
    void pose(const animation::Skeleton& skeleton, animation::Pose& pose, Span<Transform> model);
    // Only the legs, for a pose whose hips are where they should be: the feet stay where they stand.
    void poseLegs(const animation::Skeleton& skeleton, animation::Pose& pose, Span<Transform> model) const;

    u32 steps() const { return m_steps; } // so far, for sounds
    Vec3 foot(u32 side) const { return m_feet[side].at * m_lengths.legs(); }
    f32 phase() const { return m_phase; }

private:
    struct Gait { // a walk on the spot, and how fast its body would go
        u32 clip = MotionSet::kNone;
        f32 speed = 0.0f;
    };
    struct Way { // all of one direction, the slowest first
        Array<Gait> gaits;
    };
    enum : u32 { kAhead, kRight, kBack, kLeft, kWays };
    struct Stance { // upright, or bent low
        u32 idle = MotionSet::kNone;
        Way ways[kWays];
    };
    struct Mix {
        Gait gaits[2];
        f32 weights[2] = {};
        u32 count = 0;
        f32 idle = 1.0f;     // how much of it is standing
        bool backwards = false;
        f32 turned = 0.0f;   // of the legs, for steps that were recorded another way
    };
    struct Foot {
        enum class State : u8 { Free, Stands, Steps } state = State::Free;
        Vec3 at{};        // of the ankle, in the world
        f32 yaw = 0.0f;   // of the body when it was put down
        Vec3 off{};       // what is left of standing somewhere else than the motion has it
        Vec3 from{};
        f32 fromYaw = 0.0f, t = 0.0f;
        Vec3 shown{};     // the ankle from the body, and its turn
        Quat turn{}, facing{};
        f32 rise = 0.0f;  // of the ground below it, above that below the body
    };
    void mix(const Stance& stance, u32 way, f32 speed, Mix& out) const;
    void blendIn(u32 clip, f32 time, f32 weight, f32& total, Span<Transform> into) const;

    const MotionSet* m_set = nullptr;
    Lengths m_lengths;
    f32 m_quick = 1.0f;
    Stance m_stances[2];
    u32 m_way = kAhead;                  // that it goes now
    f32 m_share[kWays] = {1.0f, 0, 0, 0}; // of each way in the pose: they change over a moment
    f32 m_warp = 0.0f;                   // how far the legs are turned off that way, more is right
    u32 m_air = MotionSet::kNone, m_land = MotionSet::kNone, m_swim = MotionSet::kNone, m_tread = MotionSet::kNone;
    f32 m_inward = 0.0f;
    f32 m_lies = 0.0f, m_stroke = 0.0f; // of a swimmer: how far the body lies in the water, and the time in the stroke
    Transform m_local[kJointCount];
    Foot m_feet[2];
    Vec3 m_body{};
    Vec2 m_wanted{};
    f32 m_yaw = 0.0f, m_phase = 0.0f, m_time = 0.0f, m_low01 = 0.0f, m_flies = 0.0f, m_flown = 0.0f, m_drop = 0.0f, m_stride = 1.0f;
    u32 m_act = MotionSet::kNone;
    f32 m_actTime = 0.0f, m_actIn = 0.1f, m_actOut = 0.2f, m_actSpeed = 1.0f;
    f32 m_actLeft = -1.0f, m_actFade = 0.25f; // seconds until an act that was ended is over, of so many. Below 0: it has not been ended
    u32 m_steps = 0;
    bool m_grounded = true, m_started = false, m_touched[2] = {};
    u32 m_held = MotionSet::kNone;
    f32 m_heldTime = 0.0f, m_heldWeight = 0.0f, m_heldUpper = 1.0f;
    bool m_holds = false; // in the last frame too
    Transform m_heldPose[kJointCount];
};

} // namespace nt::characters
