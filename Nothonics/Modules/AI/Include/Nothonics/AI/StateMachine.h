#pragma once

// States of anything: a guard that patrols, searches and attacks, a door, a game with its menus. (For animation, see
// Animation/StateMachine.h.) The graph is shared by all owners of a kind; each has a machine of its own.
//
//   StateGraph<Guard> graph;
//   const u32 calm = graph.add("calm"), patrol = graph.add("patrol", {.update = &walkRound}, calm);
//   const u32 alarm = graph.add("alarm", {.enter = [](Guard& g) { g.shout(); }});
//   graph.connect(calm, alarm, [](Guard& g, f32) { return g.seesSomebody; });     // from any state within `calm`
//   graph.connect(alarm, calm, [](Guard& g, f32 time) { return time > 5.0f; });
//
//   StateMachine<Guard> machine(graph);
//   machine.update(guard, dt);                 // the first call enters the first state

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Name.h>

namespace nt::ai {

template <typename Owner>
struct StateFunctions {
    void (*enter)(Owner&) = nullptr;
    void (*update)(Owner&, f32 dt) = nullptr;
    void (*exit)(Owner&) = nullptr;
};

template <typename Owner>
class StateGraph {
public:
    static constexpr u32 kNone = 0xFFFFFFFFu, kAny = kNone;
    static constexpr u32 kMaxDepth = 16;
    using Condition = bool (*)(Owner&, f32 timeInState);

    // States can be within others: the outer one stays while the inner ones change. Entering a state that has others in it
    // enters the first of them too.
    u32 add(StringView name, const StateFunctions<Owner>& functions = {}, u32 parent = kNone) {
        const u32 index = m_states.size();
        NT_ASSERT(parent == kNone || parent < index, "a state must be added after the one around it");
        const u32 depth = parent == kNone ? 0 : m_states[parent].depth + 1;
        NT_ASSERT(depth < kMaxDepth, "states are too deep within each other");
        m_states.push({Name(name), functions, parent, kNone, depth});
        if (parent != kNone && m_states[parent].firstInside == kNone) m_states[parent].firstInside = index;
        return index;
    }
    // Tried in this order, those of outer states first. from = kAny: from every state.
    void connect(u32 from, u32 to, Condition when) { m_transitions.push({from, to, when}); }

    u32 size() const { return m_states.size(); }
    Name name(u32 state) const { return m_states[state].name; }
    u32 find(StringView name) const {
        const Name wanted(name);
        for (u32 i = 0; i < m_states.size(); ++i) {
            if (m_states[i].name == wanted) return i;
        }
        return kNone;
    }
    bool isWithin(u32 state, u32 outer) const {
        for (; state != kNone; state = m_states[state].parent) {
            if (state == outer) return true;
        }
        return false;
    }

private:
    template <typename>
    friend class StateMachine;
    struct State {
        Name name;
        StateFunctions<Owner> functions;
        u32 parent = kNone, firstInside = kNone, depth = 0;
    };
    struct Transition {
        u32 from, to;
        Condition when;
    };
    Array<State> m_states;
    Array<Transition> m_transitions;
};

template <typename Owner>
class StateMachine {
public:
    using Graph = StateGraph<Owner>;
    static constexpr u32 kNone = Graph::kNone;

    explicit StateMachine(const Graph& graph) : m_graph(&graph) {}

    void update(Owner& owner, f32 dt) {
        if (m_graph->m_states.empty()) return;
        if (m_state == kNone) go(owner, 0);
        for (f32& time : m_times) time += dt;
        // One change for each update: a circle of conditions must not hang the game.
        for (u32 depth = 0; depth <= m_graph->m_states[m_state].depth; ++depth) {
            if (tryTransitions(owner, outer(m_state, depth), depth)) break;
        }
        const u32 deepest = m_graph->m_states[m_state].depth, state = m_state;
        for (u32 depth = 0; depth <= deepest && m_state == state; ++depth) { // an update may change the state itself
            if (const auto function = m_graph->m_states[outer(state, depth)].functions.update) function(owner, dt);
        }
    }
    // Leaves and enters what is necessary. The state itself is entered again if it is the current one.
    void go(Owner& owner, u32 state) {
        const auto& states = m_graph->m_states;
        NT_ASSERT(state < states.size(), "there is no such state");
        const u32 change = ++m_changes;
        u32 shared = 0; // states that stay
        if (m_state != kNone) {
            const u32 most = min(states[m_state].depth, states[state].depth);
            while (shared <= most && outer(m_state, shared) == outer(state, shared) && outer(state, shared) != state) ++shared;
            m_previous = m_state;
            for (u32 depth = states[m_state].depth + 1; depth-- > shared;) {
                if (const auto function = states[outer(m_previous, depth)].functions.exit) function(owner);
                if (m_changes != change) return; // it went elsewhere
            }
        }
        while (states[state].firstInside != kNone) state = states[state].firstInside;
        m_state = state;
        for (u32 depth = shared; depth <= states[state].depth; ++depth) {
            m_times[depth] = 0.0f;
            if (const auto function = states[outer(state, depth)].functions.enter) function(owner);
            if (m_changes != change) return;
        }
    }
    // Leaves all states. The next update() begins again.
    void stop(Owner& owner) {
        if (m_state == kNone) return;
        const u32 state = m_state;
        ++m_changes;
        m_previous = m_state;
        m_state = kNone;
        for (u32 depth = m_graph->m_states[state].depth + 1; depth-- > 0;) {
            if (const auto function = m_graph->m_states[outer(state, depth)].functions.exit) function(owner);
        }
    }

    u32 state() const { return m_state; } // the innermost; kNone before the first update
    u32 previous() const { return m_previous; }
    bool isIn(u32 state) const { return m_state != kNone && m_graph->isWithin(m_state, state); }
    f32 time() const { return m_state == kNone ? 0.0f : m_times[m_graph->m_states[m_state].depth]; } // in the innermost state
    const Graph& graph() const { return *m_graph; }

private:
    static constexpr u32 min(u32 a, u32 b) { return a < b ? a : b; }
    // The state around `state` at a depth: 0 is the outermost.
    u32 outer(u32 state, u32 depth) const {
        while (m_graph->m_states[state].depth > depth) state = m_graph->m_states[state].parent;
        return state;
    }
    bool tryTransitions(Owner& owner, u32 from, u32 depth) {
        for (const auto& transition : m_graph->m_transitions) {
            const bool any = transition.from == Graph::kAny && depth == 0 && !isIn(transition.to);
            if ((transition.from != from && !any) || !transition.when(owner, m_times[depth])) continue;
            go(owner, transition.to);
            return true;
        }
        return false;
    }

    const Graph* m_graph;
    u32 m_state = kNone, m_previous = kNone, m_changes = 0;
    f32 m_times[Graph::kMaxDepth]{};
};

} // namespace nt::ai
