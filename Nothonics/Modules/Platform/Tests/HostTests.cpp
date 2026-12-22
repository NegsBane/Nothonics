#include "HidGamepad.h"

#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Platform/Audio.h>
#include <Nothonics/Platform/Display.h>
#include <Nothonics/Platform/FileDialog.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Locale.h>
#include <Nothonics/Platform/Process.h>
#include <Nothonics/Platform/Thread.h>
#include <Nothonics/Test/Test.h>

#if NT_PLATFORM_WINDOWS
    #include <windows.h>

    #include <shellapi.h>
    #include <shlobj.h>
#endif

using namespace nt;
using namespace nt::platform;

NT_TEST(Host, LocaleAndDisplays) {
    const Locale& locale = systemLocale();
    NT_EXPECT(locale.language.size() >= 2 && locale.firstWeekday < 7);
    Array<String> languages;
    preferredLanguages(languages);
    NT_EXPECT(!languages.empty() && languages[0].size() >= 2);

    Array<Display> all;
    displays(all);
    NT_REQUIRE(!all.empty());
    NT_EXPECT(all[0].primary && all[0].name[0] != '\0' && all[0].dpiScale > 0.0f);
    for (u32 i = 0; i < all.size(); ++i) {
        const Display& d = all[i];
        consolePrint(ConsoleStream::Output, "    %s: %ux%u at %u Hz, scale %.2f\n", d.name, d.mode.width, d.mode.height, d.mode.refreshRate, static_cast<f64>(d.dpiScale));
        NT_EXPECT(d.workWidth <= d.mode.width && d.workHeight <= d.mode.height);
        Array<DisplayMode> modes;
        displayModes(i, modes);
        NT_EXPECT(!modes.empty());
        for (u32 m = 1; m < modes.size(); ++m) NT_EXPECT(static_cast<u64>(modes[m].width) * modes[m].height <= static_cast<u64>(modes[m - 1].width) * modes[m - 1].height);
    }
}

NT_TEST(Host, HidGamepads) {
    using namespace internal;
    GamepadState state;
    // A DualShock 4: the left stick up, cross, R1 and the hat down-left, the right trigger halfway.
    HidSample sony;
    for (bool& has : sony.has) has = true;
    for (f32& axis : sony.axis) axis = 0.5f;
    sony.axis[static_cast<u32>(HidAxis::Y)] = 0.0f;
    sony.axis[static_cast<u32>(HidAxis::Rx)] = 0.0f;
    sony.buttons = (1u << 1) | (1u << 5) | (1u << 7);
    sony.hat = 5;
    translateHid(kVendorSony, sony, state);
    NT_EXPECT(state.pressed(GamepadButton::A) && state.pressed(GamepadButton::RightShoulder) && !state.pressed(GamepadButton::X));
    NT_EXPECT(state.pressed(GamepadButton::DPadDown) && state.pressed(GamepadButton::DPadLeft) && !state.pressed(GamepadButton::DPadUp));
    NT_EXPECT_NEAR(state.axis(GamepadAxis::LeftY), 1.0f, 1e-6f);
    NT_EXPECT_NEAR(state.axis(GamepadAxis::RightX), 0.0f, 1e-6f);
    NT_EXPECT_NEAR(state.axis(GamepadAxis::LeftTrigger), 0.0f, 1e-6f);
    NT_EXPECT_NEAR(state.axis(GamepadAxis::RightTrigger), 0.5f, 1e-6f);
    // A Switch Pro controller: the bottom button is its first; triggers are buttons; the right stick is Rx and Ry.
    HidSample pro;
    pro.has[0] = pro.has[1] = pro.has[3] = pro.has[4] = true;
    pro.axis[0] = pro.axis[1] = pro.axis[4] = 0.5f;
    pro.axis[3] = 1.0f;
    pro.buttons = (1u << 0) | (1u << 6);
    pro.hat = 0;
    translateHid(kVendorNintendo, pro, state);
    NT_EXPECT(state.pressed(GamepadButton::A) && state.pressed(GamepadButton::DPadUp) && !state.pressed(GamepadButton::B));
    NT_EXPECT(state.axis(GamepadAxis::RightX) == 1.0f && state.axis(GamepadAxis::LeftTrigger) == 1.0f && state.axis(GamepadAxis::RightTrigger) == 0.0f);
    // Released
    translateHid(0, HidSample{}, state);
    NT_EXPECT(state.buttons == 0 && state.axis(GamepadAxis::LeftX) == 0.0f);
}

NT_ASYNC_TEST(Host, AudioDevices) {
    static Array<AudioDeviceInfo> outputs, inputs;
    audioOutputs(outputs);
    audioInputs(inputs);
    if (NT_PLATFORM_WEB && outputs.empty() && step < 200) return false; // the browser answers later
    u32 defaults = 0;
    for (const AudioDeviceInfo& device : outputs) {
        defaults += device.isDefault;
        NT_EXPECT(!device.id.empty());
    }
    NT_EXPECT(defaults <= 1 && (NT_PLATFORM_WEB || outputs.empty() || defaults == 1));
    consolePrint(ConsoleStream::Output, "    %u outputs, %u inputs\n", outputs.size(), inputs.size());
    outputs = {};
    inputs = {};
    return true;
}

#if NT_PLATFORM_WINDOWS

NT_TEST(Host, ChosenOutputDevice) {
    Array<AudioDeviceInfo> outputs;
    audioOutputs(outputs);
    AudioDesc desc;
    desc.callback = [](f32*, u32, u32, void*) {};
    AudioDevice device;
    for (const AudioDeviceInfo& output : outputs) {
        desc.device = output.id.cStr();
        NT_EXPECT(device.open(desc));
        const Instant start = Instant::now();
        while (device.framesRendered() == 0 && start.elapsed().seconds() < 2.0) Sleep(1);
        NT_EXPECT(device.framesRendered() > 0);
    }
    desc.device = "a device that is gone"; // the default one plays
    NT_EXPECT(device.open(desc) == !outputs.empty());
}

NT_TEST(Host, EnvironmentVariables) {
    String value = "before";
    NT_EXPECT(!environmentVariable("NT_NO_SUCH_VARIABLE", value) && value == "before");
#if NT_PLATFORM_WINDOWS
    NT_EXPECT(environmentVariable("SystemRoot", value) && value.view().contains(":\\"));
    SetEnvironmentVariableW(L"NT_TEST_VARIABLE", L"\u00FCber");
    NT_EXPECT(environmentVariable("NT_TEST_VARIABLE", value) && value == "\xC3\xBC" "ber");
    SetEnvironmentVariableW(L"NT_TEST_VARIABLE", L"");
    NT_EXPECT(environmentVariable("NT_TEST_VARIABLE", value) && value.empty());
    SetEnvironmentVariableW(L"NT_TEST_VARIABLE", nullptr);
#endif
}

NT_TEST(Host, Processes) {
    String output;
    const StringView echo[] = {"/c", "echo hello there& exit 3"};
    NT_EXPECT_EQ(runProcess("cmd.exe", echo, &output), 3);
    NT_EXPECT(output.view().contains("hello there"));
    NT_EXPECT_EQ(runProcess("no such program", {}), -1);
    // More output than a pipe holds
    output.clear();
    const StringView many[] = {"/c", "for /L %i in (1,1,9000) do @echo line %i of many"};
    NT_EXPECT_EQ(runProcess("cmd.exe", many, &output), 0);
    NT_EXPECT(output.size() > 150000 && output.view().contains("line 9000 of many"));
    // Arguments arrive as they were given
    output.clear();
    const StringView odd[] = {"-NoProfile", "-Command", "Write-Output 'a \"b\" c\\'"};
    NT_EXPECT_EQ(runProcess("powershell.exe", odd, &output), 0);
    NT_EXPECT(output.view().trimmed() == "a \"b\" c\\");
    // Killing one
    Process process;
    const StringView wait[] = {"-n", "30", "127.0.0.1"};
    ProcessDesc desc;
    desc.program = "ping.exe";
    desc.arguments = wait;
    desc.capture = true;
    NT_REQUIRE(process.start(desc));
    NT_EXPECT(process.running() && !process.wait(0.05));
    process.kill();
    NT_EXPECT(!process.running());
    NT_EXPECT(executablePath().view().endsWith("PlatformTests.exe"));
}

NT_TEST(Host, DropAndIconAndMove) {
    WindowDesc desc;
    desc.width = 200;
    desc.height = 100;
    desc.visible = false;
    Window* window = createWindow(desc);
    NT_REQUIRE(window);
    const HWND hwnd = static_cast<HWND>(windowNativeHandles(window).window);

    const wchar_t names[] = L"C:\\Some folder\\\u00E4.txt\0D:\\b.png\0";
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(DROPFILES) + sizeof(names));
    DROPFILES* drop = static_cast<DROPFILES*>(GlobalLock(memory));
    drop->pFiles = sizeof(DROPFILES);
    drop->pt = POINT{12, 34};
    drop->fWide = TRUE;
    __builtin_memcpy(drop + 1, names, sizeof(names));
    GlobalUnlock(memory);
    PostMessageW(hwnd, WM_DROPFILES, reinterpret_cast<WPARAM>(memory), 0);
    bool found = false;
    pumpEvents();
    for (Event event; pollWindowEvent(window, event);) {
        if (event.type != EventType::FilesDropped) continue;
        found = true;
        NT_EXPECT(event.drop.count == 2 && event.drop.x == 12 && event.drop.y == 34);
        NT_EXPECT(event.drop.files[0] == "C:/Some folder/\u00E4.txt" && event.drop.files[1] == "D:/b.png");
    }
    NT_EXPECT(found);

    PostMessageW(hwnd, WM_DISPLAYCHANGE, 32, 0);
    pumpEvents();
    found = false;
    for (Event event; pollDeviceEvent(event);) found |= event.type == EventType::DisplaysChanged;
    NT_EXPECT(found);

    u8 pixels[32 * 32 * 4];
    for (u32 i = 0; i < sizeof(pixels); ++i) pixels[i] = static_cast<u8>(i % 4 == 3 ? 255 : i);
    setWindowIcon(window, pixels, 32, 32);
    NT_EXPECT(SendMessageW(hwnd, WM_GETICON, ICON_BIG, 0) != 0);

    Array<Display> all;
    displays(all);
    for (u32 i = 0; i < all.size(); ++i) {
        moveWindowToDisplay(window, i);
        NT_EXPECT_EQ(windowDisplay(window), i);
    }
    destroyWindow(window);
    pumpEvents();
}

NT_TEST(Host, FileDialogs) {
    // Opening one would cover the user's screen: only what works without.
    FileDialog dialog;
    NT_EXPECT(dialog.update() == FileDialog::State::Closed);
    dialog.cancel();
    if (GetEnvironmentVariableW(L"NT_TEST_DIALOGS", nullptr, 0) == 0) return;
    const FileFilter filters[] = {{"Pictures", "png;jpg"}, {"All files", "*"}};
    const FileDialogKind kinds[] = {FileDialogKind::Open, FileDialogKind::OpenMany, FileDialogKind::Save, FileDialogKind::Folder};
    for (const FileDialogKind kind : kinds) {
        FileDialogDesc desc;
        desc.kind = kind;
        desc.filters = filters;
        desc.title = "Closes on its own";
        desc.folder = "C:/Windows";
        desc.fileName = "name";
        NT_REQUIRE(dialog.show(desc));
        NT_EXPECT(!dialog.show(desc));
        Sleep(1000);
        NT_EXPECT(dialog.update() == FileDialog::State::Open);
        dialog.cancel();
        FileDialog::State state = FileDialog::State::Open;
        for (u32 i = 0; i < 300 && state == FileDialog::State::Open; ++i) {
            Sleep(10);
            state = dialog.update();
        }
        NT_EXPECT(state == FileDialog::State::Cancelled && dialog.files().empty());
    }
    // Accepting one
    FileDialogDesc desc;
    desc.kind = FileDialogKind::Save;
    desc.filters = filters;
    desc.folder = "C:/ProgramData";
    desc.fileName = "nothonics-test";
    NT_REQUIRE(dialog.show(desc));
    Sleep(1500);
    EnumWindows([](HWND hwnd, LPARAM) -> BOOL {
        DWORD process = 0;
        wchar_t name[32];
        GetWindowThreadProcessId(hwnd, &process);
        if (process == GetCurrentProcessId() && GetClassNameW(hwnd, name, 32) && lstrcmpW(name, L"#32770") == 0) PostMessageW(hwnd, WM_COMMAND, IDOK, 0);
        return TRUE;
    }, 0);
    FileDialog::State state = FileDialog::State::Open;
    for (u32 i = 0; i < 300 && state == FileDialog::State::Open; ++i) {
        Sleep(10);
        state = dialog.update();
    }
    NT_EXPECT(state == FileDialog::State::Accepted && dialog.files().size() == 1);
    if (!dialog.files().empty()) consolePrint(ConsoleStream::Output, "    %s\n", dialog.files()[0].cStr());
    NT_EXPECT(dialog.files().size() == 1 && dialog.files()[0] == "C:/ProgramData/nothonics-test.png");
}

#elif NT_PLATFORM_WEB

extern "C" __attribute__((import_module("nothonics"), import_name("testEvent"))) void ntJsTestEvent(int handle, int kind, int a, int b);

NT_ASYNC_TEST(Host, DropAndDialog) {
    static Window* window = nullptr;
    static FileDialog dialog;
    static bool dropped = false;
    if (step == 0) {
        WindowDesc desc;
        desc.width = 200;
        desc.height = 100;
        window = createWindow(desc);
        NT_REQUIRE_ASYNC(window);
        const int handle = static_cast<int>(reinterpret_cast<uptr>(windowNativeHandles(window).window));
        dropped = false;
        ntJsTestEvent(handle, 12, 20, 10);
        ntJsTestEvent(handle, 13, 0, 0);
        const FileFilter filters[] = {{"Text", "txt;md"}};
        FileDialogDesc open;
        open.filters = filters;
        NT_EXPECT(dialog.show(open));
        const u8 pixel[4] = {255, 0, 0, 255};
        setWindowIcon(window, pixel, 1, 1);
        return false;
    }
    pumpEvents();
    for (Event event; pollWindowEvent(window, event);) {
        if (event.type != EventType::FilesDropped) continue;
        dropped = true;
        NT_REQUIRE_ASYNC(event.drop.count == 2);
        NT_EXPECT(event.drop.files[0].view().endsWith("/a.txt"));
        Array<u8> data;
        NT_EXPECT(readFile(event.drop.files[0].cStr(), data) == FileError::None && data.size() == 5 && data[0] == 'h');
        NT_EXPECT(readFile(event.drop.files[1].cStr(), data) == FileError::None && data.size() == 3000 && data[2999] == 7);
    }
    static bool chosen = false;
    const FileDialog::State state = dialog.update();
    if (state == FileDialog::State::Accepted) {
        chosen = true;
        NT_REQUIRE_ASYNC(dialog.files().size() == 1);
        NT_EXPECT(dialog.files()[0].view().endsWith("/picked.txt"));
    }
    if ((!dropped || !chosen) && step < 2000) return false;
    NT_EXPECT(dropped && chosen);
    // Saving names a file in memory at once
    FileDialogDesc save;
    save.kind = FileDialogKind::Save;
    save.fileName = "Level.json";
    NT_EXPECT(dialog.show(save) && dialog.update() == FileDialog::State::Accepted);
    NT_EXPECT(dialog.files()[0] == "/downloads/Level.json");
    destroyWindow(window);
    return true;
}

#endif
