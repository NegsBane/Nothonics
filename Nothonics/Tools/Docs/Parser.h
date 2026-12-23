#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/String.h>

// Finds the public declarations of a header and the comments that belong to them. It knows C++ as this engine writes it,
// not all of it.
namespace nt::docs {

enum class Kind : u8 { Type, Enum, Function, Value, Alias, Macro, Heading, Note };

struct Item {
    Kind kind = Kind::Note;
    String name;    // empty for notes
    String scope;   // namespace, "nt::audio"
    String code;    // the declaration without bodies
    String comment; // prose, lines as written
    bool reflect = false; // struct NT_REFLECT Name
    Array<Item> members;
};

struct Header {
    String module, path; // "Audio", "Nothonics/Audio/Sound.h"
    String intro;        // what it says at the top
    Array<Item> items;
};

// False if the braces don't match: `problem` says where.
bool parseHeader(StringView text, Header& header, String& problem);

} // namespace nt::docs
