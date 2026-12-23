#pragma once

#include <Nothonics/Editor/Picture.h>
#include <Nothonics/Runtime/Game.h>
#include <Nothonics/UI/DrawList.h>

namespace nt::editor {

// How to make the game that is played: as NT_GAME declares it. Null: a runtime::SceneGame
struct GameMaker {
    runtime::Game* (*create)() = nullptr;
    void (*destroy)(runtime::Game* game) = nullptr;
};

// The game, running inside of the editor: in an engine of its own, so that nothing it does reaches the scene that is edited.
class PlaySession {
public:
    struct Desc {
        rhi::Device* device = nullptr; // null: without pictures, for tests
        String folder;                 // of the assets
        String scene;                  // a text, as it is now in the editor
        GameMaker game;
        runtime::EngineDesc engine;
        render::Camera view; // for games without a camera of their own
    };
    PlaySession() = default;
    ~PlaySession() { stop(); }
    PlaySession(const PlaySession&) = delete;
    PlaySession& operator=(const PlaySession&) = delete;

    bool start(const Desc& desc, String* error = nullptr);
    void stop();
    bool running() const { return m_engine.get() != nullptr; }
    void setPaused(bool paused) { m_paused = paused; }
    bool paused() const { return m_paused; }
    void step() { m_step = true; } // while paused: one frame of 1/60 s
    runtime::Engine& engine() { return *m_engine; }

    // Events of the window, which shows the picture there
    void handleEvent(const platform::Event& event, const ui::Rect& shown);
    // Ends the session if the game wants to.
    void update(f64 deltaSeconds, f32 uiScale);
    Picture picture;
    void setSize(platform::Extent2D size) { if (m_engine) picture.setSize(m_desc.device, size); }
    // Outside a pass
    void render(rhi::CommandList* commands);

private:
    void destroyGame();
    Desc m_desc;
    UniquePtr<runtime::Engine> m_engine;
    runtime::Game* m_game = nullptr;
    String m_sceneFolder, m_sceneFile;
    void lookWithoutCamera();
    ecs::Entity m_camera; // ours, while the game has none
    u32 m_blind = 0; // frames without any
    bool m_paused = false, m_step = false;
};

} // namespace nt::editor
