#pragma once

// A whole application around an Engine: window, GPU device, jobs, main loop.
//
//   struct MyGame : runtime::Game {
//       bool onStart(runtime::Engine& engine) override { ...create entities, add systems... return true; }
//   };
//   int main() { MyGame game; return runtime::runGame(game, {.title = "My Game"}); }

#include <Nothonics/Platform/Application.h>
#include <Nothonics/Runtime/Engine.h>

namespace nt::runtime {

struct GameDesc {
    const char* title = "Nothonics";
    u32 width = 1600;
    u32 height = 900;
    bool vsync = true;
    bool hdr = false;        // when the display supports it
    bool validation = NT_BUILD_DEBUG != 0; // of the GPU API
    // Mounted before onStart, see mountGameAssets. Changes in the folder show at once.
    const char* assetPackage = nullptr;
    const char* assetFolder = nullptr;
    bool shaderReload = true; // shaders that are saved while the game runs change at once (development builds)
    // For tests
    bool integratedGpu = false; // on the small graphics chip of a computer that has two, if it can draw this at all
    u64 frames = 0;      // quits after this many
    bool hidden = false; // without a visible window
    const char* picture = nullptr; // with `frames`: the last one is saved here, as a PNG. Not on the Web
    // A film: with `picture`, every frame from this one on is saved too, as <picture>_0001.png and so on. 0: none
    u64 filmFrom = 0;
    f64 step = 0.0;      // seconds that every frame takes for the game, whatever the clock says: a film has an even pace. 0: the clock's
    // With `frames`: the log gets what a frame of the second half of them took on average: the whole of it, the
    // parts of the CPU by zone of the profiler (Core/Profiler.h), and those of the GPU by pass of the renderer.
    bool timings = false;
    // With `timings`: savings of the renderer to leave out, to see what each is worth: "volumes" (RenderSettings::
    // shadowVolumes), "bounds" (drawBounds), "counts" (gpuDrawCounts: draws one by one, as browsers must), with
    // commas between.
    const char* without = nullptr;
    EngineDesc engine;
};

// Where a game finds its files: in `folder` while it is made (null, or missing on a player's computer: not used),
// otherwise in the package next to the program, or next to the page.
bool mountGameAssets(asset::AssetManager& assets, const char* package, const char* folder = nullptr);

class Game {
public:
    virtual ~Game() = default;

    // The game's own components, for scenes and saved games: before onStart.
    virtual void onTypes(ComponentTypes& types) { NT_UNUSED(types); }
    // False ends the application.
    virtual bool onStart(Engine& engine) = 0;
    // Not those for the user interface, such as clicks on its windows
    virtual void onEvent(Engine& engine, const platform::Event& event) { NT_UNUSED(engine), NT_UNUSED(event); }
    // Before Engine::update.
    virtual void onUpdate(Engine& engine, f64 deltaSeconds) { NT_UNUSED(engine), NT_UNUSED(deltaSeconds); }
    // After Engine::update: the place for menus and displays, with engine.ui().
    virtual void onUi(Engine& engine, ui::Context& ui) { NT_UNUSED(engine), NT_UNUSED(ui); }
    // Before the engine draws, outside a pass: for pictures that it shows.
    virtual void onPrepare(Engine& engine, rhi::CommandList* commands) { NT_UNUSED(engine), NT_UNUSED(commands); }
    // After the engine's picture, outside a pass: the target is in ColorAttachment.
    virtual void onRender(Engine& engine, rhi::CommandList* commands, rhi::Texture* target) { NT_UNUSED(engine), NT_UNUSED(commands), NT_UNUSED(target); }
    virtual void onStop(Engine& engine) { NT_UNUSED(engine); }
    // The user closes the window. False: not now, the game may ask first. (Not on the Web, where pages just go.)
    virtual bool onClose(Engine& engine) {
        NT_UNUSED(engine);
        return true;
    }

    // The scene that an editor wants to see played; empty: the game begins as always. For onStart:
    //   engine.levels().change(startScene.empty() ? "Levels/First.scene" : startScene.view());
    String startScene;

    // When the code of the game has changed while it runs: see GameModule.h.
    virtual bool canReload() const { return false; }
    virtual void onReload(Engine& engine) { NT_UNUSED(engine); }
    virtual void describe(Fields& fields) { NT_UNUSED(fields); }

    void requestQuit(int exitCode = 0) {
        m_quit = true;
        m_exitCode = exitCode;
    }
    // At the end of the frame: onStop, then a fresh engine and onStart. For options that need it.
    void requestRestart() { m_restart = true; }
    bool takeRestart() { // for those who run games
        const bool restart = m_restart;
        m_restart = false;
        return restart;
    }
    f32 uiScale = 1.0f; // the player's choice, on top of the display's
    bool quitRequested() const { return m_quit; }
    int exitCode() const { return m_exitCode; } // what runGame and runHeadless return

private:
    bool m_quit = false;
    bool m_restart = false;
    int m_exitCode = 0;
};

// Runs the game in a window until it quits. Returns the exit code of the process. (On the Web it does not
// return: see platform::runApplication.)
int runGame(Game& game, const GameDesc& desc = {});

struct HeadlessDesc {
    u64 frames = 0;       // 0: until the game quits
    bool realTime = true; // waits between the frames, as servers do; false: as fast as possible, for tests
    EngineDesc engine;
};
// Runs the game without window, GPU and input, one fixed step a frame. Not on the Web in real time. In real time it also ends
// with Ctrl+C or its console, after onStop: for dedicated servers, see SERVER of nt_add_game.
int runHeadless(Game& game, const HeadlessDesc& desc = {});

} // namespace nt::runtime
