#pragma once

#include <Game/GalleryCatalog.h>
#include <Game/OrbitCamera.h>
#include <Game/PickList.h>

#include <Nothonics/Math/Geometry.h>
#include <Nothonics/Platform/Event.h>
#include <Nothonics/Render/ArtStyle.h>
#include <Nothonics/UI/Context.h>

namespace sandbox {

// The screen of the Gallery, without the model itself: the list of packs and their groups, the list of the models of the
// chosen group, and around the view of the model its switches and what is known about it. It also holds the camera that the
// player turns. GalleryDemo shows the model in viewRect(). Needs no GPU, so tests can use it.
//
// Keys: Up and Down choose a model (also Page Up, Page Down, Home, End), Left and Right a version, Tab and Shift+Tab a group;
// typing the start of a name finds it, in this group first and then in all others. Shift+arrows turn the camera, Ctrl+arrows
// move what it looks at, + and - come closer and go away, 0 puts the view back. 1 to 6 are the switches, Space the turntable.
// Mouse: a click chooses; in the view the left button turns, the right or middle one (or Shift and the left one) moves, the
// wheel comes closer, and a double click puts the view back. Over a list the wheel scrolls it. A finger does what the left
// button does.
class GalleryScreen {
public:
    using Place = GalleryCatalog::Place;
    // Which files of a building of the pack Models
    enum class Part : nt::u8 { Outside, WithRooms, Far, Count };
    struct Shown {
        Place place;
        nt::u32 version = 1;
        Part part = Part::Outside;
        bool operator==(const Shown&) const = default;
    };
    // What the demo knows about the model that is shown
    struct Facts {
        enum class State : nt::u8 { Loading, Ready, Failed };
        State state = State::Ready;
        nt::Aabb bounds = nt::Aabb::empty(); // empty: not known yet
        nt::u32 triangles = 0;               // 0: not known
        bool hasRooms = false, hasFar = false; // there are such files of it
    };
    enum Switch : nt::u32 { kGrid, kPerson, kTurn, kSky, kPart, kStyle, kReset, kSwitches };

    GalleryScreen();

    void onEvent(const nt::platform::Event& event);
    // Under all windows. Sizes follow ui.scale(), and grow on large windows.
    void draw(nt::ui::Context& ui, nt::Vec2 extent, nt::f32 deltaSeconds, const Facts& facts);

    const GalleryCatalog& catalog() const { return m_catalog; }
    const Shown& shown() const { return m_shown; }
    const GalleryItem& item() const { return m_catalog.item(m_shown.place); }
    void show(Place place, nt::u32 version = 1);
    void stepVersion(nt::i32 by);
    void stepGroup(nt::i32 by);
    void setPart(Part part) { m_shown.part = part; }

    OrbitCamera camera;
    bool grid = true, person = false, turns = true, sky = true;
    nt::render::ArtStyle artStyle = nt::render::ArtStyle::Realistic; // how it is drawn
    nt::f32 closer = 0.0f; // notches of the wheel that the camera comes closer than the whole model needs, for pictures
    void resetView(); // the direction of the beginning, and all of the model in the picture
    // The figure of 1.8 m that stands beside a model for scale: where its feet are, and the box around both. While it is
    // shown, it is in the picture too.
    static constexpr nt::f32 kPersonHigh = 1.8f, kPersonWide = 0.4f;
    static nt::Vec3 personFeet(const nt::Aabb& bounds);
    static nt::Aabb withPerson(const nt::Aabb& bounds);
    static constexpr nt::f32 kFovY = 0.6f; // of the view, radians

    // Where things are since the last draw, in pixels
    const nt::ui::Rect& viewRect() const { return m_view; }   // the model
    const nt::ui::Rect& viewPanel() const { return m_panel; } // and what is around it
    const PickList& groupList() const { return m_groups; }
    const PickList& nameList() const { return m_names; }
    const nt::ui::Rect& switchRect(nt::u32 which) const { return m_switches[which]; } // empty: not there now
    const nt::ui::Rect& stepRect(bool next) const { return m_steps[next ? 1 : 0]; }
    bool stacked() const { return m_stacked; } // a narrow window: the view is above the lists
    nt::StringView typed() const { return m_typedAge < kTypingPause ? m_typed.view() : nt::StringView(); }

private:
    static constexpr nt::f32 kTypingPause = 1.2f, kDoubleClick = 0.4f;
    enum class Drag : nt::u8 { None, Turn, Move };

    void arrange(nt::ui::Context& ui, nt::Vec2 extent, const Facts& facts);
    void fillNames();
    void find(char letter);
    void key(const nt::platform::KeyEvent& key);
    void press(nt::Vec2 at, nt::platform::MouseButton button, bool shift, bool finger);
    void moveTo(nt::Vec2 to);
    void release();
    void toggle(nt::u32 which);
    void grab(); // the player has the view: it stops turning by itself
    const char* switchName(nt::u32 which) const;
    bool switchOn(nt::u32 which) const;

    GalleryCatalog m_catalog;
    Shown m_shown;
    PickList m_groups, m_names;
    nt::String m_typed;
    nt::f32 m_typedAge = 10.0f;

    nt::Aabb m_bounds = nt::Aabb::empty(); // that the camera was set for
    nt::f32 m_aspect = 0.0f;
    bool m_moved = false;   // the player chose a distance or a place: a new size of the window leaves them
    bool m_hasRooms = false, m_hasFar = false;

    nt::Vec2 m_mouse{-1.0f};
    bool m_mouseKnown = false;
    Drag m_drag = Drag::None;
    nt::Vec2 m_clickAt{};
    nt::f32 m_clickAge = 10.0f;
    bool m_touching = false;
    nt::u32 m_finger = 0;

    // The arrangement
    nt::Vec2 m_extent{};
    nt::f32 m_scale = 0.0f, m_unit = 1.0f, m_margin = 0.0f;
    bool m_stacked = false, m_arrangedPart = false;
    nt::ui::Rect m_panel{}, m_view{}, m_info{};
    nt::ui::Rect m_switches[kSwitches]{}, m_steps[2]{};
};

} // namespace sandbox
