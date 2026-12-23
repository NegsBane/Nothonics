#include <Nothonics/Core/AssetText.h>
#include <Nothonics/Editor/LayoutFile.h>

namespace nt::editor {

namespace {

constexpr u32 kMaxDepth = 64; // as in ui::View

// Lists of numbers on one line
void writeValue(JsonWriter& w, const JsonValue& v) {
    if (v.isArray()) {
        bool plain = true;
        for (const JsonValue& item : v.items()) plain = plain && !item.isArray() && !item.isObject();
        w.beginArray(plain);
        for (const JsonValue& item : v.items()) writeValue(w, item);
        w.endArray();
    } else if (v.isObject()) {
        w.beginObject();
        for (const JsonMember& m : v.members()) {
            w.key(m.key);
            writeValue(w, m.value);
        }
        w.endObject();
    } else {
        writeJson(w, v);
    }
}
void writeText(JsonWriter& w, const String& json) {
    JsonDocument document;
    if (document.parse(json)) writeValue(w, document.root());
    else w.null();
}
String textOf(const JsonValue& v) {
    String text;
    JsonWriter w(text);
    writeValue(w, v);
    return text;
}

bool readElement(const JsonValue& json, LayoutElement& e, u32 depth) {
    if (!json.isObject() || depth > kMaxDepth) return false;
    for (const JsonMember& m : json.members()) {
        if (m.key != "children") {
            e.set(m.key, textOf(m.value));
            continue;
        }
        if (!m.value.isArray()) return false;
        for (const JsonValue& child : m.value.items()) {
            if (!readElement(child, e.children.emplace(), depth + 1)) return false;
        }
    }
    return true;
}
void writeElement(JsonWriter& w, const LayoutElement& e) {
    w.beginObject();
    for (const LayoutProperty& p : e.properties) {
        w.key(p.key);
        writeText(w, p.value);
    }
    if (!e.children.empty()) {
        w.key("children").beginArray();
        for (const LayoutElement& child : e.children) writeElement(w, child);
        w.endArray();
    }
    w.endObject();
}

} // namespace

const String* LayoutElement::find(StringView key) const {
    for (const LayoutProperty& p : properties) {
        if (p.key == key) return &p.value;
    }
    return nullptr;
}

void LayoutElement::set(StringView key, StringView json) {
    for (u32 i = 0; i < properties.size(); ++i) {
        if (properties[i].key != key) continue;
        if (json.empty()) properties.removeAt(i);
        else properties[i].value = json;
        return;
    }
    if (!json.empty()) properties.push({String(key), String(json)});
}

String LayoutElement::find(StringView group, StringView key) const {
    if (group.empty()) {
        const String* const own = find(key);
        return own ? *own : String();
    }
    const String* const object = find(group);
    JsonDocument document;
    if (!object || !document.parse(*object)) return {};
    const JsonValue* const value = document.root().find(key);
    return value ? textOf(*value) : String();
}

void LayoutElement::set(StringView group, StringView key, StringView json) {
    if (group.empty()) return set(key, json);
    LayoutElement members;
    JsonDocument document;
    if (const String* const object = find(group); object && document.parse(*object)) {
        for (const JsonMember& m : document.root().members()) members.set(m.key, textOf(m.value));
    }
    members.set(key, json);
    String text;
    if (!members.properties.empty()) {
        JsonWriter w(text);
        writeElement(w, members);
    }
    set(group, text);
}

String LayoutElement::text(StringView key) const {
    const String* const json = find(key);
    JsonDocument document;
    return json && document.parse(*json) ? String(document.root().asString()) : String();
}

u32 LayoutElement::count() const {
    u32 all = 1;
    for (const LayoutElement& child : children) all += child.count();
    return all;
}

const LayoutElement* LayoutFile::style(StringView name) const {
    for (const LayoutNamed& s : styles) {
        if (s.name == name) return &s.element;
    }
    return nullptr;
}

String LayoutFile::valueOf(const LayoutElement& element, StringView group, StringView key, u32 depth) const {
    if (String own = element.find(group, key); !own.empty()) return own;
    if (depth > 8) return {};
    // The last style that has it
    const String names = element.text("style");
    String found;
    for (u32 at = 0; at < names.size();) {
        u32 end = at;
        while (end < names.size() && names[end] != ' ') ++end;
        if (const LayoutElement* const used = style(names.view().substr(at, end - at)); used) {
            if (String value = valueOf(*used, group, key, depth + 1); !value.empty()) found = move(value);
        }
        at = end + 1;
    }
    return found;
}

bool readLayoutFile(Span<const u8> file, LayoutFile& layout, String* error) {
    JsonDocument document;
    if (!parseAssetText(file, document, error)) return false;
    layout = LayoutFile{};
    const auto fail = [&](const char* message) {
        if (error) *error = message;
        return false;
    };
    for (const JsonMember& m : document.root().members()) {
        if (m.key == "root") {
            if (!readElement(m.value, layout.root, 0)) return fail("\"root\" is an element, with a list of \"children\"");
        } else if (m.key == "styles" || m.key == "templates") {
            for (const JsonMember& named : m.value.members()) {
                LayoutNamed& n = (m.key == "styles" ? layout.styles : layout.templates).emplace();
                n.name = named.key;
                if (!readElement(named.value, n.element, 0)) return fail("styles and templates are elements by their names");
            }
        } else if (m.key == "images") {
            for (const JsonMember& image : m.value.members()) layout.images.push({String(image.key), textOf(image.value)});
        } else {
            layout.others.push({String(m.key), textOf(m.value)});
        }
    }
    return document.root().find("root") ? true : fail("there is no \"root\"");
}

void writeLayoutFile(const LayoutFile& layout, String& text) {
    JsonWriter w(text, true);
    w.beginObject();
    for (const LayoutProperty& p : layout.others) {
        w.key(p.key);
        writeText(w, p.value);
    }
    if (!layout.images.empty()) {
        w.key("images").beginObject();
        for (const LayoutProperty& p : layout.images) {
            w.key(p.key);
            writeText(w, p.value);
        }
        w.endObject();
    }
    const auto named = [&](const char* key, const Array<LayoutNamed>& list) {
        if (list.empty()) return;
        w.key(key).beginObject();
        for (const LayoutNamed& n : list) {
            w.key(n.name);
            writeElement(w, n.element);
        }
        w.endObject();
    };
    named("styles", layout.styles);
    named("templates", layout.templates);
    w.key("root");
    writeElement(w, layout.root);
    w.endObject();
    text += "\n";
}

void writeLayoutElement(const LayoutElement& element, String& text) {
    JsonWriter w(text, true);
    writeElement(w, element);
}
bool readLayoutElement(StringView text, LayoutElement& element) {
    JsonDocument document;
    return document.parse(text) && readElement(document.root(), element, 0);
}

String jsonOf(StringView text) {
    String json;
    JsonWriter(json).string(text);
    return json;
}
String jsonOf(f32 number) {
    String json;
    JsonWriter(json).number(number);
    return json;
}
String jsonOf(bool value) { return String(value ? "true" : "false"); }
String jsonOf(Span<const f32> numbers) {
    String json;
    JsonWriter w(json);
    w.beginArray(true);
    for (const f32 n : numbers) w.number(n);
    w.endArray();
    return json;
}

} // namespace nt::editor
