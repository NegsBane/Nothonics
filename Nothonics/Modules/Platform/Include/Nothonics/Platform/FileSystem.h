#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/String.h>

// Files and directories. Paths are UTF-8 with '/' separators (see Path.h); relative paths are
// relative to the current directory.
//
// The Web: the same API works on an in-memory file system ("/" with "/persistent", "/cache" and
// "/tmp"). Files under /persistent survive page reloads once saved with beginPersistentSave()
// (see AsyncIo.h); load them at startup with beginPersistentLoad(). Fetch remote files by URL with
// beginFetch().
namespace nt::platform {

enum class FileError : u8 {
    None,
    NotFound,
    AccessDenied,
    AlreadyExists,
    NotEmpty,     // deleting a directory that has entries
    IsDirectory,  // a file operation on a directory
    NotDirectory, // a directory operation on a file
    NoSpace,
    InUse,        // locked or shared by another process
    InvalidPath,
    Other,
};

const char* fileErrorName(FileError error);

enum class FileAccess : u8 { Read, Write, ReadWrite };

enum class FileOpen : u8 {
    Existing,         // fail if the file does not exist
    CreateNew,        // fail if it exists
    CreateOrOpen,     // keep existing contents
    CreateOrTruncate, // empty an existing file
};

enum class SeekOrigin : u8 { Begin, Current, End };

// An open file. Reads and writes are synchronous and unbuffered (one system call each).
class File {
public:
    File() = default;
    ~File() { close(); }
    File(const File&) = delete;
    File& operator=(const File&) = delete;
    File(File&& other) noexcept : m_handle(other.m_handle), m_position(other.m_position) { other.m_handle = nullptr; }
    File& operator=(File&& other) noexcept;

    FileError open(const char* path, FileAccess access, FileOpen mode = FileOpen::Existing);
    void close();
    bool isOpen() const { return m_handle != nullptr; }

    // Return the bytes transferred; short only at the end of the file or on an error.
    u64 read(void* buffer, u64 size);
    u64 write(const void* data, u64 size);
    // At an absolute offset, without moving the file position.
    u64 readAt(void* buffer, u64 size, u64 offset);
    u64 writeAt(const void* data, u64 size, u64 offset);

    bool seek(i64 offset, SeekOrigin origin = SeekOrigin::Begin);
    u64 position() const { return m_position; }
    u64 size() const;
    bool resize(u64 size);
    // Writes OS buffers to the device.
    bool flush();

private:
    void* m_handle = nullptr;
    u64 m_position = 0;
};

// Whole-file helpers.
FileError readFile(const char* path, Array<u8>& out);
FileError readTextFile(const char* path, String& out);
FileError writeFile(const char* path, const void* data, usize size);
// Writes to a temporary file, then renames it over `path`: readers see the old or the new
// contents, never a partial file.
FileError writeFileAtomic(const char* path, const void* data, usize size);

struct FileInfo {
    u64 size = 0;
    bool isDirectory = false;
    i64 modifiedTime = 0; // nanoseconds since 1970-01-01 UTC
};

FileError fileInfo(const char* path, FileInfo& info);
bool fileExists(const char* path);      // a file (not a directory)
bool directoryExists(const char* path);

// Creates the directory and, with `recursive`, any missing parents. An existing directory is not
// an error.
FileError createDirectory(const char* path, bool recursive = true);
FileError deleteFile(const char* path);
// With `recursive`, deletes everything inside first.
FileError deleteDirectory(const char* path, bool recursive = false);
FileError moveFile(const char* from, const char* to, bool replaceExisting = true);
FileError copyFile(const char* from, const char* to, bool replaceExisting = true);

FileError currentDirectory(String& out);
FileError setCurrentDirectory(const char* path);

// --- Directory enumeration -------------------------------------------------------------------

struct DirectoryEntry {
    const char* name = nullptr; // valid until the next call to next()
    bool isDirectory = false;
    u64 size = 0;
    i64 modifiedTime = 0;
};

// Lists one directory's entries (not "." or ".."), in no particular order.
class DirectoryIterator {
public:
    DirectoryIterator() = default;
    ~DirectoryIterator() { close(); }
    DirectoryIterator(const DirectoryIterator&) = delete;
    DirectoryIterator& operator=(const DirectoryIterator&) = delete;

    FileError open(const char* path);
    bool next(DirectoryEntry& entry);
    void close();

private:
    void* m_state = nullptr;
};

// Calls `visit` for every entry under `path` (with `recursive`, depth first), passing its path
// relative to `path`. Return false from `visit` to stop.
using DirectoryVisitor = bool (*)(const char* relativePath, const DirectoryEntry& entry, void* user);
FileError walkDirectory(const char* path, bool recursive, DirectoryVisitor visit, void* user);

// --- Memory-mapped files ---------------------------------------------------------------------

enum class MapAccess : u8 { Read, ReadWrite };

// A file's contents mapped into memory; pages load on first touch. The Web maps the in-memory
// file directly.
class MappedFile {
public:
    MappedFile() = default;
    ~MappedFile() { close(); }
    MappedFile(const MappedFile&) = delete;
    MappedFile& operator=(const MappedFile&) = delete;

    // Maps the whole file (ReadWrite: writes go to the file). An empty file maps as size 0.
    FileError open(const char* path, MapAccess access = MapAccess::Read);
    void close();

    const u8* data() const { return m_data; }
    u8* mutableData() { return m_writable ? m_data : nullptr; }
    u64 size() const { return m_size; }
    bool isOpen() const { return m_file != nullptr || m_data != nullptr; }

private:
    u8* m_data = nullptr;
    u64 m_size = 0;
    void* m_file = nullptr;
    [[maybe_unused]] void* m_mapping = nullptr; // Windows: the file-mapping object
    bool m_writable = false;
};

// --- Known folders ---------------------------------------------------------------------------

enum class KnownFolder : u8 {
    UserData,   // settings and saves, backed up/roamed: %APPDATA%/<app>; the Web: /persistent
    Cache,      // re-creatable data: %LOCALAPPDATA%/<app>/Cache; the Web: /cache
    Temp,       // %TEMP%; the Web: /tmp
    Documents,  // the user's documents; the Web: /persistent/Documents
    Executable, // the folder holding the executable; the Web: /
};

// The name used for the per-application folders (default "Nothonics"). Call before
// knownFolderPath.
void setApplicationName(const char* utf8Name);
// Creates the UserData and Cache folders if they do not exist.
FileError knownFolderPath(KnownFolder folder, String& out);

// --- File watching ---------------------------------------------------------------------------

enum class FileChangeType : u8 { Added, Removed, Modified, Renamed };

struct FileChange {
    FileChangeType type;
    String path;    // relative to the watched directory
    String oldPath; // Renamed: the previous name
};

// Reports changes under a directory (for hot reloading). Poll once per frame. Changes are
// reported as the OS delivers them: one save can produce several Modified events.
class FileWatcher {
public:
    FileWatcher() = default;
    ~FileWatcher() { stop(); }
    FileWatcher(const FileWatcher&) = delete;
    FileWatcher& operator=(const FileWatcher&) = delete;

    FileError start(const char* directory, bool recursive = true);
    void stop();
    bool isWatching() const { return m_state != nullptr; }
    // Appends the changes since the last poll to `out`; returns how many were added.
    u32 poll(Array<FileChange>& out);

private:
    void* m_state = nullptr;
};

} // namespace nt::platform
