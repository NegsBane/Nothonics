#include "BallGame.h"

#include <Nothonics/Core/CommandLine.h>
#include <Nothonics/Platform/Crash.h>
#include <Nothonics/Platform/FileSystem.h>

int main(int argc, char** argv) {
    nt::platform::setApplicationName(NT_GAME_TITLE); // the folder for saved games and settings
    nt::platform::installCrashHandler();
    const nt::CommandLine arguments(argc, argv);

    nt::runtime::GameDesc desc;
    desc.title = NT_GAME_TITLE;
    desc.assetPackage = NT_GAME_PACKAGE;
#ifdef NT_GAME_ASSETS
    desc.assetFolder = NT_GAME_ASSETS; // the files as they are, until the game ships
#endif
    // For the test in CMakeLists.txt
    nt::u32 frames = 0;
    if (arguments.getU32("frames", frames)) desc.frames = frames;
    desc.hidden = arguments.has("hidden");

    static BallGame game; // on the Web it lives on after main
    return nt::runtime::runGame(game, desc);
}
