// Writes the descriptions of types (Core/Reflection.h) that are marked with NT_REFLECT, from the header that declares them.
#include "../Docs/Parser.h"

#include <Nothonics/Core/CommandLine.h>
#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Number.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>

using namespace nt;
using namespace nt::docs;

namespace {

bool isWordLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }
bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

StringView trimmed(StringView s) {
    while (!s.empty() && isSpace(s[0])) s = s.substr(1);
    while (!s.empty() && isSpace(s[s.size() - 1])) s = s.substr(0, s.size() - 1);
    return s;
}
bool startsWithWord(StringView s, StringView word) { return s.startsWith(word) && (s.size() == word.size() || !isWordLetter(s[word.size()])); }

// The parts between commas that are not inside of brackets
void splitList(StringView s, Array<StringView>& parts) {
    parts.clear();
    i32 depth = 0;
    usize begin = 0;
    bool value = false; // after '=', '<' can mean "less"
    for (usize i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '"' || (c == '\'' && (i == 0 || !isWordLetter(s[i - 1])))) {
            for (++i; i < s.size() && s[i] != c; ++i) i += s[i] == '\\';
            continue;
        }
        if (c == '/' && i + 1 < s.size() && s[i + 1] == '/') {
            while (i < s.size() && s[i] != '\n') ++i;
            continue;
        }
        if (depth == 0 && c == '=') value = true;
        if (c == '(' || c == '[' || c == '{' || (c == '<' && !value)) ++depth;
        if (c == ')' || c == ']' || c == '}' || (c == '>' && !value)) --depth;
        if (c != ',' || depth != 0) continue;
        parts.push(s.substr(begin, i - begin));
        begin = i + 1;
        value = false;
    }
    parts.push(s.substr(begin));
}

// A name, and what comes after it: "f32 speed[4] = ..." gives "speed" and '['.
StringView declaredName(StringView s, char& after) {
    usize end = 0;
    i32 depth = 0;
    after = '\0';
    for (; end < s.size(); ++end) {
        const char c = s[end];
        if (c == '<') ++depth;
        if (c == '>') --depth;
        if (c == ':' && end + 1 < s.size() && s[end + 1] == ':') {
            ++end;
            continue;
        }
        if (depth == 0 && (c == '=' || c == '[' || c == '{' || c == ':')) {
            after = c;
            break;
        }
    }
    s = trimmed(s.substr(0, end));
    usize begin = s.size();
    while (begin > 0 && isWordLetter(s[begin - 1])) --begin;
    return s.substr(begin);
}

// A comment on one line, for a string literal
String quoted(StringView text) {
    String out;
    bool space = false;
    for (const char c : trimmed(text)) {
        if (isSpace(c)) {
            space = true;
            continue;
        }
        if (space) out.append(' ');
        space = false;
        if (c == '"' || c == '\\') out.append('\\');
        out.append(c);
    }
    return out;
}

class Writer {
public:
    explicit Writer(StringView from) : m_from(from) {}

    bool all(const Array<Item>& items, const String& outer) {
        for (const Item& item : items) {
            if (item.kind != Kind::Type && item.kind != Kind::Enum) continue;
            String name = outer.empty() ? item.scope : outer;
            if (!name.empty()) name.append("::");
            name.append(item.name);
            // The types inside first: the outer one can have members of them
            if (!all(item.members, name)) return false;
            if (item.reflect && !(item.kind == Kind::Enum ? enumeration(item, name) : structure(item, name))) return false;
        }
        return true;
    }

    String out, problem;
    u32 types = 0;

private:
    bool failed(const String& type, StringView member, const char* what) {
        problem = m_from;
        problem.append(": ");
        problem.append(type);
        if (!member.empty()) {
            problem.append("::");
            problem.append(member);
        }
        problem.append(' ');
        problem.append(what);
        return false;
    }

    bool structure(const Item& item, const String& name) {
        if (startsWithWord(item.code, "template")) return failed(name, {}, "is a template, which cannot be described");
        out.append(String::format("\nNT_REFLECT_STRUCT_BEGIN(%s)\n", name.cStr()));
        u32 count = 0;
        Array<StringView> parts;
        for (const Item& member : item.members) {
            if (member.kind != Kind::Value) continue;
            const StringView code = member.code;
            bool fixed = false;
            constexpr StringView kNoMembers[] = {"static", "inline", "constexpr", "extern"};
            for (const StringView word : kNoMembers) fixed |= startsWithWord(code, word);
            if (fixed) continue;

            String attributes;
            bool skip = false;
            if (!marks(member.comment, attributes, skip)) return failed(name, member.name, "has a comment that begins with [, but not with a range, a unit, [hidden] or [skip]");
            if (skip) continue;
            splitList(code, parts);
            for (const StringView part : parts) {
                char after = '\0';
                const StringView field = declaredName(part, after);
                if (field.empty()) return failed(name, member.name, "is written in a way that this tool does not know");
                if (after == '[') return failed(name, field, "is an array, which cannot be described: write [skip] at the start of its comment");
                if (after == ':') return failed(name, field, "has a size in bits, which cannot be described: write [skip] at the start of its comment");
                out.append("    NT_REFLECT_FIELD(");
                out.append(field);
                out.append(attributes);
                out.append(")\n");
                ++count;
            }
        }
        if (count == 0) return failed(name, {}, "has no members to describe");
        out.append("NT_REFLECT_STRUCT_END()\n");
        ++types;
        return true;
    }

    bool enumeration(const Item& item, const String& name) {
        const StringView code = item.code;
        const usize open = code.find("{");
        if (open == StringView::kNotFound) return failed(name, {}, "has no values");
        out.append(String::format("\nNT_REFLECT_ENUM_BEGIN(%s)\n", name.cStr()));
        Array<StringView> parts;
        splitList(code.substr(open + 1, code.size() - open - 2), parts);
        for (StringView part : parts) {
            // Without the comments in front of it
            for (part = trimmed(part); part.startsWith("//"); part = trimmed(part)) {
                const usize line = part.find("\n");
                part = line == StringView::kNotFound ? StringView() : part.substr(line);
            }
            usize end = 0;
            while (end < part.size() && isWordLetter(part[end])) ++end;
            if (end == 0) continue; // after the last comma
            out.append("    NT_REFLECT_ENUM_VALUE(");
            out.append(part.substr(0, end));
            out.append(")\n");
        }
        out.append("NT_REFLECT_ENUM_END()\n");
        ++types;
        return true;
    }

    // "[0, 20 m/s] How fast it opens": the range, the unit and the text
    static bool marks(StringView comment, String& attributes, bool& skip) {
        comment = trimmed(comment);
        if (comment.startsWith("[")) {
            const usize close = comment.find("]");
            if (close == StringView::kNotFound) return false;
            StringView inside = trimmed(comment.substr(1, close - 1));
            comment = trimmed(comment.substr(close + 1));
            if (inside == "skip") {
                skip = true;
                return true;
            }
            if (inside == "hidden") {
                attributes.append(", nt::attr::hidden()");
                inside = {};
            } else if (const usize comma = inside.find(","); comma != StringView::kNotFound) {
                const StringView low = trimmed(inside.substr(0, comma));
                StringView high = trimmed(inside.substr(comma + 1));
                usize end = 0;
                while (end < high.size() && !isSpace(high[end])) ++end;
                inside = trimmed(high.substr(end));
                high = high.substr(0, end);
                f64 from = 0.0, to = 0.0;
                if (!parseF64(low, from) || !parseF64(high, to) || from > to) return false;
                attributes.append(", nt::attr::range(");
                attributes.append(low);
                attributes.append(", ");
                attributes.append(high);
                attributes.append(')');
            } else if (inside.empty()) {
                return false;
            }
            if (inside.size() > 16) return false; // no unit
            if (!inside.empty()) {
                attributes.append(", nt::attr::units(\"");
                attributes.append(quoted(inside));
                attributes.append("\")");
            }
        }
        if (!comment.empty()) {
            attributes.append(", nt::attr::tooltip(\"");
            attributes.append(quoted(comment));
            attributes.append("\")");
        }
        return true;
    }

    StringView m_from;
};

} // namespace

int main(int argc, char** argv) {
    const CommandLine arguments(argc, argv);
    if (arguments.positional().size() != 2) {
        consolePrint(ConsoleStream::Output, "NtReflect <header> <output>\n"
                      "Describes the types in the header that are marked with NT_REFLECT: see Core/Reflection.h.\n"
                      "nt_add_game(... REFLECT <header>...) and nt_reflect(<target> <header>...) in CMake call it.\n");
        return 2;
    }
    const String from = platform::pathNormalize(arguments.positional()[0]), to(arguments.positional()[1]);
    String text, problem;
    if (platform::readTextFile(from.cStr(), text) != platform::FileError::None) {
        consolePrint(ConsoleStream::Error, "%s: error: cannot be read\n", from.cStr());
        return 1;
    }
    Header header;
    if (!parseHeader(text, header, problem)) {
        consolePrint(ConsoleStream::Error, "%s: error: %s\n", from.cStr(), problem.cStr());
        return 1;
    }
    Writer writer(from);
    writer.out = String::format("// Generated from %s. Do not edit.\n#pragma once\n#include \"%s\"\n#include <Nothonics/Core/Reflection.h>\n#include <Nothonics/Math/MathReflection.h>\n"
                               "#pragma clang diagnostic push\n#pragma clang diagnostic ignored \"-Winvalid-offsetof\" // types with private members; compilers know the offsets\n", from.cStr(), from.cStr());
    if (!writer.all(header.items, String())) {
        consolePrint(ConsoleStream::Error, "error: %s\n", writer.problem.cStr());
        return 1;
    }
    writer.out.append("\n#pragma clang diagnostic pop\n");
    if (writer.types == 0) {
        consolePrint(ConsoleStream::Error, "%s: error: no type is marked with NT_REFLECT\n", from.cStr());
        return 1;
    }
    if (platform::writeFile(to.cStr(), writer.out.data(), writer.out.size()) != platform::FileError::None) {
        consolePrint(ConsoleStream::Error, "%s: error: cannot be written\n", to.cStr());
        return 1;
    }
    return 0;
}
