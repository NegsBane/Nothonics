#include <Nothonics/Core/Number.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/UI/Context.h>

// Windows side by side and behind each other's tabs. A space is a tree: its inner nodes split their rectangle in two,
// its leaves hold windows, of which one is shown. One leaf is the middle and stays when it has no windows.

namespace nt::ui {

namespace {

constexpr f32 kGap = 4.0f;       // units between two parts, to resize them
constexpr f32 kLeast = 60.0f;    // units a part keeps when resized
constexpr f32 kTarget = 34.0f;   // units: the places to drop a window at
constexpr f32 kPull = 14.0f;     // units a tab moves out of its bar before it comes off

Rect sideOf(const Rect& r, DockSide side, f32 share) {
    const Vec2 size = r.size() * share;
    switch (side) {
    case DockSide::Left: return {r.min, {r.min.x + size.x, r.max.y}};
    case DockSide::Right: return {{r.max.x - size.x, r.min.y}, r.max};
    case DockSide::Top: return {r.min, {r.max.x, r.min.y + size.y}};
    case DockSide::Bottom: return {{r.min.x, r.max.y - size.y}, r.max};
    case DockSide::Middle: break;
    }
    return r;
}

} // namespace

// --- The tree ----------------------------------------------------------------------------------------------------

Context::DockSpace& Context::findDockSpace(Id id) {
    for (const UniquePtr<DockSpace>& s : m_dockSpaces) {
        if (s->id == id) return *s;
    }
    m_dockSpaces.push(makeUnique<DockSpace>());
    DockSpace& space = *m_dockSpaces.back();
    space.id = id;
    space.nodes.push({});
    space.nodes[0].middle = space.nodes[0].used = true;
    return space;
}

// Which leaf a window is in. Null: none.
Context::DockSpace* Context::dockOf(Id window, u32& node) const {
    for (const UniquePtr<DockSpace>& s : m_dockSpaces) {
        for (u32 n = 0; n < s->nodes.size(); ++n) {
            if (!s->nodes[n].used) continue;
            for (const Id id : s->nodes[n].windows) {
                if (id != window) continue;
                node = n;
                return s.get();
            }
        }
    }
    return nullptr;
}

u32 Context::newDockNode(DockSpace& space) {
    for (u32 n = 1; n < space.nodes.size(); ++n) {
        if (space.nodes[n].used) continue;
        space.nodes[n] = DockNode();
        space.nodes[n].used = true;
        return n;
    }
    space.nodes.push({});
    space.nodes.back().used = true;
    return space.nodes.size() - 1;
}

// Makes room at a side of a node. Returns the new, empty leaf.
u32 Context::splitDockNode(DockSpace& space, u32 node, DockSide side, f32 share) {
    const u32 kept = newDockNode(space), added = newDockNode(space);
    DockNode& n = space.nodes[node];
    const u32 parent = n.parent;
    space.nodes[kept] = move(n);
    space.nodes[kept].parent = node;
    space.nodes[added].parent = node;
    for (u32 c = 0; c < 2 && space.nodes[kept].split; ++c) space.nodes[space.nodes[kept].child[c]].parent = kept;
    n = DockNode();
    n.used = n.split = true;
    n.parent = parent;
    n.vertical = side == DockSide::Top || side == DockSide::Bottom;
    const bool first = side == DockSide::Left || side == DockSide::Top;
    n.child[first ? 0 : 1] = added;
    n.child[first ? 1 : 0] = kept;
    share = clamp(share, 0.05f, 0.95f);
    n.share = first ? share : 1.0f - share;
    return added;
}

void Context::removeFromDock(Id window) {
    u32 node = 0;
    DockSpace* space = dockOf(window, node);
    if (!space) return;
    Array<Id>& windows = space->nodes[node].windows;
    for (u32 i = 0; i < windows.size(); ++i) {
        if (windows[i] != window) continue;
        windows.removeAt(i);
        if (space->nodes[node].selected == window) space->nodes[node].selected = windows.empty() ? 0 : windows[min(i, windows.size() - 1)];
        break;
    }
    if (!windows.empty() || space->nodes[node].middle || node == 0) return;
    // The other half takes the place of both
    const u32 parent = space->nodes[node].parent, above = space->nodes[parent].parent;
    const u32 other = space->nodes[parent].child[space->nodes[parent].child[0] == node ? 1 : 0];
    space->nodes[node] = DockNode();
    space->nodes[parent] = move(space->nodes[other]);
    space->nodes[other] = DockNode();
    space->nodes[parent].parent = above;
    for (u32 c = 0; c < 2 && space->nodes[parent].split; ++c) space->nodes[space->nodes[parent].child[c]].parent = parent;
}

void Context::dockAt(Id window, DockSpace& space, u32 node, DockSide side, f32 share) {
    u32 before = 0;
    const DockSpace* const old = dockOf(window, before);
    if (old == &space && before == node && (side == DockSide::Middle || (space.nodes[node].windows.size() == 1 && !space.nodes[node].middle))) return; // is there already
    if (side == DockSide::Middle) {
        while (space.nodes[node].split) node = space.nodes[node].child[0];
        // First in, then out: taking it out may move the nodes
        const Id mark = kDockMark;
        space.nodes[node].windows.push(mark);
        removeFromDock(window);
    } else {
        const u32 added = splitDockNode(space, node, side, share);
        space.nodes[added].windows.push(kDockMark);
        removeFromDock(window);
    }
    for (DockNode& n : space.nodes) {
        for (Id& id : n.windows) {
            if (id != kDockMark) continue;
            id = window;
            n.selected = window;
        }
    }
    findWindow(window, Layer::Normal).docked = true;
}

void Context::dock(StringView window, StringView space, DockSide side, f32 share) {
    DockSpace& s = findDockSpace(combine(0, space));
    u32 node = 0;
    for (u32 n = 0; side == DockSide::Middle && n < s.nodes.size(); ++n) node = s.nodes[n].middle ? n : node;
    dockAt(combine(0, window), s, node, side, share);
}

void Context::dockBeside(StringView window, StringView other, DockSide side, f32 share) {
    u32 node = 0;
    if (window == other) return;
    if (DockSpace* s = dockOf(combine(0, other), node)) dockAt(combine(0, window), *s, node, side, share);
}

void Context::undock(StringView window) {
    const Id id = combine(0, window);
    if (!docked(window)) return;
    removeFromDock(id);
    findWindow(id, Layer::Normal).docked = false;
}

bool Context::docked(StringView window) const {
    u32 node = 0;
    return dockOf(combine(0, window), node) != nullptr;
}

// --- Each frame --------------------------------------------------------------------------------------------------

// Only windows that the program still calls for take up room.
bool Context::findShownTab(DockSpace& space, u32 node) {
    DockNode& n = space.nodes[node];
    n.rect = {};
    if (n.split) {
        const bool a = findShownTab(space, n.child[0]), b = findShownTab(space, n.child[1]);
        return n.live = a || b;
    }
    n.shown = 0;
    for (const Id id : n.windows) {
        for (const UniquePtr<Window>& w : m_windows) {
            if (w->id != id || w->layer != Layer::Normal || w->frame == 0 || w->frame + 1 < m_frame) continue;
            if (n.shown == 0 || id == n.selected) n.shown = id;
        }
    }
    return n.live = n.middle || n.shown != 0;
}

void Context::layOutDock(DockSpace& space, u32 node, const Rect& rect) {
    space.nodes[node].rect = rect;
    if (!space.nodes[node].split) return;
    const u32 first = space.nodes[node].child[0], second = space.nodes[node].child[1];
    if (!space.nodes[first].live || !space.nodes[second].live) {
        layOutDock(space, space.nodes[first].live ? first : second, rect);
        return;
    }
    const u32 axis = space.nodes[node].vertical ? 1 : 0;
    const f32 gap = max(floor(kGap * m_scale), 1.0f), room = max(rect.size()[axis] - gap, 0.0f), least = min(kLeast * m_scale, room * 0.5f);
    const auto edge = [&] { return floor(rect.min[axis] + clamp(room * space.nodes[node].share, least, room - least)); };

    // The gap is a window of its own, so that the pointer is the UI's over it
    const Id id = combine(space.id, node + 1);
    Window& w = findWindow(id, Layer::Normal);
    w.frame = m_frame;
    w.docked = w.splitter = true;
    w.list.begin(m_atlas, {{0, 0}, m_screen});
    Rect bar = rect;
    bar.min[axis] = edge();
    bar.max[axis] = bar.min[axis] + gap;
    w.rect = bar;
    Window* const before = m_window;
    m_window = &w;
    const Response r = interactId(combine(id, "#split"), bar, false, true);
    if (r.held && room > 0.0f) {
        space.nodes[node].share = clamp((m_mouse[axis] - m_grab[axis] - rect.min[axis]) / room, 0.02f, 0.98f);
        bar.min[axis] = edge();
        bar.max[axis] = bar.min[axis] + gap;
        w.rect = bar;
    }
    if (r.hovered || r.held) m_nextCursor = axis == 0 ? platform::CursorShape::ResizeHorizontal : platform::CursorShape::ResizeVertical;
    w.list.fill(bar, r.hovered || r.held ? m_style.accent : m_style.border);
    m_window = before;

    Rect a = rect, b = rect;
    a.max[axis] = bar.min[axis];
    b.min[axis] = bar.max[axis];
    layOutDock(space, first, a);
    layOutDock(space, second, b);
}

Rect Context::dockSpace(StringView name, const Rect& area) {
    NT_ASSERT(m_inFrame, "between beginFrame and endFrame");
    DockSpace& space = findDockSpace(combine(0, name));
    space.rect = area.empty() ? Rect{{0, 0}, m_screen} : area;
    space.frame = m_frame;
    findShownTab(space, 0);
    layOutDock(space, 0, space.rect);
    for (const DockNode& n : space.nodes) {
        if (n.used && n.middle) return n.rect;
    }
    return space.rect;
}

// A window in a dock space, under a bar with the tabs of all the windows there. False if another one is shown.
bool Context::beginDocked(Window& window, const WindowDesc& desc, DockSpace& space, u32 nodeIndex, bool appearing) {
    DockNode& node = space.nodes[nodeIndex];
    if (appearing && node.live && node.shown != 0) node.selected = window.id; // opened later than the others: comes to the front
    window.list.begin(m_atlas, {{0, 0}, m_screen});
    window.rect = {};
    if (window.floating.x <= 0.0f && desc.size.x > 0.0f && desc.size.y > 0.0f) window.floating = desc.size * m_scale;
    if (node.rect.empty() || node.shown != window.id) return false;
    window.rect = node.rect;
    const f32 height = itemHeight() + 2.0f * floor(m_style.itemPadding.y * 0.5f);
    const Rect bar{node.rect.min, {node.rect.max.x, min(node.rect.min.y + height, node.rect.max.y)}};
    Color solid = m_style.window;
    solid.a = 255;
    window.list.fill(node.rect, solid);
    window.list.fill(bar, m_style.title);
    window.list.pushClip(bar);

    const auto live = [&](Id id) -> const Window* {
        for (const UniquePtr<Window>& w : m_windows) {
            if (w->id == id && w->layer == Layer::Normal) return w->frame + 1 >= m_frame && w->frame != 0 ? w.get() : nullptr;
        }
        return nullptr;
    };
    const f32 pad = m_style.itemPadding.x, cross = desc.open ? floor(m_style.fontSize) : 0.0f;
    f32 wanted = 0.0f;
    for (const Id id : node.windows) {
        if (const Window* w = live(id)) wanted += ceil(measureText(textStyle(), w->title).x + 2.0f * pad) + (id == window.id ? cross : 0.0f);
    }
    const f32 squeeze = wanted > bar.width() ? bar.width() / wanted : 1.0f;
    f32 x = bar.min.x;
    Id last = 0, swapA = 0, swapB = 0;
    f32 lastLeft = 0.0f;
    for (const Id id : node.windows) {
        const Window* w = live(id);
        if (!w) continue;
        const bool shown = id == window.id;
        const f32 wide = floor((ceil(measureText(textStyle(), w->title).x + 2.0f * pad) + (shown ? cross : 0.0f)) * squeeze);
        const Rect tab{{x, bar.min.y}, {x + wide, bar.max.y}};
        const Id move = combine(id, "#move"), close = combine(id, "#close");
        Rect button;
        if (shown && desc.open) {
            button = {{max(tab.max.x - pad - cross, tab.min.x), tab.min.y}, tab.max};
            if (interactId(close, button, false).clicked) *desc.open = false;
        }
        const Response r = interactId(move, tab, true, true);
        if (r.pressed || r.clicked) node.selected = id;
        if (r.held && desc.movable) {
            const f32 pull = kPull * m_scale;
            if (!bar.grown(pull).contains(m_mouse)) {
                m_undock = id;
                m_undockGrab = {min(m_grab.x, wide * 0.5f), m_grab.y};
            } else if (last != 0 && m_mouse.x < lastLeft + wide * 0.5f) {
                swapA = last, swapB = id;
            }
        } else if (last != 0 && m_active == combine(last, "#move") && m_mouse.x > tab.max.x - (tab.min.x - lastLeft) * 0.5f) {
            swapA = last, swapB = id;
        }
        const bool front = shown && m_frontWindow == window.id;
        if (shown) {
            window.list.fill(tab, solid);
            window.list.fill({tab.min, {tab.max.x, tab.min.y + floor(2.0f * m_scale)}}, front ? m_style.accent : m_style.border);
        } else if (r.hovered) {
            window.list.fill(tab, m_style.itemHot.faded(0.6f));
        }
        drawFocus(move, tab.grown(-3.0f * m_scale));
        drawText({{tab.min.x + min(pad, wide * 0.25f), tab.min.y}, {shown && desc.open ? button.min.x : tab.max.x - min(pad, wide * 0.25f) + 1.0f, tab.max.y}}, w->title,
                 shown ? m_style.text : m_style.textDim);
        if (shown && desc.open) {
            const Vec2 c = button.center();
            const f32 s = m_style.fontSize * 0.2f;
            const Color color = m_hovered == close ? m_style.error : m_style.textDim;
            window.list.line(c - Vec2{s}, c + Vec2{s}, color, 1.4f * m_scale);
            window.list.line(c + Vec2{-s, s}, c + Vec2{s, -s}, color, 1.4f * m_scale);
        }
        last = id;
        lastLeft = x;
        x += wide;
    }
    if (swapA != 0) {
        for (Id& id : node.windows) id = id == swapA ? swapB : id == swapB ? swapA : id;
    }
    window.list.popClip();
    m_windowStack.back().contents = true;
    openWindowContents(window, {{node.rect.min.x, bar.max.y}, node.rect.max}, true);
    return true;
}

// After all windows: takes off a tab that was pulled away, and shows where the window being moved can go.
void Context::finishDocking() {
    if (m_undock != 0) {
        Window& w = findWindow(m_undock, Layer::Normal);
        removeFromDock(m_undock);
        w.docked = false;
        const Vec2 size = w.floating.x > 0.0f ? w.floating : Vec2{320.0f, 260.0f} * m_scale;
        w.rect = Rect::at({floor(m_mouse.x - m_undockGrab.x), floor(m_mouse.y - m_undockGrab.y)}, size);
        w.placed = true;
        w.collapsed = false;
        bringToFront(w);
        m_grab = m_undockGrab;
        m_undock = 0;
        return;
    }
    const Id moving = m_dockDrag;
    const bool dropped = m_dockDrop;
    m_dockDrag = 0;
    m_dockDrop = false;
    if (moving == 0 || length(m_mouse - m_pressPosition) < 8.0f * m_scale) return;
    DockSpace* space = nullptr;
    for (const UniquePtr<DockSpace>& s : m_dockSpaces) {
        if (s->frame == m_frame && s->rect.contains(m_mouse)) space = s.get();
    }
    if (!space) return;
    u32 leaf = kMaxU32, leaves = 0;
    for (u32 n = 0; n < space->nodes.size(); ++n) {
        const DockNode& node = space->nodes[n];
        if (!node.used || node.split || node.rect.empty()) continue;
        ++leaves;
        if (node.rect.contains(m_mouse)) leaf = n;
    }
    const f32 side = floor(kTarget * m_scale), step = side + floor(4.0f * m_scale);
    constexpr DockSide kSides[] = {DockSide::Middle, DockSide::Left, DockSide::Right, DockSide::Top, DockSide::Bottom};
    constexpr Vec2 kWhere[] = {{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    const auto offer = [&](Vec2 center, DockSide where, u32 node, f32 share) {
        const Rect box = Rect::at({floor(center.x - side * 0.5f), floor(center.y - side * 0.5f)}, {side, side});
        const bool over = box.contains(m_mouse);
        if (over) {
            const Rect preview = sideOf(space->nodes[node].rect, where, share);
            m_foreground.box(preview, {.fill = m_style.accent.faded(0.25f), .border = m_style.accent, .borderWidth = 2.0f * m_scale});
        }
        m_foreground.box(box, {.fill = m_style.popup, .border = over ? m_style.accent : m_style.border, .borderWidth = max(m_style.borderWidth, 1.0f), .radius = m_style.radius});
        m_foreground.fill(sideOf(box.grown(-floor(7.0f * m_scale)), where, 0.45f), over ? m_style.accentHot : m_style.accent.faded(0.7f), 1.0f);
        return over;
    };
    DockSide chosen = DockSide::Middle;
    u32 target = kMaxU32;
    f32 share = 0.5f;
    if (leaf != kMaxU32) {
        const Vec2 center = space->nodes[leaf].rect.center();
        // Beside the middle when that is free, the scene keeps most of the room
        const f32 part = space->nodes[leaf].middle && space->nodes[leaf].windows.empty() ? 0.25f : 0.5f;
        for (u32 i = 0; i < 5; ++i) {
            if (!offer(center + kWhere[i] * step, kSides[i], leaf, part)) continue;
            chosen = kSides[i];
            target = leaf;
            share = part;
        }
    }
    if (leaves > 1) {
        const Vec2 center = space->rect.center(), reach = space->rect.size() * 0.5f - Vec2{side};
        for (u32 i = 1; i < 5; ++i) {
            if (!offer(center + kWhere[i] * reach, kSides[i], 0, 0.25f)) continue;
            chosen = kSides[i];
            target = 0;
            share = 0.25f;
        }
    }
    if (dropped && target != kMaxU32) dockAt(moving, *space, target, chosen, share);
}

// --- Keeping it --------------------------------------------------------------------------------------------------

void Context::saveLayout(String& out) const {
    out.clear();
    out.append("Nothonics layout 1\n");
    for (const UniquePtr<Window>& w : m_windows) {
        if (w->layer != Layer::Normal || w->splitter || !w->placed) continue;
        const Vec2 size = w->floating.x > 0.0f ? w->floating : w->rect.size();
        const Vec2 at = w->docked ? w->floatingAt : w->rect.min;
        out.appendFormat("window %llx %.1f %.1f %.1f %.1f %u\n", w->id, static_cast<f64>(at.x / m_scale), static_cast<f64>(at.y / m_scale), static_cast<f64>(size.x / m_scale),
                         static_cast<f64>(size.y / m_scale), w->collapsed ? 1u : 0u);
    }
    for (const UniquePtr<DockSpace>& s : m_dockSpaces) {
        out.appendFormat("space %llx\n", s->id);
        Array<u32> open; // before the second half comes the whole first one
        open.push(0);
        while (!open.empty()) {
            const DockNode& n = s->nodes[open.back()];
            open.pop();
            if (n.split) {
                out.appendFormat("split %s %.4f\n", n.vertical ? "y" : "x", static_cast<f64>(n.share));
                open.push(n.child[1]);
                open.push(n.child[0]);
                continue;
            }
            out.appendFormat("%s %llx", n.middle ? "middle" : "tabs", n.selected);
            for (const Id id : n.windows) out.appendFormat(" %llx", id);
            out.append("\n");
        }
    }
}

bool Context::loadLayout(StringView text) {
    usize at = 0;
    const auto line = [&] {
        const usize begin = at;
        while (at < text.size() && text[at] != '\n') ++at;
        StringView l = text.substr(begin, at - begin);
        at = min(at + 1, text.size());
        if (!l.empty() && l[l.size() - 1] == '\r') l = l.substr(0, l.size() - 1);
        return l;
    };
    const auto word = [](StringView& l) {
        usize begin = 0;
        while (begin < l.size() && l[begin] == ' ') ++begin;
        usize end = begin;
        while (end < l.size() && l[end] != ' ') ++end;
        const StringView w = l.substr(begin, end - begin);
        l = l.substr(end, l.size() - end);
        return w;
    };
    if (line() != "Nothonics layout 1") return false;
    struct Placed {
        Id id;
        f32 v[4];
        bool collapsed;
    };
    Array<Placed> windows;
    Array<UniquePtr<DockSpace>> spaces;
    Array<Id> docked;
    Array<u32> waiting; // nodes still without their contents
    while (at < text.size()) {
        StringView rest = line();
        const StringView kind = word(rest);
        if (kind.empty()) continue;
        if (kind == "window") {
            Placed p{};
            u32 collapsed = 0;
            if (!parseU64(word(rest), p.id, 16)) return false;
            for (f32& v : p.v) {
                if (!parseF32(word(rest), v) || !(abs(v) < 1e5f)) return false;
            }
            if (!parseU32(word(rest), collapsed)) return false;
            p.collapsed = collapsed != 0;
            windows.push(p);
        } else if (kind == "space") {
            if (!waiting.empty()) return false;
            spaces.push(makeUnique<DockSpace>());
            if (!parseU64(word(rest), spaces.back()->id, 16)) return false;
            newDockNode(*spaces.back());
            waiting.push(0);
        } else if (kind == "split" || kind == "tabs" || kind == "middle") {
            if (spaces.empty() || waiting.empty()) return false;
            DockSpace& space = *spaces.back();
            const u32 node = waiting.back();
            waiting.pop();
            if (kind == "split") {
                const StringView axis = word(rest);
                f32 share = 0.0f;
                if (!parseF32(word(rest), share) || space.nodes.size() > 1000) return false;
                const u32 a = newDockNode(space), b = newDockNode(space);
                space.nodes[a].parent = space.nodes[b].parent = node;
                DockNode& n = space.nodes[node];
                n.split = true;
                n.vertical = axis == "y";
                n.share = clamp(share, 0.02f, 0.98f);
                n.child[0] = a;
                n.child[1] = b;
                waiting.push(b);
                waiting.push(a);
                continue;
            }
            DockNode& n = space.nodes[node];
            n.middle = kind == "middle";
            if (!parseU64(word(rest), n.selected, 16)) return false;
            for (StringView w = word(rest); !w.empty(); w = word(rest)) {
                Id id = 0;
                if (!parseU64(w, id, 16)) return false;
                for (const Id other : docked) {
                    if (other == id) return false;
                }
                docked.push(id);
                n.windows.push(id);
            }
        } else {
            return false;
        }
    }
    if (!waiting.empty()) return false;
    for (const UniquePtr<DockSpace>& s : spaces) {
        u32 middles = 0;
        for (const DockNode& n : s->nodes) middles += n.middle ? 1 : 0;
        if (middles != 1) return false;
    }
    m_dockSpaces = move(spaces);
    for (const UniquePtr<Window>& w : m_windows) w->docked = w->splitter;
    for (const Id id : docked) findWindow(id, Layer::Normal).docked = true;
    for (const Placed& p : windows) {
        Window& w = findWindow(p.id, Layer::Normal);
        w.placed = true;
        w.collapsed = p.collapsed;
        w.floatingAt = Vec2{p.v[0], p.v[1]} * m_nextScale;
        w.floating = Vec2{max(p.v[2], 20.0f), max(p.v[3], 20.0f)} * m_nextScale;
        w.rect = Rect::at(w.floatingAt, w.floating);
    }
    return true;
}

} // namespace nt::ui
