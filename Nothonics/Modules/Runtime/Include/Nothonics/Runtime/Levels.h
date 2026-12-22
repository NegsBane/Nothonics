#pragma once

// Levels: scenes that are the world, or parts of it. One takes the place of another behind a fade; parts of large worlds come
// and go while the game runs.
//
//   engine.levels().change("Levels/Harbor.scene");              // fades out, loads, fades in
//   engine.levels().change("Levels/Boss.scene", {.fadeOut = 1.5f, .atLeast = 3.0f, .waits = true});
//   if (engine.levels().step() == LevelStep::Waiting && anyKey) engine.levels().show();
//
//   const Entity cave = engine.levels().add("Levels/Cave.scene", place);   // beside the others, at once
//   engine.levels().remove(cave, true);                         // its Saved entities are as they were when it is added again
//
// Entities that are not below a level stay: the player, the music. From the moment the old level goes until the new one is
// seen, the game stands still, so that nobody falls through a floor that is not there yet. LevelEvents tell when: at Loaded, the
// new entities are there and nothing is seen of them, the moment to put the player at the start.
//
// The cover lies over the picture and over UiScreens with an order below kOverCover; those above it are loading screens.

#include <Nothonics/Core/Json.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Runtime/SceneFile.h>
#include <Nothonics/UI/DrawList.h>

namespace nt::runtime {

class Engine;
class WorldState;

inline constexpr i32 kOverCover = 1000;

struct LevelTransition {
    f32 fadeOut = 0.4f, fadeIn = 0.6f; // seconds; 0: at once
    ui::Color color{0, 0, 0, 255};
    f32 atLeast = 0.0f;    // seconds covered, so that a loading screen can be read
    bool waits = false;    // stays covered until show(): "press any key"
    bool remember = false; // the Saved entities of the old levels are as they were when their level comes back
};

enum class LevelStep : u8 {
    Playing,
    FadingOut,
    Loading, // covered, as in the next one
    Waiting, // for show()
    FadingIn,
};

struct LevelEvent {
    enum class Kind : u8 {
        Leaving, // the old levels go now
        Loaded,  // also for add()
        Shown,   // the fade is over
        Failed,  // see the log
    };
    Kind kind = Kind::Loaded;
    Entity level; // SceneAsset, with the entities below it. Null for Leaving
    Name path;
};

class Levels {
public:
    Levels(Engine& engine, WorldState& state) : m_engine(engine), m_state(state) {}

    // In place of all levels. During another change: instead of that.
    void change(StringView path, const LevelTransition& transition = {});
    void restart(const LevelTransition& transition = {}); // the first level, as it was at first
    // Its entities are there some frames later.
    Entity add(StringView path, const Transform& at = {});
    void remove(Entity level, bool remember = false);
    bool ready(Entity level) const;
    // What was remembered, of all levels: for a new game.
    void forget();

    u32 count() const { return m_levels.size(); }
    Entity at(u32 index) const { return m_levels[index].entity; }
    StringView path(u32 index = 0) const { return index < m_levels.size() ? m_levels[index].path.view() : StringView(); }

    LevelStep step() const { return m_step; }
    bool changing() const { return m_step != LevelStep::Playing; }
    void show(); // ends Waiting
    f32 cover() const { return m_cover; } // 0: nothing hides the picture; 1: all is hidden
    ui::Color coverColor() const { return m_transition.color; }
    f32 progress() const { return m_progress; } // of loading, 0 to 1. It never goes back

private:
    friend class Engine;
    struct Level {
        String path;
        Entity entity;
        bool announced = false;
    };
    void update(f64 deltaSeconds); // real time
    bool standsStill() const { return m_step == LevelStep::Loading || m_step == LevelStep::Waiting; }
    void write(JsonWriter& json) const;
    void restore(UniquePtr<JsonDocument> saved, const LevelTransition& transition);
    void begin(const LevelTransition& transition);
    void replace();
    void send(LevelEvent::Kind kind, const Level* level = nullptr);

    Engine& m_engine;
    WorldState& m_state;
    Array<Level> m_levels;
    LevelStep m_step = LevelStep::Playing;
    LevelTransition m_transition;
    String m_next;
    asset::AssetHandle<SceneData> m_ahead; // begins to load during the fade
    UniquePtr<JsonDocument> m_restore;     // a saved game
    f32 m_cover = 0.0f, m_progress = 0.0f;
    f64 m_covered = 0.0; // seconds
    u32 m_done = 0, m_loading = 0;
};

} // namespace nt::runtime
