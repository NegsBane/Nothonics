// Replaces the code of a running game. NothonicsTestMain cannot be used: this program has to be the one that exports the engine.
#include <Nothonics/Core/Log.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Runtime/GameModule.h>

using namespace nt;
using namespace nt::runtime;

namespace {

bool expect(bool ok, const char* what) {
    if (!ok) NT_LOG_ERROR("ReloadTest", "failed: %s", what);
    return ok;
}

StringView report(Engine& engine, GameModule& game) {
    game.onEvent(engine, platform::Event{});
    StringView text;
    ecs::Query all = engine.world().query(ecs::QueryDesc().read<EntityName>());
    all.each<const EntityName>([&](Entity, const EntityName& name) {
        if (name.name.view() != "Spinner") text = name.name.view();
    });
    return text;
}

bool run() {
    String folder, code;
    platform::knownFolderPath(platform::KnownFolder::Executable, folder);
    code = platform::pathJoin(folder, "ReloadTestCode.dll");
    const auto use = [&](const char* version) { return platform::copyFile(platform::pathJoin(folder, version).cStr(), code.cStr()) == platform::FileError::None; };
    if (!expect(use("ReloadTestOld.dll"), "copy the old code")) return false;
    GameModule game(code);
    Engine engine;
    if (!expect(game.load(), "load the old code")) return false;
    game.onTypes(engine.components());
    if (!expect(engine.initialize(nullptr) && game.onStart(engine), "start")) return false;
    const auto step = [&](u32 frames) {
        for (u32 i = 0; i < frames; ++i) {
            game.onUpdate(engine, 1.0 / 60.0);
            engine.update(1.0 / 60.0);
        }
    };
    step(10);
    if (!expect(report(engine, game) == "old starts 1 value 30 mark 7 spin 1 0", report(engine, game).data())) return false;
    // The time of the file is that of the build: make it another one.
    if (!expect(use("ReloadTestNew.dll"), "copy the new code")) return false;
    game.check(engine);
    game.check(engine);
    if (!expect(game.reloads() == 1 && !game.quitRequested(), "take the new code")) return false;
    if (!expect(report(engine, game) == "new starts 1 value 30 mark 7 spin 1 0", report(engine, game).data())) return false;
    step(1);
    if (!expect(report(engine, game) == "new starts 1 value 330 mark 7 spin 1 0", report(engine, game).data())) return false;
    // And back again
    use("ReloadTestOld.dll");
    game.check(engine);
    game.check(engine);
    step(1);
    if (!expect(game.reloads() == 2 && report(engine, game) == "old starts 1 value 333 mark 7 spin 1 0", report(engine, game).data())) return false;
    game.onStop(engine);
    engine.shutdown();
    return true;
}

} // namespace

int main() {
    const bool ownJobs = jobs::initialize();
    const bool ok = run();
    if (ownJobs) jobs::shutdown();
    if (ok) NT_LOG_INFO("ReloadTest", "passed");
    return ok ? 0 : 1;
}
