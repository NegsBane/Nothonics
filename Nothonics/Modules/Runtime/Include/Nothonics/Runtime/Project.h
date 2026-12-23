#pragma once

// What a project says about the game as a whole: a file among its assets, Project.settings, which the editor writes.
//
//   {"title": "Harbor", "firstScene": "@Levels/Harbor.scene", "width": 1920, "height": 1080, "gravity": [0, -9.81, 0]}
//
// runGame reads it before it starts, and it has the last word over GameDesc. In browsers the assets arrive
// later: SceneGame loads the file there, other games can do the same and call configure().

#include <Nothonics/Runtime/Game.h>

namespace nt::runtime {

inline constexpr const char* kProjectFile = "Project.settings";

struct ProjectSettings {
    String title;
    String firstScene; // "Levels/Harbor.scene": for SceneGame, or as the game likes
    u32 width = 1600, height = 900; // of the window
    bool vsync = true;
    bool hdr = false;
    f32 stepsPerSecond = 60.0f; // of physics and scripts
    Vec3 gravity{0.0f, -9.80665f, 0.0f};
    Vec2 gravity2D{0.0f, -9.80665f};
    f32 maxOriginDistance = 0.0f; // EngineDesc::maxOriginDistance

    void describe(Fields& f);
};

// Members that the text does not have stay as they are.
bool readProject(StringView text, ProjectSettings& settings, String* error = nullptr);
String writeProject(const ProjectSettings& settings);
// From the folder, or if that is not there from the package beside the program. False: they have no such file.
bool loadProject(const char* package, const char* folder, ProjectSettings& settings);
// Steps, gravity and origin. The rest is for the window.
void configure(Engine& engine, const ProjectSettings& settings);
void configure(EngineDesc& engine, const ProjectSettings& settings); // before it starts

// A game without C++ of its own: it begins with the project's first scene, and scripts do the rest.
class SceneGame : public Game {
public:
    bool onStart(Engine& engine) override;
    void onUpdate(Engine& engine, f64 deltaSeconds) override;
    void onStop(Engine& engine) override;

private:
    asset::AssetHandle<ProjectSettings> m_settings;
    bool m_begun = false;
};

} // namespace nt::runtime
