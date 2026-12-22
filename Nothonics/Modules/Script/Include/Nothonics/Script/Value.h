#pragma once

// What scripts work with: 16 bytes for each value. Numbers, vectors and entities are in the value itself; texts, lists, maps
// and functions are objects of the Vm, which frees them when nothing refers to them any more.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/StringView.h>
#include <Nothonics/Math/Vector.h>

namespace nt::script {

enum class Type : u8 {
    Null,
    Bool,
    Number, // 64 bits
    Vector, // x, y and z
    Range,  // 0..10
    Entity, // of the program around: 64 bits
    Host,   // something else of the program around: 32 bits for its kind, 64 for which one
    // Objects
    Text,
    List,
    Map,
    Function,
    Native, // a function of the program around
    Module, // a script that runs
    Task,   // a call that can wait
    // Inside the Vm only
    Cell,
    Program,
};
inline constexpr u32 kTypeCount = 16;
const char* nameOf(Type type); // for messages: "a number"

struct Object {
    Object* next = nullptr;
    Type type;
    u8 color = 0;
    explicit Object(Type t) : type(t) {}
};

struct Text;
struct List;
struct Map;
struct Module;
struct Task;

class Value {
public:
    constexpr Value() = default;
    Value(bool value) : m_type(Type::Bool) { m_bits = value; }
    Value(f64 value) : m_type(Type::Number) { m_number = value; }
    Value(f32 value) : Value(static_cast<f64>(value)) {}
    Value(i32 value) : Value(static_cast<f64>(value)) {}
    Value(u32 value) : Value(static_cast<f64>(value)) {}
    Value(Vec3 value) : m_type(Type::Vector), m_first(__builtin_bit_cast(u32, value.x)) { m_pair[0] = value.y, m_pair[1] = value.z; }
    Value(Object* object) : m_type(object ? object->type : Type::Null) { m_object = object; }
    Value(const void*) = delete;
    static Value range(i32 from, i32 to) {
        Value v;
        v.m_type = Type::Range;
        v.m_whole[0] = from, v.m_whole[1] = to;
        return v;
    }
    static Value entity(u64 bits) {
        Value v;
        v.m_type = Type::Entity;
        v.m_bits = bits;
        return v;
    }
    static Value host(u32 kind, u64 bits) {
        Value v;
        v.m_type = Type::Host;
        v.m_first = kind;
        v.m_bits = bits;
        return v;
    }

    Type type() const { return m_type; }
    bool is(Type type) const { return m_type == type; }
    bool isNull() const { return m_type == Type::Null; }
    bool isNumber() const { return m_type == Type::Number; }
    bool isObject() const { return m_type >= Type::Text; }
    // All but null and false
    bool isTrue() const { return m_type > Type::Bool || (m_type == Type::Bool && m_bits); }

    // Only of the right type
    f64 number() const { return m_number; }
    void setNumber(f64 value) { m_number = value; } // of a number
    Vec3 vector() const { return {__builtin_bit_cast(f32, m_first), m_pair[0], m_pair[1]}; }
    i32 from() const { return m_whole[0]; }
    i32 to() const { return m_whole[1]; }
    u64 bits() const { return m_bits; }
    u32 kind() const { return m_first; }
    Object* object() const { return m_object; }
    Text* text() const;
    List* list() const;
    Map* map() const;
    Module* module() const;
    Task* task() const;
    StringView view() const; // of a text; otherwise empty

    // Numbers, texts and vectors by what they are; lists, maps and the others only if they are the same one.
    friend bool operator==(const Value& a, const Value& b);

private:
    Type m_type = Type::Null;
    u32 m_first = 0;
    union {
        u64 m_bits = 0;
        f64 m_number;
        f32 m_pair[2];
        i32 m_whole[2];
        Object* m_object;
    };
};
static_assert(sizeof(Value) == 16);

// UTF-8; never changes.
struct Text : Object {
    u32 size = 0;
    u64 hash = 0;
    Text() : Object(Type::Text) {}
    StringView view() const { return {reinterpret_cast<const char*>(this + 1), size}; }
};

struct List : Object {
    Array<Value> values;
    explicit List(Allocator& allocator) : Object(Type::List), values(allocator) {}
};

// Keeps the order in which keys came. Keys are anything but null; those that are missing give null.
struct Map : Object {
    explicit Map(Allocator& allocator) : Object(Type::Map), m_entries(allocator), m_slots(allocator) {}

    u32 size() const { return m_size; }
    Value* find(const Value& key);
    void set(const Value& key, const Value& value);
    bool remove(const Value& key);
    void clear();
    // Goes through all: `position` begins with 0. False at the end.
    bool next(u32& position, Value& key, Value& value) const;

    // For what looks for the same key again and again: where it was the last time.
    Value* findAt(u16& hint, const Text* key);

private:
    struct Entry {
        Value key, value; // without a key: removed
    };
    u32 indexOf(const Value& key) const;
    void rebuild();
    Array<Entry> m_entries;
    Array<u32> m_slots; // of entries, by hash; empty as long as there are only a few
    u32 m_size = 0;
};

inline Text* Value::text() const { return static_cast<Text*>(m_object); }
inline List* Value::list() const { return static_cast<List*>(m_object); }
inline Map* Value::map() const { return static_cast<Map*>(m_object); }
inline StringView Value::view() const { return m_type == Type::Text ? text()->view() : StringView(); }

} // namespace nt::script
