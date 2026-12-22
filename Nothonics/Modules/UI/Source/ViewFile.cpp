#include <Nothonics/Core/Number.h>
#include <Nothonics/Math/MathReflection.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/UI/View.h>

// Views from JSON: see View.h.

namespace nt::ui {

namespace {

constexpr u32 kMaxDepth = 60;

struct Reader {
    // The first problem, with the key it is about
    const char* problem = nullptr;
    String key;
};
Reader* gReader = nullptr; // of the load() that runs

void complain(const char* problem, StringView key) {
    if (!gReader || gReader->problem) return;
    gReader->problem = problem;
    gReader->key = key;
}

f32 number(const JsonValue& v, StringView key, f32 fallback) {
    if (!v.isNumber()) {
        complain("a number is expected", key);
        return fallback;
    }
    return static_cast<f32>(clamp(v.asNumber(), -1e6, 1e6));
}

bool boolean(const JsonValue& v, StringView key) {
    if (!v.isBool()) complain("true or false is expected", key);
    return v.asBool();
}

Vec2 vector(const JsonValue& v, StringView key) {
    if (v.isNumber()) return Vec2{number(v, key, 0.0f)};
    if (v.size() != 2) {
        complain("two numbers are expected", key);
        return {};
    }
    return {number(v[0u], key, 0.0f), number(v[1u], key, 0.0f)};
}

Vec4 edges(const JsonValue& v, StringView key) {
    if (v.isNumber()) return Vec4{number(v, key, 0.0f)};
    if (v.size() == 2) {
        const Vec2 two = vector(v, key);
        return {two.x, two.y, two.x, two.y};
    }
    if (v.size() != 4) {
        complain("one, two or four numbers are expected", key);
        return {};
    }
    return {number(v[0u], key, 0.0f), number(v[1u], key, 0.0f), number(v[2u], key, 0.0f), number(v[3u], key, 0.0f)};
}

Color color(const JsonValue& v, StringView key) {
    const StringView text = v.asString();
    u32 bits = 0;
    if ((text.size() == 7 || text.size() == 9) && text[0] == '#' && parseU32(text.substr(1, text.size() - 1), bits, 16)) {
        return text.size() == 7 ? Color::hex(bits) : Color::hex(bits >> 8, static_cast<u8>(bits));
    }
    complain("a color like \"#FF8800\" is expected", key);
    return {};
}

Length lengthOf(const JsonValue& v, StringView key) {
    if (v.isNumber()) return Length(number(v, key, 0.0f));
    const StringView text = v.asString();
    f32 value = 1.0f;
    if (text == "fit") return Length::fit();
    if (text == "grow" || (text.startsWith("grow ") && parseF32(text.substr(5, text.size() - 5), value))) return Length::grow(value);
    if (text.size() > 1 && text[text.size() - 1] == '%' && parseF32(text.substr(0, text.size() - 1), value)) return Length::part(value * 0.01f);
    complain("a length is expected: a number, \"50%\", \"fit\" or \"grow\"", key);
    return {};
}

Align alignOf(const JsonValue& v, StringView key) {
    constexpr StringView kNames[] = {"start", "center", "end", "stretch", "spread"};
    for (u32 i = 0; i < 5; ++i) {
        if (v.asString() == kNames[i]) return static_cast<Align>(i);
    }
    complain("start, center, end, stretch or spread is expected", key);
    return Align::Start;
}

Ease easeOf(const JsonValue& v, StringView key) {
    for (const EnumValue& e : typeOf<Ease>().enumValues) {
        if (e.name == v.asString()) return static_cast<Ease>(e.value);
    }
    complain("the name of an easing is expected, such as \"CubicOut\"", key);
    return Ease::Linear;
}

void readLook(const JsonMember& m, Look& look, bool& known) {
    const StringView k = m.key;
    const JsonValue& v = m.value;
    if (k == "fill") look.fill = color(v, k);
    else if (k == "fillBottom") look.fillBottom = color(v, k);
    else if (k == "border") look.border = color(v, k);
    else if (k == "borderWidth") look.borderWidth = number(v, k, 0.0f);
    else if (k == "radius") look.radius = number(v, k, 0.0f);
    else if (k == "shadow") look.shadow = number(v, k, 0.0f);
    else if (k == "shadowColor") look.shadowColor = color(v, k);
    else if (k == "textColor") look.text = color(v, k);
    else if (k == "tint") look.tint = color(v, k);
    else if (k == "opacity") look.opacity = number(v, k, 1.0f);
    else if (k == "scale") look.scale = number(v, k, 1.0f);
    else if (k == "offset") look.offset = vector(v, k);
    else known = false;
}

void readChange(const JsonValue& json, LookChange& c) {
    for (const JsonMember& m : json.members()) {
        const StringView k = m.key;
        const JsonValue& v = m.value;
        if (k == "fill") c.fill = color(v, k);
        else if (k == "fillBottom") c.fillBottom = color(v, k);
        else if (k == "border") c.border = color(v, k);
        else if (k == "textColor") c.text = color(v, k);
        else if (k == "tint") c.tint = color(v, k);
        else if (k == "borderWidth") c.borderWidth = number(v, k, 0.0f);
        else if (k == "opacity") c.opacity = number(v, k, 1.0f);
        else if (k == "scale") c.scale = number(v, k, 1.0f);
        else if (k == "shadow") c.shadow = number(v, k, 0.0f);
        else if (k == "offset") c.offset = vector(v, k);
        else complain("no such property of a state", k);
    }
}

void readAppear(const JsonValue& json, Appear& a) {
    for (const JsonMember& m : json.members()) {
        const StringView k = m.key;
        const JsonValue& v = m.value;
        if (k == "seconds") a.seconds = max(number(v, k, 0.0f), 0.0f);
        else if (k == "delay") a.delay = max(number(v, k, 0.0f), 0.0f);
        else if (k == "ease") a.ease = easeOf(v, k);
        else if (k == "opacity") a.opacity = number(v, k, 0.0f);
        else if (k == "scale") a.scale = number(v, k, 1.0f);
        else if (k == "offset") a.offset = vector(v, k);
        else complain("no such property of \"appear\"", k);
    }
}

} // namespace

void View::apply(const JsonValue& json, ElementDesc& d, LookChange (&changes)[5], u8& changed, u32 depth) const {
    if (depth > 8) {
        complain("styles that use each other", "style");
        return;
    }
    // Styles first, whatever the order in the file
    if (const JsonValue* style = json.find("style")) {
        const StringView names = style->asString();
        for (usize at = 0; at < names.size();) {
            usize end = at;
            while (end < names.size() && names[end] != ' ') ++end;
            const StringView name = names.substr(at, end - at);
            at = end + 1;
            if (name.empty()) continue;
            const JsonValue& found = m_file->root()["styles"][name];
            if (found.isObject()) apply(found, d, changes, changed, depth + 1);
            else complain("there is no style", name);
        }
    }
    constexpr StringView kStates[] = {"checked", "focused", "hovered", "pressed", "disabled"};
    for (const JsonMember& m : json.members()) {
        const StringView k = m.key;
        const JsonValue& v = m.value;
        bool state = false;
        for (u32 s = 0; s < 5; ++s) {
            if (k != kStates[s] || !v.isObject()) continue;
            readChange(v, changes[s]);
            changed |= static_cast<u8>(1u << s);
            state = true;
        }
        if (state || k == "style" || k == "children") continue;
        bool known = true;
        readLook(m, d.look, known);
        if (known) continue;
        if (k == "id") d.id = v.asString();
        else if (k == "flow") {
            if (v.asString() == "row") d.flow = Flow::Row;
            else if (v.asString() == "stack") d.flow = Flow::Stack;
            else if (v.asString() == "column") d.flow = Flow::Column;
            else complain("column, row or stack is expected", k);
        }
        else if (k == "width") d.width = lengthOf(v, k);
        else if (k == "height") d.height = lengthOf(v, k);
        else if (k == "least") d.least = vector(v, k);
        else if (k == "most") d.most = vector(v, k);
        else if (k == "padding") d.padding = edges(v, k);
        else if (k == "margin") d.margin = edges(v, k);
        else if (k == "gap") d.gap = number(v, k, 0.0f);
        else if (k == "align") d.align = alignOf(v, k);
        else if (k == "across") d.across = alignOf(v, k);
        else if (k == "wrap") d.wrap = boolean(v, k);
        else if (k == "anchor") d.anchor = vector(v, k);
        else if (k == "clip") d.clip = boolean(v, k);
        else if (k == "scroll") d.scroll = boolean(v, k);
        else if (k == "visible") d.visible = boolean(v, k);
        else if (k == "transition") d.transition = number(v, k, 0.0f);
        else if (k == "glide") d.glide = number(v, k, 0.0f);
        else if (k == "appear") readAppear(v, d.appear);
        else if (k == "text") d.text = v.asString();
        else if (k == "textSize") d.textSize = clamp(number(v, k, 16.0f), 1.0f, 1000.0f);
        else if (k == "bold") d.bold = boolean(v, k);
        else if (k == "textAlign") d.textAlign = alignOf(v, k);
        else if (k == "image") {
            bool found = false;
            for (const Image& i : m_images) {
                if (i.name != v.asString()) continue;
                d.image = i.image;
                if (d.imageSize.x <= 0.0f) d.imageSize = i.size;
                found = true;
            }
            if (!found) complain("no image has been given the name", v.asString());
        }
        else if (k == "imageSize") d.imageSize = vector(v, k);
        else if (k == "slice") d.slice = edges(v, k);
        else if (k == "bar") d.bar = color(v, k);
        else if (k == "barBottom") d.barBottom = color(v, k);
        else if (k == "value") d.value = number(v, k, 0.0f);
        else if (k == "button") d.button = boolean(v, k);
        else if (k == "toggle") d.toggle = boolean(v, k);
        else if (k == "slider") d.slider = boolean(v, k);
        else if (k == "steps") d.steps = static_cast<u32>(clamp(number(v, k, 0.0f), 0.0f, 10000.0f));
        else if (k == "blocks") d.blocks = boolean(v, k);
        else if (k == "modal") d.modal = boolean(v, k);
        else if (k == "disabled") d.disabled = boolean(v, k);
        else if (k == "checked") d.checked = boolean(v, k);
        else complain("there is no property", k);
    }
}

ElementId View::build(const JsonValue& json, ElementId parent, u32 depth) {
    if (!json.isObject() || depth > kMaxDepth) {
        complain("an element is expected", "children");
        return 0;
    }
    ElementDesc desc;
    LookChange changes[5];
    u8 changed = 0;
    apply(json, desc, changes, changed, 0);
    const ElementId id = add(parent, desc);
    Element* e = get(id);
    if (!e) return 0;
    for (u32 s = 0; s < 5; ++s) e->changes[s] = changes[s];
    e->changed = changed;
    e->shown = e->target = targetLook(static_cast<u32>(id));
    if (const JsonValue* children = json.find("children")) {
        if (!children->isArray()) complain("a list is expected", "children");
        for (const JsonValue& child : children->items()) build(child, id, depth + 1);
    }
    return id;
}

bool View::load(StringView json, String* error) {
    UniquePtr<JsonDocument> file = makeUnique<JsonDocument>();
    if (!file->parse(json)) {
        if (error) *error = String::format("line %u: %s", file->error().line, file->error().message);
        return false;
    }
    if (!file->root()["root"].isObject()) {
        if (error) *error = "there is no \"root\"";
        return false;
    }
    UniquePtr<JsonDocument> before = move(m_file);
    m_file = move(file);
    Reader reader;
    gReader = &reader;
    // Beside the old one first
    const u32 old = m_elements[0].children.size();
    const ElementId loaded = build(m_file->root()["root"], root(), 0);
    // The templates too must be right
    for (const JsonMember& m : m_file->root()["templates"].members()) {
        const ElementId trial = build(m.value, root(), 0);
        if (trial != 0) removeNow(static_cast<u32>(trial));
    }
    gReader = nullptr;
    if (reader.problem) {
        if (loaded != 0) removeNow(static_cast<u32>(loaded));
        m_file = move(before);
        if (error) *error = String::format("%s: %s", reader.key.cStr(), reader.problem);
        return false;
    }
    for (u32 i = 0; i < old; ++i) removeNow(m_elements[0].children[0]);
    // The outermost element is the screen unless it says otherwise
    Element& e = *get(loaded);
    const JsonValue& description = m_file->root()["root"];
    if (!description.find("width")) e.desc.width = Length::grow();
    if (!description.find("height")) e.desc.height = Length::grow();
    return true;
}

ElementId View::create(StringView templateName, ElementId parent) {
    if (!m_file) return 0;
    const JsonValue& found = m_file->root()["templates"][templateName];
    return found.isObject() ? build(found, parent, 0) : 0;
}

} // namespace nt::ui
