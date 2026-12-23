#include <Nothonics/Editor/Editor.h>
#include <Nothonics/Platform/FileSystem.h>
#if defined(NT_EDITOR_GAME)
#include <Nothonics/Runtime/GameModule.h>
#endif

// NtEditor, and the editors of games: nt_add_game(... EDITOR)
int main(int argc, char** argv) {
    nt::editor::EditorDesc desc;
#if defined(NT_EDITOR_GAME)
    desc.title = NT_GAME_TITLE;
#if defined(NT_GAME_ASSETS)
    desc.folder = NT_GAME_ASSETS;
#endif
    desc.game = {&ntCreateGame, &ntDestroyGame};
#endif
    nt::platform::setApplicationName(desc.title.cStr());
    return nt::editor::runEditor(desc, nt::CommandLine(argc, argv));
}
