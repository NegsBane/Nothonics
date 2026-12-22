#pragma once

// A script, translated for the Vm. Does not change and belongs to no Vm: compile on any thread.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/String.h>

namespace nt::script {

struct CompileError {
    String message;
    u32 line = 0, column = 0;
};

struct Instruction {
    u8 op = 0, a = 0;
    u16 b = 0, c = 0, d = 0;
};

struct Compiled {
    struct Constant {
        bool isText = false;
        f64 number = 0.0;
        String text;
    };
    struct Capture {
        bool local = true; // a variable of the function around, or one that this has captured itself
        u8 index = 0;
    };
    struct Function {
        String name;
        u32 line = 0;
        u8 parameters = 0, required = 0;
        u16 registers = 0;
        Array<Instruction> code;
        Array<u32> lines; // one for each instruction
        Array<Constant> constants;
        Array<Capture> captures;
    };
    enum class GlobalKind : u8 { Self, Variable, Property, Function, Import };
    struct Global {
        String name;
        GlobalKind kind = GlobalKind::Variable;
        String path; // of imports
        u32 line = 0;
    };
    struct Link {
        String name; // that the program around must know
        u32 line = 0;
    };
    String name;
    Array<Function> functions; // the first one is what is outside of all functions
    Array<Global> globals;     // the first one is "self"
    Array<Link> links;
};

// `name` is for messages.
bool compile(StringView source, StringView name, Compiled& out, CompileError* error = nullptr);

} // namespace nt::script
