#include <Nothonics/AI/Planner.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::ai {

Planner::ActionBuilder Planner::add(StringView name, f32 cost) {
    Action& action = m_actions.emplace();
    action.name = Name(name);
    action.cost = cost;
    return {*this, m_actions.size() - 1};
}

void Planner::set(FactSet& facts, StringView fact, bool value) {
    const Name name(fact);
    u32 index = 0;
    while (index < m_facts.size() && !(m_facts[index] == name)) ++index;
    if (index == m_facts.size()) {
        NT_VERIFY(index < kMaxFacts, "a planner has at most 64 facts");
        m_facts.push(name);
    }
    facts.known |= 1ull << index;
    facts.values = value ? facts.values | 1ull << index : facts.values & ~(1ull << index);
}

bool Planner::get(const FactSet& facts, StringView fact) const {
    const Name name(fact);
    for (u32 i = 0; i < m_facts.size(); ++i) {
        if (m_facts[i] == name) return (facts.values >> i & 1) != 0;
    }
    return false;
}

bool Planner::plan(const FactSet& now, const FactSet& goal, Array<u32>& out, u32 maxStates) const {
    out.clear();
    struct Node {
        u64 values;
        f32 cost;
        u32 parent, action;
        bool closed;
    };
    Array<Node> nodes;
    HashMap<u64, u32> known;
    nodes.push({now.values, 0.0f, ~0u, ~0u, false});
    known[now.values] = 0;
    // States are few: the best is looked for among all. Costs alone decide, so the plan is the cheapest there is.
    for (u32 looked = 0; looked < maxStates; ++looked) {
        u32 current = ~0u;
        for (u32 i = 0; i < nodes.size(); ++i) {
            if (!nodes[i].closed && (current == ~0u || nodes[i].cost < nodes[current].cost)) current = i;
        }
        if (current == ~0u) return false;
        nodes[current].closed = true;
        const FactSet state{~0ull, nodes[current].values};
        if (goal.isMetBy(state)) {
            for (u32 i = current; nodes[i].parent != ~0u; i = nodes[i].parent) out.push(nodes[i].action);
            for (u32 i = 0; i < out.size() / 2; ++i) swap(out[i], out[out.size() - 1 - i]);
            return true;
        }
        for (u32 a = 0; a < m_actions.size(); ++a) {
            const Action& action = m_actions[a];
            if (!action.enabled || !action.needed.isMetBy(state)) continue;
            const u64 values = (state.values & ~action.made.known) | (action.made.values & action.made.known);
            const f32 cost = nodes[current].cost + max(action.cost, 1e-3f);
            if (const u32* other = known.find(values)) {
                Node& node = nodes[*other];
                if (!node.closed && cost < node.cost) node.cost = cost, node.parent = current, node.action = a;
                continue;
            }
            known[values] = nodes.size();
            nodes.push({values, cost, current, a, false});
        }
    }
    return false;
}

} // namespace nt::ai
