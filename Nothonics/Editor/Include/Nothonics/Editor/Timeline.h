#pragma once

#include <Nothonics/UI/Context.h>

namespace nt::editor {

// Something on a row: a key or, if it lasts, a bar
struct TimelineItem {
    f32 start = 0.0f;
    f32 length = 0.0f; // 0: a key
    StringView label;
    ui::Color color = ui::Color::hex(0x4F8CFF);
    bool fixed = false;      // cannot be moved
    bool stretches = true;   // the ends of a bar can be dragged
    f32 fadeIn = 0.0f, fadeOut = 0.0f; // shown as slopes
};
struct TimelineRow {
    StringView label;
    Span<const TimelineItem> items;
    bool title = false; // of the rows below
    bool dim = false;
};

// What the user does. All of a drag is reported frame by frame, with what the item had before in mind: apply it to the item.
struct TimelineAction {
    enum class Kind : u8 { Nothing, Select, Move, Add };
    Kind kind = Kind::Nothing;
    u32 row = 0, item = 0;           // Add: only the row, `start` is where
    f32 start = 0.0f, length = 0.0f; // Move: how it should be
    bool scrubbed = false;           // `time` has changed
    u32 drag = 0;                    // a number for each time that the mouse goes down
};

// Rows over time, with a mark for now. The wheel zooms, the middle button moves, and a double click adds something.
class Timeline {
public:
    static constexpr u32 kNone = 0xFFFFFFFFu;
    f32 time = 0.0f;
    f32 snap = 0.0f;               // seconds; 0: anywhere. Not while Alt is held
    u32 row = kNone, item = kNone; // what is selected
    f32 names = 130.0f;            // units, for the names of the rows

    // As high as what is left of the window. What is beyond `duration` is pale.
    TimelineAction draw(ui::Context& ui, StringView id, Span<const TimelineRow> rows, f32 duration);
    void show(f32 duration); // all of it
    void select(u32 newRow, u32 newItem) { row = newRow, item = newItem; }
    // Where a time is, after draw(): for more to be drawn
    f32 pixelOf(f32 at) const { return m_area.min.x + (at - m_from) * m_scale; }
    f32 rowMiddle(u32 index) const { return m_area.min.y - m_scroll + (static_cast<f32>(index) + 0.5f) * m_rowHeight; }

private:
    enum class Hold : u8 { Nothing, Time, Item, Start, End };
    f32 snapped(ui::Context& ui, f32 at) const;

    ui::Rect m_area;          // of the rows, without their names
    f32 m_from = 0.0f, m_across = 5.0f; // seconds
    f32 m_scale = 100.0f;     // pixels per second
    f32 m_scroll = 0.0f, m_rowHeight = 22.0f; // pixels
    Hold m_hold = Hold::Nothing;
    f32 m_grabbed = 0.0f, m_start = 0.0f, m_length = 0.0f;
    bool m_moved = false, m_pans = false;
    Vec2 m_mouse, m_pressed;
    u32 m_drags = 0;
};

} // namespace nt::editor
