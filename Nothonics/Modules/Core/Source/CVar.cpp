#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Number.h>

namespace nt {
namespace {

constinit CVarBase* g_firstCVar = nullptr;
constinit bool g_replacing = false;

bool parseBool(StringView text, bool& value) {
    if (text.equalsIgnoreCase("true") || text == "1" || text.equalsIgnoreCase("yes") || text.equalsIgnoreCase("on")) {
        value = true;
        return true;
    }
    if (text.equalsIgnoreCase("false") || text == "0" || text.equalsIgnoreCase("no") || text.equalsIgnoreCase("off")) {
        value = false;
        return true;
    }
    return false;
}

} // namespace

CVarBase::CVarBase(const char* name, const char* description, CVarType type, CVarFlags flags)
    : m_name(name), m_description(description), m_type(type), m_flags(flags) {
    CVarBase* const known = findCVar(m_name);
    NT_ASSERT(known == nullptr || g_replacing, "Duplicate console variable name");
    m_before = known;
    m_next = g_firstCVar;
    g_firstCVar = this;
}

CVarBase::~CVarBase() { unlink(); }

void beginCVarReplacement() { g_replacing = true; }

void endCVarReplacement() {
    g_replacing = false;
    for (CVarBase* v = g_firstCVar; v; v = v->m_next) {
        CVarBase* const before = v->m_before;
        if (!before) continue;
        v->m_before = nullptr;
        if (!before->isDefault()) v->setFromString(before->toString());
        before->unlink();
    }
}

void CVarBase::unlink() {
    for (CVarBase** link = &g_firstCVar; *link; link = &(*link)->m_next) {
        if (*link == this) {
            *link = m_next;
            break;
        }
    }
}

void CVarBase::notifyChanged() {
    if (m_onChange) {
        m_onChange(*this);
    }
}

bool CVarBase::setFromString(StringView text) {
    if (hasAnyFlag(m_flags, CVarFlags::ReadOnly)) {
        return false;
    }
    text = text.trimmed();
    switch (m_type) {
    case CVarType::Bool: {
        bool value = false;
        if (!parseBool(text, value)) return false;
        m_value.boolean = value;
        break;
    }
    case CVarType::Int: {
        i64 value = 0;
        if (!parseI64(text, value)) return false;
        m_value.integer = value;
        break;
    }
    case CVarType::Float: {
        f64 value = 0.0;
        if (!parseF64(text, value)) return false;
        m_value.number = value;
        break;
    }
    case CVarType::String:
        m_string = text;
        break;
    }
    notifyChanged();
    return true;
}

String CVarBase::toString() const {
    switch (m_type) {
    case CVarType::Bool: return String(m_value.boolean ? "true" : "false");
    case CVarType::Int: return String::format("%lld", static_cast<long long>(m_value.integer));
    case CVarType::Float: {
        char buffer[kShortestBufferSize];
        printShortest(m_value.number, buffer, sizeof(buffer));
        return String(buffer);
    }
    case CVarType::String: return m_string;
    }
    return String();
}

void CVarBase::resetToDefault() {
    m_value = m_default;
    m_string = m_defaultString;
}

bool CVarBase::isDefault() const {
    switch (m_type) {
    case CVarType::Bool: return m_value.boolean == m_default.boolean;
    case CVarType::Int: return m_value.integer == m_default.integer;
    case CVarType::Float: return m_value.number == m_default.number;
    case CVarType::String: return m_string == m_defaultString.view();
    }
    return true;
}

CVarBase* findCVar(StringView name) {
    for (CVarBase* variable = g_firstCVar; variable; variable = variable->m_next) {
        if (variable->m_name == name) {
            return variable;
        }
    }
    return nullptr;
}

void forEachCVar(FunctionRef<void(CVarBase&)> visit) {
    for (CVarBase* variable = g_firstCVar; variable; variable = variable->m_next) {
        visit(*variable);
    }
}

bool setCVar(StringView name, StringView value) {
    CVarBase* variable = findCVar(name);
    if (!variable) {
        NT_LOG_WARNING("CVar", "Unknown console variable '%.*s'", static_cast<int>(name.size()), name.data());
        return false;
    }
    if (!variable->setFromString(value)) {
        NT_LOG_WARNING("CVar", "Cannot set '%.*s' to '%.*s'", static_cast<int>(name.size()), name.data(),
                       static_cast<int>(value.size()), value.data());
        return false;
    }
    return true;
}

} // namespace nt
