#pragma once

// Changing the code of a game while it runs. In development builds on Windows, the game's own code is a library beside the
// program: when it is built again, the program takes the new one, and goes on.
//
//   MyGame.cpp:  NT_GAME(MyGame)                                  // a runtime::Game
//   Main.cpp:    int main() { return runtime::startGame({.title = "My Game"}); }
//   CMake:       nt_add_game(MyGame HOST Source/Main.cpp SOURCES Source/MyGame.cpp ...)
//   while it runs: cmake --build <folder> --target MyGameCode
//
// The game then starts again from its beginning, in a moment. To go on where it is, it says so:
//
//   bool canReload() const override { return true; }
//   void onTypes(ComponentTypes& types) override { types.add<Door>("Door", &describeDoor); }
//   void onReload(Engine& engine) override { addSystems(engine); }     // what onStart does besides making the world
//   void describe(Fields& f) override { f("score", m_score); }         // members that the new object takes over
//
// The world stays, with everything in it. Components of the game's own types are written as text by the old code and read by
// the new, so their members can change; those that are not in onTypes are kept if their size is the same. Systems, timers and
// states are taken away: they are the old code. Everywhere else, and in what players get, all is one program.

#include <Nothonics/Platform/DynamicLibrary.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Runtime/Game.h>

#if defined(NT_GAME_CODE) && NT_PLATFORM_WINDOWS
#define NT_GAME_EXPORT extern "C" __declspec(dllexport)
#else
#define NT_GAME_EXPORT extern "C"
#endif

NT_GAME_EXPORT nt::runtime::Game* ntCreateGame();
NT_GAME_EXPORT void ntDestroyGame(nt::runtime::Game* game);

#define NT_GAME(Type)                                                                                                            \
    NT_GAME_EXPORT nt::runtime::Game* ntCreateGame() { return nt::newObject<Type>(nt::heapAllocator()); }                         \
    NT_GAME_EXPORT void ntDestroyGame(nt::runtime::Game* game) { nt::deleteObject(nt::heapAllocator(), static_cast<Type*>(game)); }

namespace nt::runtime {

// A Game whose code is in a library, and is loaded again when the file changes.
class GameModule final : public Game {
public:
    explicit GameModule(StringView path) : m_path(path) {}
    ~GameModule() override;

    bool load(); // before runGame
    // Looks for a new library. onUpdate does it twice a second.
    void check(Engine& engine);
    u32 reloads() const { return m_reloads; }
    Game* game() const { return m_game; }

    void onTypes(ComponentTypes& types) override;
    bool onStart(Engine& engine) override;
    void onEvent(Engine& engine, const platform::Event& event) override;
    void onUpdate(Engine& engine, f64 deltaSeconds) override;
    void onUi(Engine& engine, ui::Context& ui) override;
    void onRender(Engine& engine, rhi::CommandList* commands, rhi::Texture* target) override;
    void onStop(Engine& engine) override;

private:
    struct Code {
        platform::DynamicLibrary library; // never closed: whatever still points into it stays valid
        const void* module = nullptr;
        Game* (*create)() = nullptr;
        void (*destroy)(Game*) = nullptr;
    };
    bool open(Code& code);
    void reload(Engine& engine, const Code& next);
    void follow(); // what the inner game asks for

    String m_path;
    Code m_code;
    Game* m_game = nullptr;
    platform::FileInfo m_loaded, m_seen; // the file that is loaded, and as it was at the last look
    f64 m_nextLook = 0.0;
    u32 m_reloads = 0;
    bool m_stopped = false; // until onStart of the new code
};

int runGameModule(StringView path, const GameDesc& desc);

// The game that NT_GAME names.
inline int startGame(const GameDesc& desc) {
#ifdef NT_GAME_CODE_FILE
    return runGameModule(NT_GAME_CODE_FILE, desc);
#else
    static Game* const game = ntCreateGame(); // on the Web it lives on after main
    const int exitCode = runGame(*game, desc);
#if !NT_PLATFORM_WEB
    ntDestroyGame(game);
#endif
    return exitCode;
#endif
}

} // namespace nt::runtime
