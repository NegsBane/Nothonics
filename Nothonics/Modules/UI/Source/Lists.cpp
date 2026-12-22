#include <Nothonics/Math/Scalar.h>
#include <Nothonics/UI/Context.h>

namespace nt::ui {

// --- Choices -----------------------------------------------------------------------------------------------------

// After a choice: closes the list or menu it was made in, with the menus around it.
void Context::closeMenus() {
    if (!m_window || m_window->layer != Layer::Popup) return;
    i32 index = popupIndex(m_window->id);
    if (index < 0 || !m_popups[static_cast<u32>(index)].menu) return;
    while (index > 0 && m_popups[static_cast<u32>(index - 1)].menu) --index;
    closePopupsFrom(static_cast<u32>(index));
}

bool Context::beginCombo(StringView label, StringView preview) {
    StringView shown;
    const Id id = visibleId(label, shown), popup = combine(id, "#list");
    const Rect rect = placeField(shown);
    const Response r = interactId(id, rect, true);
    const f32 side = rect.height(), pad = floor(m_style.itemPadding.x * 0.7f);
    m_window->list.box(rect, {.fill = dimmed(r.hovered ? m_style.itemHot : m_style.item), .border = dimmed(m_style.border), .borderWidth = m_style.borderWidth, .radius = m_style.radius});
    drawFocus(id, rect);
    drawText({{rect.min.x + pad, rect.min.y}, {rect.max.x - side, rect.max.y}}, preview, m_style.text);
    drawArrow({rect.max.x - side * 0.5f, rect.center().y}, m_style.fontSize * 0.22f, 1, m_style.textDim);
    if (r.clicked) {
        openPopupAt(popup, {rect.min.x, rect.max.y}, true, rect.width());
        m_popups.back().menu = true;
    }
    const i32 index = popupIndex(popup);
    return index >= 0 && beginFloating(m_popups[static_cast<u32>(index)], false, {}, 0.0f);
}

void Context::endCombo() { endPopup(); }

bool Context::combo(StringView label, u32& index, Span<const StringView> options) {
    if (!beginCombo(label, index < options.size() ? options[index] : StringView())) return false;
    bool changed = false;
    for (u32 i = 0; i < options.size(); ++i) {
        pushId(i);
        if (selectable(options[i], i == index)) {
            changed = index != i;
            index = i;
        }
        popId();
    }
    endCombo();
    return changed;
}

bool Context::listBox(StringView label, u32& index, Span<const StringView> options, u32 visibleRows) {
    StringView shown;
    const Id id = visibleId(label, shown);
    if (!shown.empty()) this->label(shown);
    m_ids.push(id);
    const f32 row = itemHeight() + m_style.spacing;
    beginScroll("list", (static_cast<f32>(visibleRows) * row + floor(5.0f * m_scale) * 2.0f - m_style.spacing) / m_scale);
    const RowRange rows = beginRows(static_cast<u32>(options.size()));
    bool changed = false;
    for (u32 i = rows.begin; i < rows.end; ++i) {
        pushId(i);
        if (selectable(options[i], i == index)) {
            changed = index != i;
            index = i;
        }
        popId();
    }
    endRows();
    endScroll();
    m_ids.pop();
    return changed;
}

// --- Trees -------------------------------------------------------------------------------------------------------

bool Context::section(StringView label, bool open) {
    StringView shown;
    const Id id = visibleId(label, shown);
    u32& state = this->state(id, open ? 1 : 0);
    const f32 side = textHeight();
    const Rect rect = place({0.0f, itemHeight()}, true, measureText(headingStyle(m_style.fontSize), shown).x + side + 2.0f * m_style.itemPadding.x);
    const Response r = interactId(id, rect, true);
    if (r.clicked) state ^= 1u;
    m_window->list.fill(rect, dimmed(r.held ? m_style.itemDown : r.hovered ? m_style.itemHot : m_style.item), m_style.radius);
    drawFocus(id, rect);
    drawArrow({rect.min.x + m_style.itemPadding.x * 0.6f + side * 0.4f, rect.center().y}, m_style.fontSize * 0.24f, state & 1u, m_style.textDim);
    m_layout.build(headingStyle(m_style.fontSize), shown);
    m_window->list.text({rect.min.x + side + m_style.itemPadding.x * 0.6f, floor(rect.center().y - m_layout.size().y * 0.5f + 0.5f)}, m_layout, dimmed(m_style.text));
    return state != 0;
}

bool Context::beginTree(StringView label, bool open, bool leaf, bool selected) {
    StringView shown;
    const Id id = visibleId(label, shown);
    u32& state = this->state(id, open ? 1 : 0);
    const f32 side = textHeight();
    const Rect rect = place({0.0f, itemHeight()}, true, measureText(textStyle(), shown).x + side + m_style.itemPadding.x);
    const Response r = interactId(id, rect, true);
    if (!leaf) {
        // The arrow, a double click or a key opens it; one click on the name is for selecting
        const bool arrow = m_mouse.x < rect.min.x + side;
        if (r.clicked && (r.focused || arrow)) state ^= 1u;
        else if (r.doubleClicked && !arrow) state ^= 1u;
        if (m_focus == id && m_showFocus && ((m_moveX > 0 && state == 0) || (m_moveX < 0 && state != 0))) {
            takeStep(id);
            state ^= 1u;
        }
    }
    if (selected) m_window->list.fill(rect, dimmed(m_style.accent.faded(r.hovered ? 0.75f : 0.6f)), m_style.radius);
    else if (r.hovered) m_window->list.fill(rect, dimmed(m_style.itemHot), m_style.radius);
    drawFocus(id, rect.grown(-2.0f * m_scale));
    if (!leaf) drawArrow({rect.min.x + side * 0.5f, rect.center().y}, m_style.fontSize * 0.22f, state & 1u, selected ? m_style.accentText : m_style.textDim);
    drawText({{rect.min.x + side, rect.min.y}, rect.max}, shown, selected ? m_style.accentText : m_style.text);
    if (leaf || state == 0) return false;
    m_ids.push(id);
    indent();
    return true;
}

void Context::endTree() {
    unindent();
    m_ids.pop();
}

// --- Tabs --------------------------------------------------------------------------------------------------------

bool Context::beginTabs(StringView name) {
    Tabs tabs;
    tabs.id = makeId(name);
    const Rect rect = place({0.0f, itemHeight() + floor(3.0f * m_scale)}, true, 60.0f * m_scale);
    tabs.x = rect.min.x;
    tabs.y = rect.min.y;
    tabs.bottom = rect.max.y;
    tabs.selected = state(tabs.id);
    m_window->list.line({rect.min.x, rect.max.y - 0.5f}, {rect.max.x, rect.max.y - 0.5f}, m_style.border, m_style.borderWidth);
    m_tabs.push(tabs);
    m_ids.push(tabs.id);
    return true;
}

bool Context::tab(StringView label) {
    StringView shown;
    const Id id = visibleId(label, shown);
    Tabs& tabs = m_tabs.back();
    const u32 key = static_cast<u32>(id) | 1u;
    if (tabs.first == 0) tabs.first = key;
    if (tabs.selected == 0) tabs.selected = key;
    const f32 wide = ceil(measureText(textStyle(), shown).x + 2.0f * m_style.itemPadding.x);
    const Rect rect{{tabs.x, tabs.y}, {tabs.x + wide, tabs.bottom}};
    tabs.x += wide + floor(2.0f * m_scale);
    m_region.widest = max(m_region.widest, rect.max.x);
    const Response r = interactId(id, rect, true);
    if (r.clicked) tabs.selected = key;
    // What an earlier tab has shown this frame stays: the new one follows in the next
    const bool chosen = state(tabs.id) == key || (state(tabs.id) == 0 && tabs.first == key);
    if (chosen) m_window->list.fill({{rect.min.x, rect.max.y - floor(3.0f * m_scale)}, rect.max}, dimmed(m_style.accent), 1.5f * m_scale);
    else if (r.hovered) m_window->list.fill({rect.min, {rect.max.x, rect.max.y - floor(3.0f * m_scale)}}, dimmed(m_style.itemHot.faded(0.6f)), m_style.radius);
    drawFocus(id, rect.grown(-2.0f * m_scale));
    drawText(rect, shown, chosen ? m_style.text : m_style.textDim, TextAlign::Center);
    tabs.found = tabs.found || chosen;
    return chosen;
}

void Context::endTabs() {
    const Tabs tabs = m_tabs.back();
    m_tabs.pop();
    m_ids.pop();
    // The chosen tab may be gone
    state(tabs.id) = static_cast<u32>(tabs.found || tabs.selected != state(tabs.id) ? tabs.selected : tabs.first);
}

// --- Tables ------------------------------------------------------------------------------------------------------

f32 Context::tableRowHeight() const { return itemHeight() + floor(4.0f * m_scale); }

bool Context::beginTable(StringView name, Span<const TableColumn> columns, const TableDesc& desc) {
    const u32 count = min(static_cast<u32>(columns.size()), Region::kMaxCells);
    if (count == 0) return false;
    Table table;
    table.id = makeId(name);
    table.columns = count;
    table.scrolls = desc.height > 0.0f;
    m_ids.push(table.id);

    const Rect header = place({0.0f, desc.headers ? tableRowHeight() : 0.0f}, true, 60.0f * m_scale * static_cast<f32>(count));
    const f32 right = header.max.x - (table.scrolls ? m_style.scrollbar : 0.0f);
    f32 fixed = 0.0f, shares = 0.0f;
    f32 widths[Region::kMaxCells];
    for (u32 i = 0; i < count; ++i) {
        const f32* changed = m_columnWidths.find(combine(table.id, i));
        widths[i] = changed ? *changed : columns[i].width;
        if (widths[i] > 1.0f) fixed += widths[i] * m_scale;
        else shares += widths[i];
    }
    const f32 rest = max(right - header.min.x - fixed, 0.0f);
    f32 x = header.min.x;
    for (u32 i = 0; i < count; ++i) {
        const f32 wide = widths[i] > 1.0f ? widths[i] * m_scale : rest * widths[i] / shares;
        table.left[i] = floor(x);
        x += wide;
        table.width[i] = floor(x) - table.left[i];
    }

    if (desc.headers) {
        DrawList& list = m_window->list;
        list.fill(header, dimmed(m_style.item), m_style.radius);
        for (u32 i = 0; i < count; ++i) {
            const Id id = combine(table.id, StringView("#header")) + i;
            const Rect cell = Rect::at({table.left[i], header.min.y}, {table.width[i], header.height()});
            if (i + 1 < count) {
                // Dragging the line between two columns makes the left one wider
                const f32 grip = 4.0f * m_scale;
                const Rect edge{{cell.max.x - grip, cell.min.y}, {cell.max.x + grip, cell.max.y}};
                const Response r = interactId(id + 0x100, edge, false, true);
                if (r.pressed) m_grab.x = m_mouse.x - cell.max.x;
                if (r.held && m_mouse.x != m_mouseBefore.x) {
                    const f32 most = right - cell.min.x - 24.0f * m_scale * static_cast<f32>(count - 1 - i);
                    m_columnWidths.set(combine(table.id, i), max(clamp(m_mouse.x - m_grab.x - cell.min.x, 24.0f * m_scale, max(most, 24.0f * m_scale)) / m_scale, 1.01f));
                }
                if (r.hovered || r.held) m_nextCursor = platform::CursorShape::ResizeHorizontal;
                list.line({cell.max.x - 0.5f, cell.min.y + 4.0f * m_scale}, {cell.max.x - 0.5f, cell.max.y - 4.0f * m_scale}, dimmed(r.hovered || r.held ? m_style.accent : m_style.border), m_style.borderWidth);
            }
            const f32 pad = floor(m_style.itemPadding.x * 0.6f);
            Rect text = {{cell.min.x + pad, cell.min.y}, {cell.max.x - pad, cell.max.y}};
            if (desc.sort) {
                const Response r = interactId(id, cell, true);
                if (r.hovered) list.fill(cell, dimmed(m_style.itemHot.faded(0.6f)), m_style.radius);
                if (r.clicked) {
                    desc.sort->descending = desc.sort->column == i && !desc.sort->descending;
                    desc.sort->column = i;
                }
                drawFocus(id, cell.grown(-2.0f * m_scale));
                if (desc.sort->column == i) {
                    text.max.x -= m_style.fontSize * 0.8f;
                    drawArrow({cell.max.x - pad - m_style.fontSize * 0.35f, cell.center().y}, m_style.fontSize * 0.2f, desc.sort->descending ? 1 : 3, m_style.text);
                }
            }
            drawText(text, columns[i].name, m_style.textDim);
        }
    }
    if (table.scrolls) {
        m_region.lineBottom = max(m_region.lineBottom - m_style.spacing, header.max.y - m_style.spacing); // close to the headers
        const Rect view = place({0.0f, floor(desc.height * m_scale)}, true);
        m_window->list.frame(view, dimmed(m_style.border), m_style.borderWidth, m_style.radius);
        m_regionStack.push(m_region);
        m_region = Region();
        m_region.scroll = table.id;
        m_region.left = view.min.x;
        m_region.right = view.max.x;
        const f32 offset = beginScrollRegion(table.id, view);
        m_region.top = m_region.lineTop = m_region.lineBottom = view.min.y - offset;
        m_window->list.pushClip(view.grown(-m_style.borderWidth));
        m_bodies.push(view);
    }
    m_region.first = false;
    m_tables.push(table);
    return true;
}

void Context::endTableCell() {
    Table& table = m_tables.back();
    if (!table.inCell) return;
    m_window->list.popClip();
    table.rowBottom = max(table.rowBottom, m_region.lineBottom + floor(2.0f * m_scale));
    m_region = table.body;
    m_region.lineBottom = table.rowBottom;
    table.inCell = false;
}

void Context::tableRow(bool selected) {
    endTableCell();
    Table& table = m_tables.back();
    table.rowTop = m_region.lineBottom;
    table.rowBottom = table.rowTop + tableRowHeight();
    table.column = 0;
    m_region.lineTop = table.rowTop;
    m_region.lineBottom = table.rowBottom;
    const Rect rect{{table.left[0], table.rowTop}, {table.left[table.columns - 1] + table.width[table.columns - 1], table.rowBottom}};
    // By position, so that stripes stay with their rows when a long table scrolls
    const u32 number = static_cast<u32>((table.rowTop - m_region.top) / tableRowHeight() + 0.5f);
    if (selected) m_window->list.fill(rect, dimmed(m_style.accent.faded(0.45f)));
    else if (number % 2 == 1) m_window->list.fill(rect, dimmed(m_style.stripe));
    ++table.row;
}

void Context::tableCell() {
    endTableCell();
    Table& table = m_tables.back();
    const u32 column = min(table.column++, table.columns - 1);
    const f32 pad = floor(m_style.itemPadding.x * 0.6f), edge = floor(2.0f * m_scale);

    table.body = m_region;
    m_region = Region();
    m_region.scroll = table.body.scroll;
    m_region.left = table.left[column] + pad;
    m_region.right = table.left[column] + table.width[column] - pad;
    m_region.top = m_region.lineTop = m_region.lineBottom = table.rowTop + edge;
    m_window->list.pushClip({{table.left[column], -1e6f}, {table.left[column] + table.width[column], 1e6f}});
    table.inCell = true;
}

void Context::endTable() {
    endTableCell();
    const Table table = m_tables.back();
    m_tables.pop();
    if (table.scrolls) {
        const Rect view = m_bodies.back();
        m_bodies.pop();
        endScrollRegion(table.id, view, m_region.lineBottom - m_region.top);
        m_window->list.popClip();
        m_region = m_regionStack.back();
        m_regionStack.pop();
    }
    m_ids.pop();
}

// --- Menus -------------------------------------------------------------------------------------------------------

void Context::beginMenuBar() {
    m_inMenuBar = true;
    m_ids.push(makeId("#menubar"));
    newLine();
    m_region.lastRight = m_region.left - m_style.spacing;
}

void Context::endMenuBar() {
    m_inMenuBar = false;
    m_ids.pop();
    m_region.sameLine = false;
    if (m_region.lineBottom == m_region.lineTop) return;
    const f32 y = m_region.lineBottom + floor(2.0f * m_scale);
    m_window->list.line({m_region.left, y}, {m_region.right, y}, m_style.border, m_style.borderWidth);
    m_region.lineBottom = y;
}

bool Context::beginMenu(StringView label) {
    StringView shown;
    const Id id = visibleId(label, shown), popup = combine(id, "#menu");
    const bool bar = m_inMenuBar;
    const f32 wide = measureText(textStyle(), shown).x + 2.0f * m_style.itemPadding.x;
    Rect rect;
    if (bar) {
        sameLine(0.0f);
        m_region.sameLine = true;
        rect = place({ceil(wide), itemHeight()}, false);
    } else {
        rect = place({0.0f, itemHeight()}, true, wide + 2.0f * textHeight());
    }
    const Response r = interactId(id, rect, true);
    i32 index = popupIndex(popup);
    const bool open = index >= 0;
    // In a bar with another menu open, or in a menu, the pointer is enough
    const u32 level = m_window->layer == Layer::Popup ? static_cast<u32>(popupIndex(m_window->id) + 1) : 0;
    const bool other = level < m_popups.size() && m_popups[level].menu;
    const bool rests = r.hovered && (bar ? other : m_time - m_hoverStart > 0.15 && m_hovered == id);
    const bool right = !bar && m_focus == id && m_showFocus && m_moveX > 0;
    if (!open && (r.clicked || rests || right)) {
        if (right) takeStep(id);
        openPopupAt(popup, bar ? Vec2{rect.min.x, rect.max.y} : Vec2{rect.max.x, rect.min.y - m_style.borderWidth}, bar, 0.0f);
        index = popupIndex(popup);
        m_popups[static_cast<u32>(index)].menu = true;
    }
    if (open || r.hovered) m_window->list.fill(rect, dimmed(m_style.itemHot), m_style.radius);
    drawFocus(id, rect.grown(-2.0f * m_scale));
    if (bar) {
        drawText(rect, shown, m_style.text, TextAlign::Center);
    } else {
        drawText({{rect.min.x + textHeight(), rect.min.y}, rect.max}, shown, m_style.text);
        drawArrow({rect.max.x - textHeight() * 0.5f, rect.center().y}, m_style.fontSize * 0.2f, 0, m_style.textDim);
    }
    if (index < 0) return false;
    m_inMenuBar = false; // inside, menus go below each other
    if (!beginFloating(m_popups[static_cast<u32>(index)], false, {}, 0.0f)) return false;
    m_windowStack.back().menuBar = bar;
    return true;
}

void Context::endMenu() {
    const bool bar = m_windowStack.back().menuBar;
    endPopup();
    m_inMenuBar = bar;
}

bool Context::menuItem(StringView label, StringView shortcut, bool checked) {
    StringView shown;
    const Id id = visibleId(label, shown);
    const f32 side = textHeight(), keys = shortcut.empty() ? 0.0f : measureText(textStyle(), shortcut).x + 2.0f * m_style.itemPadding.x;
    const Rect rect = place({0.0f, itemHeight()}, true, measureText(textStyle(), shown).x + keys + side * 1.5f);
    const Response r = interactId(id, rect, true);
    // Going to another entry closes the menu beside
    if (r.hovered && m_time - m_hoverStart > 0.15 && m_window->layer == Layer::Popup) closePopupsFrom(static_cast<u32>(popupIndex(m_window->id) + 1));
    if (r.hovered) m_window->list.fill(rect, dimmed(r.held ? m_style.itemDown : m_style.itemHot), m_style.radius);
    drawFocus(id, rect.grown(-2.0f * m_scale));
    if (checked) drawCheck(Rect::at({rect.min.x + side * 0.1f, rect.center().y - side * 0.4f}, {side * 0.8f, side * 0.8f}), m_style.accentHot);
    drawText({{rect.min.x + side, rect.min.y}, rect.max}, shown, m_style.text);
    drawText({rect.min, {rect.max.x - m_style.itemPadding.x * 0.5f, rect.max.y}}, shortcut, m_style.textDim, TextAlign::Right);
    if (r.clicked) closeMenus();
    return r.clicked;
}

} // namespace nt::ui
