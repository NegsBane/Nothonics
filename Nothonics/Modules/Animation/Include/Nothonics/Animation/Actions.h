#pragma once

#include <Nothonics/Animation/Blend.h>

// Animations that play once over whatever the character does otherwise: attacks, reloading, waving, being hit.
//
//   Action attack;                                    // data, shared by all characters
//   const u32 windup = attack.addSection("windup", windupClip), strike = attack.addSection("strike", strikeClip);
//   attack.addSection("recover", recoverClip);
//   attack.mask = &upperBody;
//
//   ActionPlayer actions;                             // one per character
//   const ActionId id = actions.play(attack);
//   actions.setNext(id, windup, windup);              // the button is held: winds up in a loop
//   actions.setNext(id, windup, strike);              // released
//   machine.update(dt, pose);  actions.update(dt, skeleton, pose);
namespace nt::animation {

class Action {
public:
    static constexpr u32 kEnd = 0xFFFFFFFFu;

    struct Section {
        Name name;
        const Clip* clip = nullptr;
        f32 from = 0.0f, to = 0.0f; // seconds of the clip
        f32 speed = 1.0f;
        u32 next = kEnd;            // what follows; itself: a loop
    };
    // One after the other, unless something else is said. With `to` = 0 the whole clip. It must outlive the action.
    u32 addSection(StringView name, const Clip& clip, f32 from = 0.0f, f32 to = 0.0f, f32 speed = 1.0f);
    void setNext(u32 section, u32 next) { m_sections[section].next = next; }
    u32 section(StringView name) const; // kEnd if there is none
    const Array<Section>& sections() const { return m_sections; }

    Name slot;                       // a new action ends the one that plays in the same slot
    const JointMask* mask = nullptr; // null: the whole body. Must outlive the action
    bool additive = false;           // the clips are differences (makeAdditiveClip): recoil, flinching
    bool rootMotion = false;         // the root's movement moves the character: lunges, rolls. Not if additive
    RootMotionSettings rootMotionSettings;
    f32 fadeIn = 0.1f, fadeOut = 0.2f; // seconds. The fade out ends with the last section

private:
    Array<Section> m_sections;
};

struct ActionId {
    u32 value = 0;
    bool valid() const { return value != 0; }
    bool operator==(const ActionId&) const = default;
};

class ActionPlayer {
public:
    struct End {
        ActionId id;
        const Action* action;
        bool interrupted; // by stop() or another action
    };

    // The action must stay as it is while it plays.
    ActionId play(const Action& action, u32 section = 0, f32 speed = 1.0f);
    void stop(ActionId id, f32 fade = -1.0f); // negative: as the action says
    void stopSlot(Name slot, f32 fade = -1.0f);
    void stopAll(f32 fade = -1.0f);
    // False from the moment it starts to fade out for good.
    bool isPlaying(ActionId id) const;
    bool active() const { return !m_playing.empty(); } // also what is fading out

    // For this one time that it plays:
    void setNext(ActionId id, u32 section, u32 next);
    void jumpTo(ActionId id, u32 section);
    void setSpeed(ActionId id, f32 speed); // 0: freezes for the moment of the hit

    u32 section(ActionId id) const;  // Action::kEnd if it is over
    f32 time(ActionId id) const;     // seconds into the section, as the clip counts
    f32 weight(ActionId id) const;   // 0 to 1

    // After everything else has written the pose. onEvent is called for the clips' events.
    void update(f32 dt, const Skeleton& skeleton, Pose& pose, FunctionRef<void(const ClipEvent&)> onEvent);
    void update(f32 dt, const Skeleton& skeleton, Pose& pose);
    // The character's movement in the last update. `base`: what it would have been without the actions.
    Transform rootMotion(const Transform& base) const;
    bool moves() const; // an action with root motion plays
    // What ended in the last update.
    const Array<End>& ended() const { return m_ended; }

private:
    struct Playing {
        ActionId id;
        const Action* action = nullptr;
        Array<u32> next; // per section
        u32 section = 0;
        f32 time = 0.0f; // of the clip
        bool begins = true; // the section: events at its very start are due
        f32 speed = 1.0f;
        f32 fade = 0.0f; // 0 to 1, linear
        f32 fadeOutRate = 0.0f; // per second; 0: not on the way out
        bool interrupted = false;
        Transform motion;
        f32 motionWeight = 0.0f;
    };
    Playing* find(ActionId id);
    const Playing* find(ActionId id) const { return const_cast<ActionPlayer*>(this)->find(id); }
    void fadeOut(Playing& playing, f32 seconds, bool interrupted);
    static f32 remaining(const Playing& playing); // seconds until the end, or a very large number

    Array<Playing> m_playing; // oldest first
    Array<End> m_ended;
    u32 m_lastId = 0;
    Pose m_scratch;
};

} // namespace nt::animation
