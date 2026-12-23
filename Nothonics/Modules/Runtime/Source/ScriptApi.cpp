#include <Nothonics/Runtime/ComponentText.h>
#include "ScriptHost.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/ECS/Hierarchy.h>
#include <Nothonics/Math/Scalar.h>

// What scripts can do with the engine. Docs/Scripting.md describes it: keep the two together.

namespace nt::runtime {

using script::Call;
using script::Type;
using script::Value;
using Impl = Scripts::Impl;

namespace {

// These wait for files.
constexpr const char* kLibrary = R"(
fn spawn(path, how = null) {
    while not prefabReady(path) { wait() }
    return spawnNow(path, how)
}
fn playSound(path, how = null) {
    if soundReady(path) { playSoundNow(path, how) }
    else { run(fn() { while not soundReady(path) { wait() }
        playSoundNow(path, how) }) }
}
fn preload(path) { if path.contains(".prefab") or path.contains(".scene") { prefabReady(path) } else { soundReady(path) } }
fn saveGame(slot, title = "") {
    while not savesReady() { wait() }
    return saveGameNow(slot, title)
}
fn loadGame(slot) {
    while not savesReady() { wait() }
    return loadGameNow(slot)
}
)";

Impl& impl(Call& c) { return *static_cast<Impl*>(c.user); }

// The first argument, or another one, as an entity that is there
Entity entityIn(Call& c, u32 i = 0) {
    if (!c.arg(i).is(Type::Entity)) return c.fail("%s needs an entity, not %s", c.name, nameOf(c.arg(i).type())), Entity{};
    const Entity entity = Scripts::entityOf(c.args[i]);
    if (!impl(c).world.alive(entity)) return c.fail("this entity is gone"), Entity{};
    return entity;
}
Value valueOf(Entity entity) { return entity.isNull() ? Value() : Scripts::valueOf(entity); }

// Degrees about x, y and z, as in scenes: first z, then x, then y
Vec3 anglesOf(Quat q) {
    const f32 sine = clamp(2.0f * (q.w * q.x - q.y * q.z), -1.0f, 1.0f);
    Vec3 angles;
    angles.x = asin(sine);
    if (abs(sine) < 0.99999f) {
        angles.y = atan2(2.0f * (q.x * q.z + q.w * q.y), 1.0f - 2.0f * (q.x * q.x + q.y * q.y));
        angles.z = atan2(2.0f * (q.x * q.y + q.w * q.z), 1.0f - 2.0f * (q.x * q.x + q.z * q.z));
    } else { // straight up or down: y and z are the same turn
        angles.y = atan2(-2.0f * (q.x * q.z - q.w * q.y), 1.0f - 2.0f * (q.y * q.y + q.z * q.z));
    }
    return angles * (180.0f / kPi);
}
Quat rotationOf(Vec3 degrees) {
    const Vec3 a = degrees * (kPi / 180.0f);
    return Quat::fromAxisAngle({0, 1, 0}, a.y) * Quat::fromAxisAngle({1, 0, 0}, a.x) * Quat::fromAxisAngle({0, 0, 1}, a.z);
}

Vec3 pointIn(Call& c, u32 i) { // a vector, or where an entity is
    return c.arg(i).is(Type::Entity) ? currentWorldTransform(impl(c).world, entityIn(c, i)).translation : c.vector(i);
}

const Value* member(const Value& map, script::Vm& vm, StringView name) {
    return map.is(Type::Map) ? map.map()->find(vm.text(name)) : nullptr;
}
f32 numberOf(const Value& map, script::Vm& vm, StringView name, f32 otherwise) {
    const Value* v = member(map, vm, name);
    return v && v->isNumber() ? static_cast<f32>(v->number()) : otherwise;
}

bool sameWord(StringView a, StringView b) { return a.equalsIgnoreCase(b); }

} // namespace

// --- Members of components --------------------------------------------------------------------------------------------------

namespace {

// Finds one member of a component, to read or to change it.
class OneMember final : public FieldVisitor {
public:
    enum class Result : u8 { Missing, Done, Group, ByText, Wrong };
    OneMember(Scripts& scripts, script::Vm& vm, Span<const String> groups, StringView name, const Value* set) : m_scripts(scripts), m_vm(vm), m_groups(groups), m_name(name), m_set(set) {}

    Result result = Result::Missing;
    Value value;
    String expected;

    bool enter(const char* group) override {
        if (result != Result::Missing || m_depth != m_inside) return false;
        if (m_depth < m_groups.size()) {
            if (!(m_groups[m_depth] == group)) return false;
            ++m_depth, ++m_inside;
            return true;
        }
        if (m_name == group) result = Result::Group;
        return false;
    }
    void leave() override { --m_depth, m_inside = m_depth; }

    void field(const FieldRef& f) override {
        if (result != Result::Missing || m_depth != m_groups.size() || m_name != f.name) return;
        result = Result::Done;
        if (m_set ? !write(f, *m_set) : !read(f)) result = result == Result::ByText ? result : Result::Wrong;
    }

private:
    bool read(const FieldRef& f) {
        const f32* numbers = static_cast<const f32*>(f.value);
        switch (f.kind) {
            case FieldRef::Kind::Bool: value = Value(*static_cast<const bool*>(f.value)); return true;
            case FieldRef::Kind::Int: value = Value(*static_cast<const i32*>(f.value)); return true;
            case FieldRef::Kind::UInt: value = Value(*static_cast<const u32*>(f.value)); return true;
            case FieldRef::Kind::Number: value = Value(*numbers); return true;
            case FieldRef::Kind::Text: value = m_vm.text(static_cast<const String*>(f.value)->view()); return true;
            case FieldRef::Kind::Name: value = m_vm.text(static_cast<const Name*>(f.value)->view()); return true;
            case FieldRef::Kind::Color: return list(numbers, 4);
            case FieldRef::Kind::Numbers:
                if (f.count > 3) return list(numbers, f.count);
                value = Value(Vec3{numbers[0], f.count > 1 ? numbers[1] : 0.0f, f.count > 2 ? numbers[2] : 0.0f});
                return true;
            case FieldRef::Kind::Rotation: value = Value(anglesOf(*static_cast<const Quat*>(f.value))); return true;
            case FieldRef::Kind::Entity: value = valueOf(*static_cast<const Entity*>(f.value)); return true;
            case FieldRef::Kind::Choice: {
                const u32 which = *static_cast<const u32*>(f.value);
                value = which < f.count ? m_vm.text(f.names[which]) : Value();
                return true;
            }
            case FieldRef::Kind::Asset: {
                const String& path = *static_cast<const String*>(f.value);
                value = path.empty() ? Value() : m_vm.text((String("@") + path.view()).view());
                return true;
            }
            case FieldRef::Kind::Data: value = m_scripts.valueOf(*static_cast<const Data*>(f.value)); return true;
            case FieldRef::Kind::Reflected:
            case FieldRef::Kind::List: result = Result::ByText; return false;
        }
        return false;
    }
    bool list(const f32* numbers, u32 count) {
        script::List* l = m_vm.list();
        for (u32 i = 0; i < count; ++i) l->values.push(Value(numbers[i]));
        value = Value(l);
        return true;
    }

    bool wants(const char* what) {
        expected = what;
        return false;
    }
    bool write(const FieldRef& f, const Value& v) {
        f32* numbers = static_cast<f32*>(f.value);
        switch (f.kind) {
            case FieldRef::Kind::Bool:
                if (!v.is(Type::Bool)) return wants("true or false");
                *static_cast<bool*>(f.value) = v.isTrue();
                return true;
            case FieldRef::Kind::Int:
                if (!v.isNumber()) return wants("a number");
                *static_cast<i32*>(f.value) = static_cast<i32>(clamp(v.number(), -2147483648.0, 2147483647.0));
                return true;
            case FieldRef::Kind::UInt:
                if (!v.isNumber() || !(v.number() >= 0.0)) return wants("a number that is not negative");
                *static_cast<u32*>(f.value) = static_cast<u32>(min(v.number(), 4294967295.0));
                return true;
            case FieldRef::Kind::Number:
                if (!v.isNumber()) return wants("a number");
                *numbers = static_cast<f32>(v.number());
                return true;
            case FieldRef::Kind::Text:
                if (!v.is(Type::Text)) return wants("a text");
                *static_cast<String*>(f.value) = v.view();
                return true;
            case FieldRef::Kind::Name:
                if (!v.is(Type::Text)) return wants("a text");
                *static_cast<Name*>(f.value) = Name(v.view());
                return true;
            case FieldRef::Kind::Color:
            case FieldRef::Kind::Numbers: return writeNumbers(numbers, f.count, f.kind == FieldRef::Kind::Color, v);
            case FieldRef::Kind::Rotation:
                if (!v.is(Type::Vector)) return wants("a vector: degrees about x, y and z");
                *static_cast<Quat*>(f.value) = rotationOf(v.vector());
                return true;
            case FieldRef::Kind::Entity:
                if (!v.is(Type::Entity) && !v.isNull()) return wants("an entity or null");
                *static_cast<Entity*>(f.value) = Scripts::entityOf(v);
                return true;
            case FieldRef::Kind::Choice:
                for (u32 i = 0; i < f.count; ++i) {
                    if (!sameWord(v.view(), f.names[i])) continue;
                    *static_cast<u32*>(f.value) = i;
                    return true;
                }
                for (u32 i = 0; i < f.count; ++i) expected += i ? ", " : "one of ", expected += f.names[i];
                return false;
            case FieldRef::Kind::Asset: {
                const StringView path = v.view();
                if (!v.isNull() && !path.startsWith("@")) return wants("the path of a file, \"@Folder/File\", or null");
                (*f.load)(path.empty() ? path : path.removePrefix(1));
                return true;
            }
            case FieldRef::Kind::Data: *static_cast<Data*>(f.value) = m_scripts.dataOf(v); return true;
            case FieldRef::Kind::Reflected:
            case FieldRef::Kind::List: result = Result::ByText; return false;
        }
        return false;
    }
    bool writeNumbers(f32* numbers, u32 count, bool color, const Value& v) {
        if (v.is(Type::Vector) && count <= (color ? 4u : 3u)) {
            const Vec3 vector = v.vector();
            for (u32 i = 0; i < min(count, 3u); ++i) numbers[i] = vector[i];
            return true;
        }
        const u32 size = v.is(Type::List) ? v.list()->values.size() : 0;
        bool ok = size == count || (color && size == 3);
        for (u32 i = 0; i < size && ok; ++i) ok = v.list()->values[i].isNumber();
        if (!ok) return wants(count > 3 ? "a list of numbers" : "a vector");
        for (u32 i = 0; i < size; ++i) numbers[i] = static_cast<f32>(v.list()->values[i].number());
        return true;
    }

    Scripts& m_scripts;
    script::Vm& m_vm;
    Span<const String> m_groups;
    StringView m_name;
    const Value* m_set;
    u32 m_depth = 0, m_inside = 0;
};

} // namespace

u32 Impl::partOf(const ComponentTypes::Type* type, Span<const String> groups, StringView group) {
    const u32 count = static_cast<u32>(groups.size()) + (group.empty() ? 0 : 1);
    for (u32 i = 0; i < parts.size(); ++i) {
        const Part& p = parts[i];
        if (p.type != type || p.groups.size() != count) continue;
        bool same = group.empty() || p.groups.back() == group;
        for (u32 k = 0; k < groups.size() && same; ++k) same = p.groups[k] == groups[k];
        if (same) return i;
    }
    Part p;
    p.type = type;
    for (const String& g : groups) p.groups.push(g);
    if (!group.empty()) p.groups.push(String(group));
    parts.push(move(p));
    return parts.size() - 1;
}

bool Impl::get(script::Vm&, const Value& object, StringView name, Value& value) {
    const Entity entity = object.is(Type::Entity) ? entityOf(object) : Entity{static_cast<u32>(object.bits() & 0xFFFFFFFFu), static_cast<u32>(object.bits() >> 32)};
    if (!world.alive(entity)) return vm.fail("this entity is gone"), true;
    if (object.is(Type::Entity)) {
        const ComponentTypes::Type* type = engine.components().find(name);
        if (!type) return false;
        value = world.hasComponent(entity, type->id) ? Value::host(partOf(type, {}, {}), object.bits()) : Value();
        return true;
    }
    if (object.kind() >= parts.size()) return false;
    const ComponentTypes::Type& type = *parts[object.kind()].type;
    void* component = const_cast<void*>(world.getComponent(entity, type.id));
    if (!component) return vm.fail("the entity has no %s any more", type.name.cStr()), true;
    const auto ignore = [](const String&) {};
    OneMember one(scripts, vm, parts[object.kind()].groups.span(), name, nullptr);
    ComponentText::visit(type, component, one, false, &engine.assets(), ignore);
    if (one.result == OneMember::Result::Group) {
        const Array<String> groups = parts[object.kind()].groups; // `parts` can move
        value = Value::host(partOf(&type, groups.span(), name), object.bits());
        return true;
    }
    if (one.result == OneMember::Result::ByText && parts[object.kind()].groups.empty()) {
        String text;
        JsonWriter json(text);
        ComponentText::write(json, type, component, [](Entity& e, String& id) { id = String::format("%llu", static_cast<unsigned long long>(e.bits())); }, ignore, true);
        JsonDocument document;
        if (document.parse(text)) value = read(document.root()[name]);
        return true;
    }
    if (one.result != OneMember::Result::Done) return vm.fail("%s has no \"%s\"", type.name.cStr(), String(name).cStr()), true;
    value = one.value;
    return true;
}

bool Impl::set(script::Vm&, const Value& object, StringView name, const Value& value) {
    const Entity entity = object.is(Type::Entity) ? entityOf(object) : Entity{static_cast<u32>(object.bits() & 0xFFFFFFFFu), static_cast<u32>(object.bits() >> 32)};
    if (!world.alive(entity)) return vm.fail("this entity is gone"), true;
    if (object.is(Type::Entity)) {
        if (!engine.components().find(name)) return false;
        const String component(name);
        return vm.fail("change the members of %s, or use add(\"%s\", {...})", component.cStr(), component.cStr()), true;
    }
    if (object.kind() >= parts.size()) return false;
    const Part& part = parts[object.kind()];
    const ComponentTypes::Type& type = *part.type;
    void* component = world.getComponentMut(entity, type.id);
    if (!component) return vm.fail("the entity has no %s any more", type.name.cStr()), true;
    String problem;
    const auto note = [&](const String& message) { problem = message; };
    OneMember one(scripts, vm, part.groups.span(), name, &value);
    ComponentText::visit(type, component, one, true, &engine.assets(), note);
    const String member(name);
    if (one.result == OneMember::Result::Group || (one.result == OneMember::Result::ByText && part.groups.empty())) {
        String text;
        JsonWriter json(text);
        json.beginObject().key(name);
        write(json, value);
        json.endObject();
        JsonDocument document;
        if (document.parse(text) && part.groups.empty()) {
            ComponentText::read(document.root(), type, type.version, component, nullptr, &engine.assets(), [](Entity&, String&) {}, note);
        } else {
            problem = String::format("change the members of \"%s\" one by one", member.cStr());
        }
    } else if (one.result != OneMember::Result::Done) {
        if (one.result == OneMember::Result::Missing) return vm.fail("%s has no \"%s\"", type.name.cStr(), member.cStr()), true;
        problem = String::format("\"%s\" must be %s, not %s", member.cStr(), one.expected.empty() ? "something else" : one.expected.cStr(), nameOf(value.type()));
    }
    if (!problem.empty()) vm.fail("%s: %s", type.name.cStr(), problem.cStr());
    return true;
}

void Impl::write(JsonWriter& json, const Value& v, u32 depth) {
    switch (v.type()) {
        case Type::Bool: json.boolean(v.isTrue()); break;
        case Type::Number: json.number(v.number()); break;
        case Type::Text: json.string(v.view()); break;
        case Type::Vector: json.beginArray(true).number(v.vector().x).number(v.vector().y).number(v.vector().z).endArray(); break;
        case Type::Entity: json.string(String::format("%llu", static_cast<unsigned long long>(v.bits())).view()); break;
        case Type::List:
            if (depth > 30) return void(json.null());
            json.beginArray();
            for (const Value& item : v.list()->values) write(json, item, depth + 1);
            json.endArray();
            break;
        case Type::Map: {
            if (depth > 30) return void(json.null());
            json.beginObject();
            Value key, item;
            for (u32 at = 0; v.map()->next(at, key, item);) {
                if (!key.is(Type::Text)) continue;
                json.key(key.view());
                write(json, item, depth + 1);
            }
            json.endObject();
            break;
        }
        default: json.null(); break;
    }
}

Value Impl::read(const JsonValue& json) {
    if (json.isBool()) return Value(json.asBool());
    if (json.isNumber()) return Value(json.asNumber());
    if (json.isString()) return vm.text(json.asString());
    if (json.isArray()) {
        script::List* list = vm.list();
        for (const JsonValue& item : json.items()) list->values.push(read(item));
        return Value(list);
    }
    if (!json.isObject()) return {};
    script::Map* map = vm.map();
    for (const JsonMember& item : json.members()) map->set(vm.text(item.key), read(item.value));
    return Value(map);
}

// --- Making entities ----------------------------------------------------------------------------------------------------------

bool Impl::addComponent(Call& c, Entity entity, const ComponentTypes::Type& type, const Value& fields) {
    if (!fields.is(Type::Map) && !fields.isNull()) return c.fail("%s needs its members in a map: {...}", type.name.cStr()), false;
    String text;
    JsonWriter json(text);
    if (fields.isNull()) json.beginObject().endObject();
    else write(json, fields);
    JsonDocument document;
    if (!document.parse(text)) return c.fail("%s cannot be made of this", type.name.cStr()), false;
    const ecs::ComponentInfo& info = type.info();
    void* const component = ComponentText::allocate(info);
    info.construct(component);
    String problem;
    const auto entities = [](Entity& e, String& id) {
        u64 bits = 0;
        for (const char digit : id.view()) bits = bits * 10 + static_cast<u64>(digit >= '0' && digit <= '9' ? digit - '0' : 0);
        e = Scripts::entityOf(Value::entity(bits));
    };
    ComponentText::read(document.root(), type, type.version, component, nullptr, &engine.assets(), entities, [&](const String& message) { problem = message; });
    if (problem.empty()) world.addComponent(entity, type.id, component);
    ComponentText::free(info, component);
    if (!problem.empty()) c.fail("%s: %s", type.name.cStr(), problem.cStr());
    return problem.empty();
}

// Position, rotation, scale, name and parent
void Impl::place(Call& c, Entity entity, const Value& how) {
    if (!how.is(Type::Map)) {
        if (!how.isNull()) c.fail("%s needs a map: {position: vec(0, 1, 0)}", c.name);
        return;
    }
    if (const Value* parent = member(how, vm, "parent"); parent && !parent->isNull()) {
        const Entity above = entityOf(*parent);
        if (!world.alive(above)) return void(c.fail("the parent is no entity, or gone"));
        ecs::setParent(world, entity, above);
    }
    if (const Value* name = member(how, vm, "name"); name && name->is(Type::Text)) world.add(entity, EntityName{Name(name->view())});
    LocalTransform* local = world.getMut<LocalTransform>(entity);
    if (!local) local = &world.add(entity, LocalTransform{});
    if (const Value* v = member(how, vm, "position"); v && v->is(Type::Vector)) local->value.translation = v->vector();
    if (const Value* v = member(how, vm, "rotation"); v && v->is(Type::Vector)) local->value.rotation = rotationOf(v->vector());
    if (const Value* v = member(how, vm, "scale")) {
        if (v->is(Type::Vector)) local->value.scale = v->vector();
        if (v->isNumber()) local->value.scale = Vec3{static_cast<f32>(v->number())};
    }
}

// Those with a capital letter; others too if `onlyComponents`.
void Impl::addComponents(Call& c, Entity entity, script::Map& components, bool onlyComponents) {
    Value key, fields;
    for (u32 at = 0; components.next(at, key, fields) && !vm.failed();) {
        const StringView name = key.view();
        if (name.empty() || (!onlyComponents && !(name[0] >= 'A' && name[0] <= 'Z'))) continue;
        const ComponentTypes::Type* type = engine.components().find(name);
        if (!type) return void(c.fail("there is no component \"%s\"", String(name).cStr()));
        addComponent(c, entity, *type, fields);
    }
}

Value Impl::list(Span<const Entity> entities) {
    script::List* l = vm.list();
    for (const Entity e : entities) l->values.push(valueOf(e));
    return Value(l);
}

gameplay::SaveGames& Impl::saveGames() {
    if (saves) return *saves;
    if (!ownSaves) ownSaves = makeUnique<gameplay::SaveGames>();
    return *ownSaves;
}

namespace {

void collectNamed(ecs::World& world, Name name, Array<Entity>& out) {
    ecs::Query names = world.query(ecs::QueryDesc().read<EntityName>());
    names.each<const EntityName>([&](Entity e, const EntityName& n) {
        if (n.name == name) out.push(e);
    });
}

Entity below(const ecs::World& world, Entity top, StringView name) { // the nearest one
    Array<Entity> open;
    open.push(top);
    for (u32 i = 0; i < open.size(); ++i) {
        for (const Entity child : ecs::childrenOf(world, open[i])) {
            const EntityName* n = world.get<EntityName>(child);
            if (n && n->name.view() == name) return child;
            open.push(child);
        }
    }
    return {};
}

// --- Physics

Value hitOf(Impl& s, Entity entity, Vec3 position, Vec3 normal, f32 distance) {
    script::Map* hit = s.vm.map();
    hit->set(s.vm.text("entity"), valueOf(entity));
    hit->set(s.vm.text("position"), Value(position));
    hit->set(s.vm.text("normal"), Value(normal));
    hit->set(s.vm.text("distance"), Value(distance));
    return Value(hit);
}

Value castRay(Call& c, Vec3 from, Vec3 direction, f32 distance, Entity ignore) {
    Impl& s = impl(c);
    if (!(length(direction) > 0.0f)) return c.fail("the direction has no length");
    physics::QueryFilter filter;
    if (!ignore.isNull()) filter.ignore = s.engine.bodyOf(ignore);
    physics::RayHit hit;
    if (!s.engine.physics().raycast(from, normalize(direction), distance, hit, filter)) return {};
    return hitOf(s, s.engine.entityOf(hit.body), hit.position, hit.normal, hit.distance);
}

Value getVelocity(Call& c) {
    Impl& s = impl(c);
    const Entity e = entityIn(c);
    if (c.vm.failed()) return {};
    if (const Character* walker = s.world.get<Character>(e)) return Value(walker->achieved);
    if (const physics::BodyId id = s.engine.bodyOf(e); s.engine.physics().alive(id)) return Value(s.engine.physics().velocity(id));
    if (const physics::BodyId id = s.engine.body2DOf(e); s.engine.physics2D().alive(id)) return Value(Vec3{s.engine.physics2D().velocity(id), 0.0f});
    if (const NavAgent* agent = s.world.get<NavAgent>(e)) return Value(agent->velocity);
    if (const RigidBody* body = s.world.get<RigidBody>(e)) return Value(body->velocity);
    if (const RigidBody2D* body = s.world.get<RigidBody2D>(e)) return Value(Vec3{body->desc.velocity, 0.0f});
    return Value(Vec3{});
}

Value setVelocity(Call& c) {
    Impl& s = impl(c);
    const Entity e = entityIn(c);
    const Vec3 v = c.vector(1);
    if (c.vm.failed()) return {};
    if (Character* walker = s.world.getMut<Character>(e)) return walker->velocity = v, Value();
    // A body is made with the next step: until then its component counts.
    if (const physics::BodyId id = s.engine.bodyOf(e); s.engine.physics().alive(id)) return s.engine.physics().setVelocity(id, v), Value();
    if (const physics::BodyId id = s.engine.body2DOf(e); s.engine.physics2D().alive(id)) return s.engine.physics2D().setVelocity(id, v.xy(), s.engine.physics2D().angularVelocity(id)), Value();
    if (RigidBody* body = s.world.getMut<RigidBody>(e)) return body->velocity = v, Value();
    if (RigidBody2D* body = s.world.getMut<RigidBody2D>(e)) return body->desc.velocity = v.xy(), Value();
    return c.fail("this entity has no body to move");
}

Value push(Call& c) { // kg m/s
    Impl& s = impl(c);
    const Entity e = entityIn(c);
    const Vec3 v = c.vector(1);
    const bool at = c.has(2);
    const Vec3 point = at ? c.vector(2) : Vec3{};
    if (c.vm.failed()) return {};
    if (const physics::BodyId id = s.engine.bodyOf(e); s.engine.physics().alive(id)) {
        if (at) s.engine.physics().applyImpulseAt(id, v, point);
        else s.engine.physics().applyImpulse(id, v);
    } else if (const physics::BodyId flat = s.engine.body2DOf(e); s.engine.physics2D().alive(flat)) {
        if (at) s.engine.physics2D().applyImpulseAt(flat, v.xy(), point.xy());
        else s.engine.physics2D().applyImpulse(flat, v.xy());
    } else if (RigidBody* body = s.world.getMut<RigidBody>(e)) {
        if (body->mass > 0.0f) body->velocity += v / body->mass;
    } else {
        return c.fail("this entity has no body to push");
    }
    return {};
}

// --- Input

// An action, "context/action" or just its name, or a control: "Keyboard/Space"
struct Pressed {
    input::Action* action = nullptr;
    input::Control control;
};
Pressed inputOf(Call& c) {
    Impl& s = impl(c);
    const StringView name = c.text(0);
    Pressed p;
    if (c.vm.failed()) return p;
    input::InputSystem& in = s.engine.input();
    p.action = in.findAction(name);
    for (u32 i = 0; i < in.contextCount() && !p.action; ++i) p.action = in.context(i).find(name);
    if (!p.action) p.control = input::parseControl(name);
    if (!p.action && !p.control.valid()) c.fail("there is no action or key \"%s\"", String(name).cStr());
    return p;
}

// --- Interfaces

ui::View* viewIn(Call& c, ui::ElementId& element) {
    Impl& s = impl(c);
    const Entity e = entityIn(c);
    const StringView name = c.text(1);
    element = 0;
    if (c.vm.failed()) return nullptr;
    ui::View* view = s.engine.layoutOf(e);
    if (!view) {
        if (!s.world.has<UiLayoutAsset>(e)) c.fail("this entity has no Layout");
        return nullptr; // it is not there yet
    }
    element = view->find(name);
    if (!element) c.fail("the layout has no element \"%s\"", String(name).cStr());
    return element ? view : nullptr;
}

// --- Animation

animation::StateMachine* machineIn(Call& c, u32& parameter) {
    Impl& s = impl(c);
    const Entity e = entityIn(c);
    const StringView name = c.text(1);
    if (c.vm.failed()) return nullptr;
    const Animator* animator = s.world.get<Animator>(e);
    animation::StateMachine* machine = animator ? s.engine.machineOf(e) : nullptr;
    if (!machine || !animator->graph) return c.fail("this entity has no Animator"), nullptr;
    parameter = animator->graph->parameter(name);
    if (parameter == animation::AnimationGraph::kNoParameter) return c.fail("its animations have no \"%s\"", String(name).cStr()), nullptr;
    return machine;
}

LevelTransition transitionOf(Call& c, u32 i) {
    LevelTransition t;
    const Value how = c.arg(i);
    t.fadeOut = numberOf(how, c.vm, "fadeOut", t.fadeOut);
    t.fadeIn = numberOf(how, c.vm, "fadeIn", t.fadeIn);
    t.atLeast = numberOf(how, c.vm, "atLeast", t.atLeast);
    if (const Value* v = member(how, c.vm, "waits")) t.waits = v->isTrue();
    if (const Value* v = member(how, c.vm, "remember")) t.remember = v->isTrue();
    return t;
}
StringView pathIn(Call& c, u32 i) {
    const StringView path = c.text(i);
    return path.startsWith("@") ? path.removePrefix(1) : path;
}

} // namespace

// --- Functions ----------------------------------------------------------------------------------------------------------------

namespace {

void defineEntities(Impl& s) {
    script::Vm& vm = s.vm;
    const auto define = [&](const char* name, script::NativeFunction f, u32 least, u32 most) { vm.define(name, f, least, most, &s); };
    const auto method = [&](const char* name, script::NativeFunction f, u32 least, u32 most) { vm.method(Type::Entity, name, f, least, most, &s); };
    const auto property = [&](const char* name, script::NativeFunction get, script::NativeFunction set = nullptr) { vm.property(Type::Entity, name, get, set, &s); };

    property("alive", [](Call& c) { return Value(!impl(c).isGone(Scripts::entityOf(c.args[0]))); });
    property("name", [](Call& c) {
        const EntityName* n = impl(c).world.get<EntityName>(entityIn(c));
        return n ? c.vm.text(n->name.view()) : c.vm.text("");
    }, [](Call& c) {
        const Entity e = entityIn(c);
        const StringView name = c.text(1);
        if (!c.vm.failed()) impl(c).world.add(e, EntityName{Name(name)});
        return Value();
    });
    // Relative to the parent
    static constexpr auto local = [](Call& c) {
        const LocalTransform* t = impl(c).world.get<LocalTransform>(entityIn(c));
        return t ? t->value : Transform{};
    };
    static constexpr auto change = [](Call& c) -> Transform* {
        const Entity e = entityIn(c);
        if (c.vm.failed()) return nullptr;
        LocalTransform* t = impl(c).world.getMut<LocalTransform>(e);
        return t ? &t->value : &impl(c).world.add(e, LocalTransform{}).value;
    };
    property("position", [](Call& c) { return Value(local(c).translation); }, [](Call& c) {
        const Vec3 v = c.vector(1);
        if (Transform* t = change(c)) t->translation = v;
        return Value();
    });
    property("rotation", [](Call& c) { return Value(anglesOf(local(c).rotation)); }, [](Call& c) {
        const Vec3 v = c.vector(1);
        if (Transform* t = change(c)) t->rotation = rotationOf(v);
        return Value();
    });
    property("scale", [](Call& c) { return Value(local(c).scale); }, [](Call& c) {
        const Vec3 v = c.args[1].isNumber() ? Vec3{static_cast<f32>(c.args[1].number())} : c.vector(1);
        if (Transform* t = change(c)) t->scale = v;
        return Value();
    });
    static constexpr auto placed = [](Call& c) { return currentWorldTransform(impl(c).world, entityIn(c)); };
    property("worldPosition", [](Call& c) { return Value(placed(c).translation); });
    property("forward", [](Call& c) { return Value(placed(c).rotation.rotate({0, 0, -1})); });
    property("right", [](Call& c) { return Value(placed(c).rotation.rotate({1, 0, 0})); });
    property("up", [](Call& c) { return Value(placed(c).rotation.rotate({0, 1, 0})); });
    method("toWorld", [](Call& c) { return Value(placed(c).transformPoint(c.vector(1))); }, 1, 1);
    method("toLocal", [](Call& c) {
        const Transform t = placed(c);
        const Vec3 p = conjugate(t.rotation).rotate(c.vector(1) - t.translation);
        return Value(Vec3{t.scale.x != 0.0f ? p.x / t.scale.x : 0.0f, t.scale.y != 0.0f ? p.y / t.scale.y : 0.0f, t.scale.z != 0.0f ? p.z / t.scale.z : 0.0f});
    }, 1, 1);
    method("distance", [](Call& c) { return Value(length(pointIn(c, 1) - placed(c).translation)); }, 1, 1);
    method("lookAt", [](Call& c) {
        const Vec3 way = pointIn(c, 1) - placed(c).translation;
        const Entity e = entityIn(c);
        if (c.vm.failed() || !(length(way) > 1e-6f)) return Value();
        const Entity parent = ecs::parentOf(impl(c).world, e);
        const Quat above = parent.isNull() ? Quat{} : currentWorldTransform(impl(c).world, parent).rotation;
        const Vec3 direction = normalize(way);
        if (Transform* t = change(c)) t->rotation = conjugate(above) * Quat::lookRotation(direction, abs(direction.y) > 0.999f ? Vec3{0, 0, 1} : Vec3{0, 1, 0});
        return Value();
    }, 1, 1);

    property("parent", [](Call& c) { return valueOf(ecs::parentOf(impl(c).world, entityIn(c))); }, [](Call& c) {
        const Entity e = entityIn(c);
        if (c.vm.failed()) return Value();
        if (c.args[1].isNull()) return ecs::removeParent(impl(c).world, e), Value();
        const Entity above = entityIn(c, 1);
        if (!c.vm.failed() && !ecs::setParent(impl(c).world, e, above)) return c.fail("an entity cannot be below itself");
        return Value();
    });
    property("children", [](Call& c) { return impl(c).list(ecs::childrenOf(impl(c).world, entityIn(c))); });
    property("script", [](Call& c) {
        script::Module* m = impl(c).scripts.moduleOf(entityIn(c));
        return m ? script::Vm::value(m) : Value();
    });
    method("child", [](Call& c) { // at any depth
        const Entity e = entityIn(c);
        const StringView name = c.text(1);
        return c.vm.failed() ? Value() : valueOf(below(impl(c).world, e, name));
    }, 1, 1);
    method("send", [](Call& c) {
        const Entity e = entityIn(c);
        const StringView event = c.text(1);
        if (!c.vm.failed()) impl(c).scripts.sendTo(e, event, c.arg(2));
        return Value();
    }, 1, 2);

    // Components
    static constexpr auto typeIn = [](Call& c) -> const ComponentTypes::Type* {
        const StringView name = c.text(1);
        const ComponentTypes::Type* type = c.vm.failed() ? nullptr : impl(c).engine.components().find(name);
        if (!type) c.fail("there is no component \"%s\"", String(name).cStr());
        return type;
    };
    method("has", [](Call& c) {
        const ComponentTypes::Type* type = typeIn(c);
        return Value(type && impl(c).world.hasComponent(entityIn(c), type->id));
    }, 1, 1);
    method("add", [](Call& c) {
        const ComponentTypes::Type* type = typeIn(c);
        const Entity e = entityIn(c);
        if (type && !c.vm.failed()) impl(c).addComponent(c, e, *type, c.arg(2));
        return Value();
    }, 1, 2);
    method("remove", [](Call& c) {
        const ComponentTypes::Type* type = typeIn(c);
        const Entity e = entityIn(c);
        if (type && !c.vm.failed()) impl(c).world.removeComponent(e, type->id);
        return Value();
    }, 1, 1);

    define("create", [](Call& c) {
        Impl& i = impl(c);
        const Entity e = i.world.create(LocalTransform{});
        i.place(c, e, c.arg(0));
        if (c.arg(0).is(Type::Map)) i.addComponents(c, e, *c.args[0].map(), false);
        if (c.vm.failed()) return i.world.destroyRecursive(e), Value();
        return valueOf(e);
    }, 0, 1);
    define("spawnNow", [](Call& c) {
        Impl& i = impl(c);
        const StringView path = pathIn(c, 0);
        if (c.vm.failed() || !i.prefabReady(path)) return Value();
        const SceneData* scene = i.prefabs.find(path)->get();
        if (!scene) return c.fail("there is no \"%s\"", String(path).cStr());
        Array<Entity> made;
        const Entity top = scene->spawn(i.world, {}, &made);
        i.place(c, top, c.arg(1));
        // Its scripts are there at once, so that the caller can use them. They start with the next frame.
        ++i.round;
        for (const Entity e : made) {
            const Script* component = i.world.get<Script>(e);
            if (!component || component->script.path().empty()) continue;
            Impl::File& file = i.fileOf(component->script.path());
            if (i.check(file) != Impl::FileState::Ready) continue;
            Impl::Record& r = i.records.at(e);
            r.file = &file, r.active = component->active, r.always = component->always;
            const Script copy = *component;
            i.attach(e, copy);
        }
        return valueOf(top);
    }, 1, 2);
    define("prefabReady", [](Call& c) { return Value(impl(c).prefabReady(c.text(0))); }, 1, 1);
    define("destroy", [](Call& c) { // at the end of these calls
        for (u32 i = 0; i < c.count; ++i) {
            if (c.args[i].is(Type::Entity)) impl(c).destroyLater(Scripts::entityOf(c.args[i]));
            else if (!c.args[i].isNull()) return c.fail("destroy needs entities, not %s", nameOf(c.args[i].type()));
        }
        return Value();
    }, 1, script::kAnyCount);
    define("find", [](Call& c) {
        Array<Entity> found;
        collectNamed(impl(c).world, Name(c.text(0)), found);
        return found.empty() ? Value() : valueOf(found[0]);
    }, 1, 1);
    define("findAll", [](Call& c) {
        Array<Entity> found;
        collectNamed(impl(c).world, Name(c.text(0)), found);
        return impl(c).list(found.span());
    }, 1, 1);
    define("allWith", [](Call& c) { // a component
        Impl& i = impl(c);
        const StringView name = c.text(0);
        const ComponentTypes::Type* type = i.engine.components().find(name);
        if (!type) return c.fail("there is no component \"%s\"", String(name).cStr());
        Array<Entity> all, found;
        i.world.allEntities(all);
        for (const Entity e : all) {
            if (i.world.hasComponent(e, type->id) && !i.world.has<ecs::Prefab>(e)) found.push(e);
        }
        return i.list(found.span());
    }, 1, 1);
}

void definePhysics(Impl& s) {
    script::Vm& vm = s.vm;
    const auto define = [&](const char* name, script::NativeFunction f, u32 least, u32 most) { vm.define(name, f, least, most, &s); };
    vm.property(Type::Entity, "velocity", &getVelocity, &setVelocity, &s);
    vm.property(Type::Entity, "angularVelocity", [](Call& c) { // radians per second
        Impl& i = impl(c);
        const Entity e = entityIn(c);
        if (const physics::BodyId id = i.engine.bodyOf(e); i.engine.physics().alive(id)) return Value(i.engine.physics().angularVelocity(id));
        if (const physics::BodyId id = i.engine.body2DOf(e); i.engine.physics2D().alive(id)) return Value(Vec3{0, 0, i.engine.physics2D().angularVelocity(id)});
        return Value(Vec3{});
    }, [](Call& c) {
        Impl& i = impl(c);
        const Entity e = entityIn(c);
        const Vec3 v = c.vector(1);
        if (c.vm.failed()) return Value();
        if (const physics::BodyId id = i.engine.bodyOf(e); i.engine.physics().alive(id)) i.engine.physics().setAngularVelocity(id, v);
        else if (const physics::BodyId flat = i.engine.body2DOf(e); i.engine.physics2D().alive(flat)) i.engine.physics2D().setVelocity(flat, i.engine.physics2D().velocity(flat), v.z);
        else if (RigidBody* body = i.world.getMut<RigidBody>(e)) body->angularVelocity = v;
        else return c.fail("this entity has no body to turn");
        return Value();
    }, &s);
    vm.property(Type::Entity, "grounded", [](Call& c) {
        const Character* walker = impl(c).world.get<Character>(entityIn(c));
        return Value(walker && walker->grounded);
    }, nullptr, &s);
    vm.method(Type::Entity, "push", &push, 1, 2, &s);
    vm.method(Type::Entity, "jump", [](Call& c) {
        const Entity e = entityIn(c);
        const f64 speed = c.number(1);
        Character* walker = c.vm.failed() ? nullptr : impl(c).world.getMut<Character>(e);
        if (!walker) return c.fail("only a Character can jump");
        walker->jumpSpeed = static_cast<f32>(speed);
        return Value();
    }, 1, 1, &s);
    define("raycast", [](Call& c) { // from, direction, distance, whom to ignore
        const Vec3 from = pointIn(c, 0), direction = c.vector(1);
        const f64 distance = c.number(2, 1000.0);
        const Entity ignore = c.has(3) ? entityIn(c, 3) : c.args[0].is(Type::Entity) ? Scripts::entityOf(c.args[0]) : Entity{};
        return c.vm.failed() ? Value() : castRay(c, from, direction, static_cast<f32>(distance), ignore);
    }, 2, 4);
    define("raycast2D", [](Call& c) {
        Impl& i = impl(c);
        const Vec3 from = pointIn(c, 0), direction = c.vector(1);
        const f64 distance = c.number(2, 1000.0);
        const Entity ignore = c.has(3) ? entityIn(c, 3) : c.args[0].is(Type::Entity) ? Scripts::entityOf(c.args[0]) : Entity{};
        if (c.vm.failed()) return Value();
        if (!(length(direction.xy()) > 0.0f)) return c.fail("the direction has no length");
        physics::QueryFilter filter;
        if (!ignore.isNull()) filter.ignore = i.engine.body2DOf(ignore);
        physics::RayHit2D hit;
        if (!i.engine.physics2D().raycast(from.xy(), normalize(direction.xy()), static_cast<f32>(distance), hit, filter)) return Value();
        return hitOf(i, i.engine.entityOf2D(hit.body), Vec3{hit.position, 0.0f}, Vec3{hit.normal, 0.0f}, hit.distance);
    }, 2, 4);
    define("overlap", [](Call& c) { // entities with bodies in a ball
        Impl& i = impl(c);
        const Vec3 center = pointIn(c, 0);
        const f64 radius = c.number(1);
        if (c.vm.failed() || !(radius > 0.0)) return Value(c.vm.list());
        Array<Entity> found;
        i.engine.physics().overlap(physics::Shape::makeSphere(static_cast<f32>(radius)), physics::Pose{center, {}}, [&](const physics::OverlapHit& hit) {
            const Entity e = i.engine.entityOf(hit.body);
            if (!e.isNull()) found.push(e);
        });
        i.engine.physics2D().overlap(physics::Shape2D::makeCircle(static_cast<f32>(radius)), physics::Pose2D{center.xy(), {}}, [&](physics::BodyId body, u32) {
            const Entity e = i.engine.entityOf2D(body);
            if (!e.isNull()) found.push(e);
            return true;
        });
        return i.list(found.span());
    }, 2, 2);

    // Walking by itself: entities with a NavAgent
    static constexpr auto agentIn = [](Call& c) -> NavAgent* {
        const Entity e = entityIn(c);
        NavAgent* agent = c.vm.failed() ? nullptr : impl(c).world.getMut<NavAgent>(e);
        if (!agent) c.fail("this entity has no NavAgent");
        return agent;
    };
    vm.method(Type::Entity, "goTo", [](Call& c) {
        const Vec3 to = pointIn(c, 1);
        if (NavAgent* agent = agentIn(c)) agent->goal = to, agent->follow = {};
        return Value();
    }, 1, 1, &s);
    vm.method(Type::Entity, "follow", [](Call& c) {
        const Entity whom = entityIn(c, 1);
        if (NavAgent* agent = agentIn(c)) agent->goal = {}, agent->follow = whom;
        return Value();
    }, 1, 1, &s);
    vm.method(Type::Entity, "halt", [](Call& c) {
        if (NavAgent* agent = agentIn(c)) agent->goal = {}, agent->follow = {};
        return Value();
    }, 0, 0, &s);
}

void defineShows(Impl& s) {
    script::Vm& vm = s.vm;
    const auto define = [&](const char* name, script::NativeFunction f, u32 least, u32 most) { vm.define(name, f, least, most, &s); };
    const auto method = [&](const char* name, script::NativeFunction f, u32 least, u32 most) { vm.method(Type::Entity, name, f, least, most, &s); };
    // Animations: of a Model by their name in the file, of an Animator by the name of the state
    method("play", [](Call& c) {
        Impl& i = impl(c);
        const Entity e = entityIn(c);
        const StringView name = c.text(1);
        const f64 fade = c.number(2, 0.2);
        if (c.vm.failed()) return Value();
        if (ModelAsset* model = i.world.getMut<ModelAsset>(e)) return model->animation = Name(name), Value();
        const Animator* animator = i.world.get<Animator>(e);
        animation::StateMachine* machine = animator && animator->graph ? i.engine.machineOf(e) : nullptr;
        if (!machine) return c.fail("this entity has no Model or Animator");
        const u32 state = animator->graph->state(name);
        if (state == animation::AnimationGraph::kAnyState) return c.fail("there is no animation \"%s\"", String(name).cStr());
        machine->play(state, static_cast<f32>(fade));
        return Value();
    }, 1, 2);
    method("setParameter", [](Call& c) {
        u32 parameter = 0;
        animation::StateMachine* machine = machineIn(c, parameter);
        if (machine) machine->setFloat(parameter, c.args[2].isNumber() ? static_cast<f32>(c.args[2].number()) : c.args[2].isTrue() ? 1.0f : 0.0f);
        return Value();
    }, 2, 2);
    method("trigger", [](Call& c) {
        u32 parameter = 0;
        if (animation::StateMachine* machine = machineIn(c, parameter)) machine->trigger(parameter);
        return Value();
    }, 1, 1);
    method("parameter", [](Call& c) {
        u32 parameter = 0;
        const animation::StateMachine* machine = machineIn(c, parameter);
        return machine ? Value(machine->parameter(parameter)) : Value();
    }, 1, 1);

    // Interfaces: elements of a Layout by their id
    method("setText", [](Call& c) {
        ui::ElementId e = 0;
        String text;
        c.vm.print(c.args[2], text);
        if (ui::View* view = viewIn(c, e)) view->setText(e, text.view());
        return Value();
    }, 2, 2);
    method("setValue", [](Call& c) {
        ui::ElementId e = 0;
        const f64 value = c.number(2);
        if (ui::View* view = viewIn(c, e)) view->setValue(e, static_cast<f32>(value));
        return Value();
    }, 2, 2);
    method("setVisible", [](Call& c) {
        ui::ElementId e = 0;
        if (ui::View* view = viewIn(c, e)) view->setVisible(e, c.flag(2));
        return Value();
    }, 2, 2);
    method("setDisabled", [](Call& c) {
        ui::ElementId e = 0;
        if (ui::View* view = viewIn(c, e)) view->setDisabled(e, c.flag(2));
        return Value();
    }, 2, 2);
    method("setChecked", [](Call& c) {
        ui::ElementId e = 0;
        if (ui::View* view = viewIn(c, e)) view->setChecked(e, c.flag(2));
        return Value();
    }, 2, 2);
    method("valueOf", [](Call& c) {
        ui::ElementId e = 0;
        const ui::View* view = viewIn(c, e);
        return view ? Value(view->value(e)) : Value();
    }, 1, 1);
    method("isChecked", [](Call& c) {
        ui::ElementId e = 0;
        const ui::View* view = viewIn(c, e);
        return Value(view && view->checked(e));
    }, 1, 1);
    define("tr", [](Call& c) { return c.vm.text(impl(c).engine.texts().get(c.text(0))); }, 1, 1);
    define("setLanguage", [](Call& c) { return impl(c).engine.setLanguage(c.text(0)), Value(); }, 1, 1);

    // Sounds that nothing has to follow; for others there is the component Sound.
    define("soundReady", [](Call& c) { return Value(impl(c).soundReady(c.text(0))); }, 1, 1);
    define("playSoundNow", [](Call& c) {
        Impl& i = impl(c);
        const StringView path = pathIn(c, 0);
        if (c.vm.failed() || !i.soundReady(path)) return Value();
        const audio::Sound* sound = i.sounds.find(path)->get();
        if (!sound) return c.fail("there is no \"%s\"", String(path).cStr());
        const Value how = c.arg(1);
        audio::VoiceDesc voice;
        voice.volume = numberOf(how, c.vm, "volume", 1.0f);
        voice.pitch = numberOf(how, c.vm, "pitch", 1.0f);
        if (const Value* at = member(how, c.vm, "position"); at && at->is(Type::Vector)) voice.spatial = true, voice.position = at->vector();
        if (const Value* bus = member(how, c.vm, "bus"); bus && bus->is(Type::Text)) {
            for (u32 b = 0; b < i.engine.audio().busCount(); ++b) {
                if (i.engine.audio().busName(b) == bus->view()) voice.bus = b;
            }
        }
        i.engine.audio().play(*sound, voice);
        return Value();
    }, 1, 2);
    define("drawLine", [](Call& c) { // for one frame, to see what happens
        Impl& i = impl(c);
        const Vec3 a = c.vector(0), b = c.vector(1), color = c.has(2) ? c.vector(2) : Vec3{1, 1, 0};
        if (!c.vm.failed() && !i.engine.headless()) i.engine.debugDraw().line(a, b, LinearColor{color.x, color.y, color.z, 1.0f});
        return Value();
    }, 2, 3);
}

void defineGame(Impl& s) {
    const auto define = [&](const char* name, script::NativeFunction f, u32 least, u32 most) { s.vm.define(name, f, least, most, &s); };
    define("time", [](Call& c) { return Value(impl(c).engine.time().elapsed); }, 0, 0); // seconds; stands still while paused
    define("frame", [](Call& c) { return Value(static_cast<f64>(impl(c).engine.time().frame)); }, 0, 0);
    define("setPaused", [](Call& c) { return impl(c).engine.setPaused(c.flag(0)), Value(); }, 1, 1);
    define("isPaused", [](Call& c) { return Value(impl(c).engine.paused()); }, 0, 0);
    define("setTimeScale", [](Call& c) { return impl(c).engine.setTimeScale(c.number(0)), Value(); }, 1, 1);
    define("quit", [](Call& c) { return impl(c).quit = true, Value(); }, 0, 0);
    define("send", [](Call& c) {
        const StringView event = c.text(0);
        if (!c.vm.failed()) impl(c).scripts.send(event, c.arg(1));
        return Value();
    }, 1, 2);

    // Input
    define("pressed", [](Call& c) { // in this frame
        const Pressed p = inputOf(c);
        return Value(p.action ? p.action->pressed() : p.control.valid() && impl(c).engine.input().pressed(p.control));
    }, 1, 1);
    define("released", [](Call& c) {
        const Pressed p = inputOf(c);
        return Value(p.action ? p.action->released() : p.control.valid() && impl(c).engine.input().released(p.control));
    }, 1, 1);
    define("held", [](Call& c) {
        const Pressed p = inputOf(c);
        return Value(p.action ? p.action->down() : p.control.valid() && impl(c).engine.input().down(p.control));
    }, 1, 1);
    define("axis", [](Call& c) { // -1 to 1; with a second name: from the one to the other
        const Pressed p = inputOf(c);
        const auto level = [&](const Pressed& q) { return q.action ? q.action->value() : q.control.valid() ? impl(c).engine.input().value(q.control) : 0.0f; };
        const f32 first = level(p);
        if (!c.has(1)) return Value(first);
        Call second{c.vm, c.args + 1, 1, c.user, c.name};
        return Value(level(inputOf(second)) - first);
    }, 1, 2);
    define("stick", [](Call& c) { // of an action with two values
        const Pressed p = inputOf(c);
        if (!c.vm.failed() && !p.action) return c.fail("stick needs an action with two values");
        return p.action ? Value(Vec3{p.action->vector(), 0.0f}) : Value();
    }, 1, 1);
    static constexpr auto pointer = [](Impl& i) {
        using input::Control;
        using input::MouseControl;
        return Vec2{i.engine.input().value(Control::mouse(MouseControl::X)), i.engine.input().value(Control::mouse(MouseControl::Y))};
    };
    define("mouse", [](Call& c) { return Value(Vec3{pointer(impl(c)), 0.0f}); }, 0, 0); // pixels
    define("underMouse", [](Call& c) { // what a ray through the mouse hits
        Ray ray;
        const f64 distance = c.number(0, 1000.0);
        return !c.vm.failed() && impl(c).engine.rayThrough(pointer(impl(c)), ray) ? castRay(c, ray.origin, ray.direction, static_cast<f32>(distance), {}) : Value();
    }, 0, 1);

    // Levels and saved games
    define("changeLevel", [](Call& c) {
        const StringView path = pathIn(c, 0);
        if (!c.vm.failed()) impl(c).engine.levels().change(path, transitionOf(c, 1));
        return Value();
    }, 1, 2);
    define("restartLevel", [](Call& c) { return impl(c).engine.levels().restart(transitionOf(c, 0)), Value(); }, 0, 1);
    define("showLevel", [](Call& c) { return impl(c).engine.levels().show(), Value(); }, 0, 0);
    define("addLevel", [](Call& c) {
        const StringView path = pathIn(c, 0);
        const Vec3 at = c.has(1) ? c.vector(1) : Vec3{};
        return c.vm.failed() ? Value() : valueOf(impl(c).engine.levels().add(path, Transform::fromTranslation(at)));
    }, 1, 2);
    define("removeLevel", [](Call& c) {
        const Entity level = entityIn(c);
        if (!c.vm.failed()) impl(c).engine.levels().remove(level, c.flag(1));
        return Value();
    }, 1, 2);
    define("level", [](Call& c) { return c.vm.text(impl(c).engine.levels().path()); }, 0, 0);
    define("levelProgress", [](Call& c) { return Value(impl(c).engine.levels().progress()); }, 0, 0);
    define("savesReady", [](Call& c) { return Value(impl(c).saveGames().ready()); }, 0, 0);
    define("saveGameNow", [](Call& c) { // false: it was not possible
        Impl& i = impl(c);
        const StringView slot = c.text(0), title = c.text(1);
        if (c.vm.failed()) return Value();
        if (!gameplay::SaveGames::isSlotName(slot)) return c.fail("names of saved games have letters, digits, spaces, - and _");
        gameplay::SaveInfo info;
        info.title = title;
        info.playTime = i.engine.time().elapsed;
        const String text = i.engine.saveState();
        String error;
        const bool ok = i.saveGames().save(slot, info, {reinterpret_cast<const u8*>(text.cStr()), text.size()}, &error);
        if (!ok) NT_LOG_WARNING("Script", "Could not save '%s': %s", String(slot).cStr(), error.cStr());
        return Value(ok);
    }, 2, 2);
    define("loadGameNow", [](Call& c) {
        Impl& i = impl(c);
        const StringView slot = c.text(0);
        gameplay::SaveInfo info;
        Array<u8> content;
        String error;
        if (c.vm.failed()) return Value();
        const bool ok = i.saveGames().load(slot, info, content, &error) && i.engine.loadState({reinterpret_cast<const char*>(content.data()), content.size()}, {}, &error);
        if (!ok) NT_LOG_WARNING("Script", "Could not load '%s': %s", String(slot).cStr(), error.cStr());
        return Value(ok);
    }, 1, 1);
    define("savedGames", [](Call& c) { // the newest first
        Impl& i = impl(c);
        Array<gameplay::SaveInfo> all;
        i.saveGames().list(all);
        script::List* list = c.vm.list();
        for (const gameplay::SaveInfo& info : all) {
            script::Map* map = c.vm.map();
            map->set(c.vm.text("slot"), c.vm.text(info.slot.view()));
            map->set(c.vm.text("title"), c.vm.text(info.title.view()));
            map->set(c.vm.text("playTime"), Value(info.playTime));
            map->set(c.vm.text("savedAt"), Value(static_cast<f64>(info.savedAt)));
            list->values.push(Value(map));
        }
        return Value(list);
    }, 0, 0);
}

} // namespace

void Impl::defineFunctions() {
    defineEntities(*this);
    definePhysics(*this);
    defineShows(*this);
    defineGame(*this);
    script::Compiled compiled;
    script::CompileError problem;
    const bool ok = script::compile(kLibrary, "engine", compiled, &problem);
    NT_ASSERT(ok, "The library for scripts does not compile");
    script::Module* library = ok ? vm.make(vm.load(compiled)) : nullptr;
    if (!library) return;
    for (const script::Compiled::Global& g : compiled.globals) {
        if (g.kind != script::Compiled::GlobalKind::Function) continue;
        vm.define(g.name.cStr(), vm.function(library, g.name.view()));
    }
}

} // namespace nt::runtime
