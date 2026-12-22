#include <Nothonics/AI/Blackboard.h>

namespace nt::ai {

bool Value::operator==(const Value& other) const {
    if (m_type != other.m_type) return false;
    switch (m_type) {
    case ValueType::None: return true;
    case ValueType::Number: return m_number == other.m_number;
    case ValueType::Vector: return m_vector == other.m_vector;
    case ValueType::Bool:
    case ValueType::Id:
    case ValueType::Name: return m_id == other.m_id;
    }
    return false;
}

void Blackboard::set(Name name, const Value& value) {
    for (Entry& entry : m_entries) {
        if (entry.name == name) {
            entry.value = value;
            return;
        }
    }
    m_entries.push({name, value});
}

const Value& Blackboard::get(Name name) const {
    static const Value nothing;
    for (const Entry& entry : m_entries) {
        if (entry.name == name) return entry.value;
    }
    return nothing;
}

void Blackboard::remove(Name name) {
    for (u32 i = 0; i < m_entries.size(); ++i) {
        if (m_entries[i].name == name) {
            m_entries.removeAt(i);
            return;
        }
    }
}

} // namespace nt::ai
