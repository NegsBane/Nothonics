// The dialog runs on a thread of its own, so that the program keeps drawing behind it.

#include "Win32Common.h"

#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Platform/FileDialog.h>
#include <Nothonics/Platform/Thread.h>

#include <shobjidl.h>

namespace nt::platform {
namespace {

constexpr CLSID kFileOpenDialog = {0xDC1C5A9C, 0xE88A, 0x4DDE, {0xA5, 0xA1, 0x60, 0xF8, 0x2A, 0x20, 0xAE, 0xF7}};
constexpr CLSID kFileSaveDialog = {0xC0B4E2F3, 0xBA21, 0x4773, {0x8D, 0xBA, 0x33, 0x5E, 0xC9, 0x46, 0xEB, 0x8B}};
constexpr IID kIFileDialog = {0x42F85136, 0xDB7E, 0x439C, {0x85, 0xF1, 0xE4, 0x07, 0x5D, 0x13, 0x5F, 0xC8}};
constexpr IID kIFileOpenDialog = {0xD57C7288, 0xD4AD, 0x4768, {0xBE, 0x02, 0x9D, 0x96, 0x95, 0x32, 0xD9, 0x60}};
constexpr IID kIShellItem = {0x43826D1E, 0xE718, 0x42EE, {0xBC, 0x55, 0xA1, 0xE2, 0x61, 0xC3, 0x7B, 0xFE}};

struct Run {
    FileDialogKind kind = FileDialogKind::Open;
    String title, folder, fileName;
    struct Filter {
        String name, pattern;
    };
    Array<Filter> filters;
    HWND owner = nullptr;
    Thread thread;
    Atomic<u32> state{static_cast<u32>(FileDialog::State::Open)};
    Array<String> files;
};

void addItem(Run& run, IShellItem* item) {
    PWSTR path = nullptr;
    if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
        String file;
        win32::appendWide(file, path, -1, true);
        run.files.push(nt::move(file));
        CoTaskMemFree(path);
    }
}

bool showDialog(Run& run) {
    const bool save = run.kind == FileDialogKind::Save;
    IFileDialog* dialog = nullptr;
    if (FAILED(CoCreateInstance(save ? kFileSaveDialog : kFileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, kIFileDialog, reinterpret_cast<void**>(&dialog)))) return false;
    FILEOPENDIALOGOPTIONS options = 0;
    dialog->GetOptions(&options);
    options |= FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR;
    if (run.kind == FileDialogKind::OpenMany) options |= FOS_ALLOWMULTISELECT;
    if (run.kind == FileDialogKind::Folder) options |= FOS_PICKFOLDERS;
    dialog->SetOptions(options);
    wchar_t text[512];
    if (!run.title.empty()) {
        win32::utf8ToWide(run.title.cStr(), text, 512);
        dialog->SetTitle(text);
    }
    if (!run.fileName.empty()) {
        win32::utf8ToWide(run.fileName.cStr(), text, 512);
        dialog->SetFileName(text);
    }
    if (!run.folder.empty()) {
        IShellItem* folder = nullptr;
        if (SUCCEEDED(SHCreateItemFromParsingName(win32::WidePath(run.folder.cStr()).get(), nullptr, kIShellItem, reinterpret_cast<void**>(&folder)))) {
            dialog->SetFolder(folder);
            folder->Release();
        }
    }
    constexpr u32 kMaxFilters = 16;
    static thread_local wchar_t names[kMaxFilters][128], patterns[kMaxFilters][256];
    COMDLG_FILTERSPEC specs[kMaxFilters];
    const u32 count = run.filters.size() < kMaxFilters ? run.filters.size() : kMaxFilters;
    for (u32 i = 0; i < count; ++i) {
        win32::utf8ToWide(run.filters[i].name.cStr(), names[i], 128);
        win32::utf8ToWide(run.filters[i].pattern.cStr(), patterns[i], 256);
        specs[i] = {names[i], patterns[i]};
    }
    if (count > 0 && run.kind != FileDialogKind::Folder) {
        dialog->SetFileTypes(count, specs);
        // "*.png;*.jpg": files saved without an extension get the first
        const StringView first = run.filters[0].pattern.view().removePrefix(2);
        const String extension(first.substr(0, first.find(';')));
        win32::utf8ToWide(extension.cStr(), text, 512);
        if (extension != StringView("*")) dialog->SetDefaultExtension(text);
    }

    const bool accepted = SUCCEEDED(dialog->Show(run.owner));
    if (accepted) {
        IFileOpenDialog* open = nullptr;
        IShellItemArray* items = nullptr;
        IShellItem* item = nullptr;
        if (run.kind == FileDialogKind::OpenMany && SUCCEEDED(dialog->QueryInterface(kIFileOpenDialog, reinterpret_cast<void**>(&open)))) {
            DWORD itemCount = 0;
            if (SUCCEEDED(open->GetResults(&items))) {
                items->GetCount(&itemCount);
                for (DWORD i = 0; i < itemCount; ++i) {
                    if (FAILED(items->GetItemAt(i, &item))) continue;
                    addItem(run, item);
                    item->Release();
                }
                items->Release();
            }
            open->Release();
        } else if (SUCCEEDED(dialog->GetResult(&item))) {
            addItem(run, item);
            item->Release();
        }
    }
    dialog->Release();
    return accepted && !run.files.empty();
}

void dialogThread(void* user) {
    Run& run = *static_cast<Run*>(user);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    const bool accepted = showDialog(run);
    CoUninitialize();
    run.state.store(static_cast<u32>(accepted ? FileDialog::State::Accepted : FileDialog::State::Cancelled));
}

BOOL CALLBACK closeDialog(HWND hwnd, LPARAM) {
    wchar_t name[32];
    if (GetClassNameW(hwnd, name, 32) && lstrcmpW(name, L"#32770") == 0) PostMessageW(hwnd, WM_COMMAND, IDCANCEL, 0);
    return TRUE;
}

} // namespace

FileDialog::~FileDialog() {
    if (Run* run = static_cast<Run*>(m_state)) {
        while (run->state.load() == static_cast<u32>(State::Open)) {
            cancel();
            Sleep(10);
        }
        run->thread.join();
        deleteObject(heapAllocator(), run);
    }
}

bool FileDialog::show(const FileDialogDesc& desc) {
    if (m_state) return false;
    Run* run = newObject<Run>(heapAllocator());
    run->kind = desc.kind;
    if (desc.title) run->title = desc.title;
    if (desc.folder) run->folder = desc.folder;
    if (desc.fileName) run->fileName = desc.fileName;
    for (const FileFilter& filter : desc.filters) {
        Run::Filter f{String(filter.name), String("*.")};
        for (const char* c = filter.extensions; *c; ++c) {
            f.pattern += *c;
            if (*c == ';') f.pattern += "*.";
        }
        run->filters.push(nt::move(f));
    }
    if (desc.owner) run->owner = static_cast<HWND>(windowNativeHandles(desc.owner).window);
    m_state = run;
    m_files.clear();
    ThreadDesc thread;
    thread.name = "File dialog";
    if (run->thread.start(&dialogThread, run, thread)) return true;
    deleteObject(heapAllocator(), run);
    m_state = nullptr;
    return false;
}

FileDialog::State FileDialog::update() {
    Run* run = static_cast<Run*>(m_state);
    if (!run) return State::Closed;
    const State state = static_cast<State>(run->state.load());
    if (state == State::Open) return state;
    run->thread.join();
    m_files = nt::move(run->files);
    deleteObject(heapAllocator(), run);
    m_state = nullptr;
    return state;
}

void FileDialog::cancel() {
    if (Run* run = static_cast<Run*>(m_state)) EnumThreadWindows(static_cast<DWORD>(run->thread.id()), &closeDialog, 0);
}

void deliverFile(StringView) {}

} // namespace nt::platform
