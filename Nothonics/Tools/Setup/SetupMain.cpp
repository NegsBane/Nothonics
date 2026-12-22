// The setup program of a game: a window that asks for the folder, shows the progress and starts the game. The copy of it
// that stays in the game's folder removes the game again.
//
//   Setup.exe [--silent] [--folder=<path>] [--desktop] [--no-registration]
//   Uninstall.exe --uninstall [--silent]
#include "Install.h"

#include <Nothonics/Core/CommandLine.h>
#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Guid.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Platform/Process.h>
#include <Nothonics/Platform/Thread.h>

#include "Win32Common.h"

#include <commctrl.h>
#include <shobjidl.h>

namespace nt::setup {
namespace {

using platform::win32::WidePath;

// Text as it is, not as a path
class Wide {
public:
    explicit Wide(StringView text) {
        const int size = static_cast<int>(text.size()), units = MultiByteToWideChar(CP_UTF8, 0, text.data(), size, nullptr, 0);
        m_text.resize(static_cast<u32>(units) + 1);
        if (units > 0) MultiByteToWideChar(CP_UTF8, 0, text.data(), size, m_text.data(), units);
        m_text[static_cast<u32>(units)] = 0;
    }
    const wchar_t* get() const { return m_text.data(); }

private:
    Array<wchar_t> m_text;
};

String windowText(HWND window) {
    Array<wchar_t> text;
    text.resize(static_cast<u32>(GetWindowTextLengthW(window)) + 1);
    GetWindowTextW(window, text.data(), static_cast<int>(text.size()));
    String out;
    platform::win32::appendWide(out, text.data());
    return out;
}

String chooseFolder(HWND owner) {
    String path;
    IFileOpenDialog* dialog = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_IFileOpenDialog, reinterpret_cast<void**>(&dialog)))) return path;
    IShellItem* item = nullptr;
    PWSTR name = nullptr;
    dialog->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    dialog->SetTitle(L"Where should the game go?");
    if (SUCCEEDED(dialog->Show(owner)) && SUCCEEDED(dialog->GetResult(&item))) {
        if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &name))) platform::win32::appendWide(path, name, -1, true);
        CoTaskMemFree(name);
        item->Release();
    }
    dialog->Release();
    return path;
}

enum : u32 { kFolder = 100, kBrowse, kDesktop, kInstall, kCancel, kProgress, kLaunch, kFinish };
constexpr UINT kDone = WM_APP + 1;

struct SetupWindow {
    Payload* payload = nullptr;
    InstallOptions options;
    String program; // this one
    HWND window = nullptr;
    HWND folder = nullptr, folderLabel = nullptr, browse = nullptr, desktop = nullptr, action = nullptr, cancel = nullptr, bar = nullptr, status = nullptr, launch = nullptr;
    HFONT font = nullptr, titleFont = nullptr;
    HICON icon = nullptr;
    platform::Thread thread;
    Atomic<u32> progress{0};
    String problem;
    bool ok = false;
    bool working = false;
    bool finished = false;
    bool update = false;
    u32 dpi = 96;

    int px(int value) const { return MulDiv(value, static_cast<int>(dpi), 96); }

    HWND add(const wchar_t* type, StringView text, DWORD style, u32 id, DWORD extended = 0) {
        return CreateWindowExW(extended, type, Wide(text).get(), WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, window, reinterpret_cast<HMENU>(static_cast<usize>(id)), GetModuleHandleW(nullptr), nullptr);
    }

    void create() {
        folderLabel = add(L"STATIC", "Folder", SS_NOPREFIX, 0);
        folder = add(L"EDIT", "", WS_TABSTOP | ES_AUTOHSCROLL, kFolder, WS_EX_CLIENTEDGE);
        browse = add(L"BUTTON", "&Browse...", WS_TABSTOP, kBrowse);
        desktop = add(L"BUTTON", "Put a shortcut on the &desktop", WS_TABSTOP | BS_AUTOCHECKBOX, kDesktop);
        bar = add(PROGRESS_CLASSW, "", 0, kProgress);
        status = add(L"STATIC", "", SS_NOPREFIX, 0);
        launch = add(L"BUTTON", "&Start the game now", WS_TABSTOP | BS_AUTOCHECKBOX, kLaunch);
        action = add(L"BUTTON", update ? "&Update" : "&Install", WS_TABSTOP | BS_DEFPUSHBUTTON, kInstall);
        cancel = add(L"BUTTON", "Cancel", WS_TABSTOP, kCancel);
        SetWindowTextW(folder, WidePath(options.folder.cStr()).get());
        SendMessageW(desktop, BM_SETCHECK, update ? BST_UNCHECKED : BST_CHECKED, 0);
        SendMessageW(launch, BM_SETCHECK, BST_CHECKED, 0);
        SendMessageW(bar, PBM_SETRANGE32, 0, 1000);
        ShowWindow(bar, SW_HIDE), ShowWindow(launch, SW_HIDE), ShowWindow(status, SW_HIDE);
        layout();
        SetFocus(action);
    }

    void layout() {
        NONCLIENTMETRICSW metrics{};
        metrics.cbSize = sizeof(metrics);
        SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, dpi);
        if (font) DeleteObject(font);
        if (titleFont) DeleteObject(titleFont);
        font = CreateFontIndirectW(&metrics.lfMessageFont);
        LOGFONTW title = metrics.lfMessageFont;
        title.lfHeight = title.lfHeight * 9 / 5;
        titleFont = CreateFontIndirectW(&title);
        const HWND all[] = {folder, folderLabel, browse, desktop, action, cancel, bar, status, launch};
        for (const HWND w : all) SendMessageW(w, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        const auto place = [&](HWND w, int x, int y, int width, int height) { SetWindowPos(w, nullptr, px(x), px(y), px(width), px(height), SWP_NOZORDER | SWP_NOACTIVATE); };
        place(folderLabel, 24, 112, 432, 18);
        place(folder, 24, 132, 336, 26);
        place(browse, 368, 131, 88, 28);
        place(desktop, 24, 172, 432, 22);
        place(status, 24, 112, 432, 74);
        place(bar, 24, 140, 432, 18);
        place(launch, 24, 172, 432, 22);
        place(action, 272, 226, 88, 28);
        place(cancel, 368, 226, 88, 28);
        InvalidateRect(window, nullptr, TRUE);
    }

    void paint() {
        PAINTSTRUCT ps;
        const HDC dc = BeginPaint(window, &ps);
        RECT area;
        GetClientRect(window, &area);
        RECT top = area, bottom = area;
        top.bottom = px(92);
        bottom.top = px(212);
        FillRect(dc, &top, GetSysColorBrush(COLOR_WINDOW));
        FillRect(dc, &bottom, GetSysColorBrush(COLOR_BTNFACE));
        RECT middle = area;
        middle.top = top.bottom, middle.bottom = bottom.top;
        FillRect(dc, &middle, GetSysColorBrush(COLOR_WINDOW));
        if (icon) DrawIconEx(dc, px(24), px(20), icon, px(56), px(56), 0, nullptr, DI_NORMAL);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
        const HGDIOBJ before = SelectObject(dc, titleFont);
        RECT line{px(96), px(20), px(456), px(52)};
        DrawTextW(dc, Wide(payload->info.name).get(), -1, &line, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(dc, font);
        String detail = "Version " + payload->info.version;
        if (!payload->info.company.empty()) detail.append(" - ").append(payload->info.company);
        detail.appendFormat(" - %.1f MB", static_cast<f64>(payload->info.bytes()) / 1e6);
        line = {px(96), px(52), px(456), px(74)};
        SetTextColor(dc, GetSysColor(COLOR_GRAYTEXT));
        DrawTextW(dc, Wide(detail).get(), -1, &line, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(dc, before);
        EndPaint(window, &ps);
    }

    static void work(void* user) {
        SetupWindow& self = *static_cast<SetupWindow*>(user);
        self.ok = install(*self.payload, self.program.cStr(), self.options, self.progress, self.problem);
        PostMessageW(self.window, kDone, 0, 0);
    }

    void showPage(bool choice) {
        const int state = choice ? SW_SHOW : SW_HIDE;
        const HWND all[] = {folder, folderLabel, browse, desktop};
        for (const HWND w : all) ShowWindow(w, state);
        ShowWindow(bar, choice ? SW_HIDE : SW_SHOW);
        ShowWindow(status, choice ? SW_HIDE : SW_SHOW);
        EnableWindow(action, choice), EnableWindow(cancel, choice);
    }

    void start() {
        options.folder = platform::pathNormalize(windowText(folder));
        options.desktopShortcut = SendMessageW(desktop, BM_GETCHECK, 0, 0) == BST_CHECKED;
        progress.store(0);
        problem.clear();
        showPage(false);
        SetWindowTextW(status, L"Copying the files...");
        SendMessageW(bar, PBM_SETPOS, 0, 0);
        working = true;
        SetTimer(window, 1, 50, nullptr);
        if (!thread.start(&SetupWindow::work, this, {.name = "Setup"})) work(this);
    }

    void done() {
        if (thread.joinable()) thread.join();
        KillTimer(window, 1);
        working = false;
        if (!ok) {
            MessageBoxW(window, Wide(problem).get(), Wide(payload->info.name).get(), MB_OK | MB_ICONWARNING);
            showPage(true);
            return;
        }
        finished = true;
        ShowWindow(bar, SW_HIDE), ShowWindow(cancel, SW_HIDE);
        ShowWindow(launch, payload->info.program.empty() ? SW_HIDE : SW_SHOW);
        SetWindowTextW(status, Wide(payload->info.name + (update ? " is up to date." : " is installed.")).get());
        SetWindowPos(status, nullptr, px(24), px(124), px(432), px(40), SWP_NOZORDER);
        SetWindowTextW(action, L"&Finish");
        SetWindowPos(action, nullptr, px(368), px(226), px(88), px(28), SWP_NOZORDER);
        EnableWindow(action, TRUE);
        SetFocus(action);
        InvalidateRect(window, nullptr, TRUE);
    }

    void press(u32 id) {
        if (id == kBrowse) {
            String path = chooseFolder(window);
            if (!path.empty()) {
                // A folder of its own in the one that was chosen, except when the game is already there
                SetupInfo there;
                if (!readRecord(path, there)) path = platform::pathJoin(path, platform::pathFileName(defaultFolder(payload->info, false)));
                SetWindowTextW(folder, WidePath(path.cStr()).get());
            }
        } else if (id == kInstall) {
            if (!finished) {
                start();
                return;
            }
            if (!payload->info.program.empty() && SendMessageW(launch, BM_GETCHECK, 0, 0) == BST_CHECKED) {
                const String path = platform::pathJoin(options.folder, payload->info.program);
                platform::Process process;
                if (process.start({.program = path, .arguments = {}, .folder = options.folder})) process.detach();
            }
            DestroyWindow(window);
        } else if (id == kCancel) {
            SendMessageW(window, WM_CLOSE, 0, 0);
        }
    }

    static LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wide, LPARAM value) {
        SetupWindow* self = reinterpret_cast<SetupWindow*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        if (message == WM_NCCREATE) {
            self = static_cast<SetupWindow*>(reinterpret_cast<CREATESTRUCTW*>(value)->lpCreateParams);
            self->window = window;
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
        if (!self) return DefWindowProcW(window, message, wide, value);
        switch (message) {
        case WM_PAINT: self->paint(); return 0;
        case WM_ERASEBKGND: return 1;
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
            SetBkColor(reinterpret_cast<HDC>(wide), GetSysColor(COLOR_WINDOW));
            return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
        case WM_DPICHANGED: {
            self->dpi = HIWORD(wide);
            const RECT& r = *reinterpret_cast<const RECT*>(value);
            SetWindowPos(window, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
            self->layout();
            return 0;
        }
        case WM_TIMER: SendMessageW(self->bar, PBM_SETPOS, self->progress.load(), 0); return 0;
        case kDone: self->done(); return 0;
        case WM_COMMAND:
            if (HIWORD(wide) == BN_CLICKED) self->press(LOWORD(wide) == IDCANCEL ? static_cast<u32>(kCancel) : LOWORD(wide) == IDOK ? static_cast<u32>(kInstall) : LOWORD(wide));
            return 0;
        case WM_CLOSE:
            if (!self->working) DestroyWindow(window);
            return 0;
        case WM_DESTROY: PostQuitMessage(0); return 0;
        default: return DefWindowProcW(window, message, wide, value);
        }
    }

    int run() {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); // for the folder dialog
        INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES};
        InitCommonControlsEx(&controls);
        const HINSTANCE instance = GetModuleHandleW(nullptr);
        dpi = GetDpiForSystem();
        icon = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON, px(56), px(56), 0));
        WNDCLASSEXW type{};
        type.cbSize = sizeof(type);
        type.lpfnWndProc = &SetupWindow::procedure;
        type.hInstance = instance;
        type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        type.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
        type.lpszClassName = L"NothonicsSetup";
        RegisterClassExW(&type);
        constexpr DWORD kStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
        RECT area{0, 0, px(480), px(270)};
        AdjustWindowRectExForDpi(&area, kStyle, FALSE, 0, dpi);
        const int width = area.right - area.left, height = area.bottom - area.top;
        const int x = (GetSystemMetrics(SM_CXSCREEN) - width) / 2, y = (GetSystemMetrics(SM_CYSCREEN) - height) / 2;
        if (!CreateWindowExW(0, type.lpszClassName, Wide(payload->info.name + " Setup").get(), kStyle, x, y, width, height, nullptr, nullptr, instance, this)) return 1;
        create();
        ShowWindow(window, SW_SHOW);
        MSG message;
        while (GetMessageW(&message, nullptr, 0, 0) > 0) {
            if (IsDialogMessageW(window, &message)) continue;
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        DeleteObject(font), DeleteObject(titleFont);
        if (icon) DestroyIcon(icon);
        return finished ? 0 : 2;
    }
};

int say(bool silent, StringView text, StringView title, UINT kind) {
    if (silent) return kind == MB_ICONWARNING ? 1 : 0;
    MessageBoxW(nullptr, Wide(text).get(), Wide(title).get(), MB_OK | kind);
    return kind == MB_ICONWARNING ? 1 : 0;
}

int removeGame(const CommandLine& arguments, const String& program) {
    const bool silent = arguments.has("silent");
    String problem;
    if (const Optional<StringView> folder = arguments.value("remove-from")) { // the copy outside of the folder
        SetupInfo info;
        readRecord(*folder, info);
        if (!uninstall(*folder, problem)) return say(silent, problem, info.name, MB_ICONWARNING);
        return say(silent, info.name + " is removed. Your saved games and settings are still there.", info.name, MB_ICONINFORMATION);
    }
    const String folder(platform::pathParent(program));
    SetupInfo info;
    if (!readRecord(folder, info)) return say(silent, "There is no game in this folder that can be removed.", "Setup", MB_ICONWARNING);
    if (!silent && MessageBoxW(nullptr, Wide("Remove " + info.name + " from this computer?").get(), Wide(info.name).get(), MB_YESNO | MB_ICONQUESTION) != IDYES) return 2;
    // A running program cannot remove itself: a copy does it, from a new folder.
    String temporary;
    char unique[Guid::kTextSize + 1];
    Guid::create().print(unique);
    if (platform::knownFolderPath(platform::KnownFolder::Temp, temporary) != platform::FileError::None) return 1;
    temporary = platform::pathJoin(temporary, String("Uninstall-") + unique);
    const String copy = platform::pathJoin(temporary, kUninstaller);
    platform::Process process;
    const String from = "--remove-from=" + folder;
    const StringView with[] = {"--uninstall", from, "--silent"};
    if (platform::createDirectory(temporary.cStr()) != platform::FileError::None || platform::copyFile(program.cStr(), copy.cStr()) != platform::FileError::None ||
        !process.start({.program = copy, .arguments = Span<const StringView>(with, silent ? 3 : 2), .folder = temporary})) {
        return say(silent, "The files cannot be removed: there is no place for temporary files.", info.name, MB_ICONWARNING);
    }
    process.detach();
    return 0;
}

int run(const CommandLine& arguments) {
    const bool silent = arguments.has("silent");
    const String program = platform::executablePath();
    if (arguments.has("uninstall")) return removeGame(arguments, program);
    Payload payload;
    bool present = false;
    if (!openPayload(program.cStr(), payload, present)) return say(silent, "This setup program is damaged. Please download it again.", "Setup", MB_ICONWARNING);
    if (!present) return platform::pathFileName(program) == kUninstaller ? removeGame(arguments, program) : say(silent, "This setup program is empty. NtPackage fills it with a game.", "Setup", MB_ICONWARNING);

    InstallOptions options;
    options.registration = !arguments.has("no-registration");
    options.desktopShortcut = arguments.has("desktop");
    options.folder = platform::pathNormalize(arguments.valueOr("folder", defaultFolder(payload.info, options.registration)));
    if (silent) {
        Atomic<u32> progress{0};
        String problem;
        if (install(payload, program.cStr(), options, progress, problem)) return 0;
        consolePrint(ConsoleStream::Error, "error: %s\n", problem.cStr());
        return 1;
    }
    SetupWindow window;
    SetupInfo old;
    window.payload = &payload;
    window.options = move(options);
    window.program = program;
    window.update = readRecord(window.options.folder, old) && old.id == payload.info.id;
    return window.run();
}

} // namespace
} // namespace nt::setup

int main(int argc, char** argv) {
    return nt::setup::run(nt::CommandLine(argc, argv)); // UTF-8, as the manifest asks for
}
