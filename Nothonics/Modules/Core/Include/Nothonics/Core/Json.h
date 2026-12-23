#pragma once

#include <Nothonics/Core/FixedArray.h>
#include <Nothonics/Core/LinearAllocator.h>
#include <Nothonics/Core/Reflection.h>
#include <Nothonics/Core/String.h>

// JSON (RFC 8259) reading into an immutable document, streaming writing, and conversion of
// reflected types.
namespace nt {

enum class JsonType : u8 { Null, Bool, Number, String, Array, Object };

struct JsonMember;

class JsonValue {
public:
    JsonType type() const { return m_type; }
    bool isNull() const { return m_type == JsonType::Null; }
    bool isBool() const { return m_type == JsonType::Bool; }
    bool isNumber() const { return m_type == JsonType::Number; }
    bool isString() const { return m_type == JsonType::String; }
    bool isArray() const { return m_type == JsonType::Array; }
    bool isObject() const { return m_type == JsonType::Object; }

    // Each returns `fallback` if the value has a different type.
    bool asBool(bool fallback = false) const { return isBool() ? m_bool : fallback; }
    f64 asNumber(f64 fallback = 0.0) const { return isNumber() ? m_number : fallback; }
    // Truncates; numbers an i64 cannot hold give the fallback.
    i64 asInt(i64 fallback = 0) const {
        return isNumber() && m_number >= -9223372036854775808.0 && m_number < 9223372036854775808.0 ? static_cast<i64>(m_number) : fallback;
    }
    StringView asString(StringView fallback = {}) const { return isString() ? StringView(m_string, m_count) : fallback; }

    // Array elements or object members; 0 for other types.
    u32 size() const { return (isArray() || isObject()) ? m_count : 0; }

    Span<const JsonValue> items() const;
    Span<const JsonMember> members() const;

    // Array element, or the null value when out of range or not an array.
    const JsonValue& operator[](u32 index) const;
    // Object member, or nullptr.
    const JsonValue* find(StringView key) const;
    // Object member, or the null value when missing.
    const JsonValue& operator[](StringView key) const;
    const JsonValue& operator[](const char* key) const { return (*this)[StringView(key)]; }

    static const JsonValue& null();

private:
    friend class JsonParser;

    JsonType m_type = JsonType::Null;
    u32 m_count = 0; // string length, element count or member count
    union {
        f64 m_number = 0.0;
        bool m_bool;
        const char* m_string;
        const JsonValue* m_items;
        const JsonMember* m_members;
    };
};

struct JsonMember {
    StringView key;
    JsonValue value;
};

struct JsonError {
    const char* message = nullptr;
    u32 line = 0;
    u32 column = 0;
};

// Owns a parsed JSON tree; all nodes and strings live in an internal arena.
class JsonDocument {
public:
    JsonDocument() : JsonDocument(heapAllocator()) {}
    explicit JsonDocument(Allocator& allocator);
    JsonDocument(const JsonDocument&) = delete;
    JsonDocument& operator=(const JsonDocument&) = delete;

    // Replaces the document. On failure root() is null and error() describes the problem.
    bool parse(StringView text);

    const JsonValue& root() const { return m_root; }
    const JsonError& error() const { return m_error; }

private:
    LinearAllocator m_arena;
    JsonValue m_root;
    JsonError m_error;
};

// Writes JSON text into a String, inserting commas, quotes and escapes. Inside an object, call
// key() before each value.
class JsonWriter {
public:
    explicit JsonWriter(String& output, bool pretty = false) : m_output(output), m_pretty(pretty) {}

    JsonWriter& beginObject();
    JsonWriter& endObject();
    JsonWriter& beginArray(bool oneLine = false); // for short ones, such as vectors
    JsonWriter& endArray();
    JsonWriter& key(StringView name);

    JsonWriter& null();
    JsonWriter& boolean(bool value);
    JsonWriter& integer(i64 value);
    JsonWriter& number(f64 value); // non-finite values become null
    JsonWriter& number(f32 value); // shortest form for single precision
    JsonWriter& string(StringView value);

    // True when exactly one complete top-level value has been written.
    bool isComplete() const { return m_stack.empty() && m_wroteRoot; }

private:
    struct Level {
        bool object;
        u32 count;
        bool oneLine = false;
    };

    void beforeValue();
    void newline();
    void writeEscaped(StringView text);

    String& m_output;
    bool m_pretty;
    bool m_afterKey = false;
    bool m_wroteRoot = false;
    FixedArray<Level, 128> m_stack;
};

// Writes a parsed value again.
void writeJson(JsonWriter& writer, const JsonValue& value);

// Reflection-driven conversion. Strings map to nt::String fields, enums to their value names,
// structs to objects (recursively).
void writeJson(JsonWriter& writer, const void* object, const TypeInfo& type);

// An object with only the members that differ from those of `other`: for files whose missing members have defaults. Small
// structs of numbers, such as vectors, become arrays.
void writeJsonChanges(JsonWriter& writer, const void* object, const void* other, const TypeInfo& type);
// Only the members of a struct, into an object that the caller begins and ends.
void writeJsonMembers(JsonWriter& writer, const void* object, const void* other, const TypeInfo& type);

// Applies a JSON value onto an object; missing members keep their current values. An array with one value for each field
// does too: [1, 2, 3] for a vector. Returns false
// if any value had the wrong type (the rest are still applied).
bool readJson(const JsonValue& json, void* object, const TypeInfo& type);

template <typename T>
void writeJson(JsonWriter& writer, const T& value) {
    writeJson(writer, &value, typeOf<T>());
}

template <typename T>
void writeJsonChanges(JsonWriter& writer, const T& value, const T& other = T{}) {
    writeJsonChanges(writer, &value, &other, typeOf<T>());
}
template <typename T>
void writeJsonMembers(JsonWriter& writer, const T& value, const T& other = T{}) {
    writeJsonMembers(writer, &value, &other, typeOf<T>());
}

template <typename T>
bool readJson(const JsonValue& json, T& value) {
    return readJson(json, &value, typeOf<T>());
}

} // namespace nt
