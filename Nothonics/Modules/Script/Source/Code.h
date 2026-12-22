#pragma once

#include <Nothonics/Core/Types.h>

namespace nt::script {

// Instructions work on the registers of a function, a to d. Where it says "value", kConstant means one of the constants.
inline constexpr u16 kConstant = 0x8000;

enum class Op : u8 {
    Move,          // a = register b
    Load,          // a = constant b
    LoadNull,      // a
    LoadBool,      // a = b
    GetGlobal,     // a = global b
    SetGlobal,     // global b = value c
    Property,      // global b = value c, or what the module was given
    GetOutside,    // a = link b
    NewCell,       // a = a cell with value b
    GetCell,       // a = what is in the cell in register b
    SetCell,       // the cell in a = value b
    GetCaptured,   // a = what is in captured cell b
    SetCaptured,   // captured cell b = value c
    GetField,      // a = register b . constant c, hint d
    SetField,      // register a . constant b = value c, hint d
    GetItem,       // a = register b [value c]
    SetItem,       // register a [value b] = value c
    Add, Subtract, Multiply, Divide, Modulo, // a = value b op value c
    Negate, Not,   // a = op value b
    Equal, Less, LessEqual, // a = value b op value c, d: or not
    MakeRange,     // a = value b .. value c
    MakeVector,    // a = vec(registers from b)
    MakeText,      // a = c registers from b, one after the other
    MakeList,      // a = [c registers from b]
    AddItems,      // list a gets c registers from b
    MakeMap,       // a
    MakeFunction,  // a = function b
    Call,          // a = a(b registers after it)
    CallMember,    // a = a.constant c(b registers after it), hint d
    Return,        // value b
    // Where to: c and d together, from the next instruction on
    Jump,
    Repeat,        // back to the start of a loop
    JumpIf,        // if value b is true, or not: a
    JumpIfNull,    // if register b is null, or not: a
    JumpIfNoVector, // register b
    BeginRange,    // a: first and visible number, a + 1: end, a + 2: step, a + 3: the variable. Jumps over loops without a round
    NextRange,     // jumps back while there is a next one
    NextItem,      // a: what to go through, a + 1: where it is, a + 2: key, a + 3: value. Jumps at the end
    // Where to: d
    JumpIfEqual, JumpIfLess, JumpIfLessEqual, // if value b op value c, or not: a
};

} // namespace nt::script
