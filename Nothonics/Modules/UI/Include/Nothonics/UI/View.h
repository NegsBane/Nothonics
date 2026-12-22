#pragma once

// The interface of a game: a tree of elements that stay until they are removed, laid out by rules, with looks that
// change smoothly and movements. For tools and settings with many widgets, Context is less work.
//
//   ui::View hud;
//   hud.load(textOfTheFile);                        // see below; or add() elements one by one
//   const ui::ElementId health = hud.find("health"), start = hud.find("start");
//   each event: if (hud.handleEvent(event)) ...;    // true: not for the game
//   each frame:
//     hud.setValue(health, player.health / 100.0f);
//     hud.update({width, height}, scale, deltaSeconds);
//     if (hud.clicked(start)) ...;
//     hud.draw(ui.background());                    // any DrawList
//
// An element puts its children below each other (Column), side by side (Row) or on top of each other (Stack, where
// each sits at its anchor). Sizes are in units, pixels at a scale of 1.
//
// A file is JSON with "root", an element, and optionally "styles" and "templates" by name:
//   { "styles": { "button": { "padding": [20, 8], "fill": "#323848", "radius": 6, "button": true,
//                             "hovered": { "fill": "#4F8CFF" }, "appear": { "seconds": 0.3, "offset": [0, 20] } } },
//     "root": { "flow": "stack", "children": [
//       { "style": "button", "id": "start", "text": "Start", "anchor": [0.5, 0.5], "width": 200 } ] } }
// The keys are the members of ElementDesc, Look and Appear. A length is a number, "50%", "fit", "grow" or "grow 2"; a
// color "#RRGGBB" or "#RRGGBBAA"; padding and margin one number, two (across, down) or four from the left clockwise.

#include <Nothonics/Core/Json.h>
#include <Nothonics/Core/Optional.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Math/Ease.h>
#include <Nothonics/Platform/Event.h>
#include <Nothonics/UI/Context.h>
#include <Nothonics/UI/DrawList.h>

namespace nt::ui {

using ElementId = u64; // 0: none. Those of removed elements do nothing.

struct Length {
    enum class Kind : u8 { Fit, Units, Part, Grow };
    Kind kind = Kind::Fit;
    f32 value = 0.0f;

    constexpr Length() = default;
    constexpr Length(f32 units) : kind(Kind::Units), value(units) {}
    static constexpr Length fit() { return {}; }                                      // as large as the contents
    static constexpr Length part(f32 part) { return make(Kind::Part, part); }         // of the parent
    static constexpr Length grow(f32 share = 1.0f) { return make(Kind::Grow, share); } // its share of what the others leave
    static constexpr Length make(Kind kind, f32 value) {
        Length l;
        l.kind = kind;
        l.value = value;
        return l;
    }
    constexpr bool operator==(const Length&) const = default;
};

enum class Flow : u8 { Column, Row, Stack };
enum class Align : u8 { Start, Center, End, Stretch, Spread }; // Spread: along the flow, with equal gaps

struct Look {
    Color fill{0, 0, 0, 0}, fillBottom{0, 0, 0, 0}; // fillBottom: a gradient, if it is not clear
    Color border{0, 0, 0, 0};
    f32 borderWidth = 0.0f, radius = 0.0f, shadow = 0.0f;
    Color shadowColor{0, 0, 0, 120};
    Color text{};
    Color tint{}; // of the image
    f32 opacity = 1.0f, scale = 1.0f; // with everything in it
    Vec2 offset{};                    // the same
    bool operator==(const Look&) const = default;
};

// What a state changes: "hovered" and such.
struct LookChange {
    Optional<Color> fill{}, fillBottom{}, border{}, text{}, tint{};
    Optional<f32> borderWidth{}, opacity{}, scale{}, shadow{};
    Optional<Vec2> offset{};
};
enum class ElementState : u8 { Checked, Focused, Hovered, Pressed, Disabled }; // later ones win

struct Appear { // from this to its place when it is shown, and back when it is hidden
    f32 seconds = 0.0f, delay = 0.0f;
    Ease ease = Ease::CubicOut;
    f32 opacity = 0.0f, scale = 1.0f;
    Vec2 offset{};
};

struct ElementDesc {
    StringView id{}; // for find()
    Flow flow = Flow::Column;
    Length width{}, height{};
    Vec2 least{}, most{};   // 0: no limit
    Vec4 padding{}, margin{}; // left, top, right, bottom
    f32 gap = 0.0f;         // between the children
    Align align = Align::Start;   // of the children along the flow
    Align across = Align::Stretch;
    bool wrap = false;      // Row: goes on below when it is full. With text: breaks lines
    Vec2 anchor{};          // its place in a Stack: {0.5, 1} is the middle of the lower edge
    bool clip = false;
    bool scroll = false;    // up and down, by wheel, finger or focus. Clips
    bool visible = true;

    Look look{};
    f32 transition = 0.12f; // seconds from one state's look to another's
    f32 glide = 0.0f;       // seconds to a new place when the layout changes
    Appear appear{};

    StringView text{};
    f32 textSize = 16.0f;
    bool bold = false;
    Align textAlign = Align::Start;

    ImageId image = 0;
    Vec2 imageSize{};       // of its natural size; 0: as large as the element happens to be
    Vec4 slice{};           // borders of a nine-slice image, in its pixels

    // A bar: fills the part `value`
    Color bar{0, 0, 0, 0}, barBottom{0, 0, 0, 0};
    f32 value = 0.0f;

    bool button = false;    // reacts to mouse, touch, keyboard and gamepad
    bool toggle = false;    // a button that is checked by every other click
    bool slider = false;    // a bar that the user sets
    u32 steps = 0;          // of a slider; 0: any value
    bool blocks = false;    // keeps clicks from what is behind. Buttons always do
    bool modal = false;     // while it is visible, nothing outside reacts
    bool disabled = false, checked = false;
};

enum class Property : u8 { Opacity, Scale, Offset, Size, Value, Fill, Text, Tint, Scroll }; // Text: its color

struct Motion {
    f32 seconds = 0.3f, delay = 0.0f;
    Ease ease = Ease::CubicOut;
    u32 repeats = 1;           // 0: until the property is animated or set again
    bool backAndForth = false; // every other time the other way
    bool next = false;         // after the last one of this property, instead of in its place
};

struct ViewEvent {
    enum class Kind : u8 { Clicked, Changed, Hovered, Pressed, Focused, Cancelled }; // Changed: slider or toggle
    Kind kind;
    ElementId element = 0;
};

class View {
public:
    View();
    ~View();
    View(const View&) = delete;
    View& operator=(const View&) = delete;

    // Must outlive the view, as in Context::setFont. By default the built-in font.
    void setFont(const FontFamily& family, const FontFamily& bold);

    // --- The tree -------------------------------------------------------------------------------------------------
    ElementId root() const { return idOf(0); } // a Stack as large as the screen
    ElementId add(ElementId parent, const ElementDesc& desc);
    // After its "appear" the other way round, if it has one.
    void remove(ElementId id);
    void clear(ElementId id); // removes the children at once
    ElementId find(StringView name) const;
    StringView name(ElementId id) const; // empty if it has none
    ElementId parent(ElementId id) const;
    u32 childCount(ElementId id) const;
    ElementId child(ElementId id, u32 index) const;
    void moveChild(ElementId id, u32 index); // to another place among its siblings
    u32 count() const { return m_count; }
    bool exists(ElementId id) const { return get(id) != nullptr; }

    // --- Files ----------------------------------------------------------------------------------------------------
    // Replaces everything. Images are known by the names given to them before. On failure nothing changes.
    bool load(StringView json, String* error = nullptr);
    // One more element from the file's "templates".
    ElementId create(StringView templateName, ElementId parent);
    void nameImage(StringView name, ImageId image, Vec2 size);

    // --- Changing -------------------------------------------------------------------------------------------------
    // Setting the same again costs nothing.
    void setText(ElementId id, StringView text);
    // Texts of elements that begin with '#' are keys, "#menu.start", and "##" stands for a '#'. The source gives the text for a
    // key, or one without data if it knows none. Call it each frame: only another `revision` makes it ask again.
    using TextSource = StringView (*)(void* user, StringView key);
    // With `rightToLeft`, the view is mirrored.
    void setTexts(TextSource source, void* user, u32 revision, bool rightToLeft = false);
    void setTextFormat(ElementId id, const char* format, ...) NT_PRINTF_FORMAT(3, 4);
    void setVisible(ElementId id, bool visible);
    void setValue(ElementId id, f32 value);
    void setImage(ElementId id, ImageId image);
    void setDisabled(ElementId id, bool disabled);
    void setChecked(ElementId id, bool checked);
    void setSize(ElementId id, Length width, Length height);
    void setLook(ElementId id, const Look& look);
    void setLook(ElementId id, ElementState state, const LookChange& change);
    StringView text(ElementId id) const;
    f32 value(ElementId id) const;
    bool checked(ElementId id) const;
    bool visible(ElementId id) const;
    Look look(ElementId id) const;

    // --- Movement -------------------------------------------------------------------------------------------------
    // Opacity, Scale, Value and Scroll (in units) use x; Offset and Size x and y (units); colors r, g, b, a from 0 to 1.
    // Opacity, scale and offset come on top of the look's.
    void animate(ElementId id, Property property, Vec4 to, const Motion& motion = {});
    void animate(ElementId id, Property property, Vec4 from, Vec4 to, const Motion& motion);
    void stopAnimations(ElementId id);
    bool animating(ElementId id) const;

    // --- Each frame -----------------------------------------------------------------------------------------------
    bool handleEvent(const platform::Event& event);
    void navigate(Navigation action);
    bool covers(Vec2 point) const { return hitAt(point) != 0xFFFFFFFFu; } // what is behind does not get clicks there
    void update(Vec2 screen, f32 scale, f64 deltaSeconds);
    void draw(DrawList& list);
    // Since the update before the last one, so ask between two updates.
    Span<const ViewEvent> events() const { return m_events; }
    bool clicked(ElementId id) const { return had(id, ViewEvent::Kind::Clicked); }
    bool changed(ElementId id) const { return had(id, ViewEvent::Kind::Changed); }
    bool cancelled() const; // Escape or B

    ElementId hovered() const { return m_hovered; }
    ElementId focused() const { return m_focus; }
    // Menus for the gamepad start with the focus on something. 0: takes it away, and keys go to the game.
    void setFocus(ElementId id);
    // Where it was last drawn, in pixels.
    Rect rect(ElementId id) const;
    // How often the tree has been laid out: only after changes.
    u32 layouts() const { return m_layouts; }
    bool mirrored = false; // everything the other way round, for languages written from right to left

private:
    struct Element {
        u32 generation = 1;
        bool used = false;
        u32 parent = 0;
        Array<u32> children;
        ElementDesc desc; // its strings are empty
        String name, text;
        String key; // that the text is for
        LookChange changes[5];
        u8 changed = 0; // which states have one
        Look shown, from;
        Look target;
        f32 lookTime = 1e6f;
        // Animated, on top
        f32 opacity = 1.0f, scale = 1.0f;
        Vec2 offset;
        // Showing and hiding
        f32 presence = 0.0f; // seconds of the way
        bool wanted = true, leaving = false;
        // Layout, in pixels
        struct Measured {
            u32 epoch = 0;
            Vec2 room, size;
            f32 forced = 0.0f;
        } measured[2];
        Rect rect;
        Vec2 glide; // still to go
        bool placed = false;
        TextLayout layout;
        f32 textWidth = -1.0f;
        f32 scroll = 0.0f, scrollTo = 0.0f, content = 0.0f, view = 0.0f;
        // As drawn
        Rect drawn, hit;
        bool onScreen = false;
    };
    struct Animation {
        ElementId element = 0;
        Property property = Property::Opacity;
        Vec4 from, to;
        Motion motion;
        f32 time = 0.0f;
        u32 round = 0;
        bool started = false, hasFrom = false;
    };
    struct Placement { // while drawing: from layout to screen
        f32 scale = 1.0f;
        Vec2 offset;
        f32 opacity = 1.0f;
    };
    struct Image {
        String name;
        ImageId image;
        Vec2 size;
    };

    ElementId idOf(u32 index) const { return static_cast<u64>(m_elements[index].generation) << 32 | index; }
    Element* get(ElementId id);
    const Element* get(ElementId id) const { return const_cast<View*>(this)->get(id); }
    bool had(ElementId id, ViewEvent::Kind kind) const;
    void removeNow(u32 index);
    bool shows(const Element& e) const { return e.used && (e.wanted || e.presence > 0.0f); }
    TextStyle styleOf(const Element& e, f32 scale) const { return {e.desc.bold ? &m_bold : &m_family, e.desc.textSize * scale}; }

    // Layout
    Vec2 measure(u32 index, Vec2 room, f32 width = -1.0f);
    void rowWidths(const Element& e, Vec2 room, Array<f32>& widths);
    void arrange(u32 index, const Rect& rect);
    void arrangeWrapped(u32 index, const Rect& inner);

    // Looks and movement
    Look targetLook(u32 index) const;
    Vec4 property(const Element& e, Property property) const;
    void setProperty(Element& e, Property property, Vec4 value);
    void updateElement(u32 index, f32 delta);

    void drawElement(u32 index, DrawList& list, const Placement& placement);
    u32 hitAt(Vec2 point) const;      // what reacts or blocks there, or kMaxU32
    u32 modalElement() const;         // the last visible one, or 0
    bool inside(u32 index, u32 ancestor) const;
    bool usable(u32 index) const;     // may have the focus
    void slideTo(u32 index, f32 x);
    void setSlider(u32 index, f32 value);
    void activate(u32 index);
    void scrollIntoView(u32 index);
    void event(ViewEvent::Kind kind, ElementId id) { m_pending.push({kind, id}); }

    void takeText(Element& e, StringView text);

    // Files
    ElementId build(const JsonValue& json, ElementId parent, u32 depth);
    void apply(const JsonValue& json, ElementDesc& desc, LookChange (&changes)[5], u8& changed, u32 depth) const;

    Font m_builtin, m_builtinBold;
    FontFamily m_family, m_bold;
    Array<Element> m_elements; // the first is the root
    Array<u32> m_free;
    u32 m_count = 0;
    Array<Animation> m_animations;
    Array<Image> m_images;
    UniquePtr<JsonDocument> m_file;
    TextSource m_texts = nullptr;
    void* m_textsUser = nullptr;
    u32 m_textsRevision = 0;
    Array<ViewEvent> m_events, m_pending;

    Vec2 m_screen;
    f32 m_scale = 1.0f;
    bool m_dirty = true;
    u32 m_epoch = 0, m_layouts = 0;

    Vec2 m_pointer{-1e6f, -1e6f};
    ElementId m_hovered = 0, m_pressed = 0, m_focus = 0;
    ElementId m_scrolling = 0; // by a finger
    f32 m_pressY = 0.0f;
    bool m_showFocus = false, m_touch = false;
    u32 m_finger = 0;
    i32 m_moveX = 0, m_moveY = 0, m_sequence = 0;
};

} // namespace nt::ui
