// What the browser offers of the desktop: choosing files, the screen, the user's language.

#include "MemoryFileSystem.h"
#include "WebImports.h"

#include <Nothonics/Platform/Display.h>
#include <Nothonics/Platform/FileDialog.h>
#include <Nothonics/Platform/Locale.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Platform/Process.h>

extern "C" {
NT_WEB_IMPORT(openUrl) int ntJsOpenUrl(const char* url, nt::usize length);
// Asks for files. `accept`: ".png,.jpg". Calls nt_web_dialog_done.
NT_WEB_IMPORT(fileDialog) void ntJsFileDialog(void* dialog, int kind, const char* accept, nt::usize length);
NT_WEB_IMPORT(downloadFile) void ntJsDownloadFile(const char* name, nt::usize nameLength, const void* data, nt::usize size);
// Width, height, available width and height (CSS pixels), devicePixelRatio.
NT_WEB_IMPORT(screenInfo) void ntJsScreenInfo(nt::f32* values);
// "de-AT,en" and {metric, 24-hour clock, first weekday, decimal separator}.
NT_WEB_IMPORT(localeInfo) nt::usize ntJsLocaleInfo(char* tags, nt::usize capacity, nt::i32* values);
}

namespace nt::platform {

// --- Processes: none ---------------------------------------------------------------------------

bool Process::start(const ProcessDesc&) { return false; }
bool Process::running() { return false; }
bool Process::wait(f64) { return true; }
void Process::kill() {}
void Process::detach() {}
void Process::collect() {}
void Process::readOutput(String&) {}
bool openExternally(StringView pathOrUrl) { return ntJsOpenUrl(pathOrUrl.data(), pathOrUrl.size()) != 0; }
String executablePath() { return {}; }
bool environmentVariable(const char*, String&) { return false; }

// --- Files from the user -------------------------------------------------------------------------

namespace {
struct Request {
    FileDialog::State state = FileDialog::State::Open;
    bool abandoned = false; // its FileDialog is gone or cancelled; the browser may still answer
    Array<String> files;
};
} // namespace

FileDialog::~FileDialog() {
    if (Request* request = static_cast<Request*>(m_state)) {
        if (request->state == State::Open) request->abandoned = true;
        else deleteObject(heapAllocator(), request);
    }
}

bool FileDialog::show(const FileDialogDesc& desc) {
    if (m_state) return false;
    Request* request = newObject<Request>(heapAllocator());
    m_state = request;
    m_files.clear();
    if (desc.kind == FileDialogKind::Save) {
        createDirectory("/downloads");
        request->files.push(pathJoin("/downloads", desc.fileName ? desc.fileName : "file"));
        request->state = State::Accepted;
        return true;
    }
    String accept;
    for (const FileFilter& filter : desc.filters) {
        accept += accept.empty() ? "." : ",.";
        for (const char* c = filter.extensions; *c; ++c) {
            if (*c == ';') accept += ",.";
            else accept += *c;
        }
    }
    ntJsFileDialog(request, static_cast<int>(desc.kind), accept.cStr(), accept.size());
    return true;
}

FileDialog::State FileDialog::update() {
    Request* request = static_cast<Request*>(m_state);
    if (!request) return State::Closed;
    const State state = request->state;
    if (state == State::Open) return state;
    m_files = nt::move(request->files);
    deleteObject(heapAllocator(), request);
    m_state = nullptr;
    return state;
}

void FileDialog::cancel() {
    // A page cannot close the browser's dialog, but it can stop caring.
    Request* request = static_cast<Request*>(m_state);
    if (!request || request->state != State::Open) return;
    request->abandoned = true;
    m_state = newObject<Request>(heapAllocator());
    static_cast<Request*>(m_state)->state = State::Cancelled;
}

void deliverFile(StringView path) {
    String absolute;
    if (!memfs::resolve(String(path).cStr(), absolute)) return;
    const memfs::Node* node = memfs::find(absolute);
    const StringView name = pathFileName(absolute);
    if (node && !node->directory) ntJsDownloadFile(name.data(), name.size(), node->data.data(), node->data.size());
}

// --- Display -------------------------------------------------------------------------------------

void displays(Array<Display>& result) {
    result.clear();
    f32 values[5] = {};
    ntJsScreenInfo(values);
    Display display;
    formatString(display.name, sizeof(display.name), "Screen");
    display.primary = true;
    display.dpiScale = values[4];
    display.mode = {static_cast<u32>(values[0] * values[4] + 0.5f), static_cast<u32>(values[1] * values[4] + 0.5f), 0};
    display.workWidth = static_cast<u32>(values[2] * values[4] + 0.5f);
    display.workHeight = static_cast<u32>(values[3] * values[4] + 0.5f);
    result.push(display);
}

void displayModes(u32 display, Array<DisplayMode>& modes) {
    modes.clear();
    Array<Display> all;
    displays(all);
    if (display < all.size()) modes.push(all[display].mode);
}

u32 windowDisplay(const Window*) { return 0; }
void moveWindowToDisplay(Window*, u32) {}

// --- Locale --------------------------------------------------------------------------------------

const Locale& systemLocale() {
    static Locale* locale = nullptr;
    if (!locale) {
        locale = newObject<Locale>(heapAllocator());
        char tags[512];
        i32 values[4] = {1, 1, 1, '.'};
        ntJsLocaleInfo(tags, sizeof(tags), values);
        const StringView all(tags), first = all.substr(0, all.find(','));
        locale->language = first.substr(0, first.find('-'));
        // "zh-Hant-TW": the region is the part of two letters
        for (usize at = first.find('-'); at != StringView::kNotFound; at = first.find('-', at + 1)) {
            const StringView part = first.substr(at + 1, first.find('-', at + 1) - at - 1);
            if (part.size() == 2) locale->region = part;
        }
        locale->metric = values[0] != 0;
        locale->clock24 = values[1] != 0;
        locale->firstWeekday = static_cast<u32>(values[2]) % 7;
        locale->decimalSeparator = static_cast<char>(values[3]);
    }
    return *locale;
}

void preferredLanguages(Array<String>& result) {
    result.clear();
    char tags[512];
    i32 values[4];
    ntJsLocaleInfo(tags, sizeof(tags), values);
    StringView rest(tags);
    while (!rest.empty()) {
        const usize comma = rest.find(',');
        result.push(String(rest.substr(0, comma)));
        rest = comma == StringView::kNotFound ? StringView() : rest.removePrefix(comma + 1);
    }
}

} // namespace nt::platform

using namespace nt;
using namespace nt::platform;

extern "C" {

// Memory for a file that the user gave us; its folder is made if needed.
__attribute__((export_name("nt_web_file"))) void* nt_web_file(const char* path, usize length, usize size) {
    const String file{StringView(path, length)};
    createDirectory(String(pathParent(file)).cStr());
    File out;
    if (out.open(file.cStr(), FileAccess::Write, FileOpen::CreateOrTruncate) != FileError::None) return nullptr;
    out.close();
    memfs::Node* node = memfs::find(file);
    node->data.resize(static_cast<u32>(size));
    return node->data.data();
}

// `paths`: separated by newlines; empty: cancelled.
__attribute__((export_name("nt_web_dialog_done"))) void nt_web_dialog_done(void* dialog, const char* paths, usize length) {
    Request* request = static_cast<Request*>(dialog);
    if (request->abandoned) {
        deleteObject(heapAllocator(), request);
        return;
    }
    StringView rest(paths, length);
    while (!rest.empty()) {
        const usize end = rest.find('\n');
        request->files.push(String(rest.substr(0, end)));
        rest = end == StringView::kNotFound ? StringView() : rest.removePrefix(end + 1);
    }
    request->state = request->files.empty() ? FileDialog::State::Cancelled : FileDialog::State::Accepted;
}

} // extern "C"
