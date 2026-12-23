#include <Nothonics/Core/Number.h>
#include <Nothonics/Editor/Panels.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Runtime/Scripts.h>

namespace nt::editor {

using runtime::ComponentText;
using runtime::ComponentTypes;
using runtime::Data;
using runtime::FieldRef;

String niceName(StringView member) {
    String name;
    for (usize i = 0; i < member.size(); ++i) {
        const char c = member[i];
        const bool upper = c >= 'A' && c <= 'Z', digit = c >= '0' && c <= '9';
        const char before = i > 0 ? member[i - 1] : ' ';
        const bool afterLower = before >= 'a' && before <= 'z';
        if (i == 0) name.append(c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c);
        else if (upper && afterLower) name.append(' '), name.append(static_cast<char>(c + 32));
        else if (digit && afterLower) name.append(' '), name.append(c);
        else name.append(c);
    }
    return name;
}

// --- Rotations ----------------------------------------------------------------------------------------------------------

Quat Angles::toQuat(Vec3 degrees) {
    const Vec3 a = degrees * kDegreesToRadians;
    return Quat::fromAxisAngle({0, 1, 0}, a.y) * Quat::fromAxisAngle({1, 0, 0}, a.x) * Quat::fromAxisAngle({0, 0, 1}, a.z);
}

Vec3 Angles::of(Quat q) {
    // The matrix of y * x * z: its third column is (sin y cos x, -sin x, cos y cos x)
    const Vec3 x = q.rotate({1, 0, 0}), y = q.rotate({0, 1, 0}), z = q.rotate({0, 0, 1});
    const f32 pitch = asin(clamp(-z.y, -1.0f, 1.0f));
    Vec3 a;
    if (abs(z.y) > 0.99999f) a = {pitch, atan2(-x.z, x.x), 0.0f}; // straight up or down: all the rest is about y
    else a = {pitch, atan2(z.x, z.z), atan2(x.y, y.y)};
    a = a * kRadiansToDegrees;
    // Without the last digits, which are only noise
    const auto tidy = [](f32 v) {
        const f32 rounded = floor(v * 1000.0f + 0.5f) / 1000.0f;
        return rounded == 0.0f ? 0.0f : rounded;
    };
    return {tidy(a.x), tidy(a.y), tidy(a.z)};
}

bool Angles::edit(ui::Context& ui, StringView label, Quat& rotation) {
    const ui::Id id = ui.makeId(label);
    Known* known = nullptr;
    for (Known& k : m_known) {
        if (k.id == id) known = &k;
    }
    if (!known) {
        if (m_known.size() > 64) m_known.clear();
        m_known.push({id, rotation, of(rotation)});
        known = &m_known.back();
    } else if (abs(dot(known->rotation, rotation)) < 0.9999999f && !(known->rotation == rotation)) {
        known->rotation = rotation;
        known->degrees = of(rotation);
    }
    if (!ui.drag(label, known->degrees, 0.5f)) return false;
    rotation = known->rotation = normalize(toQuat(known->degrees));
    return true;
}

// --- The members of a component --------------------------------------------------------------------------------------------

namespace {

// Two members of the same component on two objects
void assign(const FieldRef& to, const FieldRef& from) {
    using Kind = FieldRef::Kind;
    if (to.kind != from.kind) return;
    switch (to.kind) {
    case Kind::Bool: *static_cast<bool*>(to.value) = *static_cast<const bool*>(from.value); break;
    case Kind::Int:
    case Kind::UInt:
    case Kind::Number:
    case Kind::Choice: *static_cast<u32*>(to.value) = *static_cast<const u32*>(from.value); break;
    case Kind::Text: *static_cast<String*>(to.value) = *static_cast<const String*>(from.value); break;
    case Kind::Name: *static_cast<Name*>(to.value) = *static_cast<const Name*>(from.value); break;
    case Kind::Numbers: copyMemory(to.value, from.value, sizeof(f32) * min(to.count, from.count)); break;
    case Kind::Color: *static_cast<LinearColor*>(to.value) = *static_cast<const LinearColor*>(from.value); break;
    case Kind::Rotation: *static_cast<Quat*>(to.value) = *static_cast<const Quat*>(from.value); break;
    case Kind::Entity: *static_cast<Entity*>(to.value) = *static_cast<const Entity*>(from.value); break;
    case Kind::Asset: (*to.load)(*static_cast<const String*>(from.value)); break;
    case Kind::Data: *static_cast<Data*>(to.value) = *static_cast<const Data*>(from.value); break;
    case Kind::Reflected:
        if (to.type == from.type) copyMemory(to.value, from.value, to.type->size);
        break;
    case Kind::List: break;
    }
}

struct Path {
    Array<StringView> groups;
    StringView member;
};

// Writes one member of other objects
struct Assign final : runtime::FieldVisitor {
    const Path& path;
    const FieldRef& from;
    u32 depth = 0;
    Assign(const Path& p, const FieldRef& f) : path(p), from(f) {}
    void field(const FieldRef& f) override {
        if (depth == path.groups.size() && path.member == f.name) assign(f, from);
    }
    bool enter(const char* group) override {
        if (depth >= path.groups.size() || path.groups[depth] != group) return false;
        ++depth;
        return true;
    }
    void leave() override { --depth; }
};

} // namespace

// The widgets, one for each member
struct InspectorPanel::Fields final : runtime::FieldVisitor {
    ui::Context& ui;
    Workspace& work;
    Angles& angles;
    String& assetFilter;
    ComponentValue& value;
    Path path;
    bool changed = false;
    Path changedPath;
    FunctionRef<void(const FieldRef&)> onChange;
    bool skipsData;

    Fields(ui::Context& u, Workspace& w, Angles& a, String& filter, ComponentValue& v, bool noData, FunctionRef<void(const FieldRef&)> change)
        : ui(u), work(w), angles(a), assetFilter(filter), value(v), onChange(change), skipsData(noData) {}

    bool enter(const char* group) override {
        if (!ui.beginTree(niceName(group), false)) return false;
        path.groups.push(group);
        return true;
    }
    void leave() override {
        path.groups.pop();
        ui.endTree();
    }

    static const Attribute* attribute(const FieldRef& f, StringView name) { return f.info ? f.info->findAttribute(name) : nullptr; }

    bool number(StringView label, f32& v, const FieldRef& f) {
        const Attribute* range = attribute(f, "range");
        if (range) return ui.slider(label, v, static_cast<f32>(range->number0), static_cast<f32>(range->number1), "%.3g");
        return ui.drag(label, v, max(abs(v) * 0.01f, 0.005f), -3.4e38f, 3.4e38f, "%.4g");
    }
    bool integer(StringView label, i32& v, const FieldRef& f, bool isUnsigned) {
        const Attribute* range = attribute(f, "range");
        if (range) return ui.slider(label, v, static_cast<i32>(range->number0), static_cast<i32>(range->number1));
        return ui.drag(label, v, 0.2f, isUnsigned ? 0 : -2147483647);
    }

    void field(const FieldRef& f) override {
        using Kind = FieldRef::Kind;
        if (attribute(f, "hidden") || (skipsData && f.kind == Kind::Data)) return;
        const Attribute* shown = attribute(f, "displayName");
        const String label = String::format("%s##%s", shown ? String(shown->text).cStr() : niceName(f.name).cStr(), f.name);
        path.member = f.name;
        bool now = false;
        switch (f.kind) {
        case Kind::Bool: now = ui.checkbox(label, *static_cast<bool*>(f.value)); break;
        case Kind::Int: now = integer(label, *static_cast<i32*>(f.value), f, false); break;
        case Kind::UInt: {
            u32& v = *static_cast<u32*>(f.value);
            if (v > 0x7FFFFFFFu) { // flags and the like: as text
                String text = String::format("0x%X", v);
                if (ui.textField(label, text)) {
                    const bool hex = text.view().startsWith("0x");
                    now = parseU32(hex ? text.view().substr(2) : text.view(), v, hex ? 16 : 10);
                }
                break;
            }
            i32 s = static_cast<i32>(v);
            now = integer(label, s, f, true);
            if (now) v = static_cast<u32>(s);
            break;
        }
        case Kind::Number: now = number(label, *static_cast<f32*>(f.value), f); break;
        case Kind::Text: now = ui.textField(label, *static_cast<String*>(f.value)); break;
        case Kind::Name: {
            String text(static_cast<Name*>(f.value)->view());
            now = ui.textField(label, text);
            if (now) *static_cast<Name*>(f.value) = Name(text);
            break;
        }
        case Kind::Numbers: {
            f32* v = static_cast<f32*>(f.value);
            f32 largest = 0.0f;
            for (u32 i = 0; i < f.count; ++i) largest = max(largest, abs(v[i]));
            const f32 speed = max(largest * 0.01f, 0.01f);
            if (f.count == 2) now = ui.drag(label, *reinterpret_cast<Vec2*>(v), speed);
            else if (f.count == 3) now = ui.drag(label, *reinterpret_cast<Vec3*>(v), speed);
            else if (f.count == 4) {
                Vec4 four{v[0], v[1], v[2], v[3]};
                now = ui.drag(label, four, speed);
                if (now) v[0] = four.x, v[1] = four.y, v[2] = four.z, v[3] = four.w;
            } else if (f.count == 1) now = number(label, *v, f);
            break;
        }
        case Kind::Color: now = ui.colorEdit(label, *static_cast<LinearColor*>(f.value), true); break;
        case Kind::Rotation: now = angles.edit(ui, label, *static_cast<Quat*>(f.value)); break;
        case Kind::Entity: now = entity(label, *static_cast<Entity*>(f.value)); break;
        case Kind::Choice: {
            Array<StringView> names;
            for (u32 i = 0; i < f.count; ++i) names.push(f.names[i]);
            now = ui.combo(label, *static_cast<u32*>(f.value), names);
            break;
        }
        case Kind::Asset: now = asset(label, f); break;
        case Kind::Data: now = data(label, *static_cast<Data*>(f.value)); break;
        case Kind::Reflected: now = reflected(label, f); break;
        case Kind::List: ui.value(niceName(f.name), "a list: \"Edit as text\""); break;
        }
        if (const Attribute* tip = attribute(f, "tooltip")) {
            const Attribute* units = attribute(f, "units");
            ui.tooltip(units ? String::format("%s (%s)", String(tip->text).cStr(), String(units->text).cStr()).view() : tip->text);
        }
        if (!now) return;
        changed = true;
        changedPath = path;
        onChange(f);
    }

    bool entity(StringView label, Entity& e) {
        const NodeId node = ComponentValue::nodeOf(e);
        const Node* n = work.document.find(node);
        bool now = false;
        const StringView foreign = value.foreign(e);
        if (ui.beginCombo(label, n ? n->name.view() : foreign.empty() ? StringView("None") : foreign)) {
            if (ui.selectable("None", node == kNoNode)) e = {}, now = true;
            Array<NodeId> all;
            work.document.all(all);
            const ui::RowRange rows = ui.beginRows(all.size());
            for (u32 i = rows.begin; i < rows.end; ++i) {
                ui.pushId(static_cast<u64>(all[i]));
                if (ui.selectable(work.document.find(all[i])->name, all[i] == node)) e = ComponentValue::entityOf(all[i]), now = true;
                ui.popId();
            }
            ui.endRows();
            ui.endCombo();
        }
        String dropped;
        u32 number = 0;
        if (ui.dropTarget(kDragNode, dropped) && parseU32(dropped, number)) e = ComponentValue::entityOf(number), now = true;
        return now;
    }

    bool asset(StringView label, const FieldRef& f) {
        const String& path_ = *static_cast<const String*>(f.value);
        const StringView endings = endingsOf(f.asset);
        String chosen;
        bool now = false;
        if (ui.beginCombo(label, path_.empty() ? StringView("None") : platform::pathFileName(path_))) {
            ui.textField("##find", assetFilter, "Find");
            if (ui.selectable("None", path_.empty())) now = true;
            Array<StringView> files;
            work.files.find(endings, assetFilter, files);
            ui.beginScroll("files", 260.0f);
            const ui::RowRange rows = ui.beginRows(files.size());
            for (u32 i = rows.begin; i < rows.end; ++i) {
                if (ui.selectable(files[i], files[i] == path_)) chosen = files[i], now = true;
            }
            ui.endRows();
            ui.endScroll();
            ui.endCombo();
        } else if (!path_.empty()) {
            ui.tooltip(path_);
        }
        String dropped;
        if (ui.dropTarget(kDragFile, dropped)) {
            Array<StringView> fitting;
            work.files.find(endings, dropped, fitting);
            now = false;
            for (const StringView file : fitting) now = now || file == dropped;
            if (now) chosen = move(dropped);
            else work.say("This kind of file does not fit there");
        }
        if (now) {
            (*f.load)(chosen);
            *static_cast<String*>(f.value) = move(chosen); // for the other objects
        }
        return now;
    }

    bool data(StringView label, Data& d) {
        switch (d.kind) {
        case Data::Kind::Bool: return ui.checkbox(label, d.flag);
        case Data::Kind::Number: {
            f32 v = static_cast<f32>(d.number);
            if (!ui.drag(label, v, max(abs(v) * 0.01f, 0.01f), -3.4e38f, 3.4e38f, "%.4g")) return false;
            // The shortest number that is the same, as it was typed
            const String text = String::format("%.6g", static_cast<f64>(v));
            if (!parseF64(text, d.number)) d.number = static_cast<f64>(v);
            return true;
        }
        case Data::Kind::Vector: return ui.drag(label, d.vector);
        case Data::Kind::Text: {
            const bool now = ui.textField(label, d.text);
            String file;
            if (!ui.dropTarget(kDragFile, file)) return now;
            d.text = String("@") + file.view();
            return true;
        }
        case Data::Kind::Entity: return entity(label, d.entity);
        case Data::Kind::Null: return entity(label, d.entity) && (d.kind = Data::Kind::Entity, true); // most likely it waits for one
        case Data::Kind::List: ui.value(label, String::format("%u values", d.items.size())); return false;
        case Data::Kind::Map: {
            if (!ui.beginTree(label, true)) return false;
            bool now = false;
            for (u32 i = 0; i < d.items.size(); ++i) {
                if (d.keys[i].kind != Data::Kind::Text) continue;
                now = data(String::format("%s##%s", niceName(d.keys[i].text).cStr(), d.keys[i].text.cStr()), d.items[i]) || now;
            }
            ui.endTree();
            return now;
        }
        }
        return false;
    }

    bool reflected(StringView label, const FieldRef& f) {
        const TypeInfo& type = *f.type;
        if (type.kind == TypeKind::Bool) return ui.checkbox(label, *static_cast<bool*>(f.value));
        if (type.kind == TypeKind::Float) {
            if (type.size == 4) return number(label, *static_cast<f32*>(f.value), f);
            f32 v = static_cast<f32>(*static_cast<f64*>(f.value));
            if (!number(label, v, f)) return false;
            *static_cast<f64*>(f.value) = static_cast<f64>(v);
            return true;
        }
        const auto read = [&]() -> i64 {
            const bool isSigned = type.kind == TypeKind::Int;
            switch (type.size) {
            case 1: return isSigned ? static_cast<i64>(*static_cast<i8*>(f.value)) : static_cast<i64>(*static_cast<u8*>(f.value));
            case 2: return isSigned ? static_cast<i64>(*static_cast<i16*>(f.value)) : static_cast<i64>(*static_cast<u16*>(f.value));
            case 4: return isSigned || type.kind == TypeKind::Enum ? static_cast<i64>(*static_cast<i32*>(f.value)) : static_cast<i64>(*static_cast<u32*>(f.value));
            default: return *static_cast<i64*>(f.value);
            }
        };
        const auto write = [&](i64 v) {
            switch (type.size) { // the lowest bytes come first
            case 1: *static_cast<u8*>(f.value) = static_cast<u8>(v); break;
            case 2: *static_cast<u16*>(f.value) = static_cast<u16>(v); break;
            case 4: *static_cast<u32*>(f.value) = static_cast<u32>(v); break;
            default: *static_cast<i64*>(f.value) = v; break;
            }
        };
        if (type.kind == TypeKind::Enum) {
            Array<StringView> names;
            u32 index = kMaxU32;
            for (const EnumValue& v : type.enumValues) {
                if (v.value == read()) index = names.size();
                names.push(v.name);
            }
            if (!ui.combo(label, index, names) || index >= names.size()) return false;
            write(type.enumValues[index].value);
            return true;
        }
        i32 v = static_cast<i32>(clamp(read(), static_cast<i64>(-2147483647), static_cast<i64>(2147483647)));
        if (!integer(label, v, f, type.kind == TypeKind::UInt)) return false;
        write(v);
        return true;
    }
};

// --- The panel --------------------------------------------------------------------------------------------------------------

static u64 mergeKey(NodeId node, StringView type, StringView member) {
    u64 key = hash64(&node, sizeof(node), 0x496E7370ull);
    key = hash64(type.data(), type.size(), key);
    return hash64(member.data(), member.size(), key) | 1u;
}

void InspectorPanel::place(ui::Context& ui, Workspace& work, const Node& node) {
    if (!ui.section("Place")) return;
    Transform place = node.place;
    const bool moved = ui.drag("Position", place.translation, 0.05f);
    const bool turned = m_angles.edit(ui, "Rotation", place.rotation);
    const bool scaled = ui.drag("Scale", place.scale, 0.01f);
    if (!moved && !turned && !scaled) return;
    // The others get the part that has changed
    const Transform before = node.place;
    for (const NodeId id : work.selection()) {
        Node& changed = work.document.edit(id);
        for (u32 axis = 0; axis < 3; ++axis) {
            if (place.translation[axis] != before.translation[axis]) changed.place.translation[axis] = place.translation[axis];
            if (place.scale[axis] != before.scale[axis] && place.scale[axis] != 0.0f) changed.place.scale[axis] = place.scale[axis];
        }
        if (turned) changed.place.rotation = place.rotation;
        changed.placed = true;
    }
    work.document.commit(moved ? "Position" : turned ? "Rotation" : "Scale", mergeKey(work.primary(), "", moved ? "position" : turned ? "rotation" : "scale"));
}

void InspectorPanel::component(ui::Context& ui, Workspace& work, NodeId id, StringView typeName, bool ofPrefab) {
    const ComponentTypes::Type* type = work.types().find(typeName);
    const Node& node = *work.document.find(id);
    const NodeComponent* own = node.component(typeName);
    ui.pushId(typeName);
    const bool open = ui.section(ofPrefab && own ? String::format("%s (changed)##%s", niceName(typeName).cStr(), String(typeName).cStr()) : niceName(typeName));
    bool gone = false;
    const NodeId one[] = {id};
    if (ui.beginContextMenu("component")) {
        if (ui.menuItem("Remove")) {
            Array<NodeId> having;
            for (const NodeId s : work.selection()) {
                if (work.document.find(s)->component(typeName) || !work.view.usualComponent(s, typeName).empty()) having.push(s);
            }
            work.removeComponent(having, typeName);
            gone = true;
        }
        if (ofPrefab && own && ui.menuItem("As in the prefab")) {
            work.setComponent(one, typeName, "{}", "As in the prefab");
            gone = true;
        }
        if (!gone && ui.menuItem("As new")) {
            work.setComponent(one, typeName, "{}", "Reset");
            gone = true;
        }
        if (!gone && ui.menuItem("Copy")) {
            m_copiedType = typeName;
            m_copied = own ? own->json : work.view.usualComponent(id, typeName);
        }
        if (!gone && !m_copied.empty() && m_copiedType == typeName && ui.menuItem("Paste")) {
            work.setComponent(work.selection(), typeName, m_copied, String::format("Paste %s", m_copiedType.cStr()));
            gone = true;
        }
        if (!gone && ui.menuItem("Edit as text")) {
            m_textNode = id;
            m_textType = typeName;
            m_text.clear();
            m_textError.clear();
            JsonDocument json;
            if (json.parse(own ? own->json.view() : StringView("{}"))) {
                JsonWriter writer(m_text, true);
                writeJson(writer, json.root());
            }
            m_openText = true;
        }
        ui.endPopup();
    }
    if (open && !gone && type) {
        const String usual = work.view.usualComponent(id, typeName);
        ComponentValue value(*type, own ? own->json.view() : StringView("{}"), work.document, &work.engine().assets(), usual);
        const bool script = typeName == "Script";
        Path path;
        bool changed = false;
        const auto keep = [&](const FieldRef& f) {
            // All objects that have it get this member
            for (const NodeId other : work.selection()) {
                const Node* n = work.document.find(other);
                const NodeComponent* theirs = n->component(typeName);
                const String base = work.view.usualComponent(other, typeName);
                if (other == id || (!theirs && base.empty())) continue;
                ComponentValue there(*type, theirs ? theirs->json.view() : StringView("{}"), work.document, &work.engine().assets(), base);
                Assign to(path, f);
                there.visit(to);
                const String text = there.text();
                Node& edited = work.document.edit(other);
                if (text == "{}" && !base.empty()) edited.removeComponent(typeName);
                else edited.setComponent(typeName, text);
            }
        };
        Fields fields(ui, work, m_angles, m_assetFilter, value, script, keep);
        const auto change = [&](const FieldRef& f) {
            path = fields.path;
            keep(f);
        };
        fields.onChange = change;
        value.visit(fields);
        changed = fields.changed;
        if (script) scriptProperties(ui, work, value, changed);
        if (changed) {
            const String text = value.text();
            work.setComponent(one, typeName, text, String::format("Change %s", niceName(typeName).cStr()), mergeKey(id, typeName, fields.changedPath.member));
        }
    }
    ui.popId();
}

// What the program does not know stays in the file, and can be changed there.
void InspectorPanel::unknown(ui::Context& ui, Workspace& work, NodeId id, const NodeComponent& component) {
    const String type = component.type;
    ui.pushId(type);
    if (ui.section(type)) {
        ui.label("This program does not know it", ui.style().warning);
        if (ui.button("Remove")) {
            const NodeId nodes[] = {id};
            work.removeComponent(nodes, type);
        }
    }
    ui.popId();
}

// prop speed = 90      # what the script says; the component only has what is different
void InspectorPanel::scriptProperties(ui::Context& ui, Workspace& work, ComponentValue& value, bool& changed) {
    runtime::Script& script = value.as<runtime::Script>();
    const runtime::ScriptFile* file = script.script.get();
    if (!file) return;
    if (m_script != script.script.path() || m_scriptVersion != script.script.version()) {
        m_script = script.script.path();
        m_scriptVersion = script.script.version();
        m_properties.clear();
        String text;
        platform::readTextFile(platform::pathJoin(work.folder(), m_script).cStr(), text);
        for (const script::Compiled::Global& global : file->code.globals) {
            if (global.kind != script::Compiled::GlobalKind::Property) continue;
            Property& property = m_properties.emplace();
            property.name = global.name;
            // The text behind "=" on its line, if that is a plain value
            StringView rest = text;
            for (u32 line = 1; line < global.line && !rest.empty(); ++line) {
                const usize end = rest.find("\n");
                rest = end == StringView::kNotFound ? StringView() : rest.substr(end + 1);
            }
            const usize end = rest.find("\n"), equals = rest.substr(0, end == StringView::kNotFound ? rest.size() : end).find("=");
            if (equals == StringView::kNotFound) continue;
            StringView source = rest.substr(equals + 1, (end == StringView::kNotFound ? rest.size() : end) - equals - 1);
            JsonDocument json;
            // Without what follows it, such as a comment
            for (usize size = source.size(); size > 0; --size) {
                if (!json.parse(source.substr(0, size))) continue;
                const JsonValue& v = json.root();
                if (v.isBool()) property.value = Data::of(v.asBool());
                else if (v.isNumber()) property.value = Data::of(v.asNumber());
                else if (v.isString()) property.value = Data::of(v.asString());
                break;
            }
        }
    }
    if (m_properties.empty() || !ui.beginTree("Properties", true)) return;
    const auto nothing = [](const FieldRef&) {};
    Fields fields(ui, work, m_angles, m_assetFilter, value, false, nothing);
    for (const Property& property : m_properties) {
        const Data* own = script.properties.find(property.name);
        Data now = own ? *own : property.value;
        if (!fields.data(String::format("%s##%s", niceName(property.name).cStr(), property.name.cStr()), now)) continue;
        script.properties.set(property.name, move(now));
        changed = true;
    }
    ui.endTree();
}

void InspectorPanel::addMenu(ui::Context& ui, Workspace& work, NodeId id) {
    ui.space(4.0f);
    if (ui.button("Add a component")) {
        m_filter.clear();
        ui.openPopupBelow("add", ui.lastRect().width());
        ui.focusNext();
    }
    if (!ui.beginPopup("add")) return;
    ui.textField("##find", m_filter, "Find");
    const bool first = ui.submitted();
    const auto fits = [&](StringView name) {
        const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
        const StringView part = m_filter;
        for (usize at = 0; at + part.size() <= name.size(); ++at) {
            usize same = 0;
            while (same < part.size() && lower(name[at + same]) == lower(part[same])) ++same;
            if (same == part.size()) return true;
        }
        return false;
    };
    ui.beginScroll("types", 300.0f);
    bool done = false;
    const Node& node = *work.document.find(id);
    if (fits("Collider that fits") && !node.component("Collider") && !node.component("ColliderAsset") && ui.selectable("Collider that fits")) {
        if (!work.addFittingCollider(id)) work.say("There is nothing to see that it could fit");
        done = true;
    }
    for (const auto& type : work.types().all()) {
        if (done || !fits(type->name) || node.component(type->name) || !work.view.usualComponent(id, type->name).empty()) continue;
        if (!ui.selectable(type->name) && !first) continue;
        Array<NodeId> without;
        for (const NodeId s : work.selection()) {
            if (!work.document.find(s)->component(type->name) && work.view.usualComponent(s, type->name).empty()) without.push(s);
        }
        work.setComponent(without, type->name, "{}", String::format("Add %s", type->name.cStr()));
        done = true;
    }
    ui.endScroll();
    if (done) ui.closePopup();
    ui.endPopup();
}

void InspectorPanel::textEditor(ui::Context& ui, Workspace& work) {
    if (m_openText) {
        m_openText = false;
        ui.openPopup("Component as text");
    }
    if (!ui.beginModal("Component as text", 520.0f)) return;
    ui.label(m_textType);
    ui.textArea("##text", m_text, 260.0f);
    if (!m_textError.empty()) ui.label(m_textError, ui.style().error);
    ui.row(2);
    if (ui.primaryButton("Apply")) {
        JsonDocument json;
        if (!json.parse(m_text) || !json.root().isObject()) {
            m_textError = json.error().message ? String::format("Line %u: %s", json.error().line, json.error().message) : String("It has to be an object: {...}");
        } else {
            String text;
            JsonWriter writer(text);
            writeJson(writer, json.root());
            const NodeId nodes[] = {m_textNode};
            if (work.document.find(m_textNode)) work.setComponent(nodes, m_textType, text, String::format("Change %s", m_textType.cStr()));
            ui.closePopup();
        }
    }
    if (ui.button("Cancel")) ui.closePopup();
    ui.endPopup();
}

void InspectorPanel::draw(ui::Context& ui, Workspace& work) {
    if (!ui.beginWindow("Inspector", {.size = {340, 520}})) return ui.endWindow();
    const NodeId id = work.primary();
    const Node* node = work.document.find(id);
    if (!node) {
        ui.label("Nothing is selected", ui.style().textDim);
        return ui.endWindow();
    }
    ui.pushId(static_cast<u64>(id));
    ui.beginScroll("members");
    if (work.selection().size() > 1) {
        ui.labelFormat("%u objects: changes are for all of them", work.selection().size());
    }
    m_name = node->name;
    if (ui.textField("Name", m_name) && !m_name.empty()) {
        work.document.edit(id).name = m_name;
        work.document.commit("Rename", mergeKey(id, "", "name"));
    }
    if (!node->prefab.empty()) ui.value("Prefab", platform::pathFileName(node->prefab)), ui.tooltip(node->prefab);
    for (const String& problem : work.view.problems(id)) ui.paragraph(problem);

    place(ui, work, *work.document.find(id));
    Array<String> types; // copies: what is drawn may change the node
    Array<StringView> inPrefab;
    work.view.prefabComponents(id, inPrefab);
    for (const StringView type : inPrefab) types.push(String(type));
    const u32 fromPrefab = types.size();
    for (const NodeComponent& c : work.document.find(id)->components) {
        bool there = false;
        for (const String& t : types) there = there || t == c.type;
        if (!there) types.push(c.type);
    }
    for (u32 i = 0; i < types.size() && work.document.find(id); ++i) {
        const Node& now = *work.document.find(id);
        bool removed = false;
        for (const String& r : now.removed) removed = removed || r == types[i];
        if (removed) continue;
        if (work.types().find(types[i])) component(ui, work, id, types[i], i < fromPrefab);
        else if (const NodeComponent* c = now.component(types[i])) unknown(ui, work, id, *c);
    }
    if (work.document.find(id)) addMenu(ui, work, id);
    ui.endScroll();
    textEditor(ui, work);
    ui.popId();
    ui.endWindow();
}

} // namespace nt::editor
