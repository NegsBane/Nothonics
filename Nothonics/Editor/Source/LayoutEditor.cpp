#include <Nothonics/Core/AssetText.h>
#include <Nothonics/Core/Number.h>
#include <Nothonics/Editor/LayoutEditor.h>
#include <Nothonics/Math/MathReflection.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Platform/Window.h>

namespace nt::editor {

using platform::Key;
using ui::ElementId;
using ui::Flow;
using ui::Rect;
using Path = LayoutEditor::Path;

static constexpr u64 kMerge = 0x4C61796F00000000ull;
static constexpr StringView kDragElement = "element";
static constexpr StringView kPictures = ".png .jpg .jpeg .tga .bmp .dds .ktx2";

// --- What there is ----------------------------------------------------------------------------------------------------------------

Span<const LayoutScreen> layoutScreens() {
    static constexpr LayoutScreen screens[] = {
        {"Full HD (1920 x 1080)", 1920, 1080, 1},  {"HD (1280 x 720)", 1280, 720, 1},    {"4K (3840 x 2160)", 3840, 2160, 2},
        {"Ultra wide (2560 x 1080)", 2560, 1080, 1}, {"Laptop (1920 x 1200)", 1920, 1200, 1}, {"Tablet (2048 x 1536)", 2048, 1536, 2},
        {"Phone, lying (2532 x 1170)", 2532, 1170, 3}, {"Phone, upright (1170 x 2532)", 1170, 2532, 3},
    };
    return screens;
}

String newLayout() {
    return R"({
  "styles": {
    "title": {"text": "Title", "textSize": 56, "bold": true, "textAlign": "center"},
    "button": {
      "button": true, "padding": [28, 12], "fill": "#2C3550", "border": "#4A5678", "borderWidth": 1, "radius": 8,
      "textSize": 22, "textAlign": "center", "textColor": "#E8ECF6",
      "hovered": {"fill": "#4F8CFF", "scale": 1.04}, "focused": {"border": "#FFC857"}, "pressed": {"scale": 0.97}, "disabled": {"opacity": 0.4}
    }
  },
  "root": {
    "flow": "stack", "fill": "#0B1020C0",
    "children": [
      {"flow": "column", "width": 340, "gap": 14, "anchor": [0.5, 0.5], "children": [
        {"style": "title", "id": "title", "text": "My game", "margin": [0, 0, 0, 24]},
        {"style": "button", "id": "start", "text": "Start"},
        {"style": "button", "id": "options", "text": "Options"},
        {"style": "button", "id": "quit", "text": "Quit"}
      ]}
    ]
  }
}
)";
}

struct Preset {
    const char* name;
    const char* style; // that is used if the file has one with this name
    const char* json;
};
static constexpr Preset kPresets[] = {
    {"Text", nullptr, R"({"text": "Text"})"},
    {"Button", "button", R"({"button": true, "text": "Button", "padding": [24, 10], "fill": "#323848", "radius": 6, "textAlign": "center", "hovered": {"fill": "#4F8CFF"}, "pressed": {"scale": 0.97}, "disabled": {"opacity": 0.4}})"},
    {"Picture", nullptr, R"({"width": 128, "height": 128, "fill": "#808A9C40"})"},
    {"Bar", "bar", R"({"width": 220, "height": 16, "fill": "#0A0D14C0", "bar": "#4FC36B", "radius": 8, "value": 0.7})"},
    {"Slider", "slider", R"({"slider": true, "width": 240, "height": 20, "fill": "#0A0D14C0", "bar": "#4F8CFF", "radius": 10, "value": 0.5, "focused": {"border": "#FFC857", "borderWidth": 2}})"},
    {"Check box", "check", R"({"toggle": true, "width": 28, "height": 28, "fill": "#0A0D14C0", "border": "#8A93A8", "borderWidth": 2, "radius": 6, "checked": {"fill": "#4F8CFF"}})"},
    {"Panel", "panel", R"({"flow": "column", "padding": [20, 16], "gap": 10, "fill": "#161B29E0", "border": "#3D4458", "borderWidth": 1, "radius": 10})"},
    {"Column", nullptr, R"({"flow": "column", "gap": 10})"},
    {"Row", nullptr, R"({"flow": "row", "gap": 10})"},
    {"Stack", nullptr, R"({"flow": "stack", "width": 300, "height": 200})"},
    {"Scrolling list", nullptr, R"({"flow": "column", "gap": 4, "width": 300, "height": 240, "scroll": true})"},
    {"Empty room", nullptr, R"({"width": "grow", "height": "grow"})"},
};
Span<const char* const> LayoutEditor::presets() {
    static constexpr u32 kCount = sizeof(kPresets) / sizeof(kPresets[0]);
    static const char* names[kCount];
    for (u32 i = 0; i < kCount; ++i) names[i] = kPresets[i].name;
    return names;
}

LayoutEditor::~LayoutEditor() = default;
void LayoutEditor::dispose() { deleteObject(heapAllocator(), this); }

static u64 bytesOf(const LayoutElement& e) {
    u64 all = sizeof(LayoutElement);
    for (const LayoutProperty& p : e.properties) all += sizeof(LayoutProperty) + p.key.size() + p.value.size();
    for (const LayoutElement& child : e.children) all += bytesOf(child);
    return all;
}
u64 LayoutEditor::State::bytes() const {
    u64 all = sizeof(State) + bytesOf(root) + images.size() * sizeof(LayoutProperty);
    for (const LayoutNamed& s : styles) all += bytesOf(s.element);
    for (const LayoutNamed& t : templates) all += bytesOf(t.element);
    return all;
}

bool LayoutEditor::read(Span<const u8> file, String* error) {
    State state;
    if (!readLayoutFile(file, state, error)) return false;
    // What a game could not load is not taken here either.
    ui::View trial;
    for (const LayoutProperty& image : state.images) trial.nameImage(image.key, 1, {1, 1});
    if (!trial.load(StringView(reinterpret_cast<const char*>(file.data()), file.size()), error)) return false;
    m_history.reset(move(state));
    m_template = -1;
    m_style = -1;
    m_selected.clear();
    ++m_version;
    return true;
}

bool LayoutEditor::write(Array<u8>& file, String*) {
    String text;
    writeLayoutFile(layout(), text);
    file.resize(text.size());
    __builtin_memcpy(file.data(), text.data(), text.size());
    return true;
}

// --- Changes ------------------------------------------------------------------------------------------------------------------------

LayoutElement* LayoutEditor::element(LayoutFile& file, const Path& path) const {
    if (m_template >= 0 && static_cast<u32>(m_template) >= file.templates.size()) return nullptr;
    LayoutElement* e = &tree(file);
    for (const u32 i : path) {
        if (i >= e->children.size()) return nullptr;
        e = &e->children[i];
    }
    return e;
}
const LayoutElement* LayoutEditor::element(const Path& path) const { return element(const_cast<LayoutFile&>(static_cast<const LayoutFile&>(layout())), path); }

void LayoutEditor::changed() {
    ++m_version;
    if (m_template >= static_cast<i32>(layout().templates.size())) m_template = -1;
    if (m_style >= static_cast<i32>(layout().styles.size())) m_style = -1;
    while (!element(m_selected)) m_selected.pop();
}

void LayoutEditor::change(const LayoutFile& next, StringView label, u64 merge) {
    m_history.push(State(next), label, merge);
    changed();
}
void LayoutEditor::undo() {
    if (m_history.undo()) changed();
}
void LayoutEditor::redo() {
    if (m_history.redo()) changed();
}
void LayoutEditor::showTemplate(i32 index) {
    m_template = index < static_cast<i32>(layout().templates.size()) ? max(index, -1) : -1;
    m_selected.clear();
    ++m_version;
}
void LayoutEditor::select(const Path& path) {
    if (element(path)) m_selected = path;
}

void LayoutEditor::setProperty(StringView group, StringView key, StringView json, StringView label, u64 merge) {
    LayoutFile next = layout();
    element(next, m_selected)->set(group, key, json);
    change(next, label, merge);
}

bool LayoutEditor::isSelected(const Path& path) const {
    bool same = path.size() == m_selected.size();
    for (u32 i = 0; same && i < path.size(); ++i) same = path[i] == m_selected[i];
    return same;
}

static Path above(const Path& path) {
    Path parent = path;
    if (!parent.empty()) parent.pop();
    return parent;
}

void LayoutEditor::insert(const LayoutElement& added, StringView label) {
    LayoutFile next = layout();
    LayoutElement& chosen = *element(next, m_selected);
    bool holds = m_selected.empty() || !chosen.children.empty();
    if (!holds) {
        static constexpr StringView kFull[] = {"text", "image", "bar", "slider", "button", "toggle"};
        holds = true;
        for (const StringView key : kFull) holds = holds && layout().valueOf(chosen, {}, key).empty();
    }
    Path made = holds ? m_selected : above(m_selected);
    LayoutElement& parent = *element(next, made);
    const u32 at = holds ? parent.children.size() : m_selected.back() + 1;
    parent.children.push(LayoutElement(added));
    for (u32 i = parent.children.size() - 1; i > at; --i) swap(parent.children[i], parent.children[i - 1]);
    change(next, label);
    made.push(at);
    select(made);
}

void LayoutEditor::addPreset(u32 index) {
    if (index >= presets().size()) return;
    const Preset& preset = kPresets[index];
    LayoutElement made;
    if (!readLayoutElement(preset.json, made)) return;
    if (preset.style && layout().style(preset.style)) {
        const String text = made.text("text");
        made.properties.clear();
        made.set("style", jsonOf(StringView(preset.style)));
        if (!text.empty()) made.set("text", jsonOf(text.view()));
    }
    insert(made, "New element");
}

void LayoutEditor::removeSelected() {
    if (m_selected.empty()) return m_work.say("The outermost element is the screen itself");
    LayoutFile next = layout();
    const Path parent = above(m_selected);
    LayoutElement& from = *element(next, parent);
    const u32 at = m_selected.back();
    from.children.removeAt(at);
    const u32 left = from.children.size();
    m_selected = parent;
    if (left > 0) m_selected.push(min(at, left - 1));
    change(next, "Remove an element");
}

void LayoutEditor::duplicate() {
    if (m_selected.empty()) return;
    LayoutFile next = layout();
    LayoutElement copy = selection();
    copy.set("id", {}); // names are for one
    LayoutElement& parent = *element(next, above(m_selected));
    const u32 at = m_selected.back() + 1;
    parent.children.push(move(copy));
    for (u32 i = parent.children.size() - 1; i > at; --i) swap(parent.children[i], parent.children[i - 1]);
    change(next, "Duplicate");
    m_selected.back() = at;
}

void LayoutEditor::moveTo(const Path& from, const Path& parent, u32 index) {
    if (from.empty()) return;
    // Not into itself
    bool inside = parent.size() >= from.size();
    for (u32 i = 0; inside && i < from.size(); ++i) inside = parent[i] == from[i];
    if (inside) return m_work.say("An element cannot be in itself");
    LayoutFile next = layout();
    LayoutElement& source = *element(next, above(from));
    const u32 at = from.back();
    LayoutElement moved = move(source.children[at]);
    source.children.removeAt(at);
    // What was behind it has another number now
    Path to = parent;
    const u32 level = from.size() - 1;
    bool same = to.size() >= level;
    for (u32 i = 0; same && i < level; ++i) same = to[i] == from[i];
    if (same && to.size() == level && index > at) --index;
    if (same && to.size() > level && to[level] > at) --to[level];
    LayoutElement& target = *element(next, to);
    index = min(index, target.children.size());
    target.children.push(move(moved));
    for (u32 i = target.children.size() - 1; i > index; --i) swap(target.children[i], target.children[i - 1]);
    to.push(index);
    m_selected = to;
    change(next, "Move in the tree");
}

// Not what is only for this one: its text and place
static bool belongsToStyle(StringView key) {
    static constexpr StringView kOwn[] = {"id", "text", "style", "anchor", "margin", "image", "value", "checked", "visible", "disabled"};
    for (const StringView own : kOwn) {
        if (key == own) return false;
    }
    return true;
}

String LayoutEditor::makeStyle(StringView name) {
    if (name.empty() || layout().style(name)) return {};
    LayoutFile next = layout();
    LayoutElement& e = *element(next, m_selected);
    LayoutNamed made;
    made.name = name;
    for (u32 i = 0; i < e.properties.size();) {
        if (!belongsToStyle(e.properties[i].key)) {
            ++i;
            continue;
        }
        made.element.set(e.properties[i].key, e.properties[i].value);
        e.properties.removeAt(i);
    }
    if (made.element.properties.empty()) return {};
    String styles = e.text("style");
    if (!styles.empty()) styles += " ";
    styles += name;
    e.set("style", jsonOf(styles.view()));
    next.styles.push(move(made));
    m_style = static_cast<i32>(next.styles.size()) - 1;
    change(next, "Make a style");
    return String(name);
}

bool LayoutEditor::makeTemplate(StringView name) {
    if (name.empty() || m_template >= 0) return false;
    for (const LayoutNamed& t : layout().templates) {
        if (t.name == name) return false;
    }
    LayoutFile next = layout();
    next.templates.push({String(name), selection()});
    change(next, "Make a template");
    return true;
}

void LayoutEditor::removeTemplate() {
    if (m_template < 0) return;
    LayoutFile next = layout();
    next.templates.removeAt(static_cast<u32>(m_template));
    showTemplate(-1);
    change(next, "Remove a template");
}

// --- On the stage ---------------------------------------------------------------------------------------------------------------------

void LayoutEditor::show() {
    m_entity = m_stage.world().create(runtime::UiScreen{&m_view, 0, 1.0f, true, false});
    m_seenVersion = 0;
}

void LayoutEditor::hide() {
    if (m_stage.world().alive(m_entity)) m_stage.world().destroy(m_entity);
    m_entity = {};
    m_view.clear(m_view.root());
    m_stage.update(0.0); // which lets go of the pictures
    m_images.clear();
    m_stage.setBackdrop(true);
}

void LayoutEditor::loadImages() {
    asset::AssetManager& assets = m_stage.engine().assets();
    Array<Picture> now;
    for (const LayoutProperty& p : layout().images) {
        JsonDocument json;
        if (!json.parse(p.value)) continue;
        Picture& picture = now.emplace();
        picture.name = p.key;
        const JsonValue& v = json.root();
        picture.pixels = v["pixelArt"].asBool();
        picture.file = assetOf(v.isString() ? v.asString() : v["image"].asString());
        if (picture.pixels) picture.pixelImage = assets.load<runtime::UiPixelImage>(picture.file.view());
        else picture.image = assets.load<runtime::UiImage>(picture.file.view());
    }
    m_images = move(now);
}

void LayoutEditor::build() {
    for (const Picture& p : m_images) {
        const runtime::UiImage* const image = p.get();
        m_view.nameImage(p.name, image ? image->id : 0, image ? Vec2{static_cast<f32>(image->width), static_cast<f32>(image->height)} : Vec2{32, 32});
    }
    LayoutFile file = layout();
    if (m_template >= 0) { // in the middle of an empty screen
        LayoutElement whole;
        whole.set("flow", "\"stack\"");
        LayoutElement middle;
        middle.set("anchor", "[0.5, 0.5]");
        middle.children.push(move(file.templates[static_cast<u32>(m_template)].element));
        whole.children.push(move(middle));
        file.root = move(whole);
        file.templates.clear();
    }
    String text;
    writeLayoutFile(file, text);
    m_problem.clear();
    m_view.load(text, &m_problem);
}

ElementId LayoutEditor::idOf(const Path& path) const {
    ElementId id = m_view.child(m_view.root(), 0);
    if (m_template >= 0) id = m_view.child(m_view.child(id, 0), 0);
    for (const u32 i : path) id = i < m_view.childCount(id) ? m_view.child(id, i) : 0;
    return id;
}

Rect LayoutEditor::pictureIn(const Rect& area) const {
    const LayoutScreen& device = layoutScreens()[screen];
    const f32 border = 16.0f * view.scale;
    const Vec2 room = max(area.size() - Vec2{border * 2.0f}, Vec2{16.0f});
    const f32 scale = min(room.x / device.width, room.y / device.height);
    const Vec2 size{floor(device.width * scale), floor(device.height * scale)};
    const Vec2 at = area.center() - size * 0.5f;
    return Rect::at({floor(at.x), floor(at.y)}, size);
}
f32 LayoutEditor::pixelsPerUnit() const {
    const LayoutScreen& device = layoutScreens()[screen];
    return max(pictureIn(view.rect).width() / device.width * device.scale, 1e-3f);
}
Rect LayoutEditor::rectOf(const Path& path) const {
    const ElementId id = idOf(path);
    return id == 0 || !m_problem.empty() ? Rect{} : m_view.rect(id).moved(pictureIn(view.rect).min);
}

void LayoutEditor::update(f64) {
    u64 seen = 1;
    for (const Picture& p : m_images) seen = seen * 31 + (p.pixels ? p.pixelImage.version() : p.image.version()) * 2 + (p.get() ? 1 : 0);
    if (m_seenVersion != m_version || m_seenImages != seen) {
        if (m_seenVersion != m_version) loadImages();
        m_seenVersion = m_version;
        m_seenImages = seen;
        build();
    }
    m_view.mirrored = mirrored;
    runtime::UiScreen& shown = *m_stage.world().getMut<runtime::UiScreen>(m_entity);
    shown.scale = pixelsPerUnit();
    static constexpr LinearColor kBehind[] = {{0.02f, 0.022f, 0.03f, 1}, {0.6f, 0.62f, 0.66f, 1}, {}};
    m_stage.setBackdrop(behind == 2, kBehind[min(behind, 2u)]);
}

// --- The mouse and the keyboard ---------------------------------------------------------------------------------------------------------

platform::Event LayoutEditor::mouseEvent(platform::EventType type, Vec2 mouse) const {
    const Vec2 at = mouse - pictureIn(view.rect).min;
    platform::Event e{};
    e.type = type;
    if (type == platform::EventType::MouseMove) e.mouseMove = {static_cast<i32>(at.x), static_cast<i32>(at.y)};
    else e.mouseButton = {platform::MouseButton::Left, 0, static_cast<i32>(at.x), static_cast<i32>(at.y)};
    return e;
}

bool LayoutEditor::findAt(Vec2 mouse, Path& path) const {
    bool found = false;
    Path at;
    const auto look = [&](auto&& self, const LayoutElement& e) -> void {
        if (!m_view.visible(idOf(at))) return;
        if (rectOf(at).contains(mouse)) path = at, found = true; // later ones are in front, and inner ones too
        for (u32 i = 0; i < e.children.size(); ++i) {
            at.push(i);
            self(self, e.children[i]);
            at.pop();
        }
    };
    look(look, *element({}));
    return found;
}

Flow LayoutEditor::flowOf(const Path& path) const {
    const String flow = layout().valueOf(*element(path), {}, "flow");
    return flow == "\"stack\"" ? Flow::Stack : flow == "\"row\"" ? Flow::Row : Flow::Column;
}

LayoutEditor::Hold LayoutEditor::handleAt(Vec2 mouse) const {
    const Rect r = rectOf(m_selected);
    if (m_selected.empty() || r.empty()) return Hold::Nothing;
    const f32 reach = 7.0f * view.scale;
    if (length(mouse - r.max) < reach * 1.3f) return Hold::Corner;
    if (length(mouse - Vec2{r.max.x, r.center().y}) < reach) return Hold::Right;
    if (length(mouse - Vec2{r.center().x, r.max.y}) < reach) return Hold::Bottom;
    return Hold::Nothing;
}

void LayoutEditor::hover(Vec2 mouse) {
    m_mouse = mouse;
    if (trying) m_view.handleEvent(mouseEvent(platform::EventType::MouseMove, mouse));
}

bool LayoutEditor::press(Vec2 mouse, u8 modifiers) {
    m_mouse = m_pressed = mouse;
    m_moved = false;
    m_hold = Hold::Nothing;
    if (trying) return m_view.handleEvent(mouseEvent(platform::EventType::MouseButtonDown, mouse)), true;
    m_history.seal();
    m_before = layout();
    m_hold = handleAt(mouse);
    if (m_hold == Hold::Nothing) {
        Path found;
        if (!findAt(mouse, found)) return m_selected.clear(), true;
        if ((modifiers & platform::kModifierControl) && !found.empty()) found.pop(); // what it is in
        // One that is inside of the selected one is found by its own click, but the selected one can be dragged by all of it.
        m_selected = found;
        if (!found.empty()) m_hold = Hold::Move;
    }
    m_start = rectOf(m_selected);
    return true;
}

void LayoutEditor::moveInStack(Vec2 mouse, bool snaps) {
    const f32 unit = pixelsPerUnit();
    const Path parent = above(m_selected);
    const auto edges = [&](const LayoutElement& e, StringView key) {
        JsonDocument json;
        const String text = layout().valueOf(e, {}, key);
        Vec4 v{};
        if (text.empty() || !json.parse(text)) return v;
        const JsonValue& root = json.root();
        const auto n = [&](u32 i) { return static_cast<f32>(root[i].asNumber()); };
        if (root.isNumber()) v = Vec4{static_cast<f32>(root.asNumber())};
        else if (root.size() == 2) v = {n(0), n(1), n(0), n(1)};
        else if (root.size() == 4) v = {n(0), n(1), n(2), n(3)};
        return v;
    };
    const Vec4 pad = edges(*element(parent), "padding") * unit;
    const Rect outer = rectOf(parent), inner{outer.min + Vec2{pad.x, pad.y}, outer.max - Vec2{pad.z, pad.w}};
    const Vec2 size = m_start.size(), at = m_start.min + (mouse - m_pressed);
    Vec2 anchor;
    Vec4 margin;
    for (u32 axis = 0; axis < 2; ++axis) {
        const f32 room = inner.size()[axis], middle = (at[axis] + size[axis] * 0.5f - inner.min[axis]) / max(room, 1.0f);
        const auto units = [&](f32 pixels) { return snaps && abs(pixels) < 6.0f * view.scale ? 0.0f : max(floor(pixels / unit + 0.5f), 0.0f); };
        const bool flipped = mirrored && axis == 0;
        f32 &before = margin[axis], &after = margin[axis + 2];
        const f32 low = units(flipped ? inner.max[axis] - at[axis] - size[axis] : at[axis] - inner.min[axis]);
        const f32 high = units(flipped ? at[axis] - inner.min[axis] : inner.max[axis] - at[axis] - size[axis]);
        const f32 where = flipped ? 1.0f - middle : middle;
        if (where < 1.0f / 3.0f) {
            anchor[axis] = 0.0f, before = low;
        } else if (where > 2.0f / 3.0f) {
            anchor[axis] = 1.0f, after = high;
        } else {
            anchor[axis] = 0.5f;
            const f32 off = (where - 0.5f) * room * 2.0f;
            before = units(max(off, 0.0f)), after = units(max(-off, 0.0f));
        }
    }
    LayoutFile next = layout();
    LayoutElement& e = *element(next, m_selected);
    const f32 place[] = {anchor.x, anchor.y}, around[] = {margin.x, margin.y, margin.z, margin.w};
    e.set("anchor", jsonOf(Span<const f32>(place, 2)));
    e.set("margin", margin == Vec4{} && layout().valueOf(e, {}, "margin").empty() ? String() : jsonOf(Span<const f32>(around, 4)));
    change(next, "Move an element", kMerge + 1);
}

// Among its siblings: to where the mouse is
void LayoutEditor::moveInFlow(Vec2 mouse) {
    const Path parent = above(m_selected);
    const u32 count = element(parent)->children.size(), now = m_selected.back();
    const u32 axis = flowOf(parent) == Flow::Row ? 0 : 1;
    u32 to = now;
    Path other = parent;
    other.push(0);
    for (u32 i = 0; i < count; ++i) {
        other.back() = i;
        const Rect r = rectOf(other);
        if (i == now || r.empty()) continue;
        const bool flipped = mirrored && axis == 0;
        const bool passed = flipped ? mouse[axis] < r.center()[axis] : mouse[axis] > r.center()[axis];
        if (i < now && !passed) {
            to = min(to, i);
        } else if (i > now && passed) {
            to = i;
        }
    }
    if (to == now) return;
    LayoutFile next = layout();
    Array<LayoutElement>& list = element(next, parent)->children;
    for (u32 i = now; i != to; i += to > now ? 1u : ~0u) swap(list[i], list[to > now ? i + 1 : i - 1]);
    m_selected.back() = to;
    change(next, "Move an element", kMerge + 1);
}

void LayoutEditor::drag(Vec2 mouse, u8) {
    m_mouse = mouse;
    if (trying) return void(m_view.handleEvent(mouseEvent(platform::EventType::MouseMove, mouse)));
    if (m_hold == Hold::Nothing) return;
    if (!m_moved && length(mouse - m_pressed) < 4.0f * view.scale) return;
    m_moved = true;
    if (m_hold == Hold::Move) {
        if (m_selected.empty()) return;
        if (flowOf(above(m_selected)) == Flow::Stack) moveInStack(mouse, true);
        else moveInFlow(mouse);
        return;
    }
    // Things in the middle grow to both sides.
    const f32 unit = pixelsPerUnit();
    Vec2 grow = mouse - m_pressed;
    if (flowOf(above(m_selected)) == Flow::Stack) {
        JsonDocument json;
        const String anchor = layout().valueOf(selection(), {}, "anchor");
        if (!anchor.empty() && json.parse(anchor) && json.root().size() == 2) {
            for (u32 axis = 0; axis < 2; ++axis) {
                if (abs(json.root()[axis].asNumber() - 0.5) < 1e-3) grow[axis] *= 2.0f;
            }
        }
    }
    LayoutFile next = layout();
    LayoutElement& e = *element(next, m_selected);
    const Vec2 wide = (m_start.size() + grow) / unit;
    const Vec2 size{max(floor(wide.x + 0.5f), 1.0f), max(floor(wide.y + 0.5f), 1.0f)};
    if (m_hold != Hold::Bottom) e.set("width", jsonOf(size.x));
    if (m_hold != Hold::Right) e.set("height", jsonOf(size.y));
    change(next, "Size of an element", kMerge + 1);
}

void LayoutEditor::release(Vec2 mouse, u8) {
    if (trying) m_view.handleEvent(mouseEvent(platform::EventType::MouseButtonUp, mouse));
    m_hold = Hold::Nothing;
    m_history.seal();
}
void LayoutEditor::cancel() {
    if (trying) {
        platform::Event gone{};
        gone.type = platform::EventType::MouseLeave;
        m_view.handleEvent(gone);
    } else if (m_moved && m_hold != Hold::Nothing) {
        change(m_before, "Move an element", kMerge + 1);
    }
    m_hold = Hold::Nothing;
}

void LayoutEditor::nudge(Vec2 step) {
    if (m_selected.empty()) return;
    m_before = layout();
    const Path parent = above(m_selected);
    const Flow flow = flowOf(parent);
    if (flow == Flow::Stack) {
        m_start = rectOf(m_selected);
        m_pressed = {};
        const f32 unit = pixelsPerUnit();
        return moveInStack(step * unit, false);
    }
    const f32 along = flow == Flow::Row ? step.x : step.y;
    const u32 at = m_selected.back(), count = element(parent)->children.size();
    if (along == 0.0f || (along < 0.0f && at == 0) || (along > 0.0f && at + 1 >= count)) return;
    moveTo(m_selected, parent, along > 0.0f ? at + 2 : at - 1);
}

bool LayoutEditor::key(Key key, u8 modifiers) {
    if (trying) {
        if (key == Key::Escape && !m_view.focused()) return trying = false, true;
        platform::Event e{};
        e.type = platform::EventType::KeyDown;
        e.key = {key, false, modifiers};
        const bool taken = m_view.handleEvent(e);
        e.type = platform::EventType::KeyUp;
        m_view.handleEvent(e);
        if (key == Key::Escape) m_view.setFocus(0);
        return taken || key == Key::Escape;
    }
    if (modifiers == platform::kModifierControl) {
        switch (key) {
        case Key::D: duplicate(); return true;
        case Key::X:
        case Key::C: {
            String text;
            writeLayoutElement(selection(), text);
            platform::setClipboardText(text.cStr());
            if (key == Key::X) removeSelected();
            return true;
        }
        case Key::V: {
            String text;
            LayoutElement pasted;
            if (platform::clipboardText(text) && readLayoutElement(text, pasted)) insert(pasted, "Paste");
            else m_work.say("There is nothing in the clipboard that belongs in a layout");
            return true;
        }
        default: return false;
        }
    }
    const f32 step = modifiers & platform::kModifierShift ? 10.0f : 1.0f;
    switch (key) {
    case Key::Delete: removeSelected(); return true;
    case Key::Escape:
        if (m_selected.empty()) return false;
        m_selected.pop(); // what it is in
        return true;
    case Key::Left: nudge({-step, 0}); return true;
    case Key::Right: nudge({step, 0}); return true;
    case Key::Up: nudge({0, -step}); return true;
    case Key::Down: nudge({0, step}); return true;
    case Key::T: trying = true; return true;
    default: return false;
    }
}

// --- Over the picture -------------------------------------------------------------------------------------------------------------------

void LayoutEditor::overlay(ui::Context& ui, ui::DrawList& list) {
    const f32 unit = view.scale;
    const Rect picture = pictureIn(view.rect);
    const ui::TextStyle style{ui.fontFamily(), 13.0f * unit};
    list.frame(picture.grown(unit), ui.style().border, unit);
    const LayoutScreen& device = layoutScreens()[screen];
    list.text({picture.min.x, view.rect.max.y - 20.0f * unit}, style, trying ? StringView("Trying it. Escape: back to editing") : StringView(device.name), trying ? ui.style().warning : ui.style().textDim);
    if (!m_problem.empty()) {
        list.fill({{picture.min.x, picture.min.y}, {picture.max.x, picture.min.y + 26.0f * unit}}, ui::Color::hex(0x401010, 230));
        list.text(picture.min + Vec2{8, 5} * unit, style, m_problem, ui.style().error);
    }
    if (trying) return;
    if (m_hold == Hold::Nothing) {
        Path under;
        if (picture.contains(m_mouse) && findAt(m_mouse, under)) list.frame(rectOf(under), ui.style().accent.faded(0.5f), unit);
        if (const Hold handle = handleAt(m_mouse); handle != Hold::Nothing && view.rect.contains(ui.mouse()))
            ui.setCursor(handle == Hold::Right ? platform::CursorShape::ResizeHorizontal : handle == Hold::Bottom ? platform::CursorShape::ResizeVertical : platform::CursorShape::Move);
    }
    const Rect chosen = rectOf(m_selected);
    if (chosen.empty()) return;
    if (!m_selected.empty()) {
        // What it is in, and the room between that and its contents
        const Rect parent = rectOf(above(m_selected));
        list.frame(parent, ui::Color::hex(0xFFC857, 90), unit);
        const Vec2 handles[] = {chosen.max, {chosen.max.x, chosen.center().y}, {chosen.center().x, chosen.max.y}};
        list.frame(chosen, ui.style().accent, 2.0f * unit);
        for (const Vec2 h : handles) list.box({h - Vec2{4.5f * unit}, h + Vec2{4.5f * unit}}, {.fill = ui::Color::hex(0xFFFFFF), .border = ui.style().accent, .borderWidth = 1.5f * unit, .radius = 2.0f * unit});
    } else {
        list.frame(chosen, ui.style().accent, 2.0f * unit);
    }
    const Vec2 size = chosen.size() / pixelsPerUnit();
    const String text = String::format("%.0f x %.0f", static_cast<f64>(size.x), static_cast<f64>(size.y));
    const Vec2 at{chosen.min.x, max(chosen.min.y - 20.0f * unit, view.rect.min.y + 22.0f * unit)};
    list.fill(Rect::at(at - Vec2{3, 1} * unit, ui::measureText(style, text) + Vec2{6, 2} * unit), ui.style().accent, 3.0f * unit);
    list.text(at, style, text, ui.style().accentText);
}

// --- The inspector ----------------------------------------------------------------------------------------------------------------------

enum class Kind : u8 { Text, Number, Two, Edges, Color, Length, Align, Flow, Flag, Ease, Image };
enum Part : u32 { kLayout = 1, kLook = 2, kText = 4, kPicture = 8, kBar = 16, kBehavior = 32, kState = 64, kAppear = 128 };

struct LayoutEditor::Known {
    const char* key;
    const char* label;
    Kind kind;
    u32 parts;
    const char* tip = nullptr;
    f32 usual = 0.0f, speed = 0.1f, low = 0.0f, high = 1e5f;
};
const LayoutEditor::Known LayoutEditor::kKnown[] = {
    {"flow", "Puts things", Kind::Flow, kLayout, "Below each other, side by side, or on top of each other, each at its anchor"},
    {"width", "Width", Kind::Length, kLayout, "A number, a part like 50%, \"fit\" for what is in it, or \"grow\" for what the others leave"},
    {"height", "Height", Kind::Length, kLayout, "A number, a part like 50%, \"fit\" or \"grow\""},
    {"least", "At least", Kind::Two, kLayout, "0: no limit", 0, 0.5f},
    {"most", "At most", Kind::Two, kLayout, "0: no limit", 0, 0.5f},
    {"padding", "Room inside", Kind::Edges, kLayout, "Left, top, right, bottom"},
    {"margin", "Room around", Kind::Edges, kLayout, "Left, top, right, bottom"},
    {"gap", "Between things", Kind::Number, kLayout, nullptr, 0, 0.2f},
    {"align", "Along", Kind::Align, kLayout, "Where the things in it are, in the direction in which they follow each other"},
    {"across", "Across", Kind::Align, kLayout, "The same for the other direction", 3},
    {"anchor", "Anchor", Kind::Two, kLayout, "In a stack: 0, 0 is the upper left corner, 1, 1 the lower right one", 0, 0.005f, 0, 1},
    {"wrap", "Breaks lines", Kind::Flag, kLayout | kText, "Text, and rows that are full"},
    {"clip", "Cuts off", Kind::Flag, kLayout, "What reaches out of it"},
    {"scroll", "Scrolls", Kind::Flag, kLayout},
    {"visible", "Visible", Kind::Flag, kLayout, "The game can show it later", 1},
    {"fill", "Fill", Kind::Color, kLook | kState},
    {"fillBottom", "Fill below", Kind::Color, kLook | kState, "Makes a gradient"},
    {"border", "Border", Kind::Color, kLook | kState},
    {"borderWidth", "Border width", Kind::Number, kLook | kState, nullptr, 0, 0.05f},
    {"radius", "Round corners", Kind::Number, kLook, nullptr, 0, 0.1f},
    {"shadow", "Shadow", Kind::Number, kLook | kState, "How far it reaches", 0, 0.1f},
    {"shadowColor", "Shadow color", Kind::Color, kLook},
    {"opacity", "Opacity", Kind::Number, kLook | kState, "With all that is in it", 1, 0.005f, 0, 1},
    {"scale", "Scale", Kind::Number, kLook | kState, "With all that is in it", 1, 0.005f, 0, 100},
    {"offset", "Offset", Kind::Two, kLook | kState, "Moves it without the others", 0, 0.2f, -1e5f},
    {"text", "Text", Kind::Text, kText, "\"#menu.start\" is a text of the languages"},
    {"textSize", "Size", Kind::Number, kText, nullptr, 16, 0.1f, 1, 1000},
    {"bold", "Bold", Kind::Flag, kText},
    {"textAlign", "Text is at the", Kind::Align, kText},
    {"textColor", "Text color", Kind::Color, kText | kState, nullptr, 1},
    {"image", "Picture", Kind::Image, kPicture},
    {"tint", "Tint", Kind::Color, kPicture | kState, "The picture's colors are multiplied by it", 1},
    {"imageSize", "Picture size", Kind::Two, kPicture, "Its natural size. 0: that of the file", 0, 0.5f},
    {"slice", "Fixed borders", Kind::Edges, kPicture, "Of a frame: these parts keep their size, the rest stretches. In pixels of the picture"},
    {"bar", "Bar", Kind::Color, kBar, "Fills the part that the value says"},
    {"barBottom", "Bar below", Kind::Color, kBar, "Makes a gradient"},
    {"value", "Value", Kind::Number, kBar, "0 to 1. The game sets it", 0, 0.005f, 0, 1},
    {"slider", "Slider", Kind::Flag, kBar, "The player can set it"},
    {"steps", "Steps", Kind::Number, kBar, "Of a slider. 0: any value", 0, 0.05f, 0, 10000},
    {"button", "Button", Kind::Flag, kBehavior, "Reacts to mouse, touch, keyboard and gamepad"},
    {"toggle", "Switch", Kind::Flag, kBehavior, "A button that stays on until the next click"},
    {"checked", "On", Kind::Flag, kBehavior},
    {"disabled", "Off limits", Kind::Flag, kBehavior},
    {"blocks", "Keeps clicks", Kind::Flag, kBehavior, "From what is behind it. Buttons always do"},
    {"modal", "Before all", Kind::Flag, kBehavior, "While it is seen, nothing outside of it reacts"},
    {"transition", "Changes in", Kind::Number, kBehavior, "Seconds from the look of one state to another", 0.12f, 0.005f, 0, 10},
    {"glide", "Glides for", Kind::Number, kBehavior, "Seconds to its new place when others come or go", 0, 0.005f, 0, 10},
    {"seconds", "Takes", Kind::Number, kAppear, "Seconds. When it is shown, and back when it is hidden", 0, 0.005f, 0, 60},
    {"delay", "Waits", Kind::Number, kAppear, "Seconds", 0, 0.005f, 0, 60},
    {"ease", "How", Kind::Ease, kAppear},
    {"opacity", "From opacity", Kind::Number, kAppear, nullptr, 0, 0.005f, 0, 1},
    {"scale", "From scale", Kind::Number, kAppear, nullptr, 1, 0.005f, 0, 100},
    {"offset", "From beside", Kind::Two, kAppear, "How far from its place", 0, 0.2f, -1e5f},
};

static String colorText(LinearColor linear) {
    const ui::Color c = ui::Color::fromLinear(linear);
    return c.a == 255 ? String::format("\"#%02X%02X%02X\"", c.r, c.g, c.b) : String::format("\"#%02X%02X%02X%02X\"", c.r, c.g, c.b, c.a);
}
static LinearColor colorOf(StringView text, LinearColor fallback) {
    u32 bits = 0;
    if ((text.size() != 7 && text.size() != 9) || text[0] != '#' || !parseU32(text.substr(1), bits, 16)) return fallback;
    return (text.size() == 7 ? ui::Color::hex(bits) : ui::Color::hex(bits >> 8, static_cast<u8>(bits))).toLinear();
}

// True: the user has changed it, and `json` is what it is now
bool LayoutEditor::field(ui::Context& ui, const Known& known, const String& now, String& json) {
    JsonDocument document;
    if (!now.empty()) document.parse(now);
    const JsonValue& v = document.root();
    const auto number = [&](const JsonValue& from, f32 fallback) { return static_cast<f32>(from.asNumber(static_cast<f64>(fallback))); };
    const auto choice = [&](Span<const StringView> labels, Span<const StringView> words) {
        u32 at = static_cast<u32>(known.usual);
        for (u32 i = 0; i < words.size(); ++i) at = v.asString() == words[i] ? i : at;
        if (!ui.combo(known.label, at, labels)) return false;
        json = jsonOf(words[at]);
        return true;
    };
    switch (known.kind) {
    case Kind::Text: {
        String text(v.asString());
        if (!ui.textField(known.label, text)) return false;
        json = jsonOf(text.view());
        return true;
    }
    case Kind::Number: {
        f32 value = number(v, known.usual);
        if (!ui.drag(known.label, value, known.speed, known.low, known.high, "%.4g")) return false;
        json = jsonOf(value);
        return true;
    }
    case Kind::Two: {
        const Vec2 usual{known.usual};
        Vec2 value = v.isNumber() ? Vec2{number(v, 0.0f)} : v.size() == 2 ? Vec2{number(v[0u], 0.0f), number(v[1u], 0.0f)} : usual;
        if (!ui.drag(known.label, value, known.speed)) return false;
        value = clamp(value, Vec2{known.low}, Vec2{known.high});
        const f32 parts[] = {value.x, value.y};
        json = jsonOf(Span<const f32>(parts, 2));
        return true;
    }
    case Kind::Edges: {
        Vec4 value{};
        if (v.isNumber()) value = Vec4{number(v, 0.0f)};
        else if (v.size() == 2) value = {number(v[0u], 0.0f), number(v[1u], 0.0f), number(v[0u], 0.0f), number(v[1u], 0.0f)};
        else if (v.size() == 4) value = {number(v[0u], 0.0f), number(v[1u], 0.0f), number(v[2u], 0.0f), number(v[3u], 0.0f)};
        const Vec4 before = value;
        if (!ui.drag(known.label, value, 0.2f)) return false;
        // Whole units
        for (u32 i = 0; i < 4; ++i) value[i] = value[i] == before[i] ? value[i] : floor(value[i] * 2.0f + 0.5f) * 0.5f;
        const f32 parts[] = {value.x, value.y, value.z, value.w};
        json = jsonOf(Span<const f32>(parts, 4));
        return true;
    }
    case Kind::Color: {
        LinearColor color = colorOf(v.asString(), known.usual > 0.0f ? LinearColor{1, 1, 1, 1} : LinearColor{0, 0, 0, 0});
        if (!ui.colorEdit(known.label, color, true)) return false;
        json = colorText(color);
        return true;
    }
    case Kind::Length: {
        String text = v.isNumber() ? now : String(v.asString("fit"));
        if (!ui.textField(known.label, text)) return false;
        f32 units = 0.0f;
        json = parseF32(text, units) ? jsonOf(units) : jsonOf(text.view());
        return true;
    }
    case Kind::Align: {
        static constexpr StringView words[] = {"start", "center", "end", "stretch", "spread"};
        static constexpr StringView labels[] = {"Start", "Middle", "End", "Fills it", "Spread out"};
        const u32 count = StringView(known.key) == "textAlign" ? 3 : 5;
        return choice({labels, count}, {words, count});
    }
    case Kind::Flow: {
        static constexpr StringView words[] = {"column", "row", "stack"};
        static constexpr StringView labels[] = {"Below each other", "Side by side", "On top of each other"};
        return choice(labels, words);
    }
    case Kind::Flag: {
        bool on = v.asBool(known.usual > 0.0f);
        if (!ui.checkbox(known.label, on)) return false;
        json = jsonOf(on);
        return true;
    }
    case Kind::Ease: {
        const StringView shown = v.asString("CubicOut");
        bool chosen = false;
        if (ui.beginCombo(known.label, shown)) {
            for (const EnumValue& e : typeOf<Ease>().enumValues) {
                if (ui.selectable(e.name, e.name == shown)) json = jsonOf(e.name), chosen = true;
            }
            ui.endCombo();
        }
        return chosen;
    }
    case Kind::Image: {
        bool chosen = false;
        if (ui.beginCombo(known.label, v.asString("None"))) {
            for (const LayoutProperty& image : layout().images) {
                if (ui.selectable(image.key, image.key == v.asString())) json = jsonOf(image.key.view()), chosen = true;
            }
            ui.endCombo();
        }
        return chosen;
    }
    }
    return false;
}

// All properties of a part. What the element has itself can be taken away: then it is as its styles say.
bool LayoutEditor::knownFields(ui::Context& ui, const LayoutElement& e, StringView group, u32 part, u64 merge, LayoutFile& next, LayoutElement& to) {
    u32 number = 0;
    for (const Known& known : kKnown) {
        ++number;
        if (!(known.parts & part)) continue;
        const bool own = !e.find(group, known.key).empty();
        ui.pushId(static_cast<u64>(number));
        const f32 widths[] = {1.0f, 26.0f};
        ui.row(widths);
        String json;
        const bool edited = field(ui, known, layout().valueOf(e, group, known.key), json);
        if (known.tip) ui.tooltip(known.tip);
        bool taken = false;
        if (own) {
            taken = ui.button("x");
            ui.tooltip("Not of its own");
        } else {
            ui.label("");
        }
        ui.row(1);
        ui.popId();
        if (!edited && !taken) continue;
        to.set(group, known.key, taken ? String() : json);
        change(next, taken ? "Take a property away" : known.label, taken ? 0 : merge + number);
        return true;
    }
    return false;
}

void LayoutEditor::properties(ui::Context& ui, const LayoutElement& e, bool ofStyle) {
    LayoutFile next = layout();
    LayoutElement& to = ofStyle ? next.styles[static_cast<u32>(m_style)].element : *element(next, m_selected);
    const u64 merge = kMerge + (ofStyle ? 0x2000 : 0x1000);
    struct Group {
        const char* label;
        u32 part;
        bool open;
    };
    const bool hasText = !layout().valueOf(e, {}, "text").empty(), hasBar = !layout().valueOf(e, {}, "bar").empty();
    const Group groups[] = {{"Text", kText, hasText}, {"Place and size", kLayout, true}, {"Look", kLook, true}, {"Picture", kPicture, !layout().valueOf(e, {}, "image").empty()}, {"Bar and slider", kBar, hasBar}, {"Behavior", kBehavior, false}};
    for (const Group& g : groups) {
        if (ui.section(g.label, g.open) && knownFields(ui, e, {}, g.part, merge, next, to)) return;
    }
    if (ui.section("When it is ...", false)) {
        static constexpr StringView kStates[] = {"hovered", "pressed", "focused", "checked", "disabled"};
        static constexpr StringView kLabels[] = {"Under the mouse", "Pressed", "Chosen by keys", "On", "Off limits"};
        ui.combo("State", m_state, kLabels);
        ui.tooltip("What changes then. The rest stays as it is");
        if (knownFields(ui, e, kStates[m_state], kState, merge + 0x100 * (m_state + 1), next, to)) return;
    }
    if (ui.section("When it appears", false)) knownFields(ui, e, "appear", kAppear, merge + 0x800, next, to);
}

void LayoutEditor::screenPanel(ui::Context& ui) {
    if (ui.beginCombo("Screen", layoutScreens()[screen].name)) {
        for (u32 i = 0; i < layoutScreens().size(); ++i) {
            if (ui.selectable(layoutScreens()[i].name, i == screen)) screen = i;
        }
        ui.endCombo();
    }
    static constexpr StringView kBehind[] = {"Dark", "Light", "Sky"};
    ui.combo("Behind it", behind, kBehind);
    ui.checkbox("From right to left", mirrored);
    ui.tooltip("As for languages that are written that way");
    if (ui.checkbox("Try it (T)", trying) && !trying) cancel();
    ui.tooltip("The mouse and the keys are the layout's. Escape ends it");
    if (!layout().templates.empty() && ui.beginCombo("Shows", m_template < 0 ? StringView("The layout") : layout().templates[static_cast<u32>(m_template)].name.view())) {
        if (ui.selectable("The layout", m_template < 0)) showTemplate(-1);
        for (u32 i = 0; i < layout().templates.size(); ++i) {
            if (ui.selectable(layout().templates[i].name, m_template == static_cast<i32>(i))) showTemplate(static_cast<i32>(i));
        }
        ui.endCombo();
    }
    if (m_template >= 0 && ui.button("Remove this template")) removeTemplate();
}

static String titleOf(const LayoutFile& file, const LayoutElement& e) {
    if (String id = e.text("id"); !id.empty()) return id;
    if (const String text = e.text("text"); !text.empty()) return String::format("\"%s\"", text.cStr());
    if (const String image = e.text("image"); !image.empty()) return image;
    if (const String style = e.text("style"); !style.empty()) return style;
    const String flow = file.valueOf(e, {}, "flow");
    return String(flow == "\"row\"" ? "Row" : flow == "\"stack\"" ? "Stack" : e.children.empty() ? "Element" : "Column");
}

void LayoutEditor::treePanel(ui::Context& ui) {
    if (ui.beginCombo("Add", "Choose")) {
        for (u32 i = 0; i < presets().size(); ++i) {
            if (ui.selectable(presets()[i])) addPreset(i);
        }
        ui.endCombo();
    }
    ui.tooltip("Into the chosen element, or after it");
    Array<Drawn> rows;
    Path at;
    const auto collect = [&](auto&& self, const LayoutElement& e) -> void {
        rows.push({at, at.size()});
        for (u32 i = 0; i < e.children.size(); ++i) {
            at.push(i);
            self(self, e.children[i]);
            at.pop();
        }
    };
    collect(collect, *element({}));

    ui.beginScroll("tree", 200.0f);
    const ui::Style& style = ui.style();
    const f32 height = floor(style.fontSize * 1.6f), side = floor(style.fontSize * 1.1f);
    ui::DrawList& list = ui.windowList();
    const ui::RowRange seen = ui.beginRows(rows.size(), height);
    String dropped;
    bool moves = false;
    Path target;
    u32 index = 0;
    for (u32 i = seen.begin; i < seen.end; ++i) {
        const Drawn& row = rows[i];
        const LayoutElement& e = *element(row.path);
        const Rect rect = ui.allocate({0.0f, height});
        ui.pushId(static_cast<u64>(i));
        const ui::Response r = ui.interact("row", rect);
        const bool chosen = isSelected(row.path);
        if (r.clicked) m_selected = row.path;
        if (chosen) list.fill(rect, style.accent.faded(0.65f), style.radius);
        else if (r.hovered) list.fill(rect, style.itemHot.faded(0.7f), style.radius);
        const String title = titleOf(layout(), e);
        const bool faded = layout().valueOf(e, {}, "visible") == "false";
        list.pushClip(rect);
        list.text({rect.min.x + 6.0f + static_cast<f32>(row.depth) * side, rect.min.y + (height - style.fontSize * 1.25f) * 0.5f}, {ui.fontFamily(), style.fontSize}, title, (chosen ? style.accentText : style.text).faded(faded ? 0.45f : 1.0f));
        list.popClip();
        if (!row.path.empty()) ui.dragSource(kDragElement, String::format("%u", i), title);
        if (ui.dragged() == kDragElement && rect.contains(ui.mouse())) {
            // Into it, or before or after it
            const f32 part = (ui.mouse().y - rect.min.y) / height;
            const bool into = row.path.empty() || (part > 0.25f && part < 0.75f);
            if (!into) {
                const f32 y = part >= 0.5f ? rect.max.y : rect.min.y;
                list.line({rect.min.x, y}, {rect.max.x, y}, style.accent, 2.0f * ui.scale());
            }
            if (ui.dropTarget(kDragElement, rect, dropped)) {
                moves = true;
                target = into ? row.path : above(row.path);
                index = into ? e.children.size() : row.path.back() + (part >= 0.5f ? 1 : 0);
            }
        }
        ui.popId();
    }
    ui.endRows();
    ui.endScroll();
    u32 from = 0;
    if (moves && parseU32(dropped, from) && from < rows.size()) moveTo(rows[from].path, target, index);
    ui.row(3);
    if (ui.button("Duplicate")) duplicate();
    if (ui.button("Remove")) removeSelected();
    if (ui.button("What it is in")) key(Key::Escape, 0);
    ui.row(1);
}

void LayoutEditor::elementPanel(ui::Context& ui) {
    const LayoutElement& e = selection();
    String id = e.text("id");
    if (ui.textField("Name", id, "For the game")) return setProperty({}, "id", id.empty() ? String() : jsonOf(id.view()), "Name", kMerge + 0x10);
    ui.tooltip("With it, the code and the scripts of the game find the element: view.find(\"start\")");
    // Its styles
    const String styles = e.text("style");
    if (!layout().styles.empty() && ui.beginCombo("Styles", styles.empty() ? StringView("None") : styles.view())) {
        for (const LayoutNamed& s : layout().styles) {
            const String all = String(" ") + styles + " ", one = String(" ") + s.name + " ";
            const bool has = all.view().contains(one.view());
            if (!ui.selectable(s.name, has)) continue;
            String now;
            for (u32 at = 0; at < styles.size();) {
                u32 end = at;
                while (end < styles.size() && styles[end] != ' ') ++end;
                const StringView name = styles.view().substr(at, end - at);
                if (!name.empty() && name != s.name) {
                    if (!now.empty()) now += " ";
                    now += name;
                }
                at = end + 1;
            }
            if (!has) {
                if (!now.empty()) now += " ";
                now += s.name;
            }
            setProperty({}, "style", now.empty() ? String() : jsonOf(now.view()), "Styles");
            return ui.endCombo();
        }
        ui.endCombo();
    }
    properties(ui, selection(), false);
}

void LayoutEditor::stylePanel(ui::Context& ui) {
    ui.textField("New name", m_name, "button");
    ui.beginDisabled(m_name.empty());
    ui.row(2);
    if (ui.button("Style of this") && makeStyle(m_name).empty()) m_work.say("There is one with this name, or the element has nothing of its own");
    ui.tooltip("What the chosen element has itself becomes a style, which others can use too");
    if (ui.button("Template of this") && !makeTemplate(m_name)) m_work.say("There is one with this name");
    ui.tooltip("The game makes as many of a template as it needs: view.create(\"entry\", list)");
    ui.row(1);
    ui.endDisabled();
    if (layout().styles.empty()) return ui.label("There are no styles yet", ui.style().textDim);
    if (ui.beginCombo("Edit", m_style < 0 ? StringView("Choose") : layout().styles[static_cast<u32>(m_style)].name.view())) {
        for (u32 i = 0; i < layout().styles.size(); ++i) {
            if (ui.selectable(layout().styles[i].name, m_style == static_cast<i32>(i))) m_style = static_cast<i32>(i);
        }
        ui.endCombo();
    }
    if (m_style < 0) return;
    if (ui.button("Remove the style")) {
        // It stays in the names of those that use it no more.
        LayoutFile next = layout();
        const String name = next.styles[static_cast<u32>(m_style)].name;
        next.styles.removeAt(static_cast<u32>(m_style));
        const auto forget = [&](auto&& self, LayoutElement& e) -> void {
            const String styles = e.text("style");
            String now;
            for (u32 at = 0; at < styles.size();) {
                u32 end = at;
                while (end < styles.size() && styles[end] != ' ') ++end;
                const StringView one = styles.view().substr(at, end - at);
                if (!one.empty() && one != name) now += now.empty() ? String(one) : String(" ") + one;
                at = end + 1;
            }
            if (now != styles) e.set("style", now.empty() ? String() : jsonOf(now.view()));
            for (LayoutElement& child : e.children) self(self, child);
        };
        forget(forget, next.root);
        for (LayoutNamed& s : next.styles) forget(forget, s.element);
        for (LayoutNamed& t : next.templates) forget(forget, t.element);
        return change(next, "Remove a style");
    }
    ui.indent();
    ui.pushId("style");
    properties(ui, layout().styles[static_cast<u32>(m_style)].element, true);
    ui.popId();
    ui.unindent();
}

void LayoutEditor::imagePanel(ui::Context& ui) {
    for (u32 i = 0; i < layout().images.size(); ++i) {
        const LayoutProperty& p = layout().images[i];
        JsonDocument json;
        json.parse(p.value);
        const JsonValue& v = json.root();
        String file(v.isString() ? v.asString() : v["image"].asString());
        bool pixels = v["pixelArt"].asBool();
        ui.pushId(static_cast<u64>(i));
        bool edited = pickFile(ui, p.key, file, kPictures);
        edited |= ui.checkbox("Hard pixels", pixels);
        ui.popId();
        if (!edited) continue;
        LayoutFile next = layout();
        if (file.empty()) {
            // Only if nobody shows it
            String text;
            writeLayoutElement(next.root, text);
            for (const LayoutNamed& s : next.styles) writeLayoutElement(s.element, text);
            for (const LayoutNamed& t : next.templates) writeLayoutElement(t.element, text);
            if (text.view().contains(String::format("\"image\": %s", jsonOf(p.key.view()).cStr()).view())) return m_work.say("An element still shows this picture");
            next.images.removeAt(i);
        } else {
            String value = jsonOf(file.view());
            if (pixels) value = String::format("{\"image\": %s, \"pixelArt\": true}", value.cStr());
            next.images[i].value = move(value);
        }
        return change(next, "Pictures");
    }
    String added;
    if (pickFile(ui, "Add", added, kPictures) && !added.empty()) {
        LayoutFile next = layout();
        String name(platform::pathStem(added));
        for (u32 i = 2; next.images.size() > 0; ++i) {
            bool known = false;
            for (const LayoutProperty& p : next.images) known = known || p.key == name;
            if (!known) break;
            name = String::format("%s%u", String(platform::pathStem(added)).cStr(), i);
        }
        next.images.push({name, jsonOf(added.view())});
        // The chosen element shows it, if it is there for that
        LayoutElement& e = *element(next, m_selected);
        if (!m_selected.empty() && e.children.empty() && layout().valueOf(e, {}, "text").empty()) {
            e.set("image", jsonOf(name.view()));
            if (e.find("fill")) e.set("fill", {});
        }
        change(next, "New picture");
    }
}

void LayoutEditor::panel(ui::Context& ui) {
    if (ui.section("Screen")) screenPanel(ui);
    if (ui.section("Elements")) treePanel(ui);
    if (ui.section("Element")) elementPanel(ui);
    if (ui.section("Pictures", false)) imagePanel(ui);
    if (ui.section("Styles and templates", false)) stylePanel(ui);
}

} // namespace nt::editor
