#pragma once

// What a character does, as a tree: groups of tasks, conditions, and actions that take a while. One tree is shared by all
// characters of a kind; each has a BehaviorRun.
//
//   BehaviorLibrary library;                     // what the game can do
//   library.condition<Guard>("SeesPlayer", [](Guard& g, const Call&) { return g.target.valid(); });
//   library.action<Guard>("Chase", [](Guard& g, const Call& call) { return g.walkTo(g.target, call.number("speed", 3)); });
//   library.action<Guard>("Patrol", &patrol);
//
//   Guard.behavior:
//   {
//     "select": [                                // the first one that does not fail
//       {"sequence": [{"if": "SeesPlayer"}, {"do": "Shout"}, {"do": "Chase", "speed": 5}]},
//       {"do": "Patrol"}
//     ],
//     "reactive": true                           // looks at every frame whether an earlier one can run
//   }
//
//   BehaviorTree tree;
//   loadBehaviorTree(file, library, tree, &error);
//   BehaviorRun run(tree);
//   run.update(guard, memory, dt);
//
// All kinds of nodes:
//   {"sequence": [...]}         one after the other, until one fails
//   {"select": [...]}           one after the other, until one succeeds
//   {"parallel": [...]}         all at once. Succeeds with all, fails with one; "any": true: the other way around
//   {"random": [...]}           like select, but in another order each time; "weights": [2, 1, 1]
//   {"do": "Action", ...}       everything else in it are arguments
//   {"if": "Condition", ...}    "Condition" can also be "!Condition", and "$name" or "!$name": is there such a value in memory?
//   {"wait": 2, "spread": 0.5}  seconds, more or less
//   {"set": "name", "to": 3}    a value in memory
//   {"not": {...}}              success becomes failure
//   {"always": {...}}           failure becomes success
//   {"repeat": {...}, "times": 3}    until it fails; without "times", forever
//   {"within": 5, "try": {...}}      seconds; then it is stopped, and fails
//   {"cooldown": 5, "try": {...}}    fails for so long after it has ended
//   {"while": "Condition", "try": {...}}  stopped, and fails, as soon as the condition does not hold

#include <Nothonics/AI/Blackboard.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Core/String.h>

namespace nt::ai {

enum class Status : u8 { Failure, Success, Running };

// What an action or condition is told.
struct Call {
    Blackboard& memory;
    const Blackboard& arguments; // from the tree. A text that begins with $ stands for a value in memory.
    Pcg32& random;
    f32 dt;
    f32 time;   // seconds since this action began
    bool first; // it begins now

    const Value& argument(const char* name) const;
    f32 number(const char* name, f32 fallback = 0.0f) const { return argument(name).asNumber(fallback); }
    Name text(const char* name) const { return argument(name).asName(); }
};

class BehaviorLibrary {
public:
    // stop: the action was running and is not continued.
    template <typename Agent>
    void action(StringView name, Status (*function)(Agent&, const Call&), void (*stop)(Agent&) = nullptr) {
        Entry& entry = add(name);
        entry.function = reinterpret_cast<void (*)()>(function);
        entry.stop = reinterpret_cast<void (*)()>(stop);
        entry.invoke = [](void (*f)(), void* agent, const Call& call) { return reinterpret_cast<Status (*)(Agent&, const Call&)>(f)(*static_cast<Agent*>(agent), call); };
        entry.invokeStop = [](void (*f)(), void* agent) { reinterpret_cast<void (*)(Agent&)>(f)(*static_cast<Agent*>(agent)); };
    }
    template <typename Agent>
    void condition(StringView name, bool (*function)(Agent&, const Call&)) {
        Entry& entry = add(name);
        entry.function = reinterpret_cast<void (*)()>(function);
        entry.isCondition = true;
        entry.invoke = [](void (*f)(), void* agent, const Call& call) {
            return reinterpret_cast<bool (*)(Agent&, const Call&)>(f)(*static_cast<Agent*>(agent), call) ? Status::Success : Status::Failure;
        };
    }

private:
    friend class BehaviorTree;
    friend class BehaviorReader;
    friend class BehaviorRun;
    struct Entry {
        void (*function)() = nullptr;
        void (*stop)() = nullptr;
        Status (*invoke)(void (*)(), void*, const Call&) = nullptr;
        void (*invokeStop)(void (*)(), void*) = nullptr;
        bool isCondition = false;
    };
    Entry& add(StringView name) { return m_entries[Name(name)] = Entry(); }
    HashMap<Name, Entry> m_entries;
};

enum class NodeKind : u8 { Sequence, Select, Parallel, Random, Do, If, IfMemory, Wait, Set, Not, Always, Repeat, Within, Cooldown };

class BehaviorTree {
public:
    static constexpr u32 kMaxDepth = 64;

    bool empty() const { return m_nodes.empty(); }
    u32 nodeCount() const { return m_nodes.size(); }

private:
    friend class BehaviorRun;
    friend class BehaviorReader;
    friend void describe(const BehaviorTree&, const class BehaviorRun*, String&);
    struct Node {
        NodeKind kind = NodeKind::Sequence;
        bool flag = false; // reactive, any, or negated
        u32 end = 0;       // behind everything within it: the next one beside it, if there is one
        u32 count = 0;     // of children, or of repetitions
        f32 seconds = 0.0f, spread = 0.0f;
        Name name;
        Value value;
        BehaviorLibrary::Entry entry;
        Blackboard arguments;
        Array<f32> weights;
    };
    Array<Node> m_nodes; // each one before those within it
};

// False if the text is damaged, or something in it is not in the library.
bool loadBehaviorTree(Span<const u8> text, const BehaviorLibrary& library, BehaviorTree& out, String* error = nullptr);
bool loadBehaviorTree(StringView text, const BehaviorLibrary& library, BehaviorTree& out, String* error = nullptr);

class BehaviorRun {
public:
    // The tree must outlive this. seed: for "random" and "spread".
    explicit BehaviorRun(const BehaviorTree& tree, u64 seed = 1);

    // Starts again after the tree has come to an end. The agent must have the type that the actions were made for.
    template <typename Agent>
    Status update(Agent& agent, Blackboard& memory, f32 dt) {
        return updateAny(&agent, memory, dt);
    }
    template <typename Agent>
    void stop(Agent& agent) { // what runs
        stopNode(0, &agent);
    }
    const BehaviorTree& tree() const { return *m_tree; }

private:
    friend void describe(const BehaviorTree&, const BehaviorRun*, String&);
    struct State {
        bool running = false;
        u8 last = 3;       // Status of the last visit; 3: never
        u32 seen = 0;      // the update of the last visit
        u32 child = 0;     // that runs: a node, or how often it was repeated
        f64 time = 0.0;    // when it began, or when the cooldown ends
        u64 done = 0;      // children that have been tried, or the time to wait
    };
    Status updateAny(void* agent, Blackboard& memory, f32 dt);
    Status visit(u32 node);
    Status visitNode(u32 index, State& state);
    void stopNode(u32 node, void* agent);

    const BehaviorTree* m_tree;
    Array<State> m_states;
    Pcg32 m_random;
    f64 m_time = 0.0;
    u32 m_updates = 0;
    // During an update:
    void* m_agent = nullptr;
    Blackboard* m_memory = nullptr;
    f32 m_dt = 0.0f;
};

// The tree as text, one node per line. With a run, its running nodes are marked with >, others with what they returned.
void describe(const BehaviorTree& tree, const BehaviorRun* run, String& out);

} // namespace nt::ai
