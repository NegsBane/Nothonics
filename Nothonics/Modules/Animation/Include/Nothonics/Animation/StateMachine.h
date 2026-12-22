#pragma once

#include <Nothonics/Animation/BlendSpace.h>

// Which animation plays when. The graph is data shared by all characters of a kind; each character has
// its own StateMachine.
//
//   AnimationGraph graph;
//   const u32 speed = graph.addFloat("speed"), jump = graph.addTrigger("jump");
//   const u32 ground = graph.addState("ground", locomotion, speed);   // a blend space
//   const u32 air = graph.addState("air", jumpClip);
//   graph.addTransition(ground, air, 0.1f).when(jump);
//   graph.addTransition(air, ground, 0.2f).atEnd();
//
//   StateMachine machine(graph, skeleton);
//   machine.setFloat(speed, 2.0f);
//   machine.update(dt, pose);
namespace nt::animation {

enum class Compare : u8 { Greater, Less, Equal, NotEqual, IsTrue, IsFalse };

class AnimationGraph {
public:
    static constexpr u32 kAnyState = 0xFFFFFFFFu;
    static constexpr u32 kNoParameter = 0xFFFFFFFFu;

    struct Condition {
        u32 parameter;
        Compare compare;
        f32 value;
    };
    struct Transition {
        u32 from, to;
        f32 duration;         // of the crossfade, seconds
        f32 exitPhase = -1.0f; // only after this much of the state's animation (1: a full pass)
        f32 startPhase = 0.0f; // where the new state's animation starts
        bool keepPhase = false; // start at the old state's phase: walk to run
        bool interruptible = true; // by other transitions, while it fades
        Array<Condition> conditions; // all must hold

        Transition& when(u32 parameter) { return conditions.push(Condition{parameter, Compare::IsTrue, 0}), *this; } // a bool or trigger
        Transition& unless(u32 parameter) { return conditions.push(Condition{parameter, Compare::IsFalse, 0}), *this; }
        Transition& when(u32 parameter, Compare compare, f32 value) { return conditions.push(Condition{parameter, compare, value}), *this; }
        Transition& after(f32 phase) { return exitPhase = phase, *this; }
        // So that the crossfade ends with the animation.
        Transition& atEnd() { return exitPhase = kAtEnd, *this; }
        Transition& synchronized() { return keepPhase = true, *this; }
    };
    static constexpr f32 kAtEnd = 1e9f;

    // Parameters. Triggers are set once and used up by the transition they cause.
    u32 addFloat(StringView name, f32 value = 0.0f) { return addParameter(name, value, false); }
    u32 addBool(StringView name, bool value = false) { return addParameter(name, value ? 1.0f : 0.0f, false); }
    u32 addTrigger(StringView name) { return addParameter(name, 0.0f, true); }
    u32 parameter(StringView name) const; // kNoParameter if there is none

    // States. The clips and blend spaces must outlive the graph. The first state is where machines start.
    u32 addState(StringView name, const Clip& clip, f32 speed = 1.0f);
    u32 addState(StringView name, const BlendSpace& space, u32 parameterX, u32 parameterY = kNoParameter, f32 speed = 1.0f);
    u32 state(StringView name) const;
    Name stateName(u32 state) const { return m_states[state].name; }

    // Tried in the order they were added, those from any state first. The reference is valid until the
    // next call.
    Transition& addTransition(u32 from, u32 to, f32 duration = 0.2f);

private:
    friend class StateMachine;
    struct Parameter {
        Name name;
        f32 value;
        bool trigger;
    };
    struct State {
        Name name;
        const Clip* clip = nullptr;
        const BlendSpace* space = nullptr;
        u32 x = kNoParameter, y = kNoParameter;
        f32 speed = 1.0f;
    };
    u32 addParameter(StringView name, f32 value, bool trigger);

    Array<Parameter> m_parameters;
    Array<State> m_states;
    Array<Transition> m_transitions;
};

class StateMachine {
public:
    // Set to have root motion taken out of the pose and returned by rootMotion().
    bool extractRootMotion = false;
    RootMotionSettings rootMotionSettings;

    StateMachine(const AnimationGraph& graph, const Skeleton& skeleton);

    void setFloat(u32 parameter, f32 value) { m_parameters[parameter] = value; }
    void setBool(u32 parameter, bool value) { m_parameters[parameter] = value ? 1.0f : 0.0f; }
    void trigger(u32 parameter) { m_parameters[parameter] = 1.0f; }
    f32 parameter(u32 index) const { return m_parameters[index]; }

    // Advances and writes the pose. onEvent is called for the events passed in states that weigh at
    // least half.
    void update(f32 dt, Pose& out, FunctionRef<void(const ClipEvent&)> onEvent);
    void update(f32 dt, Pose& out);
    // Jumps to a state without a transition's conditions.
    void play(u32 state, f32 fade = 0.0f, f32 phase = 0.0f);

    u32 state() const { return m_current.state; }
    f32 phase() const { return m_current.phase; } // passes through the current state's animation so far
    bool transitioning() const { return m_fade < m_fadeDuration; }
    f32 transitionProgress() const { return transitioning() ? m_fade / m_fadeDuration : 1.0f; }
    // The character's movement during the last update, in its own space.
    const Transform& rootMotion() const { return m_rootMotion; }

private:
    struct Playing {
        u32 state = 0;
        f32 phase = 0.0f; // not wrapped
    };
    BlendSpace::Mix mixOf(const AnimationGraph::State& state) const;
    f32 durationOf(u32 state) const;
    bool holds(const AnimationGraph::Transition& t) const;
    void enter(u32 state, f32 fade, f32 phase);
    void advance(Playing& playing, f32 dt, Pose& pose, Transform& motion, f32 weight, FunctionRef<void(const ClipEvent&)> onEvent) const;

    const AnimationGraph& m_graph;
    const Skeleton& m_skeleton;
    Array<f32> m_parameters;
    Playing m_current, m_previous;
    bool m_frozen = false;  // fading from a stored pose: a fade was interrupted
    bool m_interruptible = true;
    Pose m_from, m_last, m_scratch;
    f32 m_fade = 0.0f, m_fadeDuration = 0.0f;
    Transform m_rootMotion;
};

} // namespace nt::animation
