#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/CommandLine.h>
#include <Nothonics/Core/Number.h>

namespace nt {

void CommandLine::parse(int argc, const char* const* argv) {
    m_options.clear();
    m_positional.clear();
    m_assignments.clear();
    m_program = argc > 0 ? StringView(argv[0]) : StringView();

    bool onlyPositional = false;
    for (int i = 1; i < argc; ++i) {
        const StringView argument(argv[i]);
        if (onlyPositional) {
            m_positional.push(argument);
            continue;
        }
        if (argument == "--") {
            onlyPositional = true;
            continue;
        }

        StringView body;
        if (argument.startsWith("--") && argument.size() > 2) {
            body = argument.substr(2);
        } else if (argument.startsWith("-") && argument.size() > 1 && !(argument[1] >= '0' && argument[1] <= '9')) {
            body = argument.substr(1); // "-5" stays positional
        } else if (argument.startsWith("+") && argument.size() > 1) {
            const StringView assignment = argument.substr(1);
            const usize equals = assignment.find('=');
            if (equals != StringView::kNotFound) {
                m_assignments.push(Assignment{assignment.substr(0, equals), assignment.substr(equals + 1)});
                continue;
            }
            m_positional.push(argument);
            continue;
        } else {
            m_positional.push(argument);
            continue;
        }

        const usize equals = body.find('=');
        if (equals == StringView::kNotFound) {
            m_options.push(Option{body, {}, false});
        } else {
            m_options.push(Option{body.substr(0, equals), body.substr(equals + 1), true});
        }
    }
}

const CommandLine::Option* CommandLine::find(StringView name) const {
    for (u32 i = m_options.size(); i > 0; --i) { // the last occurrence wins
        if (m_options[i - 1].name == name) {
            return &m_options[i - 1];
        }
    }
    return nullptr;
}

Optional<StringView> CommandLine::value(StringView name) const {
    const Option* option = find(name);
    if (!option || !option->hasValue) {
        return kNullOptional;
    }
    return option->value;
}

StringView CommandLine::valueOr(StringView name, StringView fallback) const {
    const Optional<StringView> found = value(name);
    return found ? *found : fallback;
}

bool CommandLine::getI64(StringView name, i64& out) const {
    const Optional<StringView> text = value(name);
    return text && parseI64(*text, out);
}

bool CommandLine::getU32(StringView name, u32& out) const {
    const Optional<StringView> text = value(name);
    return text && parseU32(*text, out);
}

bool CommandLine::getF64(StringView name, f64& out) const {
    const Optional<StringView> text = value(name);
    return text && parseF64(*text, out);
}

bool CommandLine::getBool(StringView name, bool& out) const {
    const Option* option = find(name);
    if (!option) {
        return false;
    }
    if (!option->hasValue) {
        out = true;
        return true;
    }
    const StringView v = option->value;
    if (v.equalsIgnoreCase("true") || v == "1" || v.equalsIgnoreCase("yes") || v.equalsIgnoreCase("on")) {
        out = true;
        return true;
    }
    if (v.equalsIgnoreCase("false") || v == "0" || v.equalsIgnoreCase("no") || v.equalsIgnoreCase("off")) {
        out = false;
        return true;
    }
    return false;
}

u32 CommandLine::applyCVars() const {
    u32 applied = 0;
    for (const Assignment& assignment : m_assignments) {
        if (setCVar(assignment.name, assignment.value)) {
            ++applied;
        }
    }
    return applied;
}

} // namespace nt
