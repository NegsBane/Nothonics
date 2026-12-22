#pragma once

// Plans: the character has goals, and finds by itself which actions lead to them, in which order (goal-oriented action
// planning). The state of its world is up to 64 facts that are true or false.
//
//   Planner planner;
//   planner.add("getAxe", 2).needs("axeInShed").makes("hasAxe");
//   planner.add("chopTree", 4).needs("hasAxe").makes("hasWood");
//   planner.add("gatherSticks", 8).makes("hasWood");
//   planner.add("lightFire", 1).needs("hasWood").makes("warm").makes("hasWood", false);
//   FactSet now, goal;
//   planner.set(now, "axeInShed"), planner.set(goal, "warm");
//   Array<u32> plan;
//   planner.plan(now, goal, plan);              // getAxe, chopTree, lightFire

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Name.h>

namespace nt::ai {

// Some facts and whether each is true. As the state of the world, facts that are not known are false.
struct FactSet {
    u64 known = 0, values = 0;
    bool isMetBy(const FactSet& state) const { return ((state.values ^ values) & known) == 0; }
};

class Planner {
public:
    static constexpr u32 kMaxFacts = 64;

    struct Action {
        Name name;
        f32 cost = 1.0f;   // more than 0. The game can change it before each plan: how far away something is
        bool enabled = true;
        FactSet needed, made;
    };
    class ActionBuilder {
    public:
        ActionBuilder(Planner& planner, u32 action) : m_planner(planner), m_action(action) {}
        ActionBuilder& needs(StringView fact, bool value = true) { return m_planner.set(m_planner.m_actions[m_action].needed, fact, value), *this; }
        ActionBuilder& makes(StringView fact, bool value = true) { return m_planner.set(m_planner.m_actions[m_action].made, fact, value), *this; }
        operator u32() const { return m_action; }

    private:
        Planner& m_planner;
        u32 m_action;
    };

    ActionBuilder add(StringView name, f32 cost = 1.0f);
    void set(FactSet& facts, StringView fact, bool value = true);
    bool get(const FactSet& facts, StringView fact) const;
    u32 actionCount() const { return m_actions.size(); }
    Action& action(u32 index) { return m_actions[index]; }
    const Action& action(u32 index) const { return m_actions[index]; }

    // The actions with the least cost that lead to a state in which the goal is met. False if there are none, or not found
    // within so many states. An empty plan: it is met already.
    bool plan(const FactSet& now, const FactSet& goal, Array<u32>& out, u32 maxStates = 2048) const;

private:
    Array<Action> m_actions;
    Array<Name> m_facts;
};

} // namespace nt::ai
