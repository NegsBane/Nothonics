#include <Nothonics/Cook/Cook.h>
#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Editor/Editor.h>
#include <Nothonics/Platform/Crash.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Platform/Process.h>

namespace nt::editor {

// --- Cook and launch --------------------------------------------------------------------------------------------------------

CookAndLaunch::~CookAndLaunch() {
    if (m_thread.joinable()) m_thread.join();
}

void CookAndLaunch::start(StringView folder) {
    if (m_running) return;
    String cache;
    platform::knownFolderPath(platform::KnownFolder::Cache, cache);
    m_folder = folder;
    m_package = platform::pathJoin(cache, String::format("Editor/%016llx.ntpak", static_cast<unsigned long long>(hash64(folder.data(), folder.size()))));
    platform::createDirectory(String(platform::pathParent(m_package)).cStr());
    m_done.store(false);
    m_running = m_thread.start([](void* user) {
        CookAndLaunch& c = *static_cast<CookAndLaunch*>(user);
        cook::CookSettings settings;
        settings.source = c.m_folder;
        settings.package = c.m_package;
        settings.cache = platform::pathJoin(platform::pathParent(c.m_package), "Cooked");
        settings.quality = asset::BlockQuality::Fast;
        cook::CookReport report;
        c.m_good = cook::cookAssets(settings, report);
        for (const String& problem : report.problems) NT_LOG_ERROR("Editor", "%s", problem.cStr());
        c.m_result = c.m_good ? String::format("%u files, %.1f MB", report.files, static_cast<f64>(report.packageBytes) / 1048576.0) : String::format("There are %u problems with the assets: see the console", report.problems.size());
        c.m_done.store(true);
    }, this, {.name = "Cook", .stackSize = 8u << 20});
}

void CookAndLaunch::update(Workspace& work) {
    if (!m_running || !m_done.load()) return;
    m_thread.join();
    m_running = false;
    if (m_good && launches) {
        const String argument = String("--play=") + m_package.view();
        const StringView arguments[] = {argument};
        platform::Process process;
        platform::ProcessDesc program;
        const String self = platform::executablePath();
        program.program = self;
        program.arguments = arguments;
        if (process.start(program)) process.detach();
        else m_result = "The game cannot be started";
    }
    work.say(m_result);
}

// --- The program ---------------------------------------------------------------------------------------------------------------

static int playPackage(const EditorDesc& desc, StringView package, u64 frames, bool hidden) {
    const String path(package);
    runtime::GameDesc game;
    game.title = desc.title.cStr();
    game.assetPackage = path.cStr();
    game.engine = desc.gameEngine;
    game.frames = frames;
    game.hidden = hidden;
    if (!desc.game.create) {
        runtime::SceneGame scenes;
        return runtime::runGame(scenes, game);
    }
    runtime::Game* const made = desc.game.create();
    const int exitCode = runtime::runGame(*made, game);
    desc.game.destroy(made);
    return exitCode;
}

int runEditor(const EditorDesc& given, const CommandLine& arguments) {
    EditorDesc desc = given;
    u32 frames = 0;
    arguments.getU32("frames", frames);
    const bool hidden = arguments.has("hidden");
    platform::installCrashHandler();
    if (const StringView package = arguments.valueOr("play", ""); !package.empty()) return playPackage(desc, package, frames, hidden);

    u32 next = 0;
    if (desc.folder.empty() && arguments.positional().size() > next) desc.folder = arguments.positional()[next++];
    if (arguments.positional().size() > next) desc.scene = arguments.positional()[next];
    if (desc.folder.empty()) {
        consolePrint(ConsoleStream::Output, "NtEditor <asset folder> [scene in it]\n"
                                            "Shows and changes the scenes of a game that has no components of its own. For others, add EDITOR to its nt_add_game.\n");
        return 2;
    }
    String current;
    platform::currentDirectory(current);
    desc.folder = platform::pathJoin(current, desc.folder);
    if (platform::createDirectory(desc.folder.cStr()) != platform::FileError::None) {
        consolePrint(ConsoleStream::Error, "There is no folder %s\n", desc.folder.cStr());
        return 1;
    }
    if (frames > 0) desc.remember = false;
    const String title = desc.title + " - Editor", folder = desc.folder;
    runtime::GameDesc game;
    game.title = title.cStr();
    game.assetFolder = folder.cStr();
    game.frames = frames;
    game.hidden = hidden;
    game.engine.editing = true;
    game.engine.audio.device = false;
    Editor editor(move(desc));
    return runtime::runGame(editor, game);
}

} // namespace nt::editor
