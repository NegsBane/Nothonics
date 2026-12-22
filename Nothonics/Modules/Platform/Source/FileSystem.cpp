// Platform-independent parts of the file system API, built on the per-platform primitives.

#include <Nothonics/Core/Format.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Platform/AsyncIo.h>
#include <Nothonics/Platform/Path.h>

namespace nt::platform {

const char* fileErrorName(FileError error) {
    switch (error) {
    case FileError::None: return "no error";
    case FileError::NotFound: return "not found";
    case FileError::AccessDenied: return "access denied";
    case FileError::AlreadyExists: return "already exists";
    case FileError::NotEmpty: return "directory not empty";
    case FileError::IsDirectory: return "is a directory";
    case FileError::NotDirectory: return "not a directory";
    case FileError::NoSpace: return "no space left";
    case FileError::InUse: return "in use";
    case FileError::InvalidPath: return "invalid path";
    case FileError::Other: return "error";
    }
    return "error";
}

File& File::operator=(File&& other) noexcept {
    if (this != &other) {
        close();
        m_handle = other.m_handle;
        m_position = other.m_position;
        other.m_handle = nullptr;
    }
    return *this;
}

FileError readFile(const char* path, Array<u8>& out) {
    File file;
    if (const FileError error = file.open(path, FileAccess::Read); error != FileError::None) {
        return error;
    }
    const u64 size = file.size();
    out.resize(static_cast<u32>(size));
    if (file.readAt(out.data(), size, 0) != size) {
        return FileError::Other;
    }
    return FileError::None;
}

FileError readTextFile(const char* path, String& out) {
    Array<u8> bytes;
    if (const FileError error = readFile(path, bytes); error != FileError::None) {
        return error;
    }
    out.clear();
    out.append(StringView(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
    return FileError::None;
}

FileError writeFile(const char* path, const void* data, usize size) {
    File file;
    if (const FileError error = file.open(path, FileAccess::Write, FileOpen::CreateOrTruncate); error != FileError::None) {
        return error;
    }
    return file.write(data, size) == size ? FileError::None : FileError::NoSpace;
}

FileError writeFileAtomic(const char* path, const void* data, usize size) {
    String temporary(path);
    temporary.appendFormat(".tmp%llx", static_cast<unsigned long long>(Instant::now().nanoseconds));
    {
        File file;
        if (const FileError error = file.open(temporary.cStr(), FileAccess::Write, FileOpen::CreateNew);
            error != FileError::None) {
            return error;
        }
        if (file.write(data, size) != size || !file.flush()) {
            file.close();
            deleteFile(temporary.cStr());
            return FileError::NoSpace;
        }
    }
    const FileError error = moveFile(temporary.cStr(), path, true);
    if (error != FileError::None) {
        deleteFile(temporary.cStr());
    }
    return error;
}

bool fileExists(const char* path) {
    FileInfo info;
    return fileInfo(path, info) == FileError::None && !info.isDirectory;
}

bool directoryExists(const char* path) {
    FileInfo info;
    return fileInfo(path, info) == FileError::None && info.isDirectory;
}

namespace {

// Depth-first walk; `relative` holds the path from the walk's root.
FileError walk(const String& root, const String& relative, bool recursive, DirectoryVisitor visit, void* user, bool& stop) {
    const String directory = relative.size() ? pathJoin(root, relative) : String(root);
    DirectoryIterator iterator;
    if (const FileError error = iterator.open(directory.cStr()); error != FileError::None) {
        return error;
    }
    Array<String> subdirectories;
    DirectoryEntry entry;
    while (!stop && iterator.next(entry)) {
        String entryPath = relative.size() ? pathJoin(relative, entry.name) : String(entry.name);
        if (!visit(entryPath.cStr(), entry, user)) {
            stop = true;
            break;
        }
        if (recursive && entry.isDirectory) {
            subdirectories.push(nt::move(entryPath));
        }
    }
    iterator.close();
    for (const String& subdirectory : subdirectories) {
        if (stop) {
            break;
        }
        walk(root, subdirectory, recursive, visit, user, stop);
    }
    return FileError::None;
}

} // namespace

FileError walkDirectory(const char* path, bool recursive, DirectoryVisitor visit, void* user) {
    bool stop = false;
    return walk(String(path), String(), recursive, visit, user, stop);
}

namespace detail {

// Deletes everything inside `path`, deepest first (shared by the platform deleteDirectory).
FileError deleteContents(const char* path) {
    DirectoryIterator iterator;
    if (const FileError error = iterator.open(path); error != FileError::None) {
        return error;
    }
    Array<String> files;
    Array<String> directories;
    DirectoryEntry entry;
    while (iterator.next(entry)) {
        (entry.isDirectory ? directories : files).push(pathJoin(path, entry.name));
    }
    iterator.close();
    for (const String& file : files) {
        if (const FileError error = deleteFile(file.cStr()); error != FileError::None) {
            return error;
        }
    }
    for (const String& directory : directories) {
        if (const FileError error = deleteDirectory(directory.cStr(), true); error != FileError::None) {
            return error;
        }
    }
    return FileError::None;
}

} // namespace detail

} // namespace nt::platform
