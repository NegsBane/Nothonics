#pragma once

// What a character knows: values with names. Behaviors, decisions and the game write and read them.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Name.h>
#include <Nothonics/Math/Vector.h>

namespace nt::ai {

enum class ValueType : u8 { None, Bool, Number, Vector, Id, Name };

class Value {
public:
    Value() = default;
    Value(bool value) : m_type(ValueType::Bool), m_id(value ? 1 : 0) {}
    Value(f32 value) : m_type(ValueType::Number), m_number(value) {}
    Value(Vec3 value) : m_type(ValueType::Vector), m_vector(value) {}
    Value(Name value) : m_type(ValueType::Name), m_id(value.id()), m_name(value) {}
    static Value fromId(u64 id) { // an entity, an agent, anything
        Value value;
        value.m_type = ValueType::Id;
        value.m_id = id;
        return value;
    }

    ValueType type() const { return m_type; }
    // Each returns the fallback if the value has another type.
    bool asBool(bool fallback = false) const { return m_type == ValueType::Bool ? m_id != 0 : fallback; }
    f32 asNumber(f32 fallback = 0.0f) const { return m_type == ValueType::Number ? m_number : fallback; }
    Vec3 asVector(Vec3 fallback = {}) const { return m_type == ValueType::Vector ? m_vector : fallback; }
    u64 asId(u64 fallback = 0) const { return m_type == ValueType::Id ? m_id : fallback; }
    Name asName(Name fallback = {}) const { return m_type == ValueType::Name ? m_name : fallback; }
    // Whether there is something: false for no value, false, 0, and the empty name.
    bool isTrue() const { return m_type == ValueType::Vector || (m_type == ValueType::Number ? m_number != 0.0f : m_type != ValueType::None && m_id != 0); }

    bool operator==(const Value& other) const;

private:
    ValueType m_type = ValueType::None;
    f32 m_number = 0.0f;
    u64 m_id = 0;
    Vec3 m_vector{};
    Name m_name;
};

class Blackboard {
public:
    void set(Name name, const Value& value);
    // No value if it was never set.
    const Value& get(Name name) const;
    bool has(Name name) const { return get(name).type() != ValueType::None; }
    void remove(Name name);
    void clear() { m_entries.clear(); }
    u32 size() const { return m_entries.size(); }
    template <typename Visit>
    void forEach(Visit&& visit) const { // visit(Name, const Value&)
        for (const Entry& entry : m_entries) visit(entry.name, entry.value);
    }

private:
    struct Entry {
        Name name;
        Value value;
    };
    Array<Entry> m_entries; // few: they are looked through
};

} // namespace nt::ai
