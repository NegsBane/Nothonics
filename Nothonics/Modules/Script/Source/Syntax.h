#pragma once

// A script as a tree, with every name resolved.

#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Script/Compiled.h>

namespace nt::script {

enum class Token : u8 {
    End,
    Name,
    Number,
    Text,     // a whole text, or its last part
    TextPart, // an expression follows, and then the rest of the text
    // Words
    And, Break, Continue, Else, False, Fn, For, If, Import, In, Let, Not, Null, Or, Prop, Return, True, While,
    // Signs
    ParenOpen, ParenClose, BracketOpen, BracketClose, BraceOpen, BraceClose,
    Comma, Semicolon, Colon, Dot, DotDot, Question, QuestionQuestion, QuestionDot, Arrow,
    Plus, Minus, Star, Slash, Percent,
    Assign, PlusAssign, MinusAssign, StarAssign, SlashAssign, PercentAssign,
    Equal, NotEqual, Less, LessEqual, Greater, GreaterEqual,
};

struct TokenInfo {
    Token token = Token::End;
    bool newLine = false; // the first of its line
    u32 line = 1, column = 1;
    u32 start = 0, size = 0; // of a name in the source, of a text in Tokens::texts
    f64 number = 0.0;
};

struct Tokens {
    Array<TokenInfo> list; // ends with End
    String texts;          // without quotes and escapes
};
bool tokenize(StringView source, Tokens& out, CompileError& error);

enum class NodeKind : u8 {
    // Expressions
    Null, True, False, Number, Text,
    Interpolation, // list of parts
    Local, Captured, Global, Outside, // names
    Member, Item, Call, // a.text, a[b], a(list)
    List, Map,     // Map: keys and values take turns
    Function,
    Negate, Not,
    Add, Subtract, Multiply, Divide, Modulo,
    Equal, NotEqual, Less, LessEqual, Greater, GreaterEqual,
    And, Or, Otherwise, Choose, // a ?? b; a ? b : c
    Range,
    // Statements
    Let,        // variable = a
    SetGlobal,  // the same outside of functions
    Property,
    DeclareFunction, // Local or Global `a` = function
    Assign,     // a = b
    Change,     // a op= b, with the operation in `operation`
    Do,         // a
    Block, If, While,
    ForRange,   // variable from a.a to a.b step b: c
    ForEach,    // key and variable in a: c
    Return, Break, Continue,
};

struct FunctionNode;

struct Variable {
    StringView name;
    FunctionNode* function = nullptr;
    bool captured = false; // by a function inside: lives in a cell
    u8 place = 0;          // its register
};

struct Node {
    NodeKind kind = NodeKind::Null;
    NodeKind operation = NodeKind::Null;
    bool optional = false; // a?.b
    u16 depth = 1;
    u32 line = 0;
    u32 index = 0; // of a global, capture or link
    u32 count = 0; // of the list
    Node *a = nullptr, *b = nullptr, *c = nullptr;
    Node *list = nullptr, *next = nullptr;
    f64 number = 0.0;
    StringView text;
    Variable *variable = nullptr, *key = nullptr;
    FunctionNode* function = nullptr;
};

struct FunctionNode {
    FunctionNode* parent = nullptr;
    StringView name;
    u32 line = 0;
    struct Parameter {
        Variable* variable;
        Node* otherwise;
    };
    Array<Parameter> parameters;
    Array<Variable*> captures;
    Array<Variable*> visible; // while it is parsed
    Node* body = nullptr;
    bool expression = false; // => body
    u32 loops = 0;
};

struct Tree {
    Tokens tokens;
    struct Nodes {
        Node nodes[128];
        u32 used = 0;
    };
    Array<UniquePtr<Nodes>> nodes;
    Array<UniquePtr<Variable>> variables;
    Array<UniquePtr<FunctionNode>> functions; // the first one is the script itself
};

bool parse(StringView source, Tree& tree, Compiled& out, CompileError& error);
bool generate(const Tree& tree, Compiled& out, CompileError& error);

} // namespace nt::script
