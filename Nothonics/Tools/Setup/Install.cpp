#include "Install.h"

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/Path.h>

#include "Win32Common.h"

#include <objbase.h>
#include <shlobj.h>

namespace nt::setup {
namespace {

using platform::FileError;
using platform::win32::WidePath;

constexpr const char* kUninstallKey = "Software/Microsoft/Windows/CurrentVersion/Uninstall/";

String fileProblem(const char* what, StringView path, FileError error) {
    const char* reason = "";
    if (error == FileError::NoSpace) reason = " The disk is full.";
    else if (error == FileError::InUse) reason = " Another program is using it.";
    else if (error == FileError::AccessDenied) reason = " Windows does not allow it.";
    return String::format("%s\n%.*s\n%s", what, static_cast<int>(path.size()), path.data(), reason);
}

String knownFolder(const KNOWNFOLDERID& id) {
    String path;
    PWSTR wide = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(id, KF_FLAG_CREATE, nullptr, &wide))) platform::win32::appendWide(path, wide, -1, true);
    CoTaskMemFree(wide);
    return path;
}

// A name for a file or folder: the characters that Windows does not allow become spaces.
String fileName(StringView name) {
    String out;
    for (const char c : name) {
        const bool allowed = static_cast<u8>(c) >= 32 && !StringView("<>:\"/\\|?*").contains(StringView(&c, 1));
        out.append(allowed ? c : ' ');
    }
    while (!out.empty() && (out[out.size() - 1] == ' ' || out[out.size() - 1] == '.')) out.resize(out.size() - 1);
    return out.empty() ? String("Game") : out;
}

bool setText(HKEY key, const wchar_t* name, StringView value) {
    const int units = MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0);
    Array<wchar_t> wide;
    wide.resize(static_cast<u32>(units) + 1);
    if (units > 0) MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), wide.data(), units);
    wide[static_cast<u32>(units)] = 0;
    return RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(wide.data()), static_cast<DWORD>(wide.size() * sizeof(wchar_t))) == ERROR_SUCCESS;
}

void setNumber(HKEY key, const wchar_t* name, u32 value) {
    const DWORD v = value;
    RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&v), sizeof(v));
}

String nativePath(StringView path) {
    String out(path);
    for (u32 i = 0; i < out.size(); ++i) {
        if (out[i] == '/') out[i] = '\\';
    }
    return out;
}

bool registerGame(const SetupInfo& info, StringView folder) {
    const String keyName = String(kUninstallKey) + info.id;
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, WidePath(keyName.cStr()).get(), 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS) return false;
    const String remove = String("\"") + nativePath(platform::pathJoin(folder, kUninstaller)) + "\" --uninstall";
    const String icon = nativePath(platform::pathJoin(folder, info.program.empty() ? StringView(kUninstaller) : info.program.view()));
    const bool ok = setText(key, L"DisplayName", info.name) && setText(key, L"DisplayVersion", info.version) && setText(key, L"Publisher", info.company) &&
                    setText(key, L"DisplayIcon", icon) && setText(key, L"InstallLocation", nativePath(folder)) && setText(key, L"UninstallString", remove) &&
                    setText(key, L"QuietUninstallString", remove + " --silent");
    setNumber(key, L"EstimatedSize", static_cast<u32>(min<u64>(info.bytes() / 1024, 0xFFFFFFFFu)));
    setNumber(key, L"NoModify", 1);
    setNumber(key, L"NoRepair", 1);
    RegCloseKey(key);
    return ok;
}

String shortcutPath(const KNOWNFOLDERID& place, const SetupInfo& info) { return platform::pathJoin(knownFolder(place), fileName(info.name) + ".lnk"); }

bool createShortcut(StringView path, StringView program, StringView folder) {
    IShellLinkW* link = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&link)))) return false;
    bool ok = SUCCEEDED(link->SetPath(WidePath(String(program).cStr()).get())) && SUCCEEDED(link->SetWorkingDirectory(WidePath(String(folder).cStr()).get()));
    IPersistFile* file = nullptr;
    ok = ok && SUCCEEDED(link->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&file)));
    if (file) {
        ok = SUCCEEDED(file->Save(WidePath(String(path).cStr()).get(), TRUE));
        file->Release();
    }
    link->Release();
    return ok;
}

// A shortcut with the game's name can also be one that the player made for something else.
bool shortcutLeadsInto(StringView path, StringView folder) {
    IShellLinkW* link = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&link)))) return false;
    wchar_t target[MAX_PATH] = {};
    IPersistFile* file = nullptr;
    if (SUCCEEDED(link->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&file)))) {
        if (SUCCEEDED(file->Load(WidePath(String(path).cStr()).get(), STGM_READ))) link->GetPath(target, MAX_PATH, nullptr, 0);
        file->Release();
    }
    link->Release();
    const WidePath wide(String(folder).cStr());
    const int length = lstrlenW(wide.get());
    return length > 0 && lstrlenW(target) > length && target[length] == L'\\' && CompareStringOrdinal(target, length, wide.get(), length, TRUE) == CSTR_EQUAL;
}

class ComScope {
public:
    ComScope() : m_ok(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) {}
    ~ComScope() {
        if (m_ok) CoUninitialize();
    }
    ComScope(const ComScope&) = delete;
    ComScope& operator=(const ComScope&) = delete;

private:
    bool m_ok;
};

bool writeRecord(StringView folder, const SetupInfo& info, String& problem) {
    String text;
    writeInfo(info, text);
    const String path = platform::pathJoin(folder, kRecord);
    const FileError error = platform::writeFileAtomic(path.cStr(), text.data(), text.size());
    if (error != FileError::None) problem = fileProblem("This file cannot be written:", path, error);
    return error == FileError::None;
}

bool folderIsEmpty(const char* path) {
    platform::DirectoryIterator iterator;
    platform::DirectoryEntry entry;
    return iterator.open(path) != FileError::None || !iterator.next(entry);
}

// Deletes a file of the game and the folders that are empty without it.
FileError removeFile(StringView folder, StringView relative) {
    const String path = platform::pathJoin(folder, relative);
    const FileError error = platform::deleteFile(path.cStr());
    if (error != FileError::None && error != FileError::NotFound) return error;
    for (StringView parent = platform::pathParent(relative); !parent.empty() && parent != "."; parent = platform::pathParent(parent)) {
        if (platform::deleteDirectory(platform::pathJoin(folder, parent).cStr()) != FileError::None) break; // something is left in it
    }
    return FileError::None;
}

// Whether the program runs from there: Windows then does not let anybody write to it.
bool inUse(StringView path) {
    platform::File file;
    return file.open(String(path).cStr(), platform::FileAccess::ReadWrite) == FileError::InUse;
}

} // namespace

String defaultFolder(const SetupInfo& info, bool registration) {
    if (registration) {
        const String keyName = String(kUninstallKey) + info.id;
        wchar_t location[1024] = {};
        DWORD bytes = sizeof(location) - sizeof(wchar_t);
        if (RegGetValueW(HKEY_CURRENT_USER, WidePath(keyName.cStr()).get(), L"InstallLocation", RRF_RT_REG_SZ, nullptr, location, &bytes) == ERROR_SUCCESS && location[0]) {
            String path;
            platform::win32::appendWide(path, location, -1, true);
            return path;
        }
    }
    return platform::pathJoin(knownFolder(FOLDERID_UserProgramFiles), fileName(info.name));
}

bool readRecord(StringView folder, SetupInfo& info) {
    String text;
    return platform::readTextFile(platform::pathJoin(folder, kRecord).cStr(), text) == FileError::None && readInfo(text, info);
}

bool install(const Payload& payload, const char* setupProgram, const InstallOptions& options, Atomic<u32>& progress, String& problem) {
    const ComScope com;
    const SetupInfo& info = payload.info;
    const StringView folder = options.folder;
    if (!platform::pathIsAbsolute(folder)) {
        problem = "Please choose a folder with its full path, such as C:\\Games\\" + fileName(info.name) + ".";
        return false;
    }
    SetupInfo old;
    const bool update = readRecord(folder, old);
    if (update ? old.id != info.id : !folderIsEmpty(options.folder.cStr())) {
        problem = "There are other files in this folder. Please choose an empty one or one that does not exist yet.";
        return false;
    }
    if (update && !old.program.empty() && inUse(platform::pathJoin(folder, old.program))) {
        problem = info.name + " is running. Please close it and try again.";
        return false;
    }
    if (const FileError error = platform::createDirectory(options.folder.cStr()); error != FileError::None) {
        problem = fileProblem("This folder cannot be created:", folder, error);
        return false;
    }
    ULARGE_INTEGER available{};
    if (GetDiskFreeSpaceExW(WidePath(options.folder.cStr()).get(), &available, nullptr, nullptr) && available.QuadPart < info.bytes() + (16u << 20)) {
        problem = String::format("There is not enough space on this disk: %.0f MB are needed.", static_cast<f64>(info.bytes()) / 1e6 + 16.0);
        return false;
    }

    // First the record, with the files of both versions: even a setup that is cut off can be removed or repeated.
    SetupInfo record;
    record.id = info.id, record.name = info.name, record.version = info.version, record.company = info.company, record.program = info.program;
    record.registered = options.registration || old.registered;
    for (const SetupFile& f : info.files) record.files.push({f.path, f.size});
    for (const SetupFile& f : old.files) {
        if (!info.find(f.path)) record.files.push({f.path, f.size});
    }
    if (!writeRecord(folder, record, problem)) return false;

    {
        platform::MappedFile self;
        const String path = platform::pathJoin(folder, kUninstaller);
        FileError error = self.open(setupProgram);
        if (error == FileError::None) error = platform::writeFileAtomic(path.cStr(), self.data(), static_cast<usize>(payload.programSize));
        if (error != FileError::None) {
            problem = fileProblem("This file cannot be written:", path, error);
            return false;
        }
    }

    const u64 total = max<u64>(info.bytes(), 1);
    u64 done = 0;
    Array<u8> data;
    for (u32 i = 0; i < info.files.size(); ++i) {
        const SetupFile& f = info.files[i];
        const String path = platform::pathJoin(folder, f.path), partial = path + ".partial";
        platform::File file;
        FileError error = platform::createDirectory(String(platform::pathParent(path)).cStr());
        if (error == FileError::None) error = file.open(partial.cStr(), platform::FileAccess::Write, platform::FileOpen::CreateOrTruncate);
        for (u64 at = 0; error == FileError::None && at < f.size; at += kPartSize) {
            if (!readPart(payload, i, static_cast<u32>(at / kPartSize), data)) {
                file.close();
                platform::deleteFile(partial.cStr());
                problem = "This setup program is damaged. Please download it again.";
                return false;
            }
            if (file.write(data.data(), data.size()) != data.size()) error = FileError::NoSpace;
            done += data.size();
            progress.store(static_cast<u32>(done * 1000 / total));
        }
        file.close();
        if (error == FileError::None) error = platform::moveFile(partial.cStr(), path.cStr());
        if (error != FileError::None) {
            platform::deleteFile(partial.cStr());
            problem = fileProblem("This file cannot be written:", path, error);
            return false;
        }
    }
    for (const SetupFile& f : old.files) {
        if (!info.find(f.path)) removeFile(folder, f.path);
    }
    while (record.files.size() > info.files.size()) record.files.pop();
    if (!writeRecord(folder, record, problem)) return false;

    if (options.registration) {
        const String program = platform::pathJoin(folder, info.program);
        bool ok = registerGame(info, folder);
        if (!info.program.empty()) {
            ok &= createShortcut(shortcutPath(FOLDERID_Programs, info), program, folder);
            if (options.desktopShortcut) ok &= createShortcut(shortcutPath(FOLDERID_Desktop, info), program, folder);
        }
        if (!ok) {
            problem = "The game is installed, but Windows did not accept its shortcuts. You can start it from its folder.";
            return false;
        }
    }
    progress.store(1000);
    return true;
}

bool uninstall(StringView folder, String& problem) {
    const ComScope com;
    SetupInfo info;
    if (!readRecord(folder, info)) {
        problem = "There is no game in this folder that can be removed.";
        return false;
    }
    if (!info.program.empty() && inUse(platform::pathJoin(folder, info.program))) {
        problem = info.name + " is running. Please close it and try again.";
        return false;
    }
    for (const SetupFile& f : info.files) {
        if (const FileError error = removeFile(folder, f.path); error != FileError::None) {
            problem = fileProblem("This file cannot be removed:", platform::pathJoin(folder, f.path), error);
            return false;
        }
    }
    if (info.registered) {
        const KNOWNFOLDERID places[] = {FOLDERID_Programs, FOLDERID_Desktop};
        for (const KNOWNFOLDERID& place : places) {
            const String path = shortcutPath(place, info);
            if (shortcutLeadsInto(path, folder)) platform::deleteFile(path.cStr());
        }
        RegDeleteTreeW(HKEY_CURRENT_USER, WidePath((String(kUninstallKey) + info.id).cStr()).get());
    }
    // The program that Windows started may still be about to end.
    const String program = platform::pathJoin(folder, kUninstaller);
    for (u32 i = 0; i < 100; ++i) {
        const FileError error = platform::deleteFile(program.cStr());
        if (error == FileError::None || error == FileError::NotFound) break;
        Sleep(100);
    }
    platform::deleteFile(platform::pathJoin(folder, kRecord).cStr());
    platform::deleteDirectory(String(folder).cStr()); // stays if it holds something else
    return true;
}

} // namespace nt::setup
