#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Optional.h>
#include <Nothonics/Core/StringView.h>

namespace nt {

// Parses program arguments:
//   --name, -n            flags
//   --name=value, -n=v    options with a value
//   +name=value           console variable assignment (see applyCVars)
//   --                    everything after is positional
//   anything else         positional
// The parsed views point into argv, which must outlive the CommandLine.
class CommandLine {
public:
    struct Option {
        StringView name;
        StringView value;
        bool hasValue;
    };

    struct Assignment {
        StringView name;
        StringView value;
    };

    CommandLine() = default;
    CommandLine(int argc, const char* const* argv) { parse(argc, argv); }

    void parse(int argc, const char* const* argv);

    StringView program() const { return m_program; }
    bool has(StringView name) const { return find(name) != nullptr; }

    // The value of --name=value; empty if absent or given without a value.
    Optional<StringView> value(StringView name) const;
    StringView valueOr(StringView name, StringView fallback) const;

    // Each returns false if the option is absent or its value does not parse.
    bool getI64(StringView name, i64& out) const;
    bool getU32(StringView name, u32& out) const;
    bool getF64(StringView name, f64& out) const;
    // A flag given without a value counts as true; values: true/false, 1/0, yes/no, on/off.
    bool getBool(StringView name, bool& out) const;

    Span<const Option> options() const { return m_options.span(); }
    Span<const StringView> positional() const { return m_positional.span(); }
    Span<const Assignment> cvarAssignments() const { return m_assignments.span(); }

    // Applies every +name=value to the console variables. Returns how many were set.
    u32 applyCVars() const;

private:
    const Option* find(StringView name) const;

    StringView m_program;
    Array<Option> m_options;
    Array<StringView> m_positional;
    Array<Assignment> m_assignments;
};

} // namespace nt
