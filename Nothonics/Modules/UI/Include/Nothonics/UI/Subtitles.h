#pragma once

// What is said, and for players who do not hear them, sounds that matter: at the bottom of the screen, readable over any
// picture. The options are for the settings menu of a game.
//
//   subtitles.show("Guard", "Who goes there?", 2.5f);
//   subtitles.caption("a door creaks", 2.0f, 1.0f);           // [a door creaks >]: to the right
//   each frame: subtitles.update(delta);  subtitles.draw(ui.foreground(), *ui.fontFamily(), screen, scale);

#include <Nothonics/Core/String.h>
#include <Nothonics/UI/DrawList.h>

namespace nt::ui {

class Subtitles {
public:
    // Several can be there at once, the newest at the bottom. Seconds 0: as long as it takes to read. `source` is for clear.
    void show(StringView speaker, StringView text, f32 seconds = 0.0f, u64 source = 0);
    // A sound. Side: where it comes from, -1 left to 1 right.
    void caption(StringView text, f32 seconds = 0.0f, f32 side = 0.0f, u64 source = 0);
    void clear() { m_entries.clear(); }
    void clear(u64 source);
    // The color of what somebody says; else white, so that few speakers can be told apart.
    void setSpeakerColor(StringView speaker, Color color);
    static f32 readingTime(StringView text);

    void update(f32 deltaSeconds);
    // Screen in pixels, scale as for Context::setScale. Does nothing without anything to show.
    void draw(DrawList& list, const FontFamily& family, const Rect& screen, f32 scale) const;

    struct Entry {
        String speaker, text;
        f32 left = 0.0f; // seconds
        f32 side = 0.0f;
        bool sound = false;
        u64 source = 0;
    };
    const Array<Entry>& entries() const { return m_entries; }
    // As it is shown: "Guard: Who goes there?"
    String textOf(const Entry& entry) const;

    bool enabled = true;     // what is said
    bool captions = false;   // sounds
    bool speakers = true;    // names before the text
    f32 size = 24.0f;        // of the text, in units: pixels at 100% scale on a screen 1080 pixels high, larger on larger ones
    f32 background = 0.7f;   // how dark the box behind the text is, 0 to 1. Without it, the text has an outline
    f32 width = 0.7f;        // of the lines, a share of the screen
    f32 bottom = 0.06f;      // room below, a share of the screen
    u32 maxEntries = 3;      // more push out the oldest

private:
    struct Speaker {
        String name;
        Color color;
    };
    void add(Entry&& entry);

    Array<Entry> m_entries; // oldest first
    Array<Speaker> m_colors;
};

} // namespace nt::ui
