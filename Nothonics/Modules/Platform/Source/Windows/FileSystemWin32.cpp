#include "Win32Common.h"

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>

#include <shlobj.h>

namespace nt::platform {

namespace detail {
FileError deleteContents(const char* path);
}

using win32::WidePath;

namespace {

HANDLE handleOf(void* handle) { return static_cast<HANDLE>(handle); }

DWORD dispositionOf(FileOpen mode) {
    switch (mode) {
    case FileOpen::Existing: return OPEN_EXISTING;
    case FileOpen::CreateNew: return CREATE_NEW;
    case FileOpen::CreateOrOpen: return OPEN_ALWAYS;
    case FileOpen::CreateOrTruncate: return CREATE_ALWAYS;
    }
    return OPEN_EXISTING;
}

// Error for a failed open: opening a directory as a file reports access denied, so check.
FileError openError(const wchar_t* path) {
    const DWORD error = GetLastError();
    if (error == ERROR_ACCESS_DENIED) {
        const DWORD attributes = GetFileAttributesW(path);
        if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY)) {
            return FileError::IsDirectory;
        }
    }
    return win32::fileErrorFromWin32(error);
}

OVERLAPPED overlappedAt(u64 offset) {
    OVERLAPPED overlapped{};
    overlapped.Offset = static_cast<DWORD>(offset);
    overlapped.OffsetHigh = static_cast<DWORD>(offset >> 32);
    return overlapped;
}

constexpr u64 kMaxChunk = 1ull << 30; // ReadFile/WriteFile take 32-bit sizes

} // namespace

// --- File ------------------------------------------------------------------------------------

FileError File::open(const char* path, FileAccess access, FileOpen mode) {
    close();
    const WidePath widePath(path);
    DWORD desired = 0;
    DWORD share = FILE_SHARE_READ | FILE_SHARE_DELETE;
    switch (access) {
    case FileAccess::Read:
        desired = GENERIC_READ;
        share |= FILE_SHARE_WRITE;
        break;
    case FileAccess::Write: desired = GENERIC_WRITE; break;
    case FileAccess::ReadWrite: desired = GENERIC_READ | GENERIC_WRITE; break;
    }
    HANDLE handle = CreateFileW(widePath.get(), desired, share, nullptr, dispositionOf(mode), FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        return openError(widePath.get());
    }
    m_handle = handle;
    m_position = 0;
    return FileError::None;
}

void File::close() {
    if (m_handle) {
        CloseHandle(handleOf(m_handle));
        m_handle = nullptr;
    }
}

u64 File::readAt(void* buffer, u64 size, u64 offset) {
    u64 total = 0;
    while (total < size) {
        const DWORD chunk = static_cast<DWORD>(size - total < kMaxChunk ? size - total : kMaxChunk);
        OVERLAPPED overlapped = overlappedAt(offset + total);
        DWORD transferred = 0;
        if (!ReadFile(handleOf(m_handle), static_cast<u8*>(buffer) + total, chunk, &transferred, &overlapped) ||
            transferred == 0) {
            break;
        }
        total += transferred;
    }
    return total;
}

u64 File::writeAt(const void* data, u64 size, u64 offset) {
    u64 total = 0;
    while (total < size) {
        const DWORD chunk = static_cast<DWORD>(size - total < kMaxChunk ? size - total : kMaxChunk);
        OVERLAPPED overlapped = overlappedAt(offset + total);
        DWORD transferred = 0;
        if (!WriteFile(handleOf(m_handle), static_cast<const u8*>(data) + total, chunk, &transferred, &overlapped) ||
            transferred == 0) {
            break;
        }
        total += transferred;
    }
    return total;
}

u64 File::read(void* buffer, u64 size) {
    const u64 transferred = readAt(buffer, size, m_position);
    m_position += transferred;
    return transferred;
}

u64 File::write(const void* data, u64 size) {
    const u64 transferred = writeAt(data, size, m_position);
    m_position += transferred;
    return transferred;
}

bool File::seek(i64 offset, SeekOrigin origin) {
    i64 base = 0;
    if (origin == SeekOrigin::Current) base = static_cast<i64>(m_position);
    if (origin == SeekOrigin::End) base = static_cast<i64>(size());
    const i64 target = base + offset;
    if (target < 0) {
        return false;
    }
    m_position = static_cast<u64>(target);
    return true;
}

u64 File::size() const {
    LARGE_INTEGER size{};
    return GetFileSizeEx(handleOf(m_handle), &size) ? static_cast<u64>(size.QuadPart) : 0;
}

bool File::resize(u64 size) {
    FILE_END_OF_FILE_INFO info{};
    info.EndOfFile.QuadPart = static_cast<LONGLONG>(size);
    return SetFileInformationByHandle(handleOf(m_handle), FileEndOfFileInfo, &info, sizeof(info)) != FALSE;
}

bool File::flush() { return FlushFileBuffers(handleOf(m_handle)) != FALSE; }

// --- Files and directories -------------------------------------------------------------------

FileError fileInfo(const char* path, FileInfo& info) {
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExW(WidePath(path).get(), GetFileExInfoStandard, &data)) {
        return win32::lastFileError();
    }
    info.isDirectory = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    info.size = info.isDirectory ? 0 : (static_cast<u64>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
    info.modifiedTime = win32::fileTimeToUnixNanoseconds(data.ftLastWriteTime);
    return FileError::None;
}

FileError createDirectory(const char* path, bool recursive) {
    if (CreateDirectoryW(WidePath(path).get(), nullptr)) {
        return FileError::None;
    }
    const DWORD error = GetLastError();
    if (error == ERROR_ALREADY_EXISTS) {
        return directoryExists(path) ? FileError::None : FileError::AlreadyExists;
    }
    if (error == ERROR_PATH_NOT_FOUND && recursive) {
        const String normalized = pathNormalize(path);
        const StringView parent = pathParent(normalized);
        if (parent.empty() || parent.size() == normalized.size()) {
            return FileError::NotFound;
        }
        if (const FileError parentError = createDirectory(String(parent).cStr(), true); parentError != FileError::None) {
            return parentError;
        }
        return createDirectory(path, false);
    }
    return win32::fileErrorFromWin32(error);
}

FileError deleteFile(const char* path) {
    if (DeleteFileW(WidePath(path).get())) {
        return FileError::None;
    }
    const FileError error = win32::lastFileError();
    return error == FileError::AccessDenied && directoryExists(path) ? FileError::IsDirectory : error;
}

FileError deleteDirectory(const char* path, bool recursive) {
    if (recursive) {
        if (const FileError error = detail::deleteContents(path); error != FileError::None) {
            return error;
        }
    }
    if (RemoveDirectoryW(WidePath(path).get())) {
        return FileError::None;
    }
    return win32::lastFileError();
}

FileError moveFile(const char* from, const char* to, bool replaceExisting) {
    const DWORD flags = MOVEFILE_COPY_ALLOWED | (replaceExisting ? MOVEFILE_REPLACE_EXISTING : 0);
    const WidePath source(from), target(to);
    // Virus scanners and search indexes open files that have just been written, for some milliseconds: then Windows refuses
    // to replace them. In all, this waits for a quarter of a second.
    for (DWORD wait = 1;; wait *= 2) {
        if (MoveFileExW(source.get(), target.get(), flags)) return FileError::None;
        const DWORD error = GetLastError();
        const bool held = error == ERROR_ACCESS_DENIED || error == ERROR_SHARING_VIOLATION;
        if (!held || !replaceExisting || wait > 128 || directoryExists(to)) {
            SetLastError(error);
            return win32::lastFileError();
        }
        Sleep(wait);
    }
}

FileError copyFile(const char* from, const char* to, bool replaceExisting) {
    return CopyFileW(WidePath(from).get(), WidePath(to).get(), replaceExisting ? FALSE : TRUE) ? FileError::None
                                                                                            : win32::lastFileError();
}

FileError currentDirectory(String& out) {
    wchar_t buffer[MAX_PATH * 2];
    const DWORD length = GetCurrentDirectoryW(MAX_PATH * 2, buffer);
    if (length == 0 || length >= MAX_PATH * 2) {
        return win32::lastFileError();
    }
    out.clear();
    win32::appendWide(out, buffer, static_cast<int>(length), true);
    return FileError::None;
}

FileError setCurrentDirectory(const char* path) {
    return SetCurrentDirectoryW(WidePath(path).get()) ? FileError::None : win32::lastFileError();
}

// --- Directory enumeration -------------------------------------------------------------------

namespace {
struct IteratorState {
    HANDLE find = INVALID_HANDLE_VALUE;
    WIN32_FIND_DATAW data;
    bool haveFirst = false;
    String name;
};
} // namespace

FileError DirectoryIterator::open(const char* path) {
    close();
    String pattern(path);
    if (pattern.size() > 0 && pattern.view().back() != '/' && pattern.view().back() != '\\') {
        pattern.append('/');
    }
    pattern.append('*');
    IteratorState* state = newObject<IteratorState>(heapAllocator());
    state->find = FindFirstFileExW(WidePath(pattern.cStr()).get(), FindExInfoBasic, &state->data, FindExSearchNameMatch,
                                   nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (state->find == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        deleteObject(heapAllocator(), state);
        if (error == ERROR_FILE_NOT_FOUND) {
            return FileError::None; // empty directory (a drive root can lack even "." and "..")
        }
        if (error == ERROR_DIRECTORY || (error == ERROR_PATH_NOT_FOUND && fileExists(path))) {
            return FileError::NotDirectory;
        }
        return win32::fileErrorFromWin32(error);
    }
    state->haveFirst = true;
    m_state = state;
    return FileError::None;
}

bool DirectoryIterator::next(DirectoryEntry& entry) {
    auto* state = static_cast<IteratorState*>(m_state);
    if (!state) {
        return false;
    }
    for (;;) {
        if (!state->haveFirst && !FindNextFileW(state->find, &state->data)) {
            return false;
        }
        state->haveFirst = false;
        const wchar_t* name = state->data.cFileName;
        if (name[0] == L'.' && (name[1] == L'\0' || (name[1] == L'.' && name[2] == L'\0'))) {
            continue;
        }
        state->name.clear();
        win32::appendWide(state->name, name);
        entry.name = state->name.cStr();
        entry.isDirectory = (state->data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        entry.size = entry.isDirectory ? 0 : (static_cast<u64>(state->data.nFileSizeHigh) << 32) | state->data.nFileSizeLow;
        entry.modifiedTime = win32::fileTimeToUnixNanoseconds(state->data.ftLastWriteTime);
        return true;
    }
}

void DirectoryIterator::close() {
    if (auto* state = static_cast<IteratorState*>(m_state)) {
        FindClose(state->find);
        deleteObject(heapAllocator(), state);
        m_state = nullptr;
    }
}

// --- Memory-mapped files ---------------------------------------------------------------------

FileError MappedFile::open(const char* path, MapAccess access) {
    close();
    const bool writable = access == MapAccess::ReadWrite;
    const WidePath widePath(path);
    HANDLE file = CreateFileW(widePath.get(), writable ? GENERIC_READ | GENERIC_WRITE : GENERIC_READ,
                              FILE_SHARE_READ | (writable ? 0 : FILE_SHARE_WRITE), nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return openError(widePath.get());
    }
    LARGE_INTEGER size{};
    GetFileSizeEx(file, &size);
    m_file = file;
    m_writable = writable;
    m_size = static_cast<u64>(size.QuadPart);
    if (m_size == 0) {
        return FileError::None; // nothing to map; data() stays null
    }
    HANDLE mapping = CreateFileMappingW(file, nullptr, writable ? PAGE_READWRITE : PAGE_READONLY, 0, 0, nullptr);
    if (!mapping) {
        const FileError error = win32::lastFileError();
        close();
        return error;
    }
    m_mapping = mapping;
    m_data = static_cast<u8*>(MapViewOfFile(mapping, writable ? FILE_MAP_WRITE : FILE_MAP_READ, 0, 0, 0));
    if (!m_data) {
        const FileError error = win32::lastFileError();
        close();
        return error;
    }
    return FileError::None;
}

void MappedFile::close() {
    if (m_data) {
        UnmapViewOfFile(m_data);
    }
    if (m_mapping) {
        CloseHandle(static_cast<HANDLE>(m_mapping));
    }
    if (m_file) {
        CloseHandle(static_cast<HANDLE>(m_file));
    }
    m_data = nullptr;
    m_mapping = nullptr;
    m_file = nullptr;
    m_size = 0;
    m_writable = false;
}

// --- Known folders ---------------------------------------------------------------------------

namespace {

char g_applicationName[128] = "Nothonics";

// Known folder IDs (from KnownFolders.h), defined here to avoid linking uuid.lib.
constexpr GUID kRoamingAppData = {0x3EB685DB, 0x65F9, 0x4CF6, {0xA0, 0x3A, 0xE3, 0xEF, 0x65, 0x72, 0x9F, 0x3D}};
constexpr GUID kLocalAppData = {0xF1B32785, 0x6FBA, 0x4FCF, {0x9D, 0x55, 0x7B, 0x8E, 0x7F, 0x15, 0x70, 0x91}};
constexpr GUID kDocuments = {0xFDD39AD0, 0x238F, 0x46AF, {0xAD, 0xB4, 0x6C, 0x85, 0x48, 0x03, 0x69, 0xC7}};

FileError shellFolder(const GUID& id, String& out) {
    PWSTR path = nullptr;
    const HRESULT result = SHGetKnownFolderPath(id, KF_FLAG_CREATE, nullptr, &path);
    if (FAILED(result)) {
        CoTaskMemFree(path);
        return FileError::NotFound;
    }
    out.clear();
    win32::appendWide(out, path, -1, true);
    CoTaskMemFree(path);
    return FileError::None;
}

} // namespace

void setApplicationName(const char* utf8Name) {
    usize i = 0;
    for (; utf8Name[i] != '\0' && i + 1 < sizeof(g_applicationName); ++i) {
        g_applicationName[i] = utf8Name[i];
    }
    g_applicationName[i] = '\0';
}

FileError knownFolderPath(KnownFolder folder, String& out) {
    switch (folder) {
    case KnownFolder::UserData: {
        if (const FileError error = shellFolder(kRoamingAppData, out); error != FileError::None) return error;
        out = pathJoin(out, g_applicationName);
        return createDirectory(out.cStr(), true);
    }
    case KnownFolder::Cache: {
        if (const FileError error = shellFolder(kLocalAppData, out); error != FileError::None) return error;
        out = pathJoin(pathJoin(out, g_applicationName), "Cache");
        return createDirectory(out.cStr(), true);
    }
    case KnownFolder::Documents: return shellFolder(kDocuments, out);
    case KnownFolder::Temp: {
        wchar_t buffer[MAX_PATH + 1];
        const DWORD length = GetTempPathW(MAX_PATH + 1, buffer);
        if (length == 0) return win32::lastFileError();
        out.clear();
        win32::appendWide(out, buffer, static_cast<int>(length), true);
        out = pathNormalize(out);
        return FileError::None;
    }
    case KnownFolder::Executable: {
        wchar_t buffer[MAX_PATH * 2];
        const DWORD length = GetModuleFileNameW(nullptr, buffer, MAX_PATH * 2);
        if (length == 0) return win32::lastFileError();
        String exe;
        win32::appendWide(exe, buffer, static_cast<int>(length), true);
        out = String(pathParent(exe));
        return FileError::None;
    }
    }
    return FileError::InvalidPath;
}

// --- File watching ---------------------------------------------------------------------------

namespace {

struct WatchState {
    HANDLE directory = INVALID_HANDLE_VALUE;
    OVERLAPPED overlapped{};
    bool recursive = false;
    bool pending = false;
    String renamedFrom;
    alignas(DWORD) u8 buffer[64 * 1024];
};

constexpr DWORD kWatchFilter = FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE |
                               FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_CREATION;

bool issueWatch(WatchState& state) {
    state.overlapped = OVERLAPPED{};
    state.overlapped.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    state.pending = ReadDirectoryChangesW(state.directory, state.buffer, sizeof(state.buffer), state.recursive ? TRUE : FALSE,
                                          kWatchFilter, nullptr, &state.overlapped, nullptr) != FALSE;
    if (!state.pending) {
        CloseHandle(state.overlapped.hEvent);
    }
    return state.pending;
}

} // namespace

FileError FileWatcher::start(const char* directory, bool recursive) {
    stop();
    WatchState* state = newObject<WatchState>(heapAllocator());
    state->recursive = recursive;
    state->directory = CreateFileW(WidePath(directory).get(), FILE_LIST_DIRECTORY,
                                   FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                   FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, nullptr);
    if (state->directory == INVALID_HANDLE_VALUE) {
        const FileError error = win32::lastFileError();
        deleteObject(heapAllocator(), state);
        return error;
    }
    if (!issueWatch(*state)) {
        const FileError error = win32::lastFileError();
        CloseHandle(state->directory);
        deleteObject(heapAllocator(), state);
        return error;
    }
    m_state = state;
    return FileError::None;
}

void FileWatcher::stop() {
    auto* state = static_cast<WatchState*>(m_state);
    if (!state) {
        return;
    }
    if (state->pending) {
        CancelIoEx(state->directory, &state->overlapped);
        DWORD bytes = 0;
        GetOverlappedResult(state->directory, &state->overlapped, &bytes, TRUE); // wait for the cancellation
        CloseHandle(state->overlapped.hEvent);
    }
    CloseHandle(state->directory);
    deleteObject(heapAllocator(), state);
    m_state = nullptr;
}

u32 FileWatcher::poll(Array<FileChange>& out) {
    auto* state = static_cast<WatchState*>(m_state);
    if (!state || !state->pending) {
        return 0;
    }
    u32 added = 0;
    for (;;) {
        DWORD bytes = 0;
        if (!GetOverlappedResult(state->directory, &state->overlapped, &bytes, FALSE)) {
            if (GetLastError() == ERROR_IO_INCOMPLETE) {
                break; // nothing new
            }
            state->pending = false;
            CloseHandle(state->overlapped.hEvent);
            break;
        }
        CloseHandle(state->overlapped.hEvent);
        state->pending = false;
        // bytes == 0: the buffer overflowed and changes were lost; nothing to report in detail.
        for (DWORD offset = 0; bytes > 0;) {
            const auto* info = reinterpret_cast<const FILE_NOTIFY_INFORMATION*>(state->buffer + offset);
            String name;
            win32::appendWide(name, info->FileName, static_cast<int>(info->FileNameLength / sizeof(wchar_t)), true);
            switch (info->Action) {
            case FILE_ACTION_RENAMED_OLD_NAME: state->renamedFrom = nt::move(name); break;
            case FILE_ACTION_RENAMED_NEW_NAME:
                out.push(FileChange{FileChangeType::Renamed, nt::move(name), nt::move(state->renamedFrom)});
                state->renamedFrom = String();
                ++added;
                break;
            default: {
                const FileChangeType type = info->Action == FILE_ACTION_ADDED     ? FileChangeType::Added
                                            : info->Action == FILE_ACTION_REMOVED ? FileChangeType::Removed
                                                                                  : FileChangeType::Modified;
                out.push(FileChange{type, nt::move(name), String()});
                ++added;
                break;
            }
            }
            if (info->NextEntryOffset == 0) {
                break;
            }
            offset += info->NextEntryOffset;
        }
        if (!issueWatch(*state)) {
            break;
        }
    }
    return added;
}

} // namespace nt::platform
