#include <Nothonics/Core/Format.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/UI/View.h>

namespace nt::ui {

namespace {

constexpr Vec2 kNowhere{-1e6f, -1e6f};

Color blend(Color a, Color b, f32 t) {
    // Something clear has no color of its own
    if (a.a == 0) a = {b.r, b.g, b.b, 0};
    if (b.a == 0) b = {a.r, a.g, a.b, 0};
    return mix(a, b, t);
}

Look blend(const Look& a, const Look& b, f32 t) {
    Look out;
    out.fill = blend(a.fill, b.fill, t);
    // A plain filling is a gradient between twice the same
    const Color bottomA = a.fillBottom.a ? a.fillBottom : a.fill, bottomB = b.fillBottom.a ? b.fillBottom : b.fill;
    if (a.fillBottom.a || b.fillBottom.a) out.fillBottom = blend(bottomA, bottomB, t);
    out.border = blend(a.border, b.border, t);
    out.borderWidth = lerp(a.borderWidth, b.borderWidth, t);
    out.radius = lerp(a.radius, b.radius, t);
    out.shadow = lerp(a.shadow, b.shadow, t);
    out.shadowColor = blend(a.shadowColor, b.shadowColor, t);
    out.text = mix(a.text, b.text, t);
    out.tint = mix(a.tint, b.tint, t);
    out.opacity = lerp(a.opacity, b.opacity, t);
    out.scale = lerp(a.scale, b.scale, t);
    out.offset = a.offset + (b.offset - a.offset) * t;
    return out;
}

Vec4 toVec(Color c) { return Vec4{static_cast<f32>(c.r), static_cast<f32>(c.g), static_cast<f32>(c.b), static_cast<f32>(c.a)} * (1.0f / 255.0f); }
Color toColor(Vec4 v) {
    const auto channel = [](f32 x) { return static_cast<u8>(clamp(x, 0.0f, 1.0f) * 255.0f + 0.5f); };
    return {channel(v.x), channel(v.y), channel(v.z), channel(v.w)};
}

f32 startOf(Align align) { return align == Align::Center ? 0.5f : align == Align::End ? 1.0f : 0.0f; }

} // namespace

View::View() {
    m_builtin.loadBuiltin();
    m_builtinBold.loadBuiltin(1.5f);
    m_family.fonts.push(&m_builtin);
    m_bold.fonts.push(&m_builtinBold);
    m_elements.push({});
    Element& root = m_elements[0];
    root.used = true;
    root.desc.flow = Flow::Stack;
    m_count = 1;
}

View::~View() = default;

void View::setFont(const FontFamily& family, const FontFamily& bold) {
    m_family = family;
    m_bold = bold;
    m_family.fonts.push(&m_builtin);
    m_bold.fonts.push(&m_builtinBold);
    m_dirty = true;
    for (Element& e : m_elements) e.textWidth = -1.0f;
}

// --- The tree ----------------------------------------------------------------------------------------------------

View::Element* View::get(ElementId id) {
    const u32 index = static_cast<u32>(id);
    if (index >= m_elements.size() || !m_elements[index].used || m_elements[index].generation != static_cast<u32>(id >> 32)) return nullptr;
    return &m_elements[index];
}

ElementId View::add(ElementId parent, const ElementDesc& desc) {
    if (!get(parent)) return 0;
    u32 index;
    if (!m_free.empty()) {
        index = m_free.back();
        m_free.pop();
    } else {
        index = m_elements.size();
        m_elements.push({});
    }
    Element& e = m_elements[index];
    e.used = true;
    e.parent = static_cast<u32>(parent);
    e.desc = desc;
    e.name = desc.id;
    takeText(e, desc.text);
    e.desc.id = e.desc.text = {};
    e.desc.button = desc.button || desc.toggle || desc.slider;
    e.wanted = desc.visible;
    if (desc.slider) e.desc.value = clamp(desc.value, 0.0f, 1.0f);
    e.shown = e.target = targetLook(index);
    m_elements[e.parent].children.push(index);
    ++m_count;
    m_dirty = true;
    return idOf(index);
}

void View::removeNow(u32 index) {
    Element& e = m_elements[index];
    for (u32 c = e.children.size(); c-- > 0;) removeNow(m_elements[index].children[c]);
    Array<u32>& siblings = m_elements[e.parent].children;
    for (u32 i = 0; i < siblings.size(); ++i) {
        if (siblings[i] != index) continue;
        siblings.removeAt(i);
        break;
    }
    const u32 generation = m_elements[index].generation + 1;
    m_elements[index] = Element();
    m_elements[index].generation = generation;
    m_free.push(index);
    --m_count;
    m_dirty = true;
}

void View::remove(ElementId id) {
    Element* e = get(id);
    if (!e || static_cast<u32>(id) == 0) return;
    if (e->desc.appear.seconds > 0.0f && e->presence > 0.0f) {
        e->wanted = false;
        e->leaving = true;
        if (e->presence > e->desc.appear.seconds) e->presence = e->desc.appear.seconds;
        return;
    }
    removeNow(static_cast<u32>(id));
}

void View::clear(ElementId id) {
    Element* e = get(id);
    if (!e) return;
    while (!m_elements[static_cast<u32>(id)].children.empty()) removeNow(m_elements[static_cast<u32>(id)].children.back());
}

ElementId View::find(StringView name) const {
    if (name.empty()) return 0;
    for (u32 i = 0; i < m_elements.size(); ++i) {
        if (m_elements[i].used && !m_elements[i].leaving && m_elements[i].name == name) return idOf(i);
    }
    return 0;
}

StringView View::name(ElementId id) const {
    const Element* e = get(id);
    return e ? e->name.view() : StringView();
}

ElementId View::parent(ElementId id) const {
    const Element* e = get(id);
    return e && static_cast<u32>(id) != 0 ? idOf(e->parent) : 0;
}

u32 View::childCount(ElementId id) const {
    const Element* e = get(id);
    return e ? e->children.size() : 0;
}

ElementId View::child(ElementId id, u32 index) const {
    const Element* e = get(id);
    return e && index < e->children.size() ? idOf(e->children[index]) : 0;
}

void View::moveChild(ElementId id, u32 index) {
    const Element* e = get(id);
    if (!e || static_cast<u32>(id) == 0) return;
    Array<u32>& siblings = m_elements[e->parent].children;
    u32 at = 0;
    while (siblings[at] != static_cast<u32>(id)) ++at;
    index = min(index, siblings.size() - 1);
    if (at == index) return;
    for (; at < index; ++at) siblings[at] = siblings[at + 1];
    for (; at > index; --at) siblings[at] = siblings[at - 1];
    siblings[index] = static_cast<u32>(id);
    m_dirty = true;
}

void View::nameImage(StringView name, ImageId image, Vec2 size) {
    for (Image& i : m_images) {
        if (i.name == name) {
            i.image = image;
            i.size = size;
            return;
        }
    }
    m_images.push({String(name), image, size});
}

// --- Changing ----------------------------------------------------------------------------------------------------

void View::setText(ElementId id, StringView text) {
    if (Element* e = get(id)) takeText(*e, text);
}

void View::takeText(Element& e, StringView text) {
    if (text.size() > 1 && text[0] == '#') {
        if (text[1] == '#') {
            text = text.substr(1);
            e.key.clear();
        } else {
            if (e.key != text.substr(1)) e.key = text.substr(1);
            const StringView found = m_texts ? m_texts(m_textsUser, e.key.view()) : StringView();
            if (found.data()) text = found;
        }
    } else if (!e.key.empty()) {
        e.key.clear();
    }
    if (e.text == text) return;
    e.text = text;
    e.textWidth = -1.0f;
    m_dirty = true;
}

void View::setTexts(TextSource source, void* user, u32 revision, bool rightToLeft) {
    if (source == m_texts && user == m_textsUser && revision == m_textsRevision) return;
    m_texts = source;
    m_textsUser = user;
    m_textsRevision = revision;
    if (mirrored != rightToLeft) m_dirty = true;
    mirrored = rightToLeft;
    for (Element& e : m_elements) {
        if (e.used && !e.key.empty()) takeText(e, (String("#") + e.key.view()).view());
    }
}

void View::setTextFormat(ElementId id, const char* format, ...) {
    char text[512];
    __builtin_va_list arguments;
    __builtin_va_start(arguments, format);
    formatStringV(text, sizeof(text), format, arguments);
    __builtin_va_end(arguments);
    setText(id, StringView(text));
}

void View::setVisible(ElementId id, bool visible) {
    Element* e = get(id);
    if (!e || e->wanted == visible || e->leaving) return;
    e->wanted = visible;
    if (visible && e->presence <= 0.0f) e->placed = false;
    if (!visible) e->presence = e->desc.appear.seconds > 0.0f ? min(e->presence, e->desc.appear.seconds) : 0.0f;
    m_dirty = true;
}

void View::setValue(ElementId id, f32 value) {
    if (Element* e = get(id)) setProperty(*e, Property::Value, Vec4{value, 0, 0, 0});
}

void View::setImage(ElementId id, ImageId image) {
    if (Element* e = get(id)) e->desc.image = image;
}

void View::setDisabled(ElementId id, bool disabled) {
    if (Element* e = get(id)) e->desc.disabled = disabled;
}

void View::setChecked(ElementId id, bool checked) {
    if (Element* e = get(id)) e->desc.checked = checked;
}

void View::setSize(ElementId id, Length width, Length height) {
    Element* e = get(id);
    if (!e || (e->desc.width == width && e->desc.height == height)) return;
    e->desc.width = width;
    e->desc.height = height;
    m_dirty = true;
}

void View::setLook(ElementId id, const Look& look) {
    if (Element* e = get(id)) e->desc.look = look;
}

void View::setLook(ElementId id, ElementState state, const LookChange& change) {
    Element* e = get(id);
    if (!e) return;
    e->changes[static_cast<u32>(state)] = change;
    e->changed |= static_cast<u8>(1u << static_cast<u32>(state));
}

StringView View::text(ElementId id) const {
    const Element* e = get(id);
    return e ? e->text.view() : StringView();
}

f32 View::value(ElementId id) const {
    const Element* e = get(id);
    return e ? e->desc.value : 0.0f;
}

bool View::checked(ElementId id) const {
    const Element* e = get(id);
    return e && e->desc.checked;
}

bool View::visible(ElementId id) const {
    const Element* e = get(id);
    if (!e) return false;
    for (u32 i = static_cast<u32>(id);; i = m_elements[i].parent) {
        if (!m_elements[i].wanted) return false;
        if (i == 0) return true;
    }
}

Look View::look(ElementId id) const {
    const Element* e = get(id);
    return e ? e->desc.look : Look();
}

Rect View::rect(ElementId id) const {
    const Element* e = get(id);
    return e && e->onScreen ? e->drawn : Rect{};
}

// --- Layout ------------------------------------------------------------------------------------------------------

// The size an element wants in `room`, with its margins left out. `width`: already decided.
Vec2 View::measure(u32 index, Vec2 room, f32 width) {
    Element& e = m_elements[index];
    for (const Element::Measured& m : e.measured) {
        if (m.epoch == m_epoch && m.room == room && m.forced == width) return m.size;
    }
    const ElementDesc& d = e.desc;
    const Vec4 pad = d.padding * m_scale;
    const auto fixed = [&](const Length& l, f32 of) { return l.kind == Length::Kind::Units ? l.value * m_scale : l.kind == Length::Kind::Part ? of * l.value : -1.0f; };
    const auto limited = [&](f32 v, u32 axis) {
        if (d.most[axis] > 0.0f) v = min(v, d.most[axis] * m_scale);
        return max(v, d.least[axis] * m_scale);
    };
    f32 outerX = width >= 0.0f ? width : fixed(d.width, room.x), outerY = fixed(d.height, room.y);
    if (outerX >= 0.0f && width < 0.0f) outerX = limited(outerX, 0);
    if (outerY >= 0.0f) outerY = limited(outerY, 1);
    const Vec2 inner{max((outerX >= 0.0f ? outerX : limited(room.x, 0)) - pad.x - pad.z, 0.0f), max((outerY >= 0.0f ? outerY : limited(room.y, 1)) - pad.y - pad.w, 0.0f)};
    Vec2 content;
    if (!e.text.empty()) {
        const f32 wrap = d.wrap ? max(inner.x, 1.0f) : 0.0f;
        const f32 asked = e.textWidth;
        // (Text that fits in one line stays the same for any larger width.)
        if (asked < 0.0f || e.layout.style().size != d.textSize * m_scale || asked != wrap || d.textAlign != Align::Start) {
            e.layout.build(styleOf(e, m_scale), e.text, wrap);
            e.textWidth = wrap;
        }
        for (const TextLayout::Line& line : e.layout.lines()) content.x = max(content.x, line.width);
        content = {ceil(content.x), e.layout.size().y};
    }
    if (d.image != 0) content = {max(content.x, d.imageSize.x * m_scale), max(content.y, d.imageSize.y * m_scale)};

    const f32 gap = d.gap * m_scale;
    Vec2 all;
    u32 count = 0;
    if (d.flow == Flow::Row && !d.wrap) {
        Array<f32> widths;
        rowWidths(e, inner, widths);
        // As wide as the contents: those that grow keep to what they need
        const bool loose = outerX < 0.0f && d.width.kind != Length::Kind::Grow;
        for (u32 c = 0; c < e.children.size(); ++c) {
            const u32 child = m_elements[index].children[c];
            const Element& k = m_elements[child];
            if (!shows(k)) continue;
            const Vec4 margin = k.desc.margin * m_scale;
            const bool grows = k.desc.width.kind == Length::Kind::Grow;
            const Vec2 size = measure(child, inner, loose && grows ? -1.0f : widths[c]);
            all.x += size.x + margin.x + margin.z;
            all.y = max(all.y, size.y + margin.y + margin.w);
            ++count;
        }
        if (count > 1) all.x += gap * static_cast<f32>(count - 1);
    } else if (d.flow == Flow::Row) {
        Vec2 line;
        for (u32 c = 0; c < e.children.size(); ++c) {
            const u32 child = m_elements[index].children[c];
            if (!shows(m_elements[child])) continue;
            const Vec4 margin = m_elements[child].desc.margin * m_scale;
            const Vec2 size = measure(child, inner) + Vec2{margin.x + margin.z, margin.y + margin.w};
            if (line.x > 0.0f && line.x + gap + size.x > inner.x + 0.01f) {
                all = {max(all.x, line.x), all.y + line.y + gap};
                line = {};
            }
            line = {line.x + (line.x > 0.0f ? gap : 0.0f) + size.x, max(line.y, size.y)};
        }
        all = {max(all.x, line.x), all.y + line.y};
    } else {
        for (u32 c = 0; c < e.children.size(); ++c) {
            const u32 child = m_elements[index].children[c];
            const Element& k = m_elements[child];
            if (!shows(k)) continue;
            const Vec4 margin = k.desc.margin * m_scale;
            const Vec2 around{margin.x + margin.z, margin.y + margin.w};
            const Vec2 space{max(inner.x - around.x, 0.0f), max(inner.y - around.y, 0.0f)};
            const bool fills = k.desc.width.kind == Length::Kind::Grow || (d.flow == Flow::Column && d.across == Align::Stretch && k.desc.width.kind == Length::Kind::Fit);
            const Vec2 size = measure(child, space, fills && outerX >= 0.0f ? space.x : -1.0f) + around;
            all.x = max(all.x, size.x);
            all.y = d.flow == Flow::Column ? all.y + size.y : max(all.y, size.y);
            ++count;
        }
        if (d.flow == Flow::Column && count > 1) all.y += gap * static_cast<f32>(count - 1);
    }
    content = {max(content.x, all.x), max(content.y, all.y)};
    Element& self = m_elements[index];
    Vec2 size{outerX >= 0.0f ? outerX : limited(content.x + pad.x + pad.z, 0), outerY >= 0.0f ? outerY : limited(content.y + pad.y + pad.w, 1)};
    if (d.scroll && outerY < 0.0f) size.y = min(size.y, room.y);
    self.measured[1] = self.measured[0];
    self.measured[0] = {m_epoch, room, size, width};
    return size;
}

// Shares the width of a row among its children.
void View::rowWidths(const Element& e, Vec2 inner, Array<f32>& widths) {
    const u32 count = e.children.size();
    const Array<u32> children = e.children;
    widths.resize(count);
    f32 used = 0.0f, shares = 0.0f, giving = 0.0f;
    u32 shown = 0;
    for (u32 c = 0; c < count; ++c) {
        widths[c] = 0.0f;
        const Element& k = m_elements[children[c]];
        if (!shows(k)) continue;
        const ElementDesc& d = k.desc;
        const f32 margin = (d.margin.x + d.margin.z) * m_scale;
        ++shown;
        used += margin;
        if (d.width.kind == Length::Kind::Grow) {
            shares += max(d.width.value, 0.0f);
            widths[c] = d.least.x * m_scale;
            continue;
        }
        widths[c] = measure(children[c], {max(inner.x - margin, 0.0f), inner.y}).x;
        used += widths[c];
        const Element& measured = m_elements[children[c]];
        if (measured.desc.width.kind == Length::Kind::Fit && measured.desc.wrap && !measured.text.empty()) giving += widths[c];
    }
    if (shown > 1) used += e.desc.gap * m_scale * static_cast<f32>(shown - 1);
    f32 rest = inner.x - used;
    if (rest < 0.0f && giving > 0.0f) { // text that can break lines gives way
        const f32 keep = max(giving + rest, 0.0f) / giving;
        for (u32 c = 0; c < count; ++c) {
            const Element& k = m_elements[children[c]];
            if (shows(k) && k.desc.width.kind == Length::Kind::Fit && k.desc.wrap && !k.text.empty()) widths[c] = floor(widths[c] * keep);
        }
        rest = 0.0f;
    }
    for (u32 c = 0; c < count && shares > 0.0f; ++c) {
        const Element& k = m_elements[children[c]];
        if (!shows(k) || k.desc.width.kind != Length::Kind::Grow) continue;
        widths[c] = max(widths[c], max(rest, 0.0f) * k.desc.width.value / shares);
        if (k.desc.most.x > 0.0f) widths[c] = min(widths[c], k.desc.most.x * m_scale);
    }
}

void View::arrange(u32 index, const Rect& rect) {
    {
        Element& e = m_elements[index];
        if (e.placed && e.desc.glide > 0.0f) e.glide += e.rect.min - rect.min;
        else e.glide = {};
        e.rect = rect;
        e.placed = true;
    }
    const ElementDesc& d = m_elements[index].desc;
    const Vec4 pad = d.padding * m_scale;
    Rect inner{{rect.min.x + pad.x, rect.min.y + pad.y}, {max(rect.max.x - pad.z, rect.min.x + pad.x), max(rect.max.y - pad.w, rect.min.y + pad.y)}};
    Element& e = m_elements[index];
    const f32 innerWidth = inner.width();
    if (!e.text.empty()) {
        const f32 wrap = d.wrap ? max(innerWidth, 1.0f) : 0.0f;
        const TextAlign align = d.textAlign == Align::Center ? TextAlign::Center : (d.textAlign == Align::End) != mirrored ? TextAlign::Right : TextAlign::Left;
        if (wrap != e.textWidth || align != TextAlign::Left) {
            e.layout.build(styleOf(e, m_scale), e.text, wrap, align);
            e.textWidth = align == TextAlign::Left ? wrap : -1.0f;
        }
    }
    const Array<u32> children = e.children;
    const f32 gap = d.gap * m_scale;
    e.view = inner.height();
    const auto place = [&](u32 child, Rect r) {
        if (mirrored) r = {{inner.min.x + inner.max.x - r.max.x, r.min.y}, {inner.min.x + inner.max.x - r.min.x, r.max.y}};
        arrange(child, r);
    };

    if (d.flow == Flow::Stack) {
        for (const u32 child : children) {
            const Element& k = m_elements[child];
            if (!shows(k)) continue;
            const Vec4 margin = k.desc.margin * m_scale;
            const Rect space{{inner.min.x + margin.x, inner.min.y + margin.y}, {max(inner.max.x - margin.z, inner.min.x + margin.x), max(inner.max.y - margin.w, inner.min.y + margin.y)}};
            const bool growX = k.desc.width.kind == Length::Kind::Grow, growY = k.desc.height.kind == Length::Kind::Grow;
            Vec2 size = measure(child, space.size(), growX ? space.width() : -1.0f);
            if (growY) size.y = space.height();
            const Vec2 at = space.min + (space.size() - size) * m_elements[child].desc.anchor;
            place(child, Rect::at({floor(at.x + 0.5f), floor(at.y + 0.5f)}, size));
        }
        return;
    }
    if (d.flow == Flow::Row && d.wrap) {
        arrangeWrapped(index, inner);
        return;
    }

    const u32 along = d.flow == Flow::Row ? 0 : 1, over = 1 - along;
    Array<f32> widths;
    if (along == 0) rowWidths(e, inner.size(), widths);
    Array<Vec2> sizes;
    sizes.resize(children.size());
    f32 used = 0.0f, shares = 0.0f;
    u32 shown = 0;
    for (u32 c = 0; c < children.size(); ++c) {
        const Element& k = m_elements[children[c]];
        if (!shows(k)) continue;
        const Vec4 margin = k.desc.margin * m_scale;
        const Vec2 around{margin.x + margin.z, margin.y + margin.w};
        const Vec2 space{max(inner.width() - around.x, 0.0f), max(inner.height() - around.y, 0.0f)};
        const bool stretch = d.across == Align::Stretch;
        if (along == 0) {
            sizes[c] = measure(children[c], space, widths[c]);
            sizes[c].x = widths[c];
            const Length& height = m_elements[children[c]].desc.height;
            if (height.kind == Length::Kind::Grow || (height.kind == Length::Kind::Fit && stretch)) sizes[c].y = space.y;
        } else {
            const Length& width = k.desc.width;
            const bool fills = width.kind == Length::Kind::Grow || (width.kind == Length::Kind::Fit && stretch);
            f32 wide = space.x;
            if (fills && k.desc.most.x > 0.0f) wide = min(wide, k.desc.most.x * m_scale);
            sizes[c] = measure(children[c], space, fills ? wide : -1.0f);
            const Element& measured = m_elements[children[c]];
            if (measured.desc.height.kind == Length::Kind::Grow) {
                shares += max(measured.desc.height.value, 0.0f);
                sizes[c].y = measured.desc.least.y * m_scale;
            }
        }
        used += around[along] + (along == 1 && m_elements[children[c]].desc.height.kind == Length::Kind::Grow ? 0.0f : sizes[c][along]);
        ++shown;
    }
    if (shown > 1) used += gap * static_cast<f32>(shown - 1);
    f32 rest = inner.size()[along] - used;
    if (along == 1 && shares > 0.0f) {
        for (u32 c = 0; c < children.size(); ++c) {
            const Element& k = m_elements[children[c]];
            if (!shows(k) || k.desc.height.kind != Length::Kind::Grow) continue;
            sizes[c].y = max(sizes[c].y, max(rest, 0.0f) * k.desc.height.value / shares);
            if (k.desc.most.y > 0.0f) sizes[c].y = min(sizes[c].y, k.desc.most.y * m_scale);
        }
        rest = 0.0f;
    }
    if (m_elements[index].desc.scroll && along == 1) {
        Element& self = m_elements[index];
        self.content = used;
        const f32 most = max(used - self.view, 0.0f);
        self.scroll = min(self.scroll, most);
        self.scrollTo = min(self.scrollTo, most);
        rest = max(rest, 0.0f);
    }
    const Align align = d.align, across = d.across;
    f32 at = inner.min[along] + (align == Align::Spread ? 0.0f : max(rest, 0.0f) * startOf(align));
    const f32 between = gap + (align == Align::Spread && shown > 1 ? max(rest, 0.0f) / static_cast<f32>(shown - 1) : 0.0f);
    for (u32 c = 0; c < children.size(); ++c) {
        const Element& k = m_elements[children[c]];
        if (!shows(k)) continue;
        const Vec4 margin = k.desc.margin * m_scale;
        const Vec2 before{margin.x, margin.y}, after{margin.z, margin.w};
        const f32 room = inner.size()[over] - before[over] - after[over];
        Vec2 position;
        position[along] = floor(at + before[along] + 0.5f);
        position[over] = floor(inner.min[over] + before[over] + (room - sizes[c][over]) * startOf(across) + 0.5f);
        // Its end is rounded too, so that neighbours meet
        Vec2 end = position + sizes[c];
        end[along] = floor(at + before[along] + sizes[c][along] + 0.5f);
        at += before[along] + sizes[c][along] + after[along] + between;
        place(children[c], {position, end});
    }
}

void View::arrangeWrapped(u32 index, const Rect& inner) {
    const ElementDesc& d = m_elements[index].desc;
    const Array<u32> children = m_elements[index].children;
    const f32 gap = d.gap * m_scale;
    const Align align = d.align, across = d.across;
    Array<Vec2> sizes;
    sizes.resize(children.size());
    for (u32 c = 0; c < children.size(); ++c) {
        if (!shows(m_elements[children[c]])) continue;
        const Vec4 margin = m_elements[children[c]].desc.margin * m_scale;
        sizes[c] = measure(children[c], inner.size()) + Vec2{margin.x + margin.z, margin.y + margin.w};
    }
    f32 y = inner.min.y;
    for (u32 begin = 0; begin < children.size();) {
        Vec2 line;
        u32 end = begin, shown = 0;
        for (; end < children.size(); ++end) {
            if (!shows(m_elements[children[end]])) continue;
            if (shown > 0 && line.x + gap + sizes[end].x > inner.width() + 0.01f) break;
            line = {line.x + (shown > 0 ? gap : 0.0f) + sizes[end].x, max(line.y, sizes[end].y)};
            ++shown;
        }
        const f32 rest = max(inner.width() - line.x, 0.0f);
        f32 x = inner.min.x + (align == Align::Spread ? 0.0f : rest * startOf(align));
        for (u32 c = begin; c < end; ++c) {
            if (!shows(m_elements[children[c]])) continue;
            const Vec4 margin = m_elements[children[c]].desc.margin * m_scale;
            const Vec2 size = sizes[c] - Vec2{margin.x + margin.z, margin.y + margin.w};
            Rect r = Rect::at({floor(x + margin.x + 0.5f), floor(y + margin.y + (line.y - sizes[c].y) * startOf(across) + 0.5f)}, size);
            if (mirrored) r = {{inner.min.x + inner.max.x - r.max.x, r.min.y}, {inner.min.x + inner.max.x - r.min.x, r.max.y}};
            arrange(children[c], r);
            x += sizes[c].x + gap + (align == Align::Spread && shown > 1 ? rest / static_cast<f32>(shown - 1) : 0.0f);
        }
        y += line.y + gap;
        begin = end;
    }
    Element& e = m_elements[index];
    e.content = max(y - gap - inner.min.y, 0.0f);
    const f32 most = max(e.content - e.view, 0.0f);
    e.scroll = min(e.scroll, most);
    e.scrollTo = min(e.scrollTo, most);
}

// --- Looks and movement ------------------------------------------------------------------------------------------

Look View::targetLook(u32 index) const {
    const Element& e = m_elements[index];
    Look look = e.desc.look;
    if (e.changed == 0) return look;
    const ElementId id = idOf(index);
    bool disabled = e.desc.disabled;
    for (u32 i = index; i != 0 && !disabled; i = m_elements[i].parent) disabled = m_elements[i].desc.disabled;
    const bool pressed = m_pressed == id && (m_hovered == id || e.desc.slider);
    const bool states[] = {e.desc.checked, m_focus == id && m_showFocus, m_hovered == id && !m_touch, pressed, disabled};
    for (u32 s = 0; s < 5; ++s) {
        if (!states[s] || !(e.changed >> s & 1)) continue;
        const LookChange& c = e.changes[s];
        look.fill = c.fill.valueOr(look.fill);
        look.fillBottom = c.fillBottom.valueOr(look.fillBottom);
        look.border = c.border.valueOr(look.border);
        look.text = c.text.valueOr(look.text);
        look.tint = c.tint.valueOr(look.tint);
        look.borderWidth = c.borderWidth.valueOr(look.borderWidth);
        look.opacity = c.opacity.valueOr(look.opacity);
        look.scale = c.scale.valueOr(look.scale);
        look.shadow = c.shadow.valueOr(look.shadow);
        look.offset = c.offset.valueOr(look.offset);
    }
    return look;
}

Vec4 View::property(const Element& e, Property property) const {
    switch (property) {
    case Property::Opacity: return {e.opacity, 0, 0, 0};
    case Property::Scale: return {e.scale, 0, 0, 0};
    case Property::Offset: return {e.offset.x, e.offset.y, 0, 0};
    case Property::Size: {
        const Vec2 now = e.rect.size() * (1.0f / m_scale);
        return {e.desc.width.kind == Length::Kind::Units ? e.desc.width.value : now.x, e.desc.height.kind == Length::Kind::Units ? e.desc.height.value : now.y, 0, 0};
    }
    case Property::Value: return {e.desc.value, 0, 0, 0};
    case Property::Fill: return toVec(e.desc.look.fill);
    case Property::Text: return toVec(e.desc.look.text);
    case Property::Tint: return toVec(e.desc.look.tint);
    case Property::Scroll: return {e.scrollTo / m_scale, 0, 0, 0};
    }
    return {};
}

void View::setProperty(Element& e, Property property, Vec4 value) {
    switch (property) {
    case Property::Opacity: e.opacity = value.x; break;
    case Property::Scale: e.scale = value.x; break;
    case Property::Offset: e.offset = {value.x, value.y}; break;
    case Property::Size: {
        const Length width(value.x), height(value.y);
        if (e.desc.width == width && e.desc.height == height) break;
        e.desc.width = width;
        e.desc.height = height;
        m_dirty = true;
        break;
    }
    case Property::Value: e.desc.value = clamp(value.x, 0.0f, 1.0f); break;
    case Property::Fill: e.desc.look.fill = toColor(value); break;
    case Property::Text: e.desc.look.text = toColor(value); break;
    case Property::Tint: e.desc.look.tint = toColor(value); break;
    case Property::Scroll: e.scroll = e.scrollTo = clamp(value.x * m_scale, 0.0f, max(e.content - e.view, 0.0f)); break;
    }
}

void View::animate(ElementId id, Property property, Vec4 to, const Motion& motion) {
    if (!get(id)) return;
    if (!motion.next) {
        for (u32 i = m_animations.size(); i-- > 0;) {
            if (m_animations[i].element == id && m_animations[i].property == property) m_animations.removeAt(i);
        }
    }
    Animation a;
    a.element = id;
    a.property = property;
    a.to = to;
    a.motion = motion;
    m_animations.push(a);
}

void View::animate(ElementId id, Property property, Vec4 from, Vec4 to, const Motion& motion) {
    if (!get(id)) return;
    animate(id, property, to, motion);
    m_animations.back().from = from;
    m_animations.back().hasFrom = true;
    if (!motion.next) setProperty(*get(id), property, from);
}

void View::stopAnimations(ElementId id) {
    for (u32 i = m_animations.size(); i-- > 0;) {
        if (m_animations[i].element == id) m_animations.removeAt(i);
    }
}

bool View::animating(ElementId id) const {
    for (const Animation& a : m_animations) {
        if (a.element == id) return true;
    }
    return false;
}

void View::updateElement(u32 index, f32 delta) {
    Element& e = m_elements[index];
    // Coming and going
    const f32 whole = e.desc.appear.seconds + e.desc.appear.delay;
    if (e.wanted) {
        const bool was = e.presence > 0.0f;
        e.presence = whole > 0.0f ? min(e.presence + max(delta, 1e-6f), whole) : 1.0f;
        if (!was) m_dirty = true;
    } else if (e.presence > 0.0f) {
        e.presence = e.desc.appear.seconds > 0.0f ? max(e.presence - delta, 0.0f) : 0.0f;
        if (e.presence <= 0.0f) {
            e.placed = false;
            m_dirty = true;
        }
    }
    // The look of its state
    const Look target = targetLook(index);
    if (target != e.target) {
        e.from = e.shown;
        e.target = target;
        e.lookTime = 0.0f;
    }
    e.lookTime += delta;
    const f32 t = e.desc.transition > 0.0f ? e.lookTime / e.desc.transition : 1.0f;
    e.shown = t >= 1.0f ? e.target : blend(e.from, e.target, ease(Ease::QuadOut, t));
    // Scrolling and gliding
    const f32 rest = e.scrollTo - e.scroll;
    e.scroll = abs(rest) < 0.5f ? e.scrollTo : e.scroll + rest * (1.0f - exp(-20.0f * delta));
    if (e.glide.x != 0.0f || e.glide.y != 0.0f) {
        e.glide *= e.desc.glide > 0.0f ? exp(-4.6f * delta / e.desc.glide) : 0.0f; // 1% is left after the time
        if (length(e.glide) < 0.5f) e.glide = {};
    }
}

void View::update(Vec2 screen, f32 scale, f64 deltaSeconds) {
    const f32 delta = static_cast<f32>(clamp(deltaSeconds, 0.0, 0.25));
    scale = clamp(scale, 0.1f, 10.0f);
    if (screen != m_screen || scale != m_scale) {
        m_screen = screen;
        m_scale = scale;
        m_dirty = true;
        for (Element& e : m_elements) e.placed = false; // no gliding
    }

    // What a finger or the mouse is on, though it did not move itself
    if (m_moveX != 0 || m_moveY != 0 || m_sequence != 0) {
        const u32 scope = modalElement();
        const u32 current = get(m_focus) && usable(static_cast<u32>(m_focus)) && inside(static_cast<u32>(m_focus), scope) ? static_cast<u32>(m_focus) : kMaxU32;
        u32 next = kMaxU32;
        if (current == kMaxU32 || m_sequence != 0) {
            // In the order of the tree
            Array<u32> order, open;
            open.push(scope);
            while (!open.empty()) {
                const u32 i = open.back();
                open.pop();
                if (!shows(m_elements[i])) continue;
                if (usable(i)) order.push(i);
                for (u32 c = m_elements[i].children.size(); c-- > 0;) open.push(m_elements[i].children[c]);
            }
            if (!order.empty()) {
                const i32 total = static_cast<i32>(order.size());
                i32 at = m_sequence < 0 ? 0 : -1;
                for (i32 i = 0; i < total; ++i) at = order[static_cast<u32>(i)] == current ? i : at;
                next = order[static_cast<u32>(((at + (m_sequence != 0 ? m_sequence : 1)) % total + total) % total)];
            }
        } else if (m_elements[current].desc.slider && m_moveX != 0) {
            const u32 steps = m_elements[current].desc.steps;
            const f32 direction = mirrored ? -1.0f : 1.0f;
            setSlider(current, m_elements[current].desc.value + direction * static_cast<f32>(m_moveX) / static_cast<f32>(steps > 0 ? steps : 20));
        } else {
            const Rect from = m_elements[current].drawn;
            const u32 axis = m_moveX != 0 ? 0 : 1, across = 1 - axis;
            const f32 direction = static_cast<f32>(axis == 0 ? m_moveX : m_moveY);
            f32 best = 3.4e38f;
            for (u32 i = 0; i < m_elements.size(); ++i) {
                if (i == current || !usable(i) || !inside(i, scope)) continue;
                const Rect& to = m_elements[i].drawn;
                const f32 ahead = direction > 0.0f ? to.min[axis] - from.max[axis] : from.min[axis] - to.max[axis];
                if (ahead < -1.0f) continue;
                const f32 aside = max(max(to.min[across] - from.max[across], from.min[across] - to.max[across]), 0.0f);
                const f32 score = ahead + aside * 3.0f + abs(to.center()[across] - from.center()[across]) * 0.05f;
                if (score < best) {
                    best = score;
                    next = i;
                }
            }
        }
        m_moveX = m_moveY = m_sequence = 0;
        m_showFocus = true;
        if (next != kMaxU32) {
            m_focus = idOf(next);
            scrollIntoView(next);
            event(ViewEvent::Kind::Focused, m_focus);
        }
    }

    for (u32 i = 0; i < m_animations.size();) {
        Animation& a = m_animations[i];
        Element* e = get(a.element);
        bool waits = false; // for one before it
        for (u32 k = 0; k < i; ++k) waits = waits || (m_animations[k].element == a.element && m_animations[k].property == a.property);
        if (!e) {
            m_animations.removeAt(i);
            continue;
        }
        if (waits) {
            ++i;
            continue;
        }
        a.time += delta;
        const f32 at = a.time - a.motion.delay;
        if (at < 0.0f) {
            ++i;
            continue;
        }
        if (!a.started) {
            a.started = true;
            if (!a.hasFrom) a.from = property(*e, a.property);
        }
        const f32 seconds = max(a.motion.seconds, 1e-4f);
        const u32 round = static_cast<u32>(at / seconds);
        const bool done = a.motion.repeats != 0 && round >= a.motion.repeats;
        const u32 shownRound = done ? a.motion.repeats - 1 : round;
        const f32 part = done ? 1.0f : at / seconds - static_cast<f32>(round);
        const f32 t = ease(a.motion.ease, a.motion.backAndForth && shownRound % 2 == 1 ? 1.0f - part : part);
        setProperty(*e, a.property, a.from + (a.to - a.from) * t);
        if (!done) {
            ++i;
            continue;
        }
        // The next one gets only the rest of this step
        for (u32 k = i + 1; k < m_animations.size(); ++k) {
            if (m_animations[k].element != a.element || m_animations[k].property != a.property) continue;
            m_animations[k].time = at - seconds * static_cast<f32>(a.motion.repeats) - delta;
            break;
        }
        m_animations.removeAt(i);
    }

    for (u32 i = 1; i < m_elements.size(); ++i) {
        if (!m_elements[i].used) continue;
        updateElement(i, delta);
        if (m_elements[i].leaving && m_elements[i].presence <= 0.0f) removeNow(i);
    }
    m_elements[0].presence = 1.0f;

    if (m_dirty) {
        ++m_epoch;
        ++m_layouts;
        m_dirty = false;
        arrange(0, {{0, 0}, m_screen});
    }
    m_events = move(m_pending);
    m_pending.clear();
}

// --- Drawing -----------------------------------------------------------------------------------------------------

void View::draw(DrawList& list) {
    for (Element& e : m_elements) e.onScreen = false;
    drawElement(0, list, {});
    // What is under the mouse now may not be what was there when it moved
    if (!m_touch && m_pointer != kNowhere) {
        const u32 hit = hitAt(m_pointer);
        const ElementId over = hit != kMaxU32 && m_elements[hit].desc.button ? idOf(hit) : 0;
        if (over != m_hovered) {
            m_hovered = over;
            if (over != 0) event(ViewEvent::Kind::Hovered, over);
        }
    }
}

void View::drawElement(u32 index, DrawList& list, const Placement& outer) {
    Element& e = m_elements[index];
    if (!shows(e)) return;
    const ElementDesc& d = e.desc;
    const Look& look = e.shown;
    Vec2 offset = (look.offset + e.offset) * m_scale + e.glide;
    f32 scale = look.scale * e.scale, opacity = look.opacity * e.opacity;
    const Appear& appear = d.appear;
    if (appear.seconds > 0.0f || appear.delay > 0.0f) {
        const f32 way = e.wanted ? e.presence - appear.delay : e.presence;
        const f32 t = appear.seconds > 0.0f ? ease(appear.ease, way / appear.seconds) : way > 0.0f ? 1.0f : 0.0f;
        offset += appear.offset * (m_scale * (1.0f - t));
        scale *= lerp(appear.scale, 1.0f, t);
        opacity *= clamp(lerp(appear.opacity, 1.0f, t), 0.0f, 1.0f);
    }
    // Around its middle
    Placement p;
    p.scale = outer.scale * scale;
    const Vec2 center = e.rect.center();
    p.offset = (center + offset) * outer.scale + outer.offset - center * p.scale;
    p.opacity = outer.opacity * opacity;
    if (p.opacity < 0.002f || p.scale <= 0.0f) return;
    const auto map = [&](const Rect& r) { return Rect{r.min * p.scale + p.offset, r.max * p.scale + p.offset}; };
    const auto pale = [&](Color c) { return p.opacity < 1.0f ? c.faded(p.opacity) : c; };
    const Rect box = map(e.rect);
    const f32 units = m_scale * p.scale;
    e.drawn = box;
    e.hit = box.intersected(list.clip());
    e.onScreen = true;

    if (look.shadow > 0.0f) list.shadow(box, look.shadow * units, pale(look.shadowColor), look.radius * units);
    if (look.fill.a || look.fillBottom.a || (look.border.a && look.borderWidth > 0.0f)) {
        BoxStyle style;
        style.fill = pale(look.fill);
        style.gradient = look.fillBottom.a != 0;
        style.fillBottom = pale(look.fillBottom);
        style.border = pale(look.border);
        style.borderWidth = look.borderWidth * units;
        style.radius = look.radius * units;
        list.box(box, style);
    }
    const Vec4 pad = d.padding * m_scale;
    const Rect inner{{e.rect.min.x + pad.x, e.rect.min.y + pad.y}, {max(e.rect.max.x - pad.z, e.rect.min.x + pad.x), max(e.rect.max.y - pad.w, e.rect.min.y + pad.y)}};
    if (d.image != 0) {
        const bool sliced = d.slice.x + d.slice.y + d.slice.z + d.slice.w > 0.0f;
        if (sliced) list.nineSlice(d.image, box, d.imageSize, d.slice, units, pale(look.tint));
        else list.image(d.image, map(inner), {{0, 0}, {1, 1}}, pale(look.tint), look.radius * units);
    }
    if (d.bar.a && d.value > 0.0f) {
        const Rect whole = map(inner);
        Rect part = whole;
        if (mirrored) part.min.x = part.max.x - part.width() * d.value;
        else part.max.x = part.min.x + part.width() * d.value;
        // Cut from the full one, so that the corners stay round
        list.pushClip(part);
        list.box(whole, {.fill = pale(d.bar), .fillBottom = pale(d.barBottom), .gradient = d.barBottom.a != 0, .radius = max(look.radius * units - pad.x * p.scale, 0.0f)});
        list.popClip();
    }
    if (!e.text.empty()) {
        const TextLayout* layout = &e.layout;
        TextLayout scaled;
        const TextAlign align = d.textAlign == Align::Center ? TextAlign::Center : (d.textAlign == Align::End) != mirrored ? TextAlign::Right : TextAlign::Left;
        if (p.scale != 1.0f) {
            scaled.build(styleOf(e, units), e.text, d.wrap ? inner.width() * p.scale + 0.5f : 0.0f, align);
            layout = &scaled;
        }
        const Rect room = map(inner);
        const f32 part = align == TextAlign::Center ? 0.5f : align == TextAlign::Right ? 1.0f : 0.0f;
        const f32 x = d.wrap ? room.min.x : room.min.x + (room.width() - layout->size().x) * part;
        list.text({floor(x + 0.5f), floor(room.min.y + (room.height() - layout->size().y) * (e.children.empty() ? 0.5f : 0.0f) + 0.5f)}, *layout, pale(look.text));
    }

    const bool clips = d.clip || d.scroll;
    if (clips) list.pushClip(box);
    Placement inside = p;
    if (d.scroll) inside.offset.y -= floor(e.scroll * p.scale + 0.5f);
    for (u32 c = 0; c < e.children.size(); ++c) {
        const u32 child = m_elements[index].children[c];
        drawElement(child, list, inside);
    }
    const Element& self = m_elements[index];
    if (d.scroll && self.content > self.view + 1.0f) {
        const f32 wide = 4.0f * units, tall = max(box.height() * self.view / self.content, 16.0f * units), room = box.height() - tall - 2.0f * wide;
        const f32 top = box.min.y + wide + room * self.scroll / (self.content - self.view), x = mirrored ? box.min.x + wide * 0.5f : box.max.x - wide * 1.5f;
        list.fill(Rect::at({x, top}, {wide, tall}), pale(look.text.faded(0.4f)), wide * 0.5f);
    }
    if (clips) list.popClip();
    if (d.button && m_showFocus && m_focus == idOf(index) && !(self.changed >> static_cast<u32>(ElementState::Focused) & 1)) {
        list.frame(box.grown(3.0f * units), pale(Color::hex(0xFFC857)), 2.0f * units, (look.radius + 3.0f) * units);
    }
}

// --- Input -------------------------------------------------------------------------------------------------------

bool View::had(ElementId id, ViewEvent::Kind kind) const {
    for (const ViewEvent& e : m_events) {
        if (e.element == id && e.kind == kind) return true;
    }
    return false;
}

bool View::cancelled() const {
    for (const ViewEvent& e : m_events) {
        if (e.kind == ViewEvent::Kind::Cancelled) return true;
    }
    return false;
}

bool View::inside(u32 index, u32 ancestor) const {
    while (index != ancestor && index != 0) index = m_elements[index].parent;
    return index == ancestor;
}

u32 View::modalElement() const {
    u32 found = 0;
    Array<u32> open;
    open.push(0);
    while (!open.empty()) {
        const u32 i = open.back();
        open.pop();
        const Element& e = m_elements[i];
        if (!e.used || !e.wanted) continue;
        if (e.desc.modal) found = i;
        for (u32 c = e.children.size(); c-- > 0;) open.push(e.children[c]);
    }
    return found;
}

bool View::usable(u32 index) const {
    const Element& e = m_elements[index];
    if (!e.used || !e.desc.button) return false;
    for (u32 i = index;; i = m_elements[i].parent) {
        if (!m_elements[i].wanted || m_elements[i].desc.disabled) return false;
        if (i == 0) return true;
    }
}

u32 View::hitAt(Vec2 point) const {
    // The last one drawn there
    const u32 scope = modalElement();
    u32 found = kMaxU32;
    Array<u32> open;
    open.push(0);
    while (!open.empty()) {
        const u32 i = open.back();
        open.pop();
        const Element& e = m_elements[i];
        if (!e.used || !e.onScreen || !e.wanted) continue;
        const bool reacts = e.desc.button || e.desc.blocks || e.desc.scroll || e.desc.modal;
        if (reacts && e.hit.contains(point) && inside(i, scope)) found = i;
        for (u32 c = e.children.size(); c-- > 0;) open.push(e.children[c]);
    }
    if (found == kMaxU32 && scope != 0) return scope;
    if (found != kMaxU32 && m_elements[found].desc.button && !usable(found)) return m_elements[found].parent; // takes the click, does nothing
    return found;
}

void View::setSlider(u32 index, f32 value) {
    ElementDesc& d = m_elements[index].desc;
    value = clamp(value, 0.0f, 1.0f);
    if (d.steps > 0) value = floor(value * static_cast<f32>(d.steps) + 0.5f) / static_cast<f32>(d.steps);
    if (value == d.value) return;
    d.value = value;
    event(ViewEvent::Kind::Changed, idOf(index));
}

void View::slideTo(u32 index, f32 x) {
    const Element& e = m_elements[index];
    const f32 factor = e.rect.width() > 0.0f ? e.drawn.width() / e.rect.width() : 1.0f;
    const f32 left = e.drawn.min.x + e.desc.padding.x * m_scale * factor, right = e.drawn.max.x - e.desc.padding.z * m_scale * factor;
    const f32 part = right > left ? (x - left) / (right - left) : 0.0f;
    setSlider(index, mirrored ? 1.0f - part : part);
}

void View::activate(u32 index) {
    ElementDesc& d = m_elements[index].desc;
    if (d.toggle) {
        d.checked = !d.checked;
        event(ViewEvent::Kind::Changed, idOf(index));
    }
    event(ViewEvent::Kind::Clicked, idOf(index));
}

void View::scrollIntoView(u32 index) {
    for (u32 i = m_elements[index].parent; i != 0; i = m_elements[i].parent) {
        Element& e = m_elements[i];
        if (!e.desc.scroll) continue;
        const f32 margin = 8.0f * m_scale, top = m_elements[index].rect.min.y - e.rect.min.y, bottom = m_elements[index].rect.max.y - e.rect.min.y;
        const f32 most = max(e.content - e.view, 0.0f);
        if (top - margin < e.scrollTo) e.scrollTo = clamp(top - margin, 0.0f, most);
        else if (bottom + margin > e.scrollTo + e.rect.height()) e.scrollTo = clamp(bottom + margin - e.rect.height(), 0.0f, most);
    }
}

void View::setFocus(ElementId id) {
    m_focus = get(id) ? id : 0;
    if (m_focus != 0) scrollIntoView(static_cast<u32>(m_focus));
}

void View::navigate(Navigation action) {
    switch (action) {
    case Navigation::Up: --m_moveY; break;
    case Navigation::Down: ++m_moveY; break;
    case Navigation::Left: --m_moveX; break;
    case Navigation::Right: ++m_moveX; break;
    case Navigation::Next: ++m_sequence; break;
    case Navigation::Previous: --m_sequence; break;
    case Navigation::Activate:
        m_showFocus = true;
        if (get(m_focus) && usable(static_cast<u32>(m_focus)) && inside(static_cast<u32>(m_focus), modalElement())) {
            event(ViewEvent::Kind::Pressed, m_focus);
            activate(static_cast<u32>(m_focus));
        }
        break;
    case Navigation::Cancel: event(ViewEvent::Kind::Cancelled, m_focus); break;
    }
}

bool View::handleEvent(const platform::Event& e) {
    using platform::EventType, platform::Key;
    const auto scrollOf = [&](u32 index) { // the nearest one that can
        for (u32 i = index; i != 0 && i != kMaxU32; i = m_elements[i].parent) {
            if (m_elements[i].desc.scroll && m_elements[i].content > m_elements[i].view) return i;
        }
        return kMaxU32;
    };
    const auto press = [&](Vec2 point) {
        m_pointer = point;
        m_showFocus = false;
        const u32 hit = hitAt(point);
        m_pressY = point.y;
        m_pressed = m_scrolling = 0;
        if (hit == kMaxU32) return false;
        if (m_elements[hit].desc.button) {
            m_pressed = m_hovered = idOf(hit);
            if (m_focus != 0) m_focus = m_pressed;
            event(ViewEvent::Kind::Pressed, m_pressed);
            if (m_elements[hit].desc.slider) slideTo(hit, point.x);
        }
        return true;
    };
    const auto moved = [&](Vec2 point) {
        const Vec2 before = m_pointer;
        m_pointer = point;
        Element* held = get(m_pressed);
        if (held && held->desc.slider) {
            slideTo(static_cast<u32>(m_pressed), point.x);
            return true;
        }
        const u32 hit = hitAt(point);
        if (m_touch) {
            if (m_scrolling == 0 && abs(point.y - m_pressY) > 10.0f * m_scale) {
                const u32 region = scrollOf(hit);
                if (region != kMaxU32) {
                    m_scrolling = idOf(region);
                    m_pressed = 0;
                }
            }
            if (Element* region = get(m_scrolling)) {
                region->scroll = region->scrollTo = clamp(region->scrollTo + before.y - point.y, 0.0f, max(region->content - region->view, 0.0f));
                return true;
            }
        }
        const ElementId over = hit != kMaxU32 && m_elements[hit].desc.button ? idOf(hit) : 0;
        if (over != m_hovered) {
            m_hovered = over;
            if (over != 0) event(ViewEvent::Kind::Hovered, over);
        }
        return held != nullptr;
    };
    const auto let = [&](Vec2 point) {
        const bool ours = m_pressed != 0 || m_scrolling != 0;
        const u32 hit = hitAt(point);
        if (m_pressed != 0 && get(m_pressed) && hit == static_cast<u32>(m_pressed)) activate(hit);
        m_pressed = m_scrolling = 0;
        return ours;
    };
    switch (e.type) {
    case EventType::MouseMove:
        m_touch = false;
        return moved({static_cast<f32>(e.mouseMove.x), static_cast<f32>(e.mouseMove.y)});
    case EventType::MouseButtonDown:
        m_touch = false;
        if (e.mouseButton.button != platform::MouseButton::Left) return hitAt(m_pointer) != kMaxU32;
        return press({static_cast<f32>(e.mouseButton.x), static_cast<f32>(e.mouseButton.y)});
    case EventType::MouseButtonUp:
        if (e.mouseButton.button != platform::MouseButton::Left) return false;
        return let({static_cast<f32>(e.mouseButton.x), static_cast<f32>(e.mouseButton.y)});
    case EventType::MouseWheel: {
        const u32 hit = hitAt(m_pointer), region = scrollOf(hit);
        if (region != kMaxU32) {
            Element& s = m_elements[region];
            s.scrollTo = clamp(s.scrollTo - e.mouseWheel.delta * 60.0f * m_scale, 0.0f, max(s.content - s.view, 0.0f));
        }
        return hit != kMaxU32;
    }
    case EventType::MouseLeave:
        if (m_pressed == 0) {
            m_pointer = kNowhere;
            m_hovered = 0;
        }
        return false;
    case EventType::TouchBegin:
        if (m_touch && (m_pressed != 0 || m_scrolling != 0)) return hitAt({e.touch.x, e.touch.y}) != kMaxU32;
        m_touch = true;
        m_finger = e.touch.id;
        return press({e.touch.x, e.touch.y});
    case EventType::TouchMove: return m_touch && e.touch.id == m_finger && moved({e.touch.x, e.touch.y});
    case EventType::TouchEnd:
    case EventType::TouchCancel: {
        if (!m_touch || e.touch.id != m_finger) return false;
        if (e.type == EventType::TouchCancel) m_pressed = 0;
        const bool ours = let({e.touch.x, e.touch.y});
        m_hovered = 0;
        m_pointer = kNowhere;
        return ours;
    }
    case EventType::KeyDown:
        if (m_focus == 0) return false;
        switch (e.key.key) {
        case Key::Up: navigate(Navigation::Up); return true;
        case Key::Down: navigate(Navigation::Down); return true;
        case Key::Left: navigate(Navigation::Left); return true;
        case Key::Right: navigate(Navigation::Right); return true;
        case Key::Tab: navigate(e.key.modifiers & platform::kModifierShift ? Navigation::Previous : Navigation::Next); return true;
        case Key::Enter:
        case Key::NumpadEnter:
        case Key::Space:
            if (!e.key.repeat) navigate(Navigation::Activate);
            return true;
        case Key::Escape: navigate(Navigation::Cancel); return true;
        default: return false;
        }
    case EventType::FocusLost:
        m_pressed = m_scrolling = 0;
        return false;
    default: return false;
    }
}

} // namespace nt::ui
