#include <Game/Demo.h>
#include <Game/SandboxApp.h>

#include <Nothonics/Core/CommandLine.h>
#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Number.h>
#include <Nothonics/Platform/Application.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Platform/Crash.h>
#include <Nothonics/Platform/FileSystem.h>

namespace {

void printUsage() {
    nt::consolePrint(nt::ConsoleStream::Error,
                     "Usage: Sandbox [--demo=<name>] [--autorun=<seconds>] [--list-demos] [+cvar=value...]\n"
                     "  --demo=<name>        start this demo instead of the selector\n"
                     "  --autorun=<seconds>  run the demo unattended, then exit (implies --demo, default the first)\n"
                     "  --smoke=<frames>     run every demo and the selector (or the one given) unattended for this many frames, then exit;\n"
                     "                       the exit code is 0 if all of them worked\n"
                     "  --pictures=<folder>  with --smoke: save each demo's last frame as a PNG\n"
                     "  --size=<w>x<h>       the window's size, such as 1280x720\n"
                     "  --hidden             do not show the window\n"
                     "  --list-demos         print the available demos and exit\n"
                     "  +<cvar>=<value>      set a console variable, e.g. +sandbox.dropHeight=25\n");
}

} // namespace

int main(int argc, char** argv) {
    nt::platform::setApplicationName("Nothonics Sandbox");
    nt::platform::installCrashHandler(); // reports and minidumps go to <Cache>/Crashes
    const nt::CommandLine commandLine(argc, argv);
    sandbox::SandboxApp app;

    for (const nt::CommandLine::Option& option : commandLine.options()) {
        if (option.name == "list-demos") {
            for (const sandbox::DemoInfo& demo : sandbox::demos()) {
                nt::consolePrint(nt::ConsoleStream::Output, "%-12s %s\n", demo.name, demo.description);
            }
            return 0;
        }
        const char* const known[] = {"demo", "autorun", "smoke", "pictures", "size", "hidden"};
        bool found = false;
        for (const char* name : known) found |= option.name == name;
        if (!found) {
            nt::consolePrint(nt::ConsoleStream::Error, "Unknown option: --%.*s\n", static_cast<int>(option.name.size()),
                             option.name.data());
            printUsage();
            return 2;
        }
    }

    nt::u32 demo = nt::kMaxU32;
    if (const nt::Optional<nt::StringView> name = commandLine.value("demo")) {
        demo = sandbox::findDemo(*name);
        if (name->equalsIgnoreCase("selector") && !commandLine.has("autorun")) demo = sandbox::SandboxApp::kSelector;
        if (demo == nt::kMaxU32) {
            nt::consolePrint(nt::ConsoleStream::Error, "Unknown demo '%.*s' (see --list-demos)\n",
                             static_cast<int>(name->size()), name->data());
            return 2;
        }
    }

    if (commandLine.has("autorun")) {
        nt::u32 seconds = 0;
        if (!commandLine.getU32("autorun", seconds) || seconds == 0) {
            printUsage();
            return 2;
        }
        app.setAutorun(seconds);
        if (demo == nt::kMaxU32) {
            demo = 0;
        }
    }
    if (commandLine.has("smoke")) {
        nt::u32 frames = 0;
        if (!commandLine.getU32("smoke", frames) || frames == 0 || commandLine.has("autorun")) {
            printUsage();
            return 2;
        }
        app.setSmokeTest(frames, commandLine.value("pictures").valueOr(nt::StringView()));
    }
    if (demo != nt::kMaxU32) {
        app.setInitialDemo(demo);
    }

    if (commandLine.applyCVars() != commandLine.cvarAssignments().size()) {
        return 2; // setCVar has logged the problem
    }

    nt::platform::AppDesc desc;
    desc.window.title = "Nothonics Sandbox";
    desc.window.width = 1600;
    desc.window.height = 900;
    if (const nt::Optional<nt::StringView> size = commandLine.value("size")) {
        const nt::usize x = size->find('x');
        if (x == nt::StringView::kNotFound || !nt::parseU32(size->substr(0, x), desc.window.width) || !nt::parseU32(size->substr(x + 1), desc.window.height) ||
            desc.window.width == 0 || desc.window.height == 0) {
            printUsage();
            return 2;
        }
    }
    desc.window.visible = !commandLine.has("hidden");
    nt::jobs::initialize(); // one worker per extra core; fibers on desktop
    const int exitCode = nt::platform::runApplication(app, desc);
    nt::jobs::shutdown();
    return exitCode;
}
