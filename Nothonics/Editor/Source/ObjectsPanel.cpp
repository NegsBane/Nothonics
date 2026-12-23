#include <Nothonics/Core/Number.h>
#include <Nothonics/Editor/Panels.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::editor {

using ui::Rect;

static bool containsLetters(StringView text, StringView part) {
    const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
    for (usize at = 0; at + part.size() <= text.size(); ++at) {
        usize same = 0;
        while (same < part.size() && lower(text[at + same]) == lower(part[same])) ++same;
        if (same == part.size()) return true;
    }
    return false;
}

void ObjectsPanel::collect(const Document& document, NodeId parent, u32 depth) {
    for (const NodeId node : document.children(parent)) {
        if (m_filter.empty()) {
            const bool* open = m_open.find(node);
            m_rows.push({node, depth, open && *open});
            if (open && *open) collect(document, node, depth + 1);
        } else {
            const Node& n = *document.find(node);
            bool found = containsLetters(n.name, m_filter);
            for (const NodeComponent& c : n.components) found = found || containsLetters(c.type, m_filter);
            if (found) m_rows.push({node, 0, false});
            collect(document, node, depth + 1);
        }
    }
}

void ObjectsPanel::menu(ui::Context& ui, Workspace& work) {
    const NodeId node = work.primary();
    ui.beginDisabled(node == kNoNode);
    if (ui.menuItem("Rename", "F2")) m_startRenaming = true, m_renaming = node;
    if (ui.menuItem("Duplicate", "Ctrl+D")) work.duplicate();
    if (ui.menuItem("Group", "Ctrl+G")) {
        work.group();
        m_open.insert(work.primary(), true);
    }
    if (ui.menuItem("Delete", "Del")) work.removeSelection();
    ui.separator();
    if (ui.menuItem("New object inside")) {
        m_open.insert(NodeId(node), true);
        work.create("Object", "{}", {}, node);
    }
    const Node* n = work.document.find(node);
    if (n && ui.menuItem(n->hidden ? "Show" : "Hide", "H")) {
        const bool hidden = !n->hidden;
        for (const NodeId s : work.selection()) work.document.edit(s).hidden = hidden;
        work.document.commit(hidden ? "Hide" : "Show");
    }
    if (n && ui.menuItem(n->locked ? "Unlock" : "Lock")) {
        const bool locked = !n->locked;
        for (const NodeId s : work.selection()) work.document.edit(s).locked = locked;
        work.document.commit(locked ? "Lock" : "Unlock");
    }
    ui.endDisabled();
    ui.separator();
    ui.beginDisabled(!n || !n->prefab.empty());
    if (ui.menuItem("Make a prefab")) {
        String error, file = String::format("Prefabs/%s.prefab", n->name.cStr());
        for (u32 i = 2; work.files.has(file); ++i) file = String::format("Prefabs/%s %u.prefab", n->name.cStr(), i);
        if (work.makePrefab(node, file, &error)) work.say(String::format("Saved as %s", file.cStr()));
        else work.say(move(error));
    }
    ui.endDisabled();
    ui.beginDisabled(!n || n->prefab.empty());
    if (ui.menuItem("Unpack the prefab")) {
        String error;
        if (!work.unpackPrefab(node, &error)) work.say(move(error));
    }
    ui.endDisabled();
}

void ObjectsPanel::draw(ui::Context& ui, Workspace& work) {
    if (!ui.beginWindow("Objects", {.size = {260, 420}})) return ui.endWindow();
    Document& document = work.document;
    ui.textField("##filter", m_filter, "Find by name or component");
    m_rows.clear();
    collect(document, kNoNode, 0);

    // Something was selected elsewhere: open what it is in
    const NodeId primary = work.primary();
    bool reveal = false;
    if (m_seen != work.selectionVersion()) {
        m_seen = work.selectionVersion();
        reveal = primary != kNoNode;
        if (reveal && m_filter.empty()) {
            bool closed = false;
            for (NodeId above = document.find(primary)->parent; above != kNoNode; above = document.find(above)->parent) {
                bool& open = *m_open.emplace(above, false).value;
                closed = closed || !open;
                open = true;
            }
            if (closed) {
                m_rows.clear();
                collect(document, kNoNode, 0);
            }
        }
    }

    ui.beginScroll("tree");
    const ui::Style& style = ui.style();
    const f32 height = floor(style.fontSize * 1.6f), side = floor(style.fontSize * 1.1f), count = static_cast<f32>(m_rows.size());
    const Rect all = ui.allocate({0.0f, max(count * height, ui.remainingHeight() - 2.0f)});
    ui::DrawList& list = ui.windowList();
    const u32 first = static_cast<u32>(clamp((list.clip().min.y - all.min.y) / height, 0.0f, count));
    const u32 last = static_cast<u32>(clamp((list.clip().max.y - all.min.y) / height + 1.0f, 0.0f, count));
    const ui::TextStyle text{ui.fontFamily(), style.fontSize};

    NodeId moveTo = kNoNode;
    u32 moveIndex = 0;
    bool moves = false, opensMenu = false;
    String dropped, droppedFile;
    NodeId fileOn = kNoNode;
    for (u32 i = first; i < last; ++i) {
        const Row row = m_rows[i];
        const Node& node = *document.find(row.node);
        const Rect rect = Rect::at({all.min.x, all.min.y + static_cast<f32>(i) * height}, {all.width(), height});
        const f32 left = rect.min.x + static_cast<f32>(row.depth) * side;
        ui.pushId(static_cast<u64>(row.node));
        const bool parent = m_filter.empty() && !document.children(row.node).empty(), selected = work.selected(row.node);
        const ui::Response r = ui.interact("row", rect);
        const bool onArrow = parent && ui.mouse().x < left + side;
        if (r.pressed && onArrow) {
            m_open.insert(NodeId(row.node), !row.open);
        } else if (r.doubleClicked) {
            m_renaming = row.node;
            m_startRenaming = true;
        } else if (r.clicked && !onArrow) {
            if (ui.modifiers() & platform::kModifierShift) {
                // From the last one that was clicked to this one
                u32 from = i;
                for (u32 k = 0; k < m_rows.size(); ++k) {
                    if (m_rows[k].node == m_anchor) from = k;
                }
                Array<NodeId> range;
                for (u32 k = min(from, i); k <= max(from, i); ++k) range.push(m_rows[k].node);
                if (from > i) {
                    for (u32 k = 0; k < range.size() / 2; ++k) swap(range[k], range[range.size() - 1 - k]);
                }
                work.select(range);
            } else {
                work.select(row.node, (ui.modifiers() & platform::kModifierControl) != 0);
                m_anchor = row.node;
            }
            m_seen = work.selectionVersion();
        }
        if (r.rightClicked) {
            if (!selected) work.select(row.node);
            m_seen = work.selectionVersion();
            opensMenu = true;
        }
        ui.dragSource(kDragNode, String::format("%u", row.node), node.name);

        const bool faded = node.hidden || work.view.entityOf(row.node).isNull();
        if (selected) list.fill(rect, style.accent.faded(row.node == primary ? 0.65f : 0.4f), style.radius);
        else if (r.hovered) list.fill(rect, style.itemHot.faded(0.7f), style.radius);
        const ui::Color color = !work.view.problems(row.node).empty() ? style.warning : !node.prefab.empty() ? style.accentHot : style.text;
        if (parent) {
            const Vec2 center{left + side * 0.5f, rect.center().y};
            const f32 s = style.fontSize * 0.22f;
            const Vec2 points[] = {row.open ? center + Vec2{-s, -s * 0.5f} : center + Vec2{-s * 0.5f, -s}, row.open ? center + Vec2{0, s * 0.6f} : center + Vec2{s * 0.6f, 0}, row.open ? center + Vec2{s, -s * 0.5f} : center + Vec2{-s * 0.5f, s}};
            list.lines(points, style.textDim, 1.5f * ui.scale());
        }
        list.pushClip(rect);
        list.text({left + side, rect.min.y + (height - style.fontSize * 1.25f) * 0.5f}, text, node.name, (selected ? style.accentText : color).faded(faded ? 0.45f : 1.0f));
        list.popClip();
        if (node.locked) list.circle({rect.max.x - side * 0.5f, rect.center().y}, 3.0f * ui.scale(), style.textDim);

        // Between two rows, or into one
        if (ui.dragged() == kDragNode && rect.contains(ui.mouse())) {
            const f32 at = (ui.mouse().y - rect.min.y) / height;
            const bool into = at > 0.25f && at < 0.75f, below = at >= 0.75f && !row.open;
            if (into || row.open) {
                if (ui.dropTarget(kDragNode, rect, dropped)) moves = true, moveTo = row.node, moveIndex = at >= 0.75f ? 0 : document.children(row.node).size();
            } else {
                const f32 y = below ? rect.max.y : rect.min.y;
                list.line({left, y}, {rect.max.x, y}, style.accent, 2.0f * ui.scale());
                String data;
                if (ui.dropTarget(kDragNode, {{rect.min.x, y - height * 0.25f}, {rect.max.x, y + height * 0.25f}}, data)) dropped = move(data), moves = true, moveTo = node.parent, moveIndex = node.index + (below ? 1 : 0);
            }
        }
        if (ui.dropTarget(kDragFile, rect, droppedFile)) fileOn = row.node;
        ui.popId();
    }
    // The room below the last one: the top of the scene
    const Rect rest{{all.min.x, all.min.y + count * height}, all.max};
    if (!rest.empty()) {
        const ui::Response r = ui.interact("rest", rest);
        if (r.clicked) work.select(kNoNode);
        opensMenu = opensMenu || r.rightClicked;
        if (ui.dropTarget(kDragNode, rest, dropped)) moves = true, moveTo = kNoNode, moveIndex = document.children().size();
        String file;
        if (ui.dropTarget(kDragFile, rest, file) && work.place(file, {}) == kNoNode) work.say("This kind of file is nothing that can be placed");
    }
    if (reveal) {
        for (u32 i = 0; i < m_rows.size(); ++i) {
            if (m_rows[i].node == primary) ui.reveal(all.min.y + static_cast<f32>(i) * height, all.min.y + static_cast<f32>(i + 1) * height);
        }
    }
    ui.endScroll();

    u32 number = 0;
    if (moves && parseU32(dropped, number)) {
        // All that is selected, if that is one of them
        Array<NodeId> nodes;
        if (work.selected(number)) document.topmost(work.selection(), nodes);
        else nodes.push(number);
        const NodeId anchor = moveIndex < document.children(moveTo).size() ? document.children(moveTo)[moveIndex] : kNoNode;
        for (const NodeId node : nodes) {
            const u32 index = anchor != kNoNode ? document.find(anchor)->index : document.children(moveTo).size();
            if (!document.move(node, moveTo, index)) work.say("An object cannot be in itself");
        }
        if (moveTo != kNoNode) m_open.insert(NodeId(moveTo), true);
        document.commit("Move in the tree");
    }
    if (fileOn != kNoNode && !work.attach(droppedFile, fileOn)) {
        m_open.insert(NodeId(fileOn), true);
        if (work.place(droppedFile, {}, fileOn) == kNoNode) work.say("This kind of file is not for that");
    }
    if (opensMenu) ui.openPopup("object menu");
    if (ui.beginPopup("object menu")) {
        menu(ui, work);
        ui.endPopup();
    }
    rename(ui, work);
    ui.endWindow();
}

void ObjectsPanel::rename(ui::Context& ui, Workspace& work) {
    const Node* node = work.document.find(m_renaming);
    if (m_startRenaming) {
        m_startRenaming = false;
        if (!node) return;
        m_name = node->name;
        ui.openPopup("rename");
        m_focusName = true;
    }
    if (!ui.beginPopup("rename")) return;
    if (m_focusName) ui.focusNext();
    m_focusName = false;
    ui.nextWidth(200.0f);
    ui.textField("##name", m_name, "Name");
    if (ui.submitted()) {
        if (node && !m_name.empty()) {
            work.document.edit(m_renaming).name = m_name;
            work.document.commit("Rename");
        }
        ui.closePopup();
    }
    ui.endPopup();
}

} // namespace nt::editor
