#pragma once

// What hovers over things in the world: how healthy somebody is, and words where something has happened.
//
//   world.add(monster, Health{80.0f, 80.0f});
//   world.add(monster, HealthBar{.offset = {0, 2.1f, 0}, .name = "Goblin"});
//   world.getMut<Health>(monster)->hurt(25.0f);                  // the bar shows it
//   engine.overlay().note(at, "25", {.color = ui::Color::hex(0xFF7A66)}); // and a number rises
//
// Engines with a user interface draw it by themselves, under the windows. Programs with one of their own call draw().

#include <Nothonics/Core/String.h>
#include <Nothonics/Runtime/Components.h>
#include <Nothonics/UI/DrawList.h>

namespace nt::runtime {

class Engine;

struct Health {
    f32 now = 100.0f;
    f32 most = 100.0f;

    void hurt(f32 amount) { now = max(now - amount, 0.0f); }
    void heal(f32 amount) { now = min(now + amount, most); }
    f32 part() const { return most > 0.0f ? saturate(now / most) : 0.0f; }
    bool gone() const { return now <= 0.0f; }
};

// Over an entity with Health, turned to the camera. What was lost a moment ago is still seen in another color.
struct HealthBar {
    Vec3 offset{0.0f, 2.0f, 0.0f}; // from the entity, upright whichever way that lies
    f32 width = 0.8f;              // meters; not much smaller far away
    ui::Color full = ui::Color::hex(0x5DC26A), low = ui::Color::hex(0xE0402E), lost = ui::Color::hex(0xF2E3B8), back = ui::Color::hex(0x0C0F14, 200);
    String name{};                 // above the bar
    f32 second = -1.0f;            // 0 to 1: a thin bar below, for stamina or magic. Less than 0: none
    ui::Color secondColor = ui::Color::hex(0x4FA3E0);
    bool whenHurt = false;         // only while some of it is missing
    f32 seconds = 0.0f;            // only for this long after a change. 0: always
    f32 farthest = 30.0f;          // meters from the camera
    bool behindWalls = false;      // seen through what does not move
    bool visible = true;
    // Kept by the engine
    f32 shown = -1.0f, before = -1.0f, since = 1e6f;
};

struct NoteStyle {
    ui::Color color{};    // white
    f32 size = 34.0f;     // of the letters, pixels of a screen that is 1080 high
    f32 seconds = 1.2f;   // until it is gone
    f32 rise = 0.55f;     // m/s
};

struct EdgeMarkStyle {
    ui::Color color = ui::Color::hex(0xFFC24A);
    f32 size = 23.0f;            // of the letters, pixels of a screen that is 1080 high
    // Where it may be, in parts of the picture from the upper left corner: a game keeps it clear of its own panels
    ui::Rect free{{0.08f, 0.16f}, {0.92f, 0.84f}};
    bool always = false;         // also over a place that is in the picture: for one that nobody could make out there
    f32 alpha = 1.0f;
};

class Overlay {
public:
    void note(Vec3 at, StringView text, const NoteStyle& style = {});
    void clear() { m_notes.clear(); }
    u32 notes() const { return m_notes.size(); }

    // For programs that have their own ui::Context. Screen in pixels.
    void draw(Engine& engine, ui::DrawList& list, const ui::FontFamily& family, Vec2 screen);
    // Which way something lies that is out of the picture, also behind the camera. True: it is in the picture, at `pixel`.
    // False: `pixel` is where the way to it leaves `free` (as in EdgeMarkStyle). What lies behind or below is told at its left or
    // right side, not in its middle, where a player looks. toward: which way it is, of length 1
    static bool edgeOf(const Engine& engine, Vec3 at, Vec2 screen, const ui::Rect& free, Vec2& pixel, Vec2& toward);
    // An arrow there with words beside it, for a goal: "Brannoc   120 m". Nothing while the goal is in the picture
    static void drawEdgeMark(const Engine& engine, ui::DrawList& list, const ui::FontFamily& family, Vec3 at, StringView text, Vec2 screen, const EdgeMarkStyle& style = {});

    bool bars = true; // false: hides all HealthBars, for the settings menu

private:
    friend class Engine;
    void update(ecs::World& world, f32 dt);
    void shiftOrigin(Vec3 offset);
    struct Note {
        Vec3 at;
        String text;
        NoteStyle style;
        f32 age = 0.0f;
    };
    Array<Note> m_notes;
};

} // namespace nt::runtime
