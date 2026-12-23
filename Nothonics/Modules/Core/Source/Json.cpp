#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Json.h>
#include <Nothonics/Core/Number.h>
#include <Nothonics/Core/Utf.h>

namespace nt {

// --- JsonValue ----------------------------------------------------------------------------------

const JsonValue& JsonValue::null() {
    static const JsonValue value{};
    return value;
}

Span<const JsonValue> JsonValue::items() const {
    return isArray() ? Span<const JsonValue>(m_items, m_count) : Span<const JsonValue>();
}

Span<const JsonMember> JsonValue::members() const {
    return isObject() ? Span<const JsonMember>(m_members, m_count) : Span<const JsonMember>();
}

const JsonValue& JsonValue::operator[](u32 index) const {
    return (isArray() && index < m_count) ? m_items[index] : null();
}

const JsonValue* JsonValue::find(StringView key) const {
    for (const JsonMember& member : members()) {
        if (member.key == key) {
            return &member.value;
        }
    }
    return nullptr;
}

const JsonValue& JsonValue::operator[](StringView key) const {
    const JsonValue* value = find(key);
    return value ? *value : null();
}

// --- Parser -------------------------------------------------------------------------------------

class JsonParser {
public:
    JsonParser(StringView text, LinearAllocator& arena, JsonError& error)
        : m_begin(text.data()), m_cursor(text.data()), m_end(text.data() + text.size()), m_arena(arena), m_error(error) {}

    bool parseDocument(JsonValue& root) {
        skipWhitespace();
        if (!parseValue(root)) {
            return false;
        }
        skipWhitespace();
        return m_cursor == m_end || fail("unexpected characters after the JSON value");
    }

private:
    static constexpr u32 kMaxDepth = 512;

    bool fail(const char* message) {
        if (!m_error.message) {
            m_error.message = message;
            m_error.line = 1;
            m_error.column = 1;
            for (const char* p = m_begin; p < m_cursor; ++p) {
                if (*p == '\n') {
                    ++m_error.line;
                    m_error.column = 1;
                } else {
                    ++m_error.column;
                }
            }
        }
        return false;
    }

    void skipWhitespace() {
        while (m_cursor < m_end && (*m_cursor == ' ' || *m_cursor == '\t' || *m_cursor == '\n' || *m_cursor == '\r')) {
            ++m_cursor;
        }
    }

    bool consumeLiteral(const char* literal) {
        const char* p = m_cursor;
        for (; *literal != '\0'; ++literal, ++p) {
            if (p >= m_end || *p != *literal) {
                return false;
            }
        }
        m_cursor = p;
        return true;
    }

    bool parseValue(JsonValue& out) {
        if (m_cursor >= m_end) {
            return fail("unexpected end of input");
        }
        switch (*m_cursor) {
        case '{': return parseObject(out);
        case '[': return parseArray(out);
        case '"': {
            StringView text;
            if (!parseString(text)) {
                return false;
            }
            out.m_type = JsonType::String;
            out.m_string = text.data();
            out.m_count = static_cast<u32>(text.size());
            return true;
        }
        case 't':
            if (consumeLiteral("true")) {
                out.m_type = JsonType::Bool;
                out.m_bool = true;
                return true;
            }
            return fail("invalid literal");
        case 'f':
            if (consumeLiteral("false")) {
                out.m_type = JsonType::Bool;
                out.m_bool = false;
                return true;
            }
            return fail("invalid literal");
        case 'n':
            if (consumeLiteral("null")) {
                out.m_type = JsonType::Null;
                return true;
            }
            return fail("invalid literal");
        default: return parseNumber(out);
        }
    }

    bool parseNumber(JsonValue& out) {
        const char* start = m_cursor;
        auto isDigit = [this] { return m_cursor < m_end && *m_cursor >= '0' && *m_cursor <= '9'; };
        if (m_cursor < m_end && *m_cursor == '-') {
            ++m_cursor;
        }
        if (!isDigit()) {
            return fail("invalid value");
        }
        if (*m_cursor == '0') {
            ++m_cursor; // no leading zeros
        } else {
            while (isDigit()) {
                ++m_cursor;
            }
        }
        if (m_cursor < m_end && *m_cursor == '.') {
            ++m_cursor;
            if (!isDigit()) {
                return fail("digits expected after the decimal point");
            }
            while (isDigit()) {
                ++m_cursor;
            }
        }
        if (m_cursor < m_end && (*m_cursor == 'e' || *m_cursor == 'E')) {
            ++m_cursor;
            if (m_cursor < m_end && (*m_cursor == '+' || *m_cursor == '-')) {
                ++m_cursor;
            }
            if (!isDigit()) {
                return fail("digits expected in the exponent");
            }
            while (isDigit()) {
                ++m_cursor;
            }
        }
        f64 value = 0.0;
        if (!parseF64(StringView(start, static_cast<usize>(m_cursor - start)), value)) {
            return fail("invalid number");
        }
        out.m_type = JsonType::Number;
        out.m_number = value;
        return true;
    }

    bool parseHex4(u32& value) {
        if (m_end - m_cursor < 4) {
            return fail("truncated \\u escape");
        }
        value = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = *m_cursor++;
            u32 digit;
            if (c >= '0' && c <= '9') digit = static_cast<u32>(c - '0');
            else if (c >= 'a' && c <= 'f') digit = static_cast<u32>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') digit = static_cast<u32>(c - 'A' + 10);
            else return fail("invalid \\u escape");
            value = value * 16 + digit;
        }
        return true;
    }

    // Decodes a string into the arena (escapes never make it longer than the source).
    bool parseString(StringView& out) {
        ++m_cursor; // opening quote
        const char* scan = m_cursor;
        while (scan < m_end && *scan != '"') {
            scan += (*scan == '\\' && scan + 1 < m_end) ? 2 : 1;
        }
        char* buffer = m_arena.allocateArray<char>(static_cast<usize>(scan - m_cursor) + 1);
        usize length = 0;
        for (;;) {
            if (m_cursor >= m_end) {
                return fail("unterminated string");
            }
            const char c = *m_cursor++;
            if (c == '"') {
                break;
            }
            if (static_cast<u8>(c) < 0x20) {
                return fail("control character in string");
            }
            if (c != '\\') {
                buffer[length++] = c;
                continue;
            }
            if (m_cursor >= m_end) {
                return fail("unterminated escape");
            }
            const char escape = *m_cursor++;
            switch (escape) {
            case '"': buffer[length++] = '"'; break;
            case '\\': buffer[length++] = '\\'; break;
            case '/': buffer[length++] = '/'; break;
            case 'b': buffer[length++] = '\b'; break;
            case 'f': buffer[length++] = '\f'; break;
            case 'n': buffer[length++] = '\n'; break;
            case 'r': buffer[length++] = '\r'; break;
            case 't': buffer[length++] = '\t'; break;
            case 'u': {
                u32 unit = 0;
                if (!parseHex4(unit)) {
                    return false;
                }
                char32_t codePoint = unit;
                if (unit >= 0xD800 && unit <= 0xDBFF && m_end - m_cursor >= 6 && m_cursor[0] == '\\' && m_cursor[1] == 'u') {
                    const char* save = m_cursor;
                    m_cursor += 2;
                    u32 low = 0;
                    if (!parseHex4(low)) {
                        return false;
                    }
                    if (low >= 0xDC00 && low <= 0xDFFF) {
                        codePoint = 0x10000 + ((unit - 0xD800) << 10) + (low - 0xDC00);
                    } else {
                        m_cursor = save; // not a pair; the high surrogate alone becomes U+FFFD
                    }
                }
                char bytes[4];
                const u32 count = encodeUtf8(codePoint, bytes); // lone surrogates encode as U+FFFD
                for (u32 i = 0; i < count; ++i) {
                    buffer[length++] = bytes[i];
                }
                break;
            }
            default: return fail("invalid escape sequence");
            }
        }
        buffer[length] = '\0';
        out = StringView(buffer, length);
        return true;
    }

    bool parseArray(JsonValue& out) {
        if (++m_depth > kMaxDepth) {
            return fail("nesting too deep");
        }
        ++m_cursor; // '['
        const u32 base = m_values.size();
        skipWhitespace();
        if (m_cursor < m_end && *m_cursor == ']') {
            ++m_cursor;
        } else {
            for (;;) {
                skipWhitespace();
                JsonValue element;
                if (!parseValue(element)) {
                    return false;
                }
                m_values.push(element);
                skipWhitespace();
                if (m_cursor < m_end && *m_cursor == ',') {
                    ++m_cursor;
                    continue;
                }
                if (m_cursor < m_end && *m_cursor == ']') {
                    ++m_cursor;
                    break;
                }
                return fail("expected ',' or ']'");
            }
        }
        const u32 count = m_values.size() - base;
        JsonValue* items = m_arena.allocateArray<JsonValue>(count ? count : 1);
        for (u32 i = 0; i < count; ++i) {
            items[i] = m_values[base + i];
        }
        m_values.resize(base);
        out.m_type = JsonType::Array;
        out.m_items = items;
        out.m_count = count;
        --m_depth;
        return true;
    }

    bool parseObject(JsonValue& out) {
        if (++m_depth > kMaxDepth) {
            return fail("nesting too deep");
        }
        ++m_cursor; // '{'
        const u32 base = m_members.size();
        skipWhitespace();
        if (m_cursor < m_end && *m_cursor == '}') {
            ++m_cursor;
        } else {
            for (;;) {
                skipWhitespace();
                if (m_cursor >= m_end || *m_cursor != '"') {
                    return fail("expected a member name");
                }
                JsonMember member;
                if (!parseString(member.key)) {
                    return false;
                }
                skipWhitespace();
                if (m_cursor >= m_end || *m_cursor != ':') {
                    return fail("expected ':'");
                }
                ++m_cursor;
                skipWhitespace();
                if (!parseValue(member.value)) {
                    return false;
                }
                m_members.push(member);
                skipWhitespace();
                if (m_cursor < m_end && *m_cursor == ',') {
                    ++m_cursor;
                    continue;
                }
                if (m_cursor < m_end && *m_cursor == '}') {
                    ++m_cursor;
                    break;
                }
                return fail("expected ',' or '}'");
            }
        }
        const u32 count = m_members.size() - base;
        JsonMember* members = m_arena.allocateArray<JsonMember>(count ? count : 1);
        for (u32 i = 0; i < count; ++i) {
            members[i] = m_members[base + i];
        }
        m_members.resize(base);
        out.m_type = JsonType::Object;
        out.m_members = members;
        out.m_count = count;
        --m_depth;
        return true;
    }

    const char* m_begin;
    const char* m_cursor;
    const char* m_end;
    LinearAllocator& m_arena;
    JsonError& m_error;
    Array<JsonValue> m_values;   // scratch stack of array elements being parsed
    Array<JsonMember> m_members; // scratch stack of object members being parsed
    u32 m_depth = 0;
};

JsonDocument::JsonDocument(Allocator& allocator) : m_arena(16 * 1024, allocator) {}

bool JsonDocument::parse(StringView text) {
    m_arena.reset();
    m_root = JsonValue();
    m_error = JsonError();
    JsonParser parser(text, m_arena, m_error);
    if (!parser.parseDocument(m_root)) {
        m_root = JsonValue();
        return false;
    }
    return true;
}

// --- Writer -------------------------------------------------------------------------------------

void JsonWriter::newline() {
    if (m_pretty) {
        m_output.append('\n');
        for (u32 i = 0; i < m_stack.size(); ++i) {
            m_output.append("  ");
        }
    }
}

void JsonWriter::beforeValue() {
    if (m_afterKey) {
        m_afterKey = false;
        return;
    }
    if (m_stack.empty()) {
        NT_ASSERT(!m_wroteRoot, "JsonWriter: only one top-level value is allowed");
        m_wroteRoot = true;
        return;
    }
    Level& level = m_stack.back();
    NT_ASSERT(!level.object, "JsonWriter: call key() before each value in an object");
    if (level.count++ > 0) {
        m_output.append(',');
    }
    if (!level.oneLine) newline();
    else if (m_pretty && level.count > 1) m_output.append(' ');
}

JsonWriter& JsonWriter::key(StringView name) {
    NT_ASSERT(!m_stack.empty() && m_stack.back().object && !m_afterKey, "JsonWriter: key() outside an object");
    Level& level = m_stack.back();
    if (level.count++ > 0) {
        m_output.append(',');
    }
    newline();
    writeEscaped(name);
    m_output.append(m_pretty ? ": " : ":");
    m_afterKey = true;
    return *this;
}

JsonWriter& JsonWriter::beginObject() {
    beforeValue();
    m_output.append('{');
    m_stack.push(Level{true, 0});
    return *this;
}

JsonWriter& JsonWriter::endObject() {
    NT_ASSERT(!m_stack.empty() && m_stack.back().object, "JsonWriter: endObject() without beginObject()");
    const bool hadMembers = m_stack.back().count > 0;
    m_stack.pop();
    if (hadMembers) {
        newline();
    }
    m_output.append('}');
    return *this;
}

JsonWriter& JsonWriter::beginArray(bool oneLine) {
    beforeValue();
    m_output.append('[');
    m_stack.push(Level{false, 0, oneLine});
    return *this;
}

JsonWriter& JsonWriter::endArray() {
    NT_ASSERT(!m_stack.empty() && !m_stack.back().object, "JsonWriter: endArray() without beginArray()");
    const bool hadItems = m_stack.back().count > 0 && !m_stack.back().oneLine;
    m_stack.pop();
    if (hadItems) {
        newline();
    }
    m_output.append(']');
    return *this;
}

void writeJson(JsonWriter& writer, const JsonValue& value) {
    if (value.isObject()) {
        writer.beginObject();
        for (const JsonMember& member : value.members()) {
            writer.key(member.key);
            writeJson(writer, member.value);
        }
        writer.endObject();
    } else if (value.isArray()) {
        writer.beginArray();
        for (const JsonValue& item : value.items()) writeJson(writer, item);
        writer.endArray();
    } else if (value.isString()) {
        writer.string(value.asString());
    } else if (value.isNumber()) {
        writer.number(value.asNumber());
    } else if (value.isBool()) {
        writer.boolean(value.asBool());
    } else {
        writer.null();
    }
}

JsonWriter& JsonWriter::null() {
    beforeValue();
    m_output.append("null");
    return *this;
}

JsonWriter& JsonWriter::boolean(bool value) {
    beforeValue();
    m_output.append(value ? "true" : "false");
    return *this;
}

JsonWriter& JsonWriter::integer(i64 value) {
    beforeValue();
    m_output.appendFormat("%lld", static_cast<long long>(value));
    return *this;
}

JsonWriter& JsonWriter::number(f64 value) {
    if (__builtin_isnan(value) || __builtin_isinf(value)) {
        return null();
    }
    beforeValue();
    char buffer[kShortestBufferSize];
    printShortest(value, buffer, sizeof(buffer));
    m_output.append(buffer);
    return *this;
}

JsonWriter& JsonWriter::number(f32 value) {
    if (__builtin_isnan(value) || __builtin_isinf(value)) {
        return null();
    }
    beforeValue();
    char buffer[kShortestBufferSize];
    printShortest(value, buffer, sizeof(buffer));
    m_output.append(buffer);
    return *this;
}

JsonWriter& JsonWriter::string(StringView value) {
    beforeValue();
    writeEscaped(value);
    return *this;
}

void JsonWriter::writeEscaped(StringView value) {
    m_output.append('"');
    for (char c : value) {
        switch (c) {
        case '"': m_output.append("\\\""); break;
        case '\\': m_output.append("\\\\"); break;
        case '\n': m_output.append("\\n"); break;
        case '\r': m_output.append("\\r"); break;
        case '\t': m_output.append("\\t"); break;
        case '\b': m_output.append("\\b"); break;
        case '\f': m_output.append("\\f"); break;
        default:
            if (static_cast<u8>(c) < 0x20) {
                m_output.appendFormat("\\u%04x", static_cast<unsigned>(c));
            } else {
                m_output.append(c);
            }
        }
    }
    m_output.append('"');
}

// --- Reflection conversion ----------------------------------------------------------------------

namespace {

i64 readSigned(const void* p, u32 size) {
    switch (size) {
    case 1: return *static_cast<const i8*>(p);
    case 2: return *static_cast<const i16*>(p);
    case 4: return *static_cast<const i32*>(p);
    default: return *static_cast<const i64*>(p);
    }
}

u64 readUnsigned(const void* p, u32 size) {
    switch (size) {
    case 1: return *static_cast<const u8*>(p);
    case 2: return *static_cast<const u16*>(p);
    case 4: return *static_cast<const u32*>(p);
    default: return *static_cast<const u64*>(p);
    }
}

void writeInteger(void* p, u32 size, u64 bits) {
    switch (size) {
    case 1: *static_cast<u8*>(p) = static_cast<u8>(bits); break;
    case 2: *static_cast<u16*>(p) = static_cast<u16>(bits); break;
    case 4: *static_cast<u32*>(p) = static_cast<u32>(bits); break;
    default: *static_cast<u64*>(p) = bits; break;
    }
}

} // namespace

void writeJson(JsonWriter& writer, const void* object, const TypeInfo& type) {
    switch (type.kind) {
    case TypeKind::Bool: writer.boolean(*static_cast<const bool*>(object)); break;
    case TypeKind::Int: writer.integer(readSigned(object, type.size)); break;
    case TypeKind::UInt: {
        const u64 value = readUnsigned(object, type.size);
        if (value > static_cast<u64>(kMaxI64)) {
            writer.number(static_cast<f64>(value));
        } else {
            writer.integer(static_cast<i64>(value));
        }
        break;
    }
    case TypeKind::Float:
        if (type.size == sizeof(f32)) {
            writer.number(*static_cast<const f32*>(object));
        } else {
            writer.number(*static_cast<const f64*>(object));
        }
        break;
    case TypeKind::String: writer.string(static_cast<const String*>(object)->view()); break;
    case TypeKind::Enum: {
        const i64 value = readSigned(object, type.size);
        const StringView name = type.enumName(value);
        if (name.empty()) {
            writer.integer(value);
        } else {
            writer.string(name);
        }
        break;
    }
    case TypeKind::Struct:
        writer.beginObject();
        for (const FieldInfo& field : type.fields) {
            writer.key(field.name);
            writeJson(writer, field.pointer(object), *field.type);
        }
        writer.endObject();
        break;
    }
}

namespace {

bool sameValue(const void* a, const void* b, const TypeInfo& type) {
    if (type.kind == TypeKind::String) return static_cast<const String*>(a)->view() == static_cast<const String*>(b)->view();
    if (type.kind != TypeKind::Struct) return __builtin_memcmp(a, b, type.size) == 0;
    for (const FieldInfo& field : type.fields) {
        if (!sameValue(field.pointer(a), field.pointer(b), *field.type)) return false;
    }
    return true;
}

bool isVector(const TypeInfo& type) {
    if (type.kind != TypeKind::Struct || type.fields.size() < 2 || type.fields.size() > 4) return false;
    for (const FieldInfo& field : type.fields) {
        if (field.type->kind != TypeKind::Float) return false;
    }
    return true;
}

} // namespace

void writeJsonChanges(JsonWriter& writer, const void* object, const void* other, const TypeInfo& type) {
    if (isVector(type)) {
        writer.beginArray(true);
        for (const FieldInfo& field : type.fields) writeJson(writer, field.pointer(object), *field.type);
        writer.endArray();
        return;
    }
    if (type.kind != TypeKind::Struct) return writeJson(writer, object, type);
    writer.beginObject();
    writeJsonMembers(writer, object, other, type);
    writer.endObject();
}

void writeJsonMembers(JsonWriter& writer, const void* object, const void* other, const TypeInfo& type) {
    for (const FieldInfo& field : type.fields) {
        const void* const value = field.pointer(object);
        const void* const before = field.pointer(other);
        if (sameValue(value, before, *field.type)) continue;
        writer.key(field.name);
        writeJsonChanges(writer, value, before, *field.type);
    }
}

bool readJson(const JsonValue& json, void* object, const TypeInfo& type) {
    switch (type.kind) {
    case TypeKind::Bool:
        if (!json.isBool()) return false;
        *static_cast<bool*>(object) = json.asBool();
        return true;
    case TypeKind::Int:
    case TypeKind::UInt:
        if (!json.isNumber()) return false;
        writeInteger(object, type.size, static_cast<u64>(json.asInt()));
        return true;
    case TypeKind::Float:
        if (!json.isNumber()) return false;
        if (type.size == sizeof(f32)) {
            *static_cast<f32*>(object) = static_cast<f32>(json.asNumber());
        } else {
            *static_cast<f64*>(object) = json.asNumber();
        }
        return true;
    case TypeKind::String:
        if (!json.isString()) return false;
        *static_cast<String*>(object) = json.asString();
        return true;
    case TypeKind::Enum: {
        i64 value = 0;
        if (json.isString() && type.enumValue(json.asString(), value)) {
            writeInteger(object, type.size, static_cast<u64>(value));
            return true;
        }
        if (json.isNumber()) {
            writeInteger(object, type.size, static_cast<u64>(json.asInt()));
            return true;
        }
        return false;
    }
    case TypeKind::Struct: {
        bool ok = true;
        if (json.isArray()) { // [1, 2, 3] for a vector: the fields in their order
            if (json.size() != type.fields.size()) return false;
            for (u32 i = 0; i < json.size(); ++i) ok = readJson(json[i], type.fields[i].pointer(object), *type.fields[i].type) && ok;
            return ok;
        }
        if (!json.isObject()) return false;
        for (const FieldInfo& field : type.fields) {
            if (const JsonValue* member = json.find(field.name)) {
                ok = readJson(*member, field.pointer(object), *field.type) && ok;
            }
        }
        return ok;
    }
    }
    return false;
}

} // namespace nt
