#include <Nothonics/Animation/StateMachine.h>
#include <Nothonics/Core/Assert.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::animation {

// --- Graph ------------------------------------------------------------------------------------------------

u32 AnimationGraph::addParameter(StringView name, f32 value, bool trigger) {
    m_parameters.push(Parameter{Name(name), value, trigger});
    return m_parameters.size() - 1;
}
u32 AnimationGraph::parameter(StringView name) const {
    const Name wanted(name);
    for (u32 i = 0; i < m_parameters.size(); ++i) {
        if (m_parameters[i].name == wanted) return i;
    }
    return kNoParameter;
}

u32 AnimationGraph::addState(StringView name, const Clip& clip, f32 speed) {
    State s;
    s.name = Name(name);
    s.clip = &clip;
    s.speed = speed;
    m_states.push(s);
    return m_states.size() - 1;
}
u32 AnimationGraph::addState(StringView name, const BlendSpace& space, u32 parameterX, u32 parameterY, f32 speed) {
    State s;
    s.name = Name(name);
    s.space = &space;
    s.x = parameterX;
    s.y = parameterY;
    s.speed = speed;
    m_states.push(s);
    return m_states.size() - 1;
}
u32 AnimationGraph::state(StringView name) const {
    const Name wanted(name);
    for (u32 i = 0; i < m_states.size(); ++i) {
        if (m_states[i].name == wanted) return i;
    }
    return kAnyState;
}

AnimationGraph::Transition& AnimationGraph::addTransition(u32 from, u32 to, f32 duration) {
    NT_ASSERT(to < m_states.size() && (from == kAnyState || from < m_states.size()), "Add the states first");
    Transition t;
    t.from = from;
    t.to = to;
    t.duration = duration;
    m_transitions.push(static_cast<Transition&&>(t));
    return m_transitions.back();
}

// --- Machine ----------------------------------------------------------------------------------------------

StateMachine::StateMachine(const AnimationGraph& graph, const Skeleton& skeleton) : m_graph(graph), m_skeleton(skeleton) {
    NT_ASSERT(!graph.m_states.empty(), "An animation graph needs a state");
    for (const AnimationGraph::Parameter& p : graph.m_parameters) m_parameters.push(p.value);
}

BlendSpace::Mix StateMachine::mixOf(const AnimationGraph::State& s) const {
    auto value = [&](u32 parameter) { return parameter < m_parameters.size() ? m_parameters[parameter] : 0.0f; };
    return s.space->mixAt(Vec2{value(s.x), value(s.y)});
}

f32 StateMachine::durationOf(u32 state) const {
    const AnimationGraph::State& s = m_graph.m_states[state];
    const f32 length = s.clip ? s.clip->duration : s.space->duration(mixOf(s));
    return s.speed != 0.0f ? length / abs(s.speed) : 0.0f;
}

bool StateMachine::holds(const AnimationGraph::Transition& t) const {
    if (t.exitPhase >= 0.0f) {
        f32 exit = t.exitPhase;
        if (exit == AnimationGraph::kAtEnd) {
            const f32 length = durationOf(m_current.state);
            exit = length > 0.0f ? max(1.0f - t.duration / length, 0.0f) : 0.0f;
        }
        if (m_current.phase < exit - 1e-5f) return false;
    }
    for (const AnimationGraph::Condition& c : t.conditions) {
        const f32 v = m_parameters[c.parameter];
        bool ok = false;
        switch (c.compare) {
        case Compare::Greater: ok = v > c.value; break;
        case Compare::Less: ok = v < c.value; break;
        case Compare::Equal: ok = v == c.value; break;
        case Compare::NotEqual: ok = v != c.value; break;
        case Compare::IsTrue: ok = v != 0.0f; break;
        case Compare::IsFalse: ok = v == 0.0f; break;
        }
        if (!ok) return false;
    }
    return t.exitPhase >= 0.0f || !t.conditions.empty();
}

void StateMachine::enter(u32 state, f32 fade, f32 phase) {
    if (fade > 0.0f && !m_last.joints.empty()) {
        m_frozen = transitioning(); // in the middle of a fade: go on from what is on screen
        if (m_frozen) m_from = m_last;
        m_previous = m_current;
        m_fadeDuration = fade;
    } else {
        m_fadeDuration = 0.0f;
    }
    m_fade = 0.0f;
    m_current = Playing{state, phase};
}

void StateMachine::play(u32 state, f32 fade, f32 phase) {
    enter(state, fade, phase);
    m_interruptible = true;
}

void StateMachine::advance(Playing& playing, f32 dt, Pose& pose, Transform& motion, f32 weight, FunctionRef<void(const ClipEvent&)> onEvent) const {
    const AnimationGraph::State& s = m_graph.m_states[playing.state];
    pose.morphs.resize(m_last.morphs.size());
    const f32 from = playing.phase;
    if (s.clip) {
        const Clip& clip = *s.clip;
        playing.phase += clip.duration > 0.0f ? dt * s.speed / clip.duration : 0.0f;
        const f32 before = from * clip.duration, now = playing.phase * clip.duration;
        clip.sample(clip.wrap(now), m_skeleton, pose);
        if (weight >= 0.5f) clip.eventsBetween(before, now, onEvent);
        if (extractRootMotion) {
            motion = animation::rootMotion(clip, m_skeleton, before, now, rootMotionSettings);
            removeRootMotion(clip, m_skeleton, clip.wrap(now), pose, rootMotionSettings);
        }
        return;
    }
    const BlendSpace::Mix mix = mixOf(s);
    const f32 length = s.space->duration(mix);
    playing.phase += length > 0.0f ? dt * s.speed / length : 0.0f;
    if (!extractRootMotion) {
        s.space->sample(mix, playing.phase, m_skeleton, pose);
    } else {
        motion = s.space->rootMotion(mix, from, playing.phase, m_skeleton, rootMotionSettings);
        Pose poses[BlendSpace::kMaxActive];
        const Pose* list[BlendSpace::kMaxActive];
        for (u32 i = 0; i < mix.count; ++i) {
            const Clip& clip = *s.space->samples()[mix.samples[i]].clip;
            const f32 time = clip.wrap(playing.phase * clip.duration);
            clip.sample(time, m_skeleton, poses[i]);
            removeRootMotion(clip, m_skeleton, time, poses[i], rootMotionSettings);
            list[i] = &poses[i];
        }
        blend(Span<const Pose* const>(list, mix.count), Span<const f32>(mix.weights, mix.count), pose);
    }
    if (weight < 0.5f || mix.count == 0) return;
    // The clip that weighs most speaks for all of them.
    u32 heaviest = 0;
    for (u32 i = 1; i < mix.count; ++i) heaviest = mix.weights[i] > mix.weights[heaviest] ? i : heaviest;
    const Clip& clip = *s.space->samples()[mix.samples[heaviest]].clip;
    clip.eventsBetween(from * clip.duration, playing.phase * clip.duration, onEvent);
}

void StateMachine::update(f32 dt, Pose& out) {
    update(dt, out, [](const ClipEvent&) {});
}

void StateMachine::update(f32 dt, Pose& out, FunctionRef<void(const ClipEvent&)> onEvent) {
    m_last.morphs.resize(max(m_last.morphs.size(), out.morphs.size()));
    if (!transitioning() || m_interruptible) {
        const AnimationGraph::Transition* chosen = nullptr;
        for (u32 pass = 0; pass < 2 && !chosen; ++pass) {
            for (const AnimationGraph::Transition& t : m_graph.m_transitions) {
                const bool fits = pass == 0 ? t.from == AnimationGraph::kAnyState && t.to != m_current.state : t.from == m_current.state;
                if (!fits || !holds(t)) continue;
                chosen = &t;
                break;
            }
        }
        if (chosen) {
            for (const AnimationGraph::Condition& c : chosen->conditions) {
                if (m_graph.m_parameters[c.parameter].trigger) m_parameters[c.parameter] = 0.0f;
            }
            enter(chosen->to, chosen->duration, chosen->keepPhase ? m_current.phase - floor(m_current.phase) : chosen->startPhase);
            m_interruptible = chosen->interruptible;
        }
    }
    const bool fading = transitioning();
    m_fade += dt;
    const f32 weight = fading ? smoothstep(0.0f, 1.0f, min(m_fade / m_fadeDuration, 1.0f)) : 1.0f;
    m_rootMotion = {};
    advance(m_current, dt, out, m_rootMotion, weight, onEvent);
    if (fading) {
        Transform motion;
        if (!m_frozen) {
            advance(m_previous, dt, m_from, motion, 1.0f - weight, onEvent);
            m_rootMotion = {lerp(motion.translation, m_rootMotion.translation, weight), nlerp(motion.rotation, m_rootMotion.rotation, weight), {1, 1, 1}};
        }
        blend(m_from, out, weight, out);
    }
    m_last = out;
}

} // namespace nt::animation
