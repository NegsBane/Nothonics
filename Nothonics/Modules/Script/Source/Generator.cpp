#include "Code.h"
#include "Syntax.h"

#include <Nothonics/Core/Hash.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::script {

namespace {

constexpr u32 kMaxRegisters = 240;

class Generator {
public:
    Generator(const Tree& tree, Compiled& out, CompileError& error) : m_tree(tree), m_out(out), m_error(error) {}

    bool run() {
        m_out.functions.resize(m_tree.functions.size());
        for (u32 i = 0; i < m_tree.functions.size(); ++i) m_places.insert(m_tree.functions[i].get(), i);
        for (const UniquePtr<FunctionNode>& f : m_tree.functions) function(*f);
        return !m_failed;
    }

private:
    void fail(u32 line, const char* message) {
        if (!m_failed) m_error = {String(message), line, 1};
        m_failed = true;
    }

    // --- Instructions ---------------------------------------------------------------------------------------------------
    u32 emit(Op op, u32 line, u32 a = 0, u32 b = 0, u32 c = 0, u32 d = 0) {
        m_code->code.push({static_cast<u8>(op), static_cast<u8>(a), static_cast<u16>(b), static_cast<u16>(c), static_cast<u16>(d)});
        m_code->lines.push(line);
        return m_code->code.size() - 1;
    }
    u32 here() const { return m_code->code.size(); }
    // The jump at `at` leads to `to`.
    void link(u32 at, u32 to) {
        Instruction& i = m_code->code[at];
        const i32 way = static_cast<i32>(to) - static_cast<i32>(at) - 1;
        if (static_cast<Op>(i.op) >= Op::JumpIfEqual) {
            if (way < -0x7FFF || way > 0x7FFF) fail(m_code->lines[at], "the function is too long");
            i.d = static_cast<u16>(static_cast<i16>(way));
        } else {
            i.c = static_cast<u16>(static_cast<u32>(way) & 0xFFFF);
            i.d = static_cast<u16>(static_cast<u32>(way) >> 16);
        }
    }
    void link(const Array<u32>& jumps, u32 to) {
        for (const u32 at : jumps) link(at, to);
    }

    u8 take(u32 line, u32 count = 1) {
        const u32 first = m_free;
        m_free += count;
        if (m_free > kMaxRegisters) {
            fail(line, "the function has too many variables, or an expression too many parts");
            m_free = first;
            return 0;
        }
        if (m_free > m_code->registers) m_code->registers = static_cast<u16>(m_free);
        return static_cast<u8>(first);
    }

    u16 constant(u64 hash, bool isText, f64 number, StringView text, u32 line) {
        if (const u32* known = m_constants.find(hash)) {
            const Compiled::Constant& c = m_code->constants[*known];
            if (c.isText == isText && (isText ? c.text == text : __builtin_bit_cast(u64, c.number) == __builtin_bit_cast(u64, number))) return static_cast<u16>(*known);
        }
        const u32 index = m_code->constants.size();
        if (index >= kConstant) return fail(line, "the function is too long"), static_cast<u16>(0);
        m_constants.set(hash, index);
        m_code->constants.push({isText, number, String(text)});
        return static_cast<u16>(index);
    }
    u16 constant(StringView text, u32 line) { return constant(hash64(text.data(), text.size()), true, 0.0, text, line); }
    u16 constant(f64 number, u32 line) { return constant(hashMix(__builtin_bit_cast(u64, number)), false, number, {}, line); }

    // --- Functions --------------------------------------------------------------------------------------------------------
    void function(const FunctionNode& f) {
        Compiled::Function code;
        m_code = &code;
        m_function = &f;
        m_free = 0;
        m_loops.clear();
        m_constants.clear();
        code.name = f.name;
        code.line = f.line;
        code.parameters = static_cast<u8>(f.parameters.size());
        for (const FunctionNode::Parameter& p : f.parameters) {
            p.variable->place = take(f.line);
            if (!p.otherwise) code.required = static_cast<u8>(m_free);
        }
        for (const FunctionNode::Parameter& p : f.parameters) {
            if (p.otherwise) {
                const u32 given = emit(Op::JumpIfNull, p.otherwise->line, 0, p.variable->place);
                into(p.otherwise, p.variable->place);
                link(given, here());
            }
            if (p.variable->captured) emit(Op::NewCell, f.line, p.variable->place, p.variable->place);
        }
        for (const Variable* v : f.captures) {
            Compiled::Capture& c = code.captures.emplace();
            c.local = v->function == f.parent;
            c.index = static_cast<u8>(c.local ? v->place : captured(*f.parent, v));
        }
        if (f.expression) {
            const u16 result = value(f.body);
            emit(Op::Return, f.body->line, 0, result);
        } else {
            // What is outside of functions can use those that come later.
            for (const Node* n = f.parent ? nullptr : f.body->list; n; n = n->next) {
                if (n->kind == NodeKind::DeclareFunction) statement(n);
            }
            for (const Node* n = f.body->list; n; n = n->next) {
                if (f.parent || n->kind != NodeKind::DeclareFunction) statement(n);
            }
            const u8 nothing = take(f.line);
            emit(Op::LoadNull, f.line, nothing);
            emit(Op::Return, f.line, 0, nothing);
        }
        m_out.functions[*m_places.find(&f)] = move(code);
    }
    static u32 captured(const FunctionNode& f, const Variable* v) {
        for (u32 i = 0; i < f.captures.size(); ++i) {
            if (f.captures[i] == v) return i;
        }
        return 0;
    }

    // --- Values -----------------------------------------------------------------------------------------------------------
    static bool isPlain(const Node* n) { return n->kind == NodeKind::Local && !n->variable->captured; } // it is in a register

    // The register of a variable, or a new one with the value
    u8 place(const Node* n) {
        if (isPlain(n)) return n->variable->place;
        const u8 at = take(n->line);
        into(n, at);
        return at;
    }
    // The same, or a constant
    u16 value(const Node* n) {
        if (n->kind == NodeKind::Number) return constant(n->number, n->line) | kConstant;
        if (n->kind == NodeKind::Text) return constant(n->text, n->line) | kConstant;
        return place(n);
    }

    void into(const Node* n, u8 to) {
        const u32 free = m_free;
        const u32 line = n->line;
        switch (n->kind) {
            case NodeKind::Null: emit(Op::LoadNull, line, to); break;
            case NodeKind::True: emit(Op::LoadBool, line, to, 1); break;
            case NodeKind::False: emit(Op::LoadBool, line, to, 0); break;
            case NodeKind::Number: emit(Op::Load, line, to, constant(n->number, line)); break;
            case NodeKind::Text: emit(Op::Load, line, to, constant(n->text, line)); break;
            case NodeKind::Interpolation: {
                const u8 first = parts(n->list, n->count, line);
                emit(Op::MakeText, line, to, first, n->count);
                break;
            }
            case NodeKind::Local:
                if (n->variable->captured) emit(Op::GetCell, line, to, n->variable->place);
                else if (n->variable->place != to) emit(Op::Move, line, to, n->variable->place);
                break;
            case NodeKind::Captured: emit(Op::GetCaptured, line, to, n->index); break;
            case NodeKind::Global: emit(Op::GetGlobal, line, to, n->index); break;
            case NodeKind::Outside: emit(Op::GetOutside, line, to, n->index); break;
            case NodeKind::Member: {
                const u8 object = place(n->a);
                const u32 none = n->optional ? emit(Op::JumpIfNull, line, 1, object) : 0;
                emit(Op::GetField, line, to, object, constant(n->text, line));
                if (n->optional) {
                    const u32 done = emit(Op::Jump, line);
                    link(none, here());
                    emit(Op::LoadNull, line, to);
                    link(done, here());
                }
                break;
            }
            case NodeKind::Item: {
                const u8 object = place(n->a);
                emit(Op::GetItem, line, to, object, value(n->b));
                break;
            }
            case NodeKind::Call: call(n, to); break;
            case NodeKind::List: {
                constexpr u32 kAtOnce = 32;
                if (n->count == 0) {
                    emit(Op::MakeList, line, to);
                    break;
                }
                const u8 list = take(line);
                const Node* item = n->list;
                for (u32 done = 0; done < n->count; done += kAtOnce) {
                    const u32 count = min(kAtOnce, n->count - done);
                    const u32 before = m_free;
                    const u8 first = parts(item, count, line);
                    for (u32 i = 0; i < count; ++i) item = item->next;
                    emit(done ? Op::AddItems : Op::MakeList, line, list, first, count);
                    m_free = before;
                }
                emit(Op::Move, line, to, list);
                break;
            }
            case NodeKind::Map: {
                const u8 map = take(line);
                emit(Op::MakeMap, line, map);
                for (const Node* key = n->list; key; key = key->next->next) {
                    const u32 before = m_free;
                    if (key->kind == NodeKind::Text) {
                        const u16 item = value(key->next);
                        emit(Op::SetField, key->line, map, constant(key->text, key->line), item);
                    } else {
                        const u16 k = value(key);
                        emit(Op::SetItem, key->line, map, k, value(key->next));
                    }
                    m_free = before;
                }
                emit(Op::Move, line, to, map);
                break;
            }
            case NodeKind::Function: emit(Op::MakeFunction, line, to, *m_places.find(n->function)); break;
            case NodeKind::Negate: emit(Op::Negate, line, to, value(n->a)); break;
            case NodeKind::Not: emit(Op::Not, line, to, value(n->a)); break;
            case NodeKind::Add: binary(Op::Add, n->a, n->b, to, line); break;
            case NodeKind::Subtract: binary(Op::Subtract, n->a, n->b, to, line); break;
            case NodeKind::Multiply: binary(Op::Multiply, n->a, n->b, to, line); break;
            case NodeKind::Divide: binary(Op::Divide, n->a, n->b, to, line); break;
            case NodeKind::Modulo: binary(Op::Modulo, n->a, n->b, to, line); break;
            case NodeKind::Equal: binary(Op::Equal, n->a, n->b, to, line, 1); break;
            case NodeKind::NotEqual: binary(Op::Equal, n->a, n->b, to, line, 0); break;
            case NodeKind::Less: binary(Op::Less, n->a, n->b, to, line, 1); break;
            case NodeKind::LessEqual: binary(Op::LessEqual, n->a, n->b, to, line, 1); break;
            case NodeKind::Greater: binary(Op::Less, n->b, n->a, to, line, 1); break;
            case NodeKind::GreaterEqual: binary(Op::LessEqual, n->b, n->a, to, line, 1); break;
            case NodeKind::Range: binary(Op::MakeRange, n->a, n->b, to, line); break;
            case NodeKind::And:
            case NodeKind::Or: {
                into(n->a, to);
                const u32 done = emit(Op::JumpIf, line, n->kind == NodeKind::Or, to);
                into(n->b, to);
                link(done, here());
                break;
            }
            case NodeKind::Otherwise: {
                into(n->a, to);
                const u32 done = emit(Op::JumpIfNull, line, 0, to);
                into(n->b, to);
                link(done, here());
                break;
            }
            case NodeKind::Choose: {
                Array<u32> no;
                jump(n->a, false, no);
                into(n->b, to);
                const u32 done = emit(Op::Jump, line);
                link(no, here());
                into(n->c, to);
                link(done, here());
                break;
            }
            default: fail(line, "this is no value"); break;
        }
        m_free = free;
    }
    void binary(Op op, const Node* a, const Node* b, u8 to, u32 line, u32 way = 0) {
        const u16 left = value(a);
        emit(op, line, to, left, value(b), way);
    }
    // One register after the other
    u8 parts(const Node* item, u32 count, u32 line) {
        const u8 first = take(line, count);
        for (u32 i = 0; i < count; ++i, item = item->next) into(item, static_cast<u8>(first + i));
        return first;
    }

    void call(const Node* n, u8 to) {
        const u32 line = n->line;
        const Node* f = n->a;
        if (f->kind == NodeKind::Outside && f->text == "vec" && n->count == 3) {
            const u8 first = parts(n->list, 3, line);
            emit(Op::MakeVector, line, to, first);
            return;
        }
        // In place, if `to` is the last register anyway
        const u8 base = to + 1u == m_free ? to : take(line);
        const bool member = f->kind == NodeKind::Member;
        into(member ? f->a : f, base);
        const u32 none = member && f->optional ? emit(Op::JumpIfNull, line, 1, base) : 0;
        if (n->count > 0) parts(n->list, n->count, line);
        if (member) emit(Op::CallMember, line, base, n->count, constant(f->text, line));
        else emit(Op::Call, line, base, n->count);
        if (member && f->optional) link(none, here());
        if (base != to) emit(Op::Move, line, to, base);
    }

    // Jumps if the value is true, or not.
    void jump(const Node* n, bool when, Array<u32>& jumps) {
        const u32 free = m_free;
        switch (n->kind) {
            case NodeKind::Not: jump(n->a, !when, jumps); break;
            case NodeKind::And:
            case NodeKind::Or:
                if ((n->kind == NodeKind::Or) == when) { // the first one is enough
                    jump(n->a, when, jumps);
                    jump(n->b, when, jumps);
                } else {
                    Array<u32> over;
                    jump(n->a, !when, over);
                    jump(n->b, when, jumps);
                    link(over, here());
                }
                break;
            case NodeKind::True:
            case NodeKind::False:
                if ((n->kind == NodeKind::True) == when) jumps.push(emit(Op::Jump, n->line));
                break;
            case NodeKind::Equal: compare(Op::JumpIfEqual, n->a, n->b, when, jumps, n->line); break;
            case NodeKind::NotEqual: compare(Op::JumpIfEqual, n->a, n->b, !when, jumps, n->line); break;
            case NodeKind::Less: compare(Op::JumpIfLess, n->a, n->b, when, jumps, n->line); break;
            case NodeKind::LessEqual: compare(Op::JumpIfLessEqual, n->a, n->b, when, jumps, n->line); break;
            case NodeKind::Greater: compare(Op::JumpIfLess, n->b, n->a, when, jumps, n->line); break;
            case NodeKind::GreaterEqual: compare(Op::JumpIfLessEqual, n->b, n->a, when, jumps, n->line); break;
            default: {
                const u16 v = value(n);
                jumps.push(emit(Op::JumpIf, n->line, when, v));
            }
        }
        m_free = free;
    }
    void compare(Op op, const Node* a, const Node* b, bool when, Array<u32>& jumps, u32 line) {
        const u16 left = value(a);
        const u16 right = value(b);
        jumps.push(emit(op, line, when, left, right));
    }

    // --- What can be changed ----------------------------------------------------------------------------------------------
    struct Place {
        const Node* node = nullptr; // a variable, or a member or item of `object`
        u8 object = 0;
        u16 key = 0;
    };
    Place placeOf(const Node* n) {
        Place p{n, 0, 0};
        if (n->kind == NodeKind::Member) p.object = place(n->a), p.key = constant(n->text, n->line);
        if (n->kind == NodeKind::Item) p.object = place(n->a), p.key = value(n->b);
        return p;
    }
    void load(const Place& p, u8 to) {
        if (p.node->kind == NodeKind::Member) emit(Op::GetField, p.node->line, to, p.object, p.key);
        else if (p.node->kind == NodeKind::Item) emit(Op::GetItem, p.node->line, to, p.object, p.key);
        else into(p.node, to);
    }
    void store(const Place& p, u16 v) {
        const Node* n = p.node;
        switch (n->kind) {
            case NodeKind::Member: emit(Op::SetField, n->line, p.object, p.key, v); break;
            case NodeKind::Item: emit(Op::SetItem, n->line, p.object, p.key, v); break;
            case NodeKind::Local:
                if (n->variable->captured) emit(Op::SetCell, n->line, n->variable->place, v);
                else if (v & kConstant) emit(Op::Load, n->line, n->variable->place, v & ~kConstant);
                else if (v != n->variable->place) emit(Op::Move, n->line, n->variable->place, v);
                break;
            case NodeKind::Captured: emit(Op::SetCaptured, n->line, 0, n->index, v); break;
            case NodeKind::Global: emit(Op::SetGlobal, n->line, 0, n->index, v); break;
            default: break;
        }
    }

    // These read what they need before they write to their register.
    static bool writesLast(const Node* n) {
        switch (n->kind) {
            case NodeKind::Null: case NodeKind::True: case NodeKind::False: case NodeKind::Number: case NodeKind::Text: case NodeKind::Interpolation:
            case NodeKind::Local: case NodeKind::Captured: case NodeKind::Global: case NodeKind::Outside: case NodeKind::Member: case NodeKind::Item:
            case NodeKind::Negate: case NodeKind::Not: case NodeKind::Add: case NodeKind::Subtract: case NodeKind::Multiply: case NodeKind::Divide:
            case NodeKind::Modulo: case NodeKind::Equal: case NodeKind::NotEqual: case NodeKind::Less: case NodeKind::LessEqual: case NodeKind::Greater:
            case NodeKind::GreaterEqual: case NodeKind::Range: return true;
            default: return false;
        }
    }

    void change(const Node* n) {
        const Node* target = n->a;
        const u32 line = n->line;
        if (isPlain(target)) {
            const u8 to = target->variable->place;
            if (n->kind == NodeKind::Change) emit(operation(n->operation), line, to, to, value(n->b));
            else if (writesLast(n->b)) into(n->b, to);
            else store(placeOf(target), value(n->b));
            return;
        }
        // Vectors are values: for a.position.x, what is in a.position changes and is put back.
        const Node* outer = target->a;
        const bool part = target->kind == NodeKind::Member && (target->text == "x" || target->text == "y" || target->text == "z") && !isPlain(outer) &&
                          (outer->kind == NodeKind::Member || outer->kind == NodeKind::Item || outer->kind == NodeKind::Local || outer->kind == NodeKind::Captured || outer->kind == NodeKind::Global);
        Place around, p;
        if (part) {
            around = placeOf(outer);
            p = {target, take(line), constant(target->text, line)};
            load(around, p.object);
        } else {
            p = placeOf(target);
        }
        if (n->kind == NodeKind::Change) {
            const u8 result = take(line);
            load(p, result);
            emit(operation(n->operation), line, result, result, value(n->b));
            store(p, result);
        } else {
            store(p, value(n->b));
        }
        if (part) {
            const u32 done = emit(Op::JumpIfNoVector, line, 0, p.object);
            store(around, p.object);
            link(done, here());
        }
    }
    static Op operation(NodeKind kind) {
        switch (kind) {
            case NodeKind::Subtract: return Op::Subtract;
            case NodeKind::Multiply: return Op::Multiply;
            case NodeKind::Divide: return Op::Divide;
            case NodeKind::Modulo: return Op::Modulo;
            default: return Op::Add;
        }
    }

    // --- Statements -------------------------------------------------------------------------------------------------------
    struct Loop {
        Array<u32> ends, nexts; // jumps
    };

    void statement(const Node* n) {
        const u32 free = m_free;
        const u32 line = n->line;
        switch (n->kind) {
            case NodeKind::Let: {
                const u8 at = take(line);
                into(n->a, at);
                n->variable->place = at;
                if (n->variable->captured) emit(Op::NewCell, line, at, at);
                return; // it keeps its register
            }
            case NodeKind::DeclareFunction: {
                if (n->a->kind == NodeKind::Global) {
                    const u8 f = place(n->b);
                    emit(Op::SetGlobal, line, 0, n->a->index, f);
                    break;
                }
                Variable* v = n->a->variable;
                v->place = take(line);
                if (!v->captured) return into(n->b, v->place);
                emit(Op::LoadNull, line, v->place);
                emit(Op::NewCell, line, v->place, v->place);
                const u8 f = place(n->b);
                emit(Op::SetCell, line, v->place, f);
                m_free = v->place + 1u;
                return;
            }
            case NodeKind::SetGlobal: {
                const u16 v = value(n->a);
                emit(Op::SetGlobal, line, 0, n->index, v);
                break;
            }
            case NodeKind::Property: {
                const u16 v = value(n->a);
                emit(Op::Property, line, 0, n->index, v);
                break;
            }
            case NodeKind::Assign:
            case NodeKind::Change: change(n); break;
            case NodeKind::Do: place(n->a); break;
            case NodeKind::Block:
                for (const Node* s = n->list; s; s = s->next) statement(s);
                break;
            case NodeKind::If: {
                Array<u32> no;
                jump(n->a, false, no);
                m_free = free;
                statement(n->b);
                if (n->c) {
                    const u32 done = emit(Op::Jump, line);
                    link(no, here());
                    statement(n->c);
                    link(done, here());
                } else {
                    link(no, here());
                }
                break;
            }
            case NodeKind::While: {
                m_loops.emplace();
                const u32 start = here();
                jump(n->a, false, m_loops.back().ends);
                m_free = free;
                statement(n->c);
                const u32 next = here();
                link(emit(Op::Repeat, line), start);
                endLoop(next);
                break;
            }
            case NodeKind::ForRange: {
                const u8 state = take(line, 4);
                into(n->a->a, state);
                into(n->a->b, static_cast<u8>(state + 1));
                if (n->b) into(n->b, static_cast<u8>(state + 2));
                else emit(Op::Load, line, state + 2u, constant(1.0, line));
                m_loops.emplace();
                const u32 begin = emit(Op::BeginRange, line, state);
                const u32 start = here();
                variable(n->variable, static_cast<u8>(state + 3), line);
                statement(n->c);
                const u32 next = here();
                link(emit(Op::NextRange, line, state), start);
                link(begin, here());
                endLoop(next);
                break;
            }
            case NodeKind::ForEach: {
                const u8 state = take(line, 4);
                into(n->a, state);
                emit(Op::Load, line, state + 1u, constant(0.0, line));
                m_loops.emplace();
                const u32 start = here();
                m_loops.back().ends.push(emit(Op::NextItem, line, state));
                if (n->key) variable(n->key, static_cast<u8>(state + 2), line);
                variable(n->variable, static_cast<u8>(state + 3), line);
                statement(n->c);
                const u32 next = here();
                link(emit(Op::Jump, line), start);
                endLoop(next);
                break;
            }
            case NodeKind::Return: {
                u16 v;
                if (n->a) v = value(n->a);
                else emit(Op::LoadNull, line, v = take(line));
                emit(Op::Return, line, 0, v);
                break;
            }
            case NodeKind::Break: m_loops.back().ends.push(emit(Op::Jump, line)); break;
            case NodeKind::Continue: m_loops.back().nexts.push(emit(Op::Jump, line)); break;
            default: fail(line, "this is no statement"); break;
        }
        m_free = free;
    }
    void variable(Variable* v, u8 at, u32 line) {
        v->place = at;
        if (v->captured) emit(Op::NewCell, line, at, at); // a new one in each round
    }
    void endLoop(u32 next) {
        link(m_loops.back().nexts, next);
        link(m_loops.back().ends, here());
        m_loops.pop();
    }

    const Tree& m_tree;
    Compiled& m_out;
    CompileError& m_error;
    HashMap<const FunctionNode*, u32> m_places;
    Compiled::Function* m_code = nullptr;
    const FunctionNode* m_function = nullptr;
    HashMap<u64, u32> m_constants;
    Array<Loop> m_loops;
    u32 m_free = 0;
    bool m_failed = false;
};

} // namespace

bool generate(const Tree& tree, Compiled& out, CompileError& error) { return Generator(tree, out, error).run(); }

} // namespace nt::script
