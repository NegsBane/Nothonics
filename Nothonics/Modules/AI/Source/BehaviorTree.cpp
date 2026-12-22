#include <Nothonics/AI/BehaviorTree.h>
#include <Nothonics/Core/AssetText.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::ai {

const Value& Call::argument(const char* name) const {
    const Value& value = arguments.get(Name(name));
    if (value.type() == ValueType::Name && value.asName().view().startsWith("$")) return memory.get(Name(value.asName().view().substr(1)));
    return value;
}

// --- Files --------------------------------------------------------------------------------------------------

class BehaviorReader {
public:
    BehaviorReader(const BehaviorLibrary& library, BehaviorTree& tree, String* error) : m_library(library), m_tree(tree), m_error(error) {}

    bool read(const JsonValue& json, u32 depth = 0) {
        if (depth >= BehaviorTree::kMaxDepth) return fail("the tree is too deep");
        if (!json.isObject()) return fail("a node must be an object");
        const u32 index = m_tree.m_nodes.size();
        m_tree.m_nodes.emplace();
        const auto node = [&]() -> BehaviorTree::Node& { return m_tree.m_nodes[index]; }; // the array moves
        const auto finish = [&] {
            node().end = m_tree.m_nodes.size();
            return true;
        };
        const auto group = [&](NodeKind kind, const JsonValue& children) {
            node().kind = kind;
            node().flag = json[kind == NodeKind::Parallel ? "any" : "reactive"].asBool(false);
            if (!children.isArray() || children.size() == 0) return fail("a group needs a list with at least one node");
            if (children.size() > 64) return fail("a group has at most 64 nodes");
            node().count = children.size();
            for (const JsonValue& child : children.items()) {
                if (!read(child, depth + 1)) return false;
            }
            return finish();
        };
        const auto around = [&](NodeKind kind, const JsonValue& child) {
            node().kind = kind;
            node().count = 1;
            return read(child, depth + 1) && finish();
        };
        const auto seconds = [&](const JsonValue& value) {
            node().seconds = static_cast<f32>(value.asNumber(-1.0));
            return node().seconds >= 0.0f || fail("a time must be a number of seconds");
        };

        if (const JsonValue* children = json.find("sequence")) return group(NodeKind::Sequence, *children);
        if (const JsonValue* children = json.find("select")) return group(NodeKind::Select, *children);
        if (const JsonValue* children = json.find("parallel")) return group(NodeKind::Parallel, *children);
        if (const JsonValue* children = json.find("random")) {
            if (const JsonValue* weights = json.find("weights")) {
                if (weights->size() != children->size()) return fail("\"weights\" must have a number for each node");
                for (const JsonValue& weight : weights->items()) {
                    node().weights.push(static_cast<f32>(weight.asNumber(-1.0)));
                    if (!(node().weights.back() > 0.0f)) return fail("a weight must be a number above 0");
                }
            }
            return group(NodeKind::Random, *children);
        }
        if (const JsonValue* name = json.find("do")) return call(NodeKind::Do, *name, json, index) && finish();
        if (const JsonValue* name = json.find("if")) return call(NodeKind::If, *name, json, index) && finish();
        if (const JsonValue* time = json.find("wait")) {
            node().kind = NodeKind::Wait;
            node().spread = static_cast<f32>(json["spread"].asNumber(0.0));
            return seconds(*time) && finish();
        }
        if (const JsonValue* name = json.find("set")) {
            node().kind = NodeKind::Set;
            node().name = Name(name->asString());
            if (node().name.isEmpty()) return fail("\"set\" needs the name of a value");
            const JsonValue* to = json.find("to");
            return (!to || value(*to, node().value)) && finish(); // without "to", it is removed
        }
        if (const JsonValue* child = json.find("not")) return around(NodeKind::Not, *child);
        if (const JsonValue* child = json.find("always")) return around(NodeKind::Always, *child);
        if (const JsonValue* child = json.find("repeat")) {
            if (!around(NodeKind::Repeat, *child)) return false;
            const i64 times = json["times"].asInt(0);
            if (times < 0 || times > 1000000) return fail("\"times\" must be 0 or more");
            node().count = static_cast<u32>(times);
            return true;
        }
        if (const JsonValue* time = json.find("within")) return seconds(*time) && around(NodeKind::Within, json["try"]);
        if (const JsonValue* time = json.find("cooldown")) return seconds(*time) && around(NodeKind::Cooldown, json["try"]);
        if (const JsonValue* condition = json.find("while")) {
            // A sequence that looks at its condition all the time.
            node().kind = NodeKind::Sequence;
            node().flag = true;
            node().count = 2;
            const u32 first = m_tree.m_nodes.size();
            m_tree.m_nodes.emplace();
            if (!call(NodeKind::If, *condition, json, first)) return false;
            m_tree.m_nodes[first].end = first + 1;
            return read(json["try"], depth + 1) && finish();
        }
        return fail("a node of an unknown kind");
    }

private:
    bool fail(String message) {
        if (m_error) *m_error = move(message);
        return false;
    }

    bool value(const JsonValue& json, Value& out) {
        if (json.isBool()) out = Value(json.asBool());
        else if (json.isNumber()) out = Value(static_cast<f32>(json.asNumber()));
        else if (json.isString()) out = Value(Name(json.asString()));
        else if (json.isArray() && json.size() == 3) out = Value(Vec3{static_cast<f32>(json[0u].asNumber()), static_cast<f32>(json[1u].asNumber()), static_cast<f32>(json[2u].asNumber())});
        else return fail("a value must be true, false, a number, a text, or three numbers");
        return true;
    }

    bool call(NodeKind kind, const JsonValue& name, const JsonValue& json, u32 index) {
        BehaviorTree::Node& node = m_tree.m_nodes[index];
        StringView text = name.asString();
        node.kind = kind;
        if (kind == NodeKind::If && text.startsWith("!")) {
            node.flag = true;
            text = text.substr(1);
        }
        if (kind == NodeKind::If && text.startsWith("$")) {
            node.kind = NodeKind::IfMemory;
            text = text.substr(1);
        }
        node.name = Name(text);
        if (text.empty()) return fail("the name of an action or condition is missing");
        if (node.kind != NodeKind::IfMemory) {
            const BehaviorLibrary::Entry* entry = m_library.m_entries.find(node.name);
            if (!entry || entry->isCondition != (kind == NodeKind::If)) {
                return fail(String::format("there is no %s '%.*s'", kind == NodeKind::If ? "condition" : "action", static_cast<int>(text.size()), text.data()));
            }
            node.entry = *entry;
        }
        for (const JsonMember& member : json.members()) {
            if (member.key == "do" || member.key == "if" || member.key == "while" || member.key == "try") continue;
            Value argument;
            if (!value(member.value, argument)) return false;
            node.arguments.set(Name(member.key), argument);
        }
        return true;
    }

    const BehaviorLibrary& m_library;
    BehaviorTree& m_tree;
    String* m_error;
};

bool loadBehaviorTree(Span<const u8> text, const BehaviorLibrary& library, BehaviorTree& out, String* error) {
    out = BehaviorTree();
    JsonDocument document;
    if (!parseAssetText(text, document, error)) return false;
    if (BehaviorReader(library, out, error).read(document.root())) return true;
    out = BehaviorTree();
    return false;
}

bool loadBehaviorTree(StringView text, const BehaviorLibrary& library, BehaviorTree& out, String* error) {
    return loadBehaviorTree(Span<const u8>{reinterpret_cast<const u8*>(text.data()), text.size()}, library, out, error);
}

// --- Running ------------------------------------------------------------------------------------------------

BehaviorRun::BehaviorRun(const BehaviorTree& tree, u64 seed) : m_tree(&tree), m_random(seed) { m_states.resize(tree.m_nodes.size()); }

Status BehaviorRun::updateAny(void* agent, Blackboard& memory, f32 dt) {
    if (m_states.empty()) return Status::Failure;
    m_agent = agent;
    m_memory = &memory;
    m_dt = dt;
    m_time += static_cast<f64>(dt);
    ++m_updates;
    const Status status = visit(0);
    m_agent = nullptr;
    m_memory = nullptr;
    return status;
}

Status BehaviorRun::visit(u32 node) {
    State& state = m_states[node];
    const Status status = visitNode(node, state);
    state.running = status == Status::Running;
    state.last = static_cast<u8>(status);
    state.seen = m_updates;
    return status;
}

void BehaviorRun::stopNode(u32 index, void* agent) {
    if (m_states.empty() || !m_states[index].running) return;
    // The innermost first.
    const BehaviorTree::Node& node = m_tree->m_nodes[index];
    for (u32 child = index + 1; child < node.end; child = m_tree->m_nodes[child].end) stopNode(child, agent);
    m_states[index].running = false;
    if (node.kind == NodeKind::Do && node.entry.stop) node.entry.invokeStop(node.entry.stop, agent);
    if (node.kind == NodeKind::Cooldown) m_states[index].time = m_time + static_cast<f64>(node.seconds);
}

Status BehaviorRun::visitNode(u32 index, State& state) {
    const BehaviorTree::Node& node = m_tree->m_nodes[index];
    const u32 child = index + 1;
    const bool first = !state.running;
    switch (node.kind) {
    case NodeKind::Sequence:
    case NodeKind::Select: {
        const Status goesOn = node.kind == NodeKind::Sequence ? Status::Success : Status::Failure;
        const u32 before = first ? ~0u : state.child;
        for (u32 at = first || node.flag ? child : state.child; at < node.end; at = m_tree->m_nodes[at].end) {
            const Status status = visit(at);
            if (status == goesOn) continue;
            // An earlier one took over from the one that ran.
            if (before != ~0u && before != at) stopNode(before, m_agent);
            state.child = at;
            return status;
        }
        return goesOn;
    }
    case NodeKind::Random: {
        if (first) state.done = 0;
        for (;;) {
            if (first || !m_states[state.child].running) {
                // One of those that are left.
                f32 sum = 0.0f;
                u32 number = 0;
                for (u32 at = child; at < node.end; at = m_tree->m_nodes[at].end, ++number) sum += (state.done >> number & 1) != 0 ? 0.0f : node.weights.empty() ? 1.0f : node.weights[number];
                if (sum <= 0.0f) return Status::Failure;
                f32 pick = m_random.nextFloat() * sum;
                u32 chosen = ~0u, chosenNumber = 0;
                number = 0;
                for (u32 at = child; at < node.end; at = m_tree->m_nodes[at].end, ++number) {
                    if ((state.done >> number & 1) != 0) continue;
                    chosen = at; // the last one, if rounding leaves something
                    chosenNumber = number;
                    pick -= node.weights.empty() ? 1.0f : node.weights[number];
                    if (pick < 0.0f) break;
                }
                state.child = chosen;
                state.done |= 1ull << chosenNumber;
            }
            if (const Status status = visit(state.child); status != Status::Failure) return status;
        }
    }
    case NodeKind::Parallel: {
        if (first) state.done = 0; // those that have ended
        const Status ends = node.flag ? Status::Success : Status::Failure;
        u32 number = 0;
        bool all = true;
        for (u32 at = child; at < node.end; at = m_tree->m_nodes[at].end, ++number) {
            if ((state.done >> number & 1) != 0) continue;
            const Status status = visit(at);
            if (status == Status::Running) {
                all = false;
                continue;
            }
            state.done |= 1ull << number;
            if (status != ends) continue;
            for (u32 other = child; other < node.end; other = m_tree->m_nodes[other].end) stopNode(other, m_agent);
            return ends;
        }
        return !all ? Status::Running : ends == Status::Success ? Status::Failure : Status::Success;
    }
    case NodeKind::Do:
    case NodeKind::If: {
        if (first) state.time = m_time;
        const Call call{*m_memory, node.arguments, m_random, m_dt, static_cast<f32>(m_time - state.time), first};
        const Status status = node.entry.invoke(node.entry.function, m_agent, call);
        return node.flag ? (status == Status::Success ? Status::Failure : Status::Success) : status;
    }
    case NodeKind::IfMemory: return m_memory->get(node.name).isTrue() != node.flag ? Status::Success : Status::Failure;
    case NodeKind::Wait:
        if (first) state.time = m_time + static_cast<f64>(max(node.seconds + m_random.nextFloat(-node.spread, node.spread), 0.0f));
        return m_time >= state.time ? Status::Success : Status::Running;
    case NodeKind::Set:
        if (node.value.type() == ValueType::None) m_memory->remove(node.name);
        else m_memory->set(node.name, node.value);
        return Status::Success;
    case NodeKind::Not: {
        const Status status = visit(child);
        return status == Status::Running ? status : status == Status::Success ? Status::Failure : Status::Success;
    }
    case NodeKind::Always: return visit(child) == Status::Running ? Status::Running : Status::Success;
    case NodeKind::Repeat: {
        if (first) state.child = 0;
        const Status status = visit(child);
        if (status == Status::Failure) return Status::Failure;
        // Once for each update: something that ends at once must not hang the game.
        if (status == Status::Success && ++state.child == node.count && node.count > 0) return Status::Success;
        return Status::Running;
    }
    case NodeKind::Within: {
        if (first) state.time = m_time;
        if (m_time - state.time >= static_cast<f64>(node.seconds) && !first) {
            stopNode(child, m_agent);
            return Status::Failure;
        }
        return visit(child);
    }
    case NodeKind::Cooldown: {
        if (first && m_time < state.time) return Status::Failure;
        const Status status = visit(child);
        if (status != Status::Running) state.time = m_time + static_cast<f64>(node.seconds);
        return status;
    }
    }
    return Status::Failure;
}

// ------------------------------------------------------------------------------------------------------------

void describe(const BehaviorTree& tree, const BehaviorRun* run, String& out) {
    constexpr const char* kNames[] = {"sequence", "select", "parallel", "random", "do", "if", "if $", "wait", "set", "not", "always", "repeat", "within", "cooldown"};
    Array<u32> ends;
    for (u32 i = 0; i < tree.m_nodes.size(); ++i) {
        while (!ends.empty() && i >= ends.back()) ends.pop();
        const BehaviorTree::Node& node = tree.m_nodes[i];
        const BehaviorRun::State* state = run ? &run->m_states[i] : nullptr;
        const bool now = state && state->seen == run->m_updates && state->last != 3;
        out += !now ? "  " : state->running ? "> " : state->last == static_cast<u8>(Status::Success) ? "+ " : "- ";
        for (u32 depth = 0; depth < ends.size(); ++depth) out += "  ";
        if (node.flag && (node.kind == NodeKind::Sequence || node.kind == NodeKind::Select)) out += "reactive ";
        out += kNames[static_cast<u32>(node.kind)];
        if (node.kind == NodeKind::Do || node.kind == NodeKind::If || node.kind == NodeKind::Set) out += " ";
        if (node.flag && (node.kind == NodeKind::If || node.kind == NodeKind::IfMemory)) out += "not ";
        out += node.name.view();
        if (node.kind == NodeKind::Wait || node.kind == NodeKind::Within || node.kind == NodeKind::Cooldown) out += String::format(" %g s", static_cast<f64>(node.seconds));
        out += "\n";
        ends.push(node.end);
    }
}

} // namespace nt::ai
