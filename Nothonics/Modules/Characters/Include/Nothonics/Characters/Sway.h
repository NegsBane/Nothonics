#pragma once

#include <Nothonics/Animation/Skeleton.h>
#include <Nothonics/Physics/Deformable.h>

// Tails, long hair, wings and floppy ears: joints that nobody moves on purpose. They hang on a joint of the body, follow it late,
// and swing back.
namespace nt::characters {

// Joints one below the other in the skeleton of a PersonKit, after those of the body (kJointCount and more)
struct SwayChain {
    u32 first = 0, count = 0; // `first` hangs on its parent in the skeleton, each other on the one before
    f32 stiffness = 0.4f;     // 0: a rope; 1: a stick
    f32 damping = 0.3f;       // 1: no swinging at all
    f32 gravity = 0.5f;       // 0: keeps its shape; 1: hangs down
    f32 wind = 0.5f;          // how much the wind and their own speed move it
    f32 wag = 0.0f;           // radians that it moves by itself, slowly, from side to side
    f32 radius = 0.0f;        // meters; not 0: stays outside of the body, with this much room
    bool close = false;       // it lies on the body: of each part it stays as far away as it rests there, at most `radius`
    f32 give = 0.0f;          // if it is close: meters that it may come closer than at rest, before the body pushes it
    f32 carried = 0.0f;       // how much of a start and a stop it takes part in at once: 1: it does not swing from them
    u32 passes = 0;           // bits: parts of the body, as limbsOf() names them, that it goes through all the same
    bool around = false;      // cloth that goes around the body: each part of it always stays on its own side of every limb
};

// Swings the chains of one body. Each joint has a weight at its end, which is pulled to where the joint above holds it, falls, is
// blown, and is pushed out of the body; its distance to the joint never changes. All in steps of the same length, so that it is the
// same at any frame rate. A person does this by itself; whoever poses a skeleton in another way calls it after everything else.
class Sway {
public:
    // body: the parts of the body in the rest pose, in the same order as they come to update(). What swung before goes on where it was,
    // if there are as many joints. legs: the parts that cloth around the body avoids, a bit for each: not the arms, which hang beside it.
    void setup(const animation::Skeleton& skeleton, Span<const SwayChain> chains, Span<const physics::RoundedCone> body = {}, u32 legs = 0xFFFFFFFFu);
    bool empty() const { return m_chains.empty(); }
    void rest() { m_awake = false; } // begins anew from the rest pose: after a time in which nobody saw it

    struct Around {
        Transform place;                         // of the skeleton in the world, with its size as the scale
        Vec3 wind{};                             // m/s
        Span<const physics::RoundedCone> body;   // in the skeleton's space
        bool ground = true;                      // there is one, at the skeleton's origin
    };
    // Poses the joints of the chains. `model` has to be right for all the others.
    void update(f32 dt, const animation::Skeleton& skeleton, const Around& around, Span<Transform> pose, Span<Transform> model);

    static constexpr u32 kMost = 176; // joints of all chains together that swing

private:
    struct Bone {
        u32 joint = 0, chain = 0, place = 0; // place: in its chain
        i32 above = -1;       // the bone in this list that it hangs on; -1: a joint of the body
        Vec3 along{};         // to its end, in its own space
        f32 length = 0.0f;
        Vec3 at{}, speed{};   // of its end, in the world, where a grown human is as tall as the skeleton
        Quat turn{};          // of the joint, in the world
        Vec3 rests{}, carried{}; // of cloth around the legs: where its end is at rest, and where the legs carry it now, in the world
        f32 near[2] = {}, low = 0.0f, pull = 0.0f; // how much it is at each leg, how much of that at the shin, and how strongly they carry it
        Vec3 side{};          // of the body, where it is at rest: behind it, before it or beside it
        u32 through = 0;      // the parts of the body that it is in at rest: it does not avoid them
        f32 room[32] = {};    // from each part, if it is to stay as close as it was
    };
    Array<SwayChain> m_chains;
    Array<Bone> m_bones;
    Transform m_still[5]; // the way back from hips, thighs and shins at rest
    Vec3 m_axes[32] = {}; // which way the parts of the body point at rest
    Transform m_before;
    Vec3 m_rode{}; // how fast all of it went
    f32 m_time = 0.0f, m_left = 0.0f;
    bool m_awake = false;
};

} // namespace nt::characters
