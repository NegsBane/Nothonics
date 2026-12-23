#pragma once

// An immediate-mode user interface: every frame the program calls a function for each window and widget, which draws
// it and says what the user did with it.
//
//   ui::Context ui;                                 // with the built-in font
//   each event: if (ui.handleEvent(event)) ...;     // true: meant for the UI, not for the game
//   each frame:
//     ui.beginFrame({width, height}, deltaSeconds);
//     if (ui.beginWindow("Settings")) {
//         ui.slider("Volume", volume, 0.0f, 1.0f);
//         if (ui.button("Reset")) volume = 0.8f;
//     }
//     ui.endWindow();
//     ui.endFrame();
//     ui.updateWindow(window);                      // cursor shape and text input
//     renderer.prepare(commands, ui.atlas());       // UiRenderer
//     renderer.render(commands, ui.drawList(), extent);
//
// A widget is known by its label together with the window and the ids around it. Two widgets with the same label need
// different ids: "Remove##3" shows "Remove"; or put pushId(3) and popId() around them.
//
// Everything works with mouse, touch, keyboard (Tab, arrows, Enter, Escape) and gamepads (see navigate).

#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Platform/Event.h>
#include <Nothonics/Platform/Window.h>
#include <Nothonics/UI/Style.h>

namespace nt::ui {

using Id = u64;

struct WindowDesc {
    // In units (see Style). Where it is and how large, the first time; after that the user decides.
    Vec2 position{-1.0f, -1.0f}; // negative: beside the last one
    Vec2 size{};                 // 0: fits the contents (in this direction)
    // Keeps the window at a place on the screen, such as {1, 0} for the top right corner, `position` away from the edges.
    bool anchored = false;
    Vec2 anchor{};
    bool* open = nullptr;   // gets a close button; not shown while false
    bool titleBar = true;
    bool movable = true;
    bool resizable = true;  // if it has a size
    bool background = true;
    bool input = true;      // false: clicks go through, for overlays
    bool modal = false;     // nothing else reacts while it is open
    bool dockable = true;   // the user may put it into a dock space (see dockSpace); needs a title bar
};

enum class DockSide : u8 { Middle, Left, Right, Top, Bottom };

// What the user does with a widget
struct Response {
    bool hovered = false;
    bool held = false;
    bool pressed = false;      // this frame
    bool clicked = false;      // released over it, or activated by key or gamepad
    bool doubleClicked = false;
    bool rightClicked = false;
    bool focused = false;      // by the keyboard or gamepad
};

enum class Navigation : u8 { Up, Down, Left, Right, Next, Previous, Activate, Cancel };

struct TableColumn {
    StringView name;
    f32 width = 1.0f; // up to 1: a share of what the others leave; above: units
};
struct TableSort {
    u32 column = 0;
    bool descending = false;
};
struct TableDesc {
    f32 height = 0.0f;         // units; 0: as high as its rows
    bool headers = true;
    TableSort* sort = nullptr; // changed by clicks on the headers; the program sorts
};

struct RowRange {
    u32 begin = 0, end = 0;
};

class Context {
public:
    Context();
    // One more, for another place such as a display in the world: with the glyphs and fonts of `parent`, which must outlive
    // it. Its frames begin after the parent's, and are drawn before the parent begins the next.
    explicit Context(Context& parent);
    ~Context();
    Context(const Context&) = delete;
    Context& operator=(const Context&) = delete;

    // --- Setup ----------------------------------------------------------------------------------------------------
    // The fonts must outlive the context. By default the built-in one.
    void setFont(const FontFamily& family, const FontFamily& headings);
    void setStyle(const Style& style) { m_baseStyle = style; }
    const FontFamily* fontFamily() const { return &m_family; }
    const FontFamily* headingFamily() const { return &m_headings; }
    const Style& style() const { return m_style; } // in pixels, for drawing of one's own
    // The size of everything: the display's scale (platform::windowDpiScale) times the user's choice.
    void setScale(f32 scale) { m_nextScale = scale; }
    f32 scale() const { return m_scale; }
    // By default the system's
    void setClipboard(void (*write)(StringView text, void* user), bool (*read)(String& text, void* user), void* user);

    // --- Frames ---------------------------------------------------------------------------------------------------
    // True if the event is the UI's: a click on a window, or a key while a text field is edited.
    bool handleEvent(const platform::Event& event);
    // For gamepads, or other keys than the usual ones.
    void navigate(Navigation action);
    // Reads the first gamepad: d-pad, left stick, A, B and the shoulder buttons.
    void navigateWithGamepad(f64 deltaSeconds);
    void beginFrame(Vec2 screen, f64 deltaSeconds);
    void endFrame();
    const DrawList& drawList() const { return m_output; } // after endFrame
    GlyphAtlas& atlas() { return *m_atlas; }

    bool wantsMouse() const;    // the pointer is over a window or holds something
    bool wantsKeyboard() const; // a text field is being edited, or a popup is open
    platform::CursorShape cursor() const { return m_cursor; }
    bool editingText() const { return m_edit.id != 0; }
    // Sets the cursor and text input of the window to what the UI needs. After endFrame.
    void updateWindow(platform::Window* window);

    // --- Windows --------------------------------------------------------------------------------------------------
    // False: closed or rolled up, so there is no need for its contents. endWindow always.
    bool beginWindow(StringView title, const WindowDesc& desc = {});
    void endWindow();
    void focusWindow(StringView title); // brings it to the front, also of the tabs at its place
    // Over everything, in pixels; does not react.
    DrawList& foreground() { return m_foreground; }
    DrawList& background() { return m_background; } // the same, under all windows

    // --- Docking --------------------------------------------------------------------------------------------------
    // A place where windows fit side by side, or behind each other as tabs, as in an editor. The user drags them in by
    // their titles and out by their tabs. Each frame before the windows; `area` in pixels, empty: the whole screen.
    // Returns the middle, where the windows leave room for the scene.
    //   if (!ui.loadLayout(saved)) ui.dock("Objects", "main", DockSide::Left, 0.2f);   // once
    //   const Rect scene = ui.dockSpace("main");                                       // each frame
    Rect dockSpace(StringView name, const Rect& area = {});
    // Puts a window at the side of a space, with that share of it, or in the middle.
    void dock(StringView window, StringView space, DockSide side, f32 share = 0.25f);
    // Beside another window in a space. Middle: as another tab.
    void dockBeside(StringView window, StringView other, DockSide side, f32 share = 0.5f);
    void undock(StringView window);
    bool docked(StringView window) const;
    // Where all windows are, as text for a file. Loading a damaged one changes nothing and returns false.
    void saveLayout(String& out) const;
    bool loadLayout(StringView text);

    // --- Popups ---------------------------------------------------------------------------------------------------
    // Opens at the mouse, or under the last widget. Closes with a click elsewhere, Escape or closePopup.
    void openPopup(StringView name);
    void openPopupBelow(StringView name, f32 width = 0.0f); // width in pixels
    // endPopup only if true.
    bool beginPopup(StringView name);
    void endPopup();
    void closePopup(); // the innermost open one, from inside it
    // A window in the middle that has to be closed first. openPopup opens it. endPopup only if true.
    bool beginModal(StringView title, f32 width = 380.0f);
    // For the last widget: shown after the mouse has been on it for a moment.
    void tooltip(StringView text);
    // A right click on the last widget opens it. endPopup only if true.
    bool beginContextMenu(StringView name);

    // --- Layout ---------------------------------------------------------------------------------------------------
    // Widgets go below each other. These change where the next one goes, or how wide it is.
    void sameLine(f32 spacing = -1.0f); // units; negative: the style's
    void row(Span<const f32> widths);   // the next widgets side by side: up to 1 shares of the rest, above 1 units
    void row(u32 count);                // equal shares
    void nextWidth(f32 width);          // units; up to 1: a share
    void space(f32 height);             // units
    void separator();
    void indent();
    void unindent();
    f32 availableWidth() const;  // pixels
    f32 remainingHeight() const; // pixels to the end of the window or scrolling part
    // A place for something of one's own, in pixels; width 0: all there is. Draw into windowList(), react to `interact`.
    Rect allocate(Vec2 size);
    Response interact(StringView id, const Rect& rect, bool focusable = false);
    DrawList& windowList();
    // A part that scrolls. Height in units; 0: the rest of the window. endScroll always.
    void beginScroll(StringView name, f32 height = 0.0f);
    void endScroll();
    // The innermost scrolling part goes to its end after this frame. For logs: if (ui.scrolledToEnd()) ui.scrollToEnd();
    void scrollToEnd();
    bool scrolledToEnd() const;
    // Long lists: only the rows in view are worth calling for.
    //   const RowRange rows = ui.beginRows(count); for (i in rows) ui.selectable(...); ui.endRows();
    RowRange beginRows(u32 count, f32 rowHeight = 0.0f); // pixels; 0: of a selectable
    void endRows();

    // The innermost scrolling part shows this place, if it does not yet: of a row that beginRows left out, for example.
    void reveal(f32 top, f32 bottom); // pixels

    void pushId(StringView id);
    void pushId(u64 id);
    void popId();
    Id makeId(StringView label) const;
    void beginDisabled(bool disabled = true); // the widgets until endDisabled are pale and do nothing
    void endDisabled();
    // Moves the keyboard focus to the next widget.
    void focusNext() { m_focusNext = true; }

    // --- Drag and drop --------------------------------------------------------------------------------------------
    // The last widget can be dragged to a place that takes this kind of thing. `data` is for that place; `shown` goes along
    // with the pointer. True while it is on its way.
    bool dragSource(StringView kind, StringView data, StringView shown);
    // The last widget takes such things: it gets a frame while one is over it. True once, when it is let go there.
    bool dropTarget(StringView kind, String& data) { return dropTarget(kind, m_lastRect, data); }
    // The same for a place, in pixels: in the window, or outside of all windows in the scene behind them
    bool dropTarget(StringView kind, const Rect& rect, String& data);
    StringView dragged() const { return m_dragKind; } // the kind of what is on its way; empty: nothing
    StringView draggedData() const { return m_dragData; }

    // --- Pointer and keys, for widgets of one's own -----------------------------------------------------------------
    Vec2 mouse() const { return m_mouse; } // pixels
    u8 modifiers() const { return m_modifiers; } // platform::KeyModifier
    bool mouseDown(platform::MouseButton button) const { return static_cast<u32>(button) < 3 && m_down[static_cast<u32>(button)]; }
    f32 wheel() const { return m_wheel; } // turned in this frame, for widgets that take it when the pointer is over them
    // A widget is held or edited: changes until then belong together, for undo.
    bool busy() const { return m_active != 0 || m_edit.id != 0; }
    void setCursor(platform::CursorShape shape) { m_nextCursor = shape; } // in this frame

    const Response& lastItem() const { return m_lastItem; }
    const Rect& lastRect() const { return m_lastRect; }

    // --- Widgets --------------------------------------------------------------------------------------------------
    void label(StringView text);
    void label(StringView text, Color color);
    void labelFormat(const char* format, ...) NT_PRINTF_FORMAT(2, 3);
    void paragraph(StringView text); // breaks lines
    void heading(StringView text);
    // Paragraph with [b]bold[/b], [color=#FF8800]colors[/color] and [link=name]links[/link]; "[[" is a bracket. Returns
    // the name of a clicked link.
    StringView richText(StringView text);
    void value(StringView label, StringView text); // like a field, but fixed

    bool button(StringView label);
    bool primaryButton(StringView label); // the one most likely wanted
    bool imageButton(StringView id, ImageId image, Vec2 size); // units
    void image(ImageId image, Vec2 size, Color tint = {});     // units
    bool checkbox(StringView label, bool& value);
    bool toggle(StringView label, bool& value);
    bool radio(StringView label, bool selected);
    // A row that can be chosen. Width: all there is.
    bool selectable(StringView label, bool selected = false);
    void progress(f32 part, StringView text = {});

    // True while the value changes. Double click or Enter to type a number; arrow keys change it by a step.
    bool slider(StringView label, f32& value, f32 low, f32 high, const char* format = "%.2f");
    bool slider(StringView label, i32& value, i32 low, i32 high);
    bool drag(StringView label, f32& value, f32 speed = 0.01f, f32 low = -3.4e38f, f32 high = 3.4e38f, const char* format = "%.3f");
    bool drag(StringView label, i32& value, f32 speed = 0.2f, i32 low = -2147483647, i32 high = 2147483647);
    bool drag(StringView label, Vec2& value, f32 speed = 0.01f);
    bool drag(StringView label, Vec3& value, f32 speed = 0.01f);
    bool drag(StringView label, Vec4& value, f32 speed = 0.01f);

    // True when the text changes. `hint` shows while it is empty.
    bool textField(StringView label, String& text, StringView hint = {}, bool password = false);
    // Of the last text field: finished with Enter.
    bool submitted() const { return m_submitted; }
    // For consoles and the like: the field being edited is the last widget; the arrow keys up (-1) and down (1) in it; Tab,
    // which then does not go on to the next widget; and the caret behind text that the program has put in.
    bool editingLast() const { return m_edit.id != 0 && m_edit.id == m_lastId; }
    i32 lineStep() const { return m_lineStep; }
    bool takeTab();
    void caretToEnd() { m_edit.cursor = m_edit.anchor = kMaxU32; }
    // More than one line. Height in units.
    bool textArea(StringView label, String& text, f32 height = 120.0f);

    bool combo(StringView label, u32& index, Span<const StringView> options);
    // With contents of one's own, such as selectables. endCombo only if true.
    bool beginCombo(StringView label, StringView preview);
    void endCombo();
    bool listBox(StringView label, u32& index, Span<const StringView> options, u32 visibleRows = 6);
    bool colorEdit(StringView label, LinearColor& color, bool alpha = false);
    bool colorPicker(StringView label, LinearColor& color, bool alpha = false);

    // A header that folds away what follows.
    bool section(StringView label, bool open = true);
    // Trees: endTree only if true. A leaf has no arrow and is never open.
    bool beginTree(StringView label, bool open = false, bool leaf = false, bool selected = false);
    void endTree();
    // Tabs: if (beginTabs("t")) { if (tab("One")) {...} if (tab("Two")) {...} endTabs(); }
    bool beginTabs(StringView name);
    bool tab(StringView label);
    void endTabs();

    // Tables: endTable only if true.
    //   if (beginTable("files", columns)) { for (...) { tableRow(); tableCell(); label(...); tableCell(); label(...); } endTable(); }
    bool beginTable(StringView name, Span<const TableColumn> columns, const TableDesc& desc = {});
    void tableRow(bool selected = false);
    void tableCell();
    void endTable();
    f32 tableRowHeight() const;

    // Menus: in a menu bar (first in a window), or in any popup. endMenu only if true.
    void beginMenuBar();
    void endMenuBar();
    bool beginMenu(StringView label);
    void endMenu();
    bool menuItem(StringView label, StringView shortcut = {}, bool checked = false);

    // Values from left to right. low == high: fits them.
    void plotLines(StringView label, Span<const f32> values, f32 low = 0.0f, f32 high = 0.0f, f32 height = 60.0f);
    void plotBars(StringView label, Span<const f32> values, f32 low = 0.0f, f32 high = 0.0f, f32 height = 60.0f);

private:
    enum class Layer : u8 { Normal, Popup, Tooltip };
    struct Scroll {
        f32 offset = 0.0f, target = 0.0f;
        f32 content = 0.0f, view = 0.0f; // heights
        f32 speed = 0.0f;                // after a flick
        f32 top = 0.0f;                  // of the view
        u64 frame = 0;
        bool toEnd = false;
        f32 most() const { return content > view ? content - view : 0.0f; }
    };
    struct Window {
        Id id = 0;
        String title;
        Rect rect;
        Vec2 content; // of the last frame, with the padding
        Layer layer = Layer::Normal;
        u32 order = 0;
        u64 frame = 0; // last shown
        bool collapsed = false;
        bool measured = false; // false: not to be seen yet
        bool input = true, modal = false;
        bool placed = false;   // has a position of its own
        bool docked = false;   // under all others
        bool splitter = false; // between two docked ones
        Vec2 floating, floatingAt; // size and position before it was docked
        DrawList list;
    };
    struct DockNode {
        bool used = false, split = false, vertical = false; // vertical: one above the other
        bool middle = false;
        bool live = false;  // to be seen
        u32 parent = 0, child[2] = {};
        f32 share = 0.5f;   // of the first child
        Array<Id> windows;
        Id selected = 0, shown = 0;
        Rect rect;
    };
    struct DockSpace {
        Id id = 0;
        u64 frame = 0;
        Rect rect;
        Array<DockNode> nodes; // the first is the root
    };
    static constexpr Id kDockMark = 1; // stands in for a window on the move
    // Where widgets go: a window's contents, a scrolling part or a table's cell
    struct Region {
        Id scroll = 0; // the scrolling part it is in
        f32 left = 0.0f, right = 0.0f, top = 0.0f;
        f32 lineTop = 0.0f, lineBottom = 0.0f, lastRight = 0.0f;
        f32 indent = 0.0f;
        f32 widest = 0.0f; // right end of what has a width of its own
        bool first = true, sameLine = false;
        f32 sameLineSpacing = 0.0f;
        f32 nextWidth = 0.0f; // pixels, 0: none
        static constexpr u32 kMaxCells = 16;
        u32 cells = 0, cell = 0;
        f32 cellLeft[kMaxCells], cellWidth[kMaxCells];
    };
    struct Popup {
        Id id = 0;
        Vec2 position;
        f32 width = 0.0f;
        Rect opener;
        u64 openedFrame = 0;
        Id returnFocus = 0;
        bool menu = false; // closes with the choice of an item
        bool below = false;
    };
    struct FocusItem {
        Id id = 0, window = 0, scroll = 0;
        Rect rect;
    };
    struct KeyPress {
        platform::Key key;
        u8 modifiers;
        u32 typed; // how much of m_typed came before it
    };
    struct Edit { // the text field being edited
        Id id = 0;
        u32 cursor = 0, anchor = 0;
        Vec2 scroll;
        f32 wantedX = -1.0f; // when moving up and down
        f64 blink = 0.0;
        String buffer; // of number fields
        String before;
        bool number = false, justStarted = false;
    };
    struct Table {
        Id id = 0;
        u32 columns = 0, column = 0, row = 0;
        f32 left[Region::kMaxCells], width[Region::kMaxCells];
        f32 rowTop = 0.0f, rowBottom = 0.0f;
        Region body; // the table's own, while a cell is filled
        bool inCell = false, scrolls = false;
    };
    struct Tabs {
        Id id = 0;
        Id selected = 0, first = 0;
        bool found = false;
        f32 x = 0.0f, y = 0.0f, bottom = 0.0f;
    };
    struct Frame { // what beginWindow and beginPopup save
        Window* window = nullptr;
        Region region;
        u32 ids = 0;
        bool contents = false, menuBar = false;
    };

    // Ids and state
    static Id combine(Id seed, StringView text) { return hash64(text.data(), text.size(), seed); }
    static Id combine(Id seed, u32 number) { return hashCombine(seed, number); }
    Id visibleId(StringView label, StringView& shown) const;
    u32& state(Id id, u32 initial = 0) { return *m_states.emplace(id, initial).value; }

    // Windows and popups
    Window& findWindow(Id id, Layer layer);
    void openWindowContents(Window& window, const Rect& body, bool scrolls);
    void closeWindowContents(Window& window, bool scrolls);
    void bringToFront(Window& window);
    Window* windowAt(Vec2 point) const;
    bool beginFloating(Popup& popup, bool modal, StringView title, f32 width);
    void openPopupAt(Id id, Vec2 position, bool below, f32 width);
    void closePopupsFrom(u32 index);
    i32 popupIndex(Id id) const;
    void press(u32 button, Vec2 position);
    void release(u32 button, Vec2 position);
    void pushWindow();
    void popWindow();

    // Docking
    DockSpace& findDockSpace(Id id);
    DockSpace* dockOf(Id window, u32& node) const;
    static u32 newDockNode(DockSpace& space);
    static u32 splitDockNode(DockSpace& space, u32 node, DockSide side, f32 share);
    void removeFromDock(Id window);
    void dockAt(Id window, DockSpace& space, u32 node, DockSide side, f32 share);
    bool findShownTab(DockSpace& space, u32 node);
    void layOutDock(DockSpace& space, u32 node, const Rect& rect);
    bool beginDocked(Window& window, const WindowDesc& desc, DockSpace& space, u32 node, bool appearing);
    void finishDocking();

    // Layout and items
    Rect place(Vec2 size, bool fills, f32 smallest = 0.0f);
    void newLine();
    f32 itemHeight() const;
    f32 textHeight() const;
    TextStyle textStyle() const { return {&m_family, m_style.fontSize}; }
    TextStyle headingStyle(f32 size) const { return {&m_headings, size}; }
    Response interactId(Id id, const Rect& rect, bool focusable, bool keepsTouch = false);
    void drawText(const Rect& rect, StringView text, Color color, TextAlign align = TextAlign::Left);
    void drawFocus(Id id, const Rect& rect);
    Color dimmed(Color color) const { return m_disabled > 0 ? color.faded(0.45f) : color; }
    // The label at the left and the rest for the field
    Rect placeField(StringView shown, f32 height = 0.0f);
    bool buttonLike(StringView label, bool primary);
    f32 beginScrollRegion(Id id, const Rect& view);
    void endScrollRegion(Id id, const Rect& view, f32 contentHeight);
    f32 takeStep(Id id); // -1, 0, 1: left and right while the widget has the focus
    // Editing: what happened to the text this frame
    enum EditEvent : u8 { kEditNothing = 0, kEditChanged = 1, kEditEnded = 2, kEditCancelled = 4 };
    // Draws the text of a field and lets the user edit it, if it is the one being edited.
    u8 editText(Id id, const Rect& rect, const Response& response, String& text, bool multiline, bool password, StringView hint);
    bool numberEntry(Id id, const Rect& rect, const Response& response, f64& value, const char* format, bool integer);
    void startEditing(Id id, StringView text, bool number, bool selectAll);
    void stopEditing();
    void replaceSelection(String& text, StringView with);
    void drawField(const Rect& rect, const Response& response, bool editing);
    void closeMenus();
    void endTableCell();
    void drawArrow(Vec2 center, f32 size, u32 direction, Color color); // 0 right, 1 down, 2 left, 3 up
    void drawCheck(const Rect& box, Color color);
    bool sliderField(StringView label, f64& value, f64 low, f64 high, const char* format, bool integer);
    bool dragField(Id id, const Rect& rect, f64& value, f64 speed, f64 low, f64 high, const char* format, bool integer, StringView prefix = {}, Color prefixColor = {});
    bool dragVector(StringView label, Span<f32> values, f32 speed);
    void plot(StringView label, Span<const f32> values, f32 low, f32 high, f32 height, bool bars);
    void finishNavigation();
    void finishScrolling();
    void finishDragging();

    Context* m_parent = nullptr;
    bool m_ownFonts = false; // set, rather than those of the parent
    Font m_builtin, m_builtinBold;
    FontFamily m_family, m_headings;
    Style m_baseStyle, m_style;
    f32 m_scale = 1.0f, m_nextScale = 1.0f;
    void (*m_writeClipboard)(StringView, void*) = nullptr;
    bool (*m_readClipboard)(String&, void*) = nullptr;
    void* m_clipboardUser = nullptr;
    UniquePtr<GlyphAtlas> m_ownAtlas;
    GlyphAtlas* m_atlas = nullptr;
    DrawList m_output, m_background, m_foreground;
    TextLayout m_layout;

    Vec2 m_screen;
    f32 m_delta = 0.0f;
    f64 m_time = 0.0;
    u64 m_frame = 0;
    bool m_inFrame = false;

    // Pointer
    Vec2 m_mouse{-1e6f, -1e6f}, m_mouseBefore{-1e6f, -1e6f}, m_pressPosition;
    bool m_down[3] = {}, m_pressed[3] = {}, m_released[3] = {}, m_ours[3] = {}, m_double = false;
    bool m_pressedNow = false; // whoever took it
    f64 m_lastPress = -10.0;
    Vec2 m_lastPressPosition;
    f32 m_wheel = 0.0f;
    bool m_touch = false; // the pointer is a finger
    u32 m_finger = 0;
    bool m_fingerGone = false;
    u8 m_modifiers = 0;
    bool m_hoverSeen = false, m_editSeen = false;
    Array<KeyPress> m_keys;
    bool m_textInputOn = false;
    String m_typed, m_composition;
    u32 m_compositionCursor = 0;

    // Windows
    Array<UniquePtr<Window>> m_windows;
    Array<Window*> m_sorted;
    Window* m_window = nullptr; // the one being filled
    Window* m_hoveredWindow = nullptr;
    Id m_frontWindow = 0; // of the normal ones
    u32 m_nextOrder = 1;
    u32 m_newWindows = 0;
    Array<Frame> m_windowStack;
    Array<Popup> m_popups;
    Array<UniquePtr<DockSpace>> m_dockSpaces;
    Id m_dockDrag = 0;      // the window being moved, which may end up in a space
    bool m_dockDrop = false; // let go of
    Id m_undock = 0;        // the window whose tab was pulled off
    Vec2 m_undockGrab;
    u8 m_resizing = 0; // 1: right, 2: bottom, 4: left

    // Items
    Region m_region;
    Array<Region> m_regionStack;
    Array<Rect> m_bodies; // of the windows and scrolling parts being filled
    Array<Id> m_ids;
    HashMap<Id, u32> m_states; // open or closed, chosen tabs and such
    HashMap<Id, f32> m_columnWidths; // that the user has changed, in units
    HashMap<Id, Vec3> m_hues;        // of color pickers: gray and black have none
    bool m_inMenuBar = false;
    Array<Table> m_tables;
    Array<Tabs> m_tabs;
    Array<Vec2> m_rowStack; // start and height of long lists
    Id m_active = 0;        // held by the pointer
    bool m_activeKeepsTouch = false, m_activeSeen = false;
    Vec2 m_grab;            // where in the item the pointer took it
    f64 m_dragStart = 0.0, m_dragSum = 0.0;
    String m_dragKind, m_dragData, m_dragShown; // see dragSource
    Id m_dragFrom = 0;
    bool m_dragCancelled = false; // until the button is released
    Id m_hovered = 0;
    f64 m_hoverStart = 0.0;
    u32 m_disabled = 0;
    Array<bool> m_disabledStack;
    Response m_lastItem;
    Rect m_lastRect;
    Id m_lastId = 0;
    bool m_submitted = false;
    platform::CursorShape m_cursor = platform::CursorShape::Arrow, m_nextCursor = platform::CursorShape::Arrow;

    // Focus
    Id m_focus = 0;
    bool m_showFocus = false, m_focusNext = false, m_focusSeen = false;
    Id m_editOnFocus = 0; // reached with Tab: starts editing
    bool m_activate = false, m_cancel = false;
    i32 m_sequence = 0; // steps with Tab
    i32 m_moveX = 0, m_moveY = 0;
    Array<FocusItem> m_items;
    f32 m_fieldLeft = -1.0f; // where the label of the field being made starts
    f64 m_repeat = 0.0;
    u32 m_padBefore = 0;

    // Scrolling
    HashMap<Id, Scroll> m_scrolls;
    Id m_wheelScroll = 0, m_nextWheelScroll = 0; // under the pointer
    Id m_touchScroll = 0;
    Edit m_edit;
    Rect m_editArea;
    i32 m_lineStep = 0; // see lineStep
    String m_endedText; // of the last number field
    Array<Vec2> m_points;
    Array<TextRange> m_ranges;
};

} // namespace nt::ui
