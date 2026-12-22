#pragma once

#include "Code.h"

#include <Nothonics/Script/Vm.h>

namespace nt::script {

struct Program : Object {
    struct Function {
        const Compiled::Function* source = nullptr;
        Array<Instruction> code; // with hints of its own
        Array<Value> constants;
    };
    explicit Program(Allocator& allocator) : Object(Type::Program), functions(allocator), names(allocator), outside(allocator) {}
    Compiled compiled;
    Array<Function> functions;
    Array<const Text*> names; // of the globals
    Array<Value> outside;     // for each link
};

struct Module : Object {
    explicit Module(Allocator& allocator) : Object(Type::Module), values(allocator), defaults(allocator) {}
    Program* program = nullptr;
    Array<Value> values;   // of the globals
    Array<Value> defaults; // of those that are properties
    Map* properties = nullptr; // while it is made

    u32 find(const Text* name, u16& hint) const {
        const Array<const Text*>& names = program->names;
        if (hint < names.size() && names[hint] == name) return hint;
        for (u32 i = 0; i < names.size(); ++i) {
            if (names[i] == name || (names[i]->hash == name->hash && names[i]->view() == name->view())) return hint = static_cast<u16>(i), i;
        }
        return kMaxU32;
    }
};

struct Vm::Cell : Object {
    Value value;
    explicit Cell(const Value& v) : Object(Type::Cell), value(v) {}
};

struct Vm::Closure : Object {
    Program::Function* function = nullptr;
    Module* module = nullptr;
    Array<Cell*> captures;
    explicit Closure(Allocator& allocator) : Object(Type::Function), captures(allocator) {}
};

struct Vm::Native : Object {
    const char* name = "";
    NativeFunction function = nullptr;
    u8 least = 0, most = 0;
    void* user = nullptr;
    Native() : Object(Type::Native) {}
};

struct Vm::Frame {
    Closure* closure = nullptr;
    const Instruction* next = nullptr;
    u32 base = 0;
    u32 result = 0; // where what it returns goes
};

struct Task : Object {
    enum class State : u8 { Idle, Running, Waiting, Done, Stopped };
    explicit Task(Allocator& allocator) : Object(Type::Task), stack(allocator), frames(allocator) {}
    Array<Value> stack;
    Array<Vm::Frame> frames;
    Value result;
    Module* owner = nullptr;
    Task* caller = nullptr; // whose function of the program began it
    u32 count = 0;          // of its arguments
    f64 wake = 0.0;
    State state = State::Idle;
    bool shared = false; // scripts know it: it is not used again
};

} // namespace nt::script
