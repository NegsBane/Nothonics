#include <Nothonics/Core/Memory.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Runtime/Fields.h>

namespace nt::runtime {

namespace {

bool sameText(StringView a, StringView b) { // whatever the case
    if (a.size() != b.size()) return false;
    const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
    for (usize i = 0; i < a.size(); ++i) {
        if (lower(a[i]) != lower(b[i])) return false;
    }
    return true;
}

} // namespace

// --- Reading ----------------------------------------------------------------------------------------------------------

const JsonValue* Fields::member(StringView name) {
    Level& level = m_levels.back();
    const Span<const JsonMember> members = level.json->members();
    const auto take = [&](StringView key) -> const JsonValue* {
        for (u32 i = 0; i < members.size(); ++i) {
            if (!(members[i].key == key)) continue;
            level.used[i] = true;
            return &members[i].value;
        }
        return nullptr;
    };
    if (const JsonValue* value = take(name)) return value;
    for (const Rename& r : m_renames) {
        if (name != StringView(r.now)) continue;
        if (const JsonValue* value = take(r.before)) return value;
    }
    return nullptr;
}

void Fields::renamed(const char* before, const char* now) {
    if (m_mode == Mode::Read) m_renames.push({before, now});
}

void Fields::warn(String message) {
    if (m_warn) (*m_warn)(move(message));
}

void Fields::wrong(const char* name, const char* expected) { warn(String::format("\"%s\" must be %s", name, expected)); }

void Fields::enterItem(const JsonValue& json) {
    Level& level = m_levels.emplace();
    level.json = json.isObject() ? &json : &JsonValue::null();
    level.used.resize(level.json->members().size());
    for (bool& u : level.used) u = false;
}

// --- Writing ----------------------------------------------------------------------------------------------------------

bool Fields::isDefault(const void* value, usize size) const {
    const Level& level = m_levels.back();
    const auto* at = static_cast<const u8*>(value);
    if (!level.object || at < level.object || at + size > level.object + level.size) return false;
    return __builtin_memcmp(at, level.fresh + (at - level.object), size) == 0;
}

void Fields::begin() {
    for (Level& level : m_levels) {
        if (level.begun) continue;
        if (level.name) m_writer->key(level.name);
        m_writer->beginObject();
        level.begun = true;
    }
}

void Fields::key(const char* name) {
    begin();
    m_writer->key(name);
}

void Fields::enterItem(const void* object, const void* fresh, usize size) {
    Level& level = m_levels.emplace();
    level.object = static_cast<const u8*>(object);
    level.fresh = static_cast<const u8*>(fresh);
    level.size = size;
    if (m_mode != Mode::Write) return;
    m_writer->beginObject();
    level.begun = true;
}

void Fields::beginList(const char* name) {
    key(name);
    m_writer->beginArray();
}

void Fields::endList() { m_writer->endArray(); }

// --- Both -------------------------------------------------------------------------------------------------------------

bool Fields::enter(const char* name) {
    if (m_mode == Mode::Visit && !m_visitor->enter(name)) return false;
    if (m_mode == Mode::Read) {
        const JsonValue* json = member(name);
        if (!json) return false;
        if (!json->isObject()) {
            wrong(name, "an object: {...}");
            return false;
        }
        enterItem(*json);
        return true;
    }
    Level inner;
    inner.object = m_levels.back().object;
    inner.fresh = m_levels.back().fresh;
    inner.size = m_levels.back().size;
    inner.name = name;
    m_levels.push(move(inner));
    return true;
}

void Fields::leave() {
    const Level& level = m_levels.back();
    if (m_mode == Mode::Read) {
        for (u32 i = 0; i < level.used.size(); ++i) {
            const StringView key = level.json->members()[i].key;
            if (!level.used[i] && !key.startsWith("_")) warn(String::format("there is no \"%.*s\"", static_cast<int>(key.size()), key.data()));
        }
    } else if (m_mode == Mode::Write && level.begun) {
        m_writer->endObject();
    } else if (m_mode == Mode::Visit && m_levels.size() > 1) {
        m_visitor->leave();
    }
    m_levels.pop();
}

void Fields::operator()(const char* name, bool& value) {
    if (m_mode == Mode::Visit) return visit({name, FieldRef::Kind::Bool, &value});
    if (m_mode == Mode::Read) {
        const JsonValue* json = member(name);
        if (!json) return;
        if (json->isBool()) value = json->asBool();
        else wrong(name, "true or false");
    } else if (m_mode == Mode::Write && !isDefault(&value, sizeof(value))) {
        key(name);
        m_writer->boolean(value);
    }
}

void Fields::operator()(const char* name, i32& value) {
    if (m_mode == Mode::Visit) return visit({name, FieldRef::Kind::Int, &value});
    if (m_mode == Mode::Read) {
        const JsonValue* json = member(name);
        if (!json) return;
        if (json->isNumber()) value = static_cast<i32>(clamp<i64>(json->asInt(), -2147483648ll, 2147483647ll));
        else wrong(name, "a number");
    } else if (m_mode == Mode::Write && !isDefault(&value, sizeof(value))) {
        key(name);
        m_writer->integer(value);
    }
}

void Fields::operator()(const char* name, u32& value) {
    if (m_mode == Mode::Visit) return visit({name, FieldRef::Kind::UInt, &value});
    if (m_mode == Mode::Read) {
        const JsonValue* json = member(name);
        if (!json) return;
        if (json->isNumber() && json->asNumber() >= 0.0) value = static_cast<u32>(clamp<i64>(json->asInt(), 0, 0xFFFFFFFFll));
        else wrong(name, "a number that is not negative");
    } else if (m_mode == Mode::Write && !isDefault(&value, sizeof(value))) {
        key(name);
        m_writer->integer(value);
    }
}

void Fields::operator()(const char* name, f32& value) {
    if (m_mode == Mode::Visit) return visit({name, FieldRef::Kind::Number, &value});
    if (m_mode == Mode::Read) {
        const JsonValue* json = member(name);
        if (!json) return;
        if (json->isNumber()) value = static_cast<f32>(json->asNumber());
        else wrong(name, "a number");
    } else if (m_mode == Mode::Write && !isDefault(&value, sizeof(value))) {
        key(name);
        m_writer->number(value);
    }
}

void Fields::operator()(const char* name, String& value) {
    if (m_mode == Mode::Visit) return visit({name, FieldRef::Kind::Text, &value});
    if (m_mode == Mode::Read) {
        const JsonValue* json = member(name);
        if (!json) return;
        if (json->isString()) value = String(json->asString());
        else wrong(name, "a text");
    } else if (m_mode == Mode::Write) {
        const Level& level = m_levels.back();
        const auto* at = reinterpret_cast<const u8*>(&value);
        const bool known = level.object && at >= level.object && at + sizeof(String) <= level.object + level.size;
        if (known ? value == *reinterpret_cast<const String*>(level.fresh + (at - level.object)) : value.empty()) return;
        key(name);
        m_writer->string(value.view());
    }
}

void Fields::operator()(const char* name, Name& value) {
    if (m_mode == Mode::Visit) return visit({name, FieldRef::Kind::Name, &value});
    if (m_mode == Mode::Read) {
        const JsonValue* json = member(name);
        if (!json) return;
        if (json->isString()) value = Name(json->asString());
        else wrong(name, "a text");
    } else if (m_mode == Mode::Write && !isDefault(&value, sizeof(value))) {
        key(name);
        m_writer->string(value.view());
    }
}

void Fields::numbers(const char* name, f32* values, u32 count, u32 least) {
    if (m_mode == Mode::Visit) return visit({name, count == 4 && least == 3 ? FieldRef::Kind::Color : FieldRef::Kind::Numbers, values, count});
    if (m_mode == Mode::Read) {
        const JsonValue* json = member(name);
        if (!json) return;
        const bool flat = count == 2 && json->size() == 3 && (*json)[2u].asNumber(1.0) == 0.0; // a vector of a script
        bool ok = json->isArray() && json->size() >= least && (json->size() <= count || flat);
        for (u32 i = 0; ok && i < json->size(); ++i) ok = (*json)[i].isNumber();
        if (!ok) return warn(String::format("\"%s\" must be a list of %u numbers", name, count));
        for (u32 i = 0; i < min(json->size(), count); ++i) values[i] = static_cast<f32>((*json)[i].asNumber());
    } else if (m_mode == Mode::Write && !isDefault(values, count * sizeof(f32))) {
        key(name);
        m_writer->beginArray(true);
        for (u32 i = 0; i < count; ++i) m_writer->number(values[i]);
        m_writer->endArray();
    }
}

void Fields::operator()(const char* name, Quat& value) {
    if (m_mode == Mode::Visit) return visit({name, FieldRef::Kind::Rotation, &value});
    if (m_mode == Mode::Read) {
        for (const JsonMember& m : m_levels.back().json->members()) {
            if (!(m.key == name) || m.value.size() != 3) continue;
            Vec3 angles{};
            numbers(name, &angles.x, 3, 3);
            angles = angles * kDegreesToRadians;
            value = Quat::fromAxisAngle({0, 1, 0}, angles.y) * Quat::fromAxisAngle({1, 0, 0}, angles.x) * Quat::fromAxisAngle({0, 0, 1}, angles.z);
            return;
        }
    }
    numbers(name, &value.x, 4, 4);
    if (m_mode == Mode::Read) {
        const f32 size = dot(value, value); // (left alone if it is right, so that saving does not change it)
        if (!(size > 1e-12f)) value = {};
        else if (abs(size - 1.0f) > 1e-5f) value = normalize(value);
    }
}

void Fields::operator()(const char* name, ecs::Entity& value) {
    if (m_mode == Mode::Visit) return visit({name, FieldRef::Kind::Entity, &value});
    if (m_mode == Mode::Entities) {
        String unused;
        if (!value.isNull()) (*m_entities)(value, unused);
        return;
    }
    if (m_mode == Mode::Read) {
        const JsonValue* json = member(name);
        if (!json) return;
        value = {};
        if (json->isNull()) return;
        String id = json->isNumber() ? String::format("%lld", static_cast<long long>(json->asInt())) : String(json->asString());
        if (id.empty()) return wrong(name, "the \"id\" of an entity");
        (*m_entities)(value, id);
        if (value.isNull()) warn(String::format("\"%s\": there is no entity with the id '%s'", name, id.cStr()));
        return;
    }
    if (value.isNull()) return;
    String id;
    (*m_entities)(value, id);
    if (id.empty()) return warn(String::format("\"%s\" is an entity that is not in the scene", name));
    key(name);
    bool digits = id.size() < 16 && (id[0] != '0' || id.size() == 1); // ("007" has to stay a text)
    i64 number = 0;
    for (usize i = 0; digits && i < id.size(); ++i) digits = id[i] >= '0' && id[i] <= '9', number = number * 10 + (id[i] - '0');
    if (digits) m_writer->integer(number);
    else m_writer->string(id.view());
}

void Fields::asset(const char* name, const String& path, const AnyHandle& handle) {
    if (m_mode == Mode::Visit) {
        const auto change = [&](StringView wanted) { handle.load(handle.handle, wanted, m_context, m_assets); };
        const FunctionRef<void(StringView)> load = change;
        FieldRef ref{name, FieldRef::Kind::Asset, const_cast<String*>(&path)};
        ref.load = &load;
        ref.asset = handle.type;
        return visit(ref);
    }
    if (m_mode == Mode::Read) {
        const JsonValue* json = member(name);
        if (!json) return;
        const StringView wanted = assetReference(*json);
        if (wanted.empty() && !json->isNull()) return wrong(name, "the path of an asset: \"@Folder/File\"");
        handle.load(handle.handle, wanted, m_context, m_assets);
    } else if (m_mode == Mode::Write && !path.empty()) {
        key(name);
        m_writer->string((String("@") + path.view()).view());
    }
}

void Fields::choose(const char* name, u32& value, const char* const* names, u32 count, const void* where) {
    if (m_mode == Mode::Visit) return visit({name, FieldRef::Kind::Choice, &value, count, names});
    if (m_mode == Mode::Read) {
        const JsonValue* json = member(name);
        if (!json) return;
        for (u32 i = 0; i < count; ++i) {
            if (!sameText(json->asString(), names[i])) continue;
            value = i;
            return;
        }
        String known;
        for (u32 i = 0; i < count; ++i) known += i ? ", " : "", known += names[i];
        wrong(name, known.cStr());
    } else if (m_mode == Mode::Write && value < count && !isDefault(where, 1)) { // (the lowest byte of the enumeration)
        key(name);
        m_writer->string(names[value]);
    }
}

void Fields::visit(FieldRef field) {
    field.info = m_info;
    m_visitor->field(field);
}

void Fields::reflected(const char* name, void* value, const TypeInfo& type, const FieldInfo* info) {
    m_info = info;
    if (m_mode == Mode::Visit && type.kind != TypeKind::Struct && type.kind != TypeKind::String) {
        FieldRef ref{name, FieldRef::Kind::Reflected, value};
        ref.type = &type;
        return visit(ref);
    }
    if (type.id == typeIdOf<ecs::Entity>()) return (*this)(name, *static_cast<ecs::Entity*>(value));
    if (type.kind == TypeKind::Struct) {
        bool vector = type.fields.size() > 0 && type.fields.size() <= 4;
        for (const FieldInfo& field : type.fields) vector = vector && field.type->kind == TypeKind::Float && field.type->size == 4;
        if (vector) return numbers(name, static_cast<f32*>(value), static_cast<u32>(type.fields.size()), static_cast<u32>(type.fields.size()));
        if (!enter(name)) return;
        for (const FieldInfo& field : type.fields) reflected(field.name.data(), field.pointer(value), *field.type, &field);
        leave();
        m_info = nullptr;
        return;
    }
    if (type.kind == TypeKind::String) return (*this)(name, *static_cast<String*>(value));
    if (m_mode == Mode::Read) {
        const JsonValue* json = member(name);
        if (json && !readJson(*json, value, type)) wrong(name, type.kind == TypeKind::Enum ? "one of its names" : type.kind == TypeKind::Bool ? "true or false" : "a number");
    } else if (m_mode == Mode::Write && !isDefault(value, type.size)) {
        key(name);
        writeJson(*m_writer, value, type);
    }
}

void Fields::listItem(StringView path) {
    if (path.empty()) m_writer->null();
    else m_writer->string((String("@") + path).view());
}

Data Fields::dataOf(const JsonValue& json, const char* name) {
    Data d;
    if (json.isBool()) return Data::of(json.asBool());
    if (json.isNumber()) return Data::of(json.asNumber());
    if (json.isString()) return Data::of(json.asString());
    const auto listOf = [&](const JsonValue& list) {
        d.kind = Data::Kind::List;
        for (const JsonValue& item : list.items()) d.items.push(dataOf(item, name));
        return move(d);
    };
    if (json.isArray()) {
        if (json.size() != 3 || !json[0u].isNumber() || !json[1u].isNumber() || !json[2u].isNumber()) return listOf(json);
        return Data::of(Vec3{static_cast<f32>(json[0u].asNumber()), static_cast<f32>(json[1u].asNumber()), static_cast<f32>(json[2u].asNumber())});
    }
    if (!json.isObject()) return d;
    if (json.members().size() == 1) {
        const JsonMember& only = json.members()[0];
        if (only.key == "list" && only.value.isArray()) return listOf(only.value);
        if (only.key == "entity") {
            d.kind = Data::Kind::Entity;
            String id = only.value.isNumber() ? String::format("%lld", static_cast<long long>(only.value.asInt())) : String(only.value.asString());
            if (!id.empty()) (*m_entities)(d.entity, id);
            if (d.entity.isNull()) warn(String::format("\"%s\": there is no entity with the id '%s'", name, id.cStr()));
            return d;
        }
        if (only.key == "pairs" && only.value.isArray()) {
            d.kind = Data::Kind::Map;
            for (const JsonValue& pair : only.value.items()) {
                if (pair.size() != 2) continue;
                d.keys.push(dataOf(pair[0u], name));
                d.items.push(dataOf(pair[1u], name));
            }
            return d;
        }
    }
    d.kind = Data::Kind::Map;
    for (const JsonMember& member : json.members()) {
        d.keys.push(Data::of(member.key));
        d.items.push(dataOf(member.value, name));
    }
    return d;
}

void Fields::write(const char* name, const Data& data) {
    switch (data.kind) {
        case Data::Kind::Null: m_writer->null(); break;
        case Data::Kind::Bool: m_writer->boolean(data.flag); break;
        case Data::Kind::Number: m_writer->number(data.number); break;
        case Data::Kind::Vector: m_writer->beginArray(true).number(data.vector.x).number(data.vector.y).number(data.vector.z).endArray(); break;
        case Data::Kind::Text: m_writer->string(data.text.view()); break;
        case Data::Kind::Entity: {
            String id;
            ecs::Entity entity = data.entity;
            if (!entity.isNull()) (*m_entities)(entity, id);
            if (id.empty()) return m_writer->null(), warn(String::format("\"%s\" has an entity that is not in the scene", name));
            m_writer->beginObject().key("entity").string(id.view()).endObject();
            break;
        }
        case Data::Kind::List: {
            const Array<Data>& items = data.items;
            const bool likeVector = items.size() == 3 && items[0].kind == Data::Kind::Number && items[1].kind == Data::Kind::Number && items[2].kind == Data::Kind::Number;
            if (likeVector) m_writer->beginObject().key("list");
            m_writer->beginArray();
            for (const Data& item : items) write(name, item);
            m_writer->endArray();
            if (likeVector) m_writer->endObject();
            break;
        }
        case Data::Kind::Map: {
            bool texts = !(data.keys.size() == 1 && (data.keys[0].text == "list" || data.keys[0].text == "entity" || data.keys[0].text == "pairs"));
            for (const Data& key : data.keys) texts = texts && key.kind == Data::Kind::Text;
            m_writer->beginObject();
            if (!texts) m_writer->key("pairs").beginArray();
            for (u32 i = 0; i < data.keys.size(); ++i) {
                if (texts) {
                    m_writer->key(data.keys[i].text.view());
                    write(name, data.items[i]);
                } else {
                    m_writer->beginArray();
                    write(name, data.keys[i]);
                    write(name, data.items[i]);
                    m_writer->endArray();
                }
            }
            if (!texts) m_writer->endArray();
            m_writer->endObject();
            break;
        }
    }
}

void Fields::eachEntity(Data& data) {
    String unused;
    if (data.kind == Data::Kind::Entity && !data.entity.isNull()) (*m_entities)(data.entity, unused);
    for (Data& item : data.items) eachEntity(item);
    for (Data& key : data.keys) eachEntity(key);
}

void Fields::operator()(const char* name, Data& value) {
    if (m_mode == Mode::Visit) return visit({name, FieldRef::Kind::Data, &value});
    if (m_mode == Mode::Entities) return eachEntity(value);
    if (m_mode == Mode::Read) {
        if (const JsonValue* json = member(name)) value = dataOf(*json, name);
    } else if (!value.isNull()) {
        key(name);
        write(name, value);
    }
}

void Fields::operator()(const char* name, Array<Vec2>& points) {
    if (m_mode == Mode::Visit) return visit({name, FieldRef::Kind::List});
    if (m_mode == Mode::Read) {
        const JsonValue* json = member(name);
        if (!json) return;
        if (!json->isArray()) return wrong(name, "a list of points: [[0, 0], [1, 0]]");
        points.clear();
        for (const JsonValue& item : json->items()) {
            if (item.size() != 2 || !item[0u].isNumber() || !item[1u].isNumber()) return wrong(name, "a list of points: [[0, 0], [1, 0]]");
            points.push({static_cast<f32>(item[0u].asNumber()), static_cast<f32>(item[1u].asNumber())});
        }
    } else if (m_mode == Mode::Write && !points.empty()) {
        beginList(name);
        for (const Vec2& p : points) m_writer->beginArray(true).number(p.x).number(p.y).endArray();
        endList();
    }
}

// --- Component types --------------------------------------------------------------------------------------------------

void ComponentTypes::addType(Type&& type) {
    for (UniquePtr<Type>& known : m_types) {
        if (known->name == type.name || known->id == type.id) {
            *known = move(type);
            return;
        }
    }
    m_types.push(makeUnique<Type>(move(type)));
}

const ComponentTypes::Type* ComponentTypes::find(StringView name) const {
    for (const UniquePtr<Type>& type : m_types) {
        if (type->name == name) return type.get();
    }
    for (const Rename& r : m_renames) {
        if (r.before == name && !(r.now == name)) return find(r.now.view());
    }
    return nullptr;
}

const ComponentTypes::Type* ComponentTypes::find(ecs::ComponentId id) const {
    for (const UniquePtr<Type>& type : m_types) {
        if (type->id == id) return type.get();
    }
    return nullptr;
}

} // namespace nt::runtime
