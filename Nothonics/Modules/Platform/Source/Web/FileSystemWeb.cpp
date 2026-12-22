// The Web's file system: an in-memory tree (files are Array<u8>), so the synchronous file API works
// on the browser's main thread. /persistent is mirrored to OPFS or IndexedDB on request; remote
// files load with fetch(). Every change goes through here, so watching and mapping are exact.

#include "MemoryFileSystem.h"
#include "WebImports.h"

#include <Nothonics/Platform/AsyncIo.h>
#include <Nothonics/Platform/Path.h>

extern "C" {
NT_WEB_IMPORT(nowUnixMs) double ntJsNowUnixMs();
}

namespace nt::platform {

namespace detail {
FileError deleteContents(const char* path);
}

namespace memfs {

FileSystem& fileSystem() {
    static FileSystem* instance = nullptr;
    if (!instance) {
        instance = newObject<FileSystem>(heapAllocator());
        const char* const roots[] = {"/", "/persistent", "/cache", "/tmp"};
        for (const char* directory : roots) {
            Node* node = newObject<Node>(heapAllocator());
            node->directory = true;
            node->modifiedTime = nowNanoseconds();
            instance->nodes.insert(String(directory), node);
        }
    }
    return *instance;
}

i64 nowNanoseconds() { return static_cast<i64>(ntJsNowUnixMs() * 1e6); }

bool resolve(const char* path, String& out) {
    const StringView view(path);
    const usize root = pathRootLength(view);
    if (root > 1 || (root == 0 && view.size() >= 2 && view[1] == ':')) {
        return false; // drive letters and UNC names do not exist here
    }
    out = pathJoin(fileSystem().currentDirectory, view);
    return out.size() > 0;
}

Node* find(const String& absolutePath) {
    Node** node = fileSystem().nodes.find(absolutePath);
    return node ? *node : nullptr;
}

void retain(Node* node) { ++node->references; }

void release(Node* node) {
    if (--node->references == 0 && node->removed) {
        deleteObject(heapAllocator(), node);
    }
}

void notify(FileChangeType type, const String& absolutePath, const String* oldAbsolutePath) {
    for (Watcher* watcher = fileSystem().watchers; watcher; watcher = watcher->next) {
        const StringView directory = watcher->directory;
        const StringView path = absolutePath;
        const bool inside = path.size() > directory.size() && path.substr(0, directory.size()) == directory &&
                            (directory == "/" || path[directory.size()] == '/');
        if (!inside) {
            continue;
        }
        const StringView relative = path.substr(directory == "/" ? 1 : directory.size() + 1);
        if (!watcher->recursive && pathParent(relative).size() > 0) {
            continue;
        }
        FileChange change{type, String(relative), String()};
        if (oldAbsolutePath) {
            change.oldPath = pathRelative(*oldAbsolutePath, directory);
        }
        watcher->changes.push(nt::move(change));
    }
}

} // namespace memfs

using namespace memfs;

namespace {

struct OpenFile {
    Node* node;
    String path;
    bool writable;
};

OpenFile* openFileOf(void* handle) { return static_cast<OpenFile*>(handle); }

void touch(Node* node, const String& path) {
    node->modifiedTime = nowNanoseconds();
    notify(FileChangeType::Modified, path, nullptr);
}

} // namespace

// --- File ------------------------------------------------------------------------------------

FileError File::open(const char* path, FileAccess access, FileOpen mode) {
    close();
    String absolute;
    if (!resolve(path, absolute)) {
        return FileError::InvalidPath;
    }
    Node* node = find(absolute);
    if (node && node->directory) {
        return FileError::IsDirectory;
    }
    if (node && mode == FileOpen::CreateNew) {
        return FileError::AlreadyExists;
    }
    if (!node) {
        if (mode == FileOpen::Existing) {
            return FileError::NotFound;
        }
        Node* parent = find(String(pathParent(absolute)));
        if (!parent) {
            return FileError::NotFound;
        }
        if (!parent->directory) {
            return FileError::NotDirectory;
        }
        node = newObject<Node>(heapAllocator());
        node->modifiedTime = nowNanoseconds();
        fileSystem().nodes.insert(absolute, node);
        notify(FileChangeType::Added, absolute, nullptr);
    } else if (mode == FileOpen::CreateOrTruncate && node->data.size() > 0) {
        node->data.clear();
        touch(node, absolute);
    }
    retain(node);
    m_handle = newObject<OpenFile>(heapAllocator(), OpenFile{node, nt::move(absolute), access != FileAccess::Read});
    m_position = 0;
    return FileError::None;
}

void File::close() {
    if (OpenFile* file = openFileOf(m_handle)) {
        release(file->node);
        deleteObject(heapAllocator(), file);
        m_handle = nullptr;
    }
}

u64 File::readAt(void* buffer, u64 size, u64 offset) {
    const Array<u8>& data = openFileOf(m_handle)->node->data;
    if (offset >= data.size()) {
        return 0;
    }
    const u64 count = size < data.size() - offset ? size : data.size() - offset;
    __builtin_memcpy(buffer, data.data() + offset, count);
    return count;
}

u64 File::writeAt(const void* source, u64 size, u64 offset) {
    OpenFile* file = openFileOf(m_handle);
    if (!file->writable || offset + size > 0xFFFFFFFFull) {
        return 0;
    }
    Array<u8>& data = file->node->data;
    if (offset + size > data.size()) {
        const u32 old = data.size();
        data.resize(static_cast<u32>(offset + size));
        __builtin_memset(data.data() + old, 0, offset - (old < offset ? old : offset)); // a gap reads as zeros
    }
    __builtin_memcpy(data.data() + offset, source, size);
    touch(file->node, file->path);
    return size;
}

u64 File::read(void* buffer, u64 size) {
    const u64 count = readAt(buffer, size, m_position);
    m_position += count;
    return count;
}

u64 File::write(const void* data, u64 size) {
    const u64 count = writeAt(data, size, m_position);
    m_position += count;
    return count;
}

bool File::seek(i64 offset, SeekOrigin origin) {
    i64 base = origin == SeekOrigin::Current ? static_cast<i64>(m_position)
               : origin == SeekOrigin::End   ? static_cast<i64>(size())
                                             : 0;
    if (base + offset < 0) {
        return false;
    }
    m_position = static_cast<u64>(base + offset);
    return true;
}

u64 File::size() const { return openFileOf(m_handle)->node->data.size(); }

bool File::resize(u64 size) {
    OpenFile* file = openFileOf(m_handle);
    if (!file->writable || size > 0xFFFFFFFFull) {
        return false;
    }
    const u32 old = file->node->data.size();
    file->node->data.resize(static_cast<u32>(size));
    if (size > old) {
        __builtin_memset(file->node->data.data() + old, 0, size - old);
    }
    touch(file->node, file->path);
    return true;
}

bool File::flush() { return true; }

// --- Files and directories -------------------------------------------------------------------

FileError fileInfo(const char* path, FileInfo& info) {
    String absolute;
    if (!resolve(path, absolute)) {
        return FileError::InvalidPath;
    }
    const Node* node = find(absolute);
    if (!node) {
        return FileError::NotFound;
    }
    info.isDirectory = node->directory;
    info.size = node->directory ? 0 : node->data.size();
    info.modifiedTime = node->modifiedTime;
    return FileError::None;
}

FileError createDirectory(const char* path, bool recursive) {
    String absolute;
    if (!resolve(path, absolute)) {
        return FileError::InvalidPath;
    }
    if (const Node* node = find(absolute)) {
        return node->directory ? FileError::None : FileError::AlreadyExists;
    }
    const String parentPath(pathParent(absolute));
    Node* parent = find(parentPath);
    if (!parent) {
        if (!recursive) {
            return FileError::NotFound;
        }
        if (const FileError error = createDirectory(parentPath.cStr(), true); error != FileError::None) {
            return error;
        }
        parent = find(parentPath);
    }
    if (!parent->directory) {
        return FileError::NotDirectory;
    }
    Node* node = newObject<Node>(heapAllocator());
    node->directory = true;
    node->modifiedTime = nowNanoseconds();
    fileSystem().nodes.insert(absolute, node);
    notify(FileChangeType::Added, absolute, nullptr);
    return FileError::None;
}

namespace {

bool hasChildren(const String& directory) {
    for (const auto& entry : fileSystem().nodes) {
        const StringView path = entry.key;
        if (path.size() > directory.size() && pathParent(path) == directory.view()) {
            return true;
        }
    }
    return false;
}

void removeNode(const String& absolute, Node* node) {
    fileSystem().nodes.remove(absolute);
    node->removed = true;
    if (node->references == 0) {
        deleteObject(heapAllocator(), node);
    }
    notify(FileChangeType::Removed, absolute, nullptr);
}

} // namespace

FileError deleteFile(const char* path) {
    String absolute;
    if (!resolve(path, absolute)) {
        return FileError::InvalidPath;
    }
    Node* node = find(absolute);
    if (!node) {
        return FileError::NotFound;
    }
    if (node->directory) {
        return FileError::IsDirectory;
    }
    removeNode(absolute, node);
    return FileError::None;
}

FileError deleteDirectory(const char* path, bool recursive) {
    String absolute;
    if (!resolve(path, absolute)) {
        return FileError::InvalidPath;
    }
    Node* node = find(absolute);
    if (!node) {
        return FileError::NotFound;
    }
    if (!node->directory) {
        return FileError::NotDirectory;
    }
    if (absolute == "/" || absolute == "/persistent" || absolute == "/cache" || absolute == "/tmp") {
        return FileError::AccessDenied;
    }
    if (recursive) {
        if (const FileError error = detail::deleteContents(absolute.cStr()); error != FileError::None) {
            return error;
        }
    } else if (hasChildren(absolute)) {
        return FileError::NotEmpty;
    }
    removeNode(absolute, node);
    return FileError::None;
}

FileError moveFile(const char* from, const char* to, bool replaceExisting) {
    String source, target;
    if (!resolve(from, source) || !resolve(to, target)) {
        return FileError::InvalidPath;
    }
    Node* node = find(source);
    if (!node) {
        return FileError::NotFound;
    }
    if (source == target.view()) {
        return FileError::None;
    }
    if (Node* existing = find(target)) {
        if (!replaceExisting) return FileError::AlreadyExists;
        if (existing->directory || node->directory) return FileError::AccessDenied;
        removeNode(target, existing);
    }
    const Node* parent = find(String(pathParent(target)));
    if (!parent) {
        return FileError::NotFound;
    }
    if (node->directory) {
        // Move the subtree: every path under `source` gets the new prefix.
        Array<String> children;
        for (const auto& entry : fileSystem().nodes) {
            const StringView path = entry.key;
            if (path.size() > source.size() && path.substr(0, source.size()) == source.view() && path[source.size()] == '/') {
                children.push(String(path));
            }
        }
        for (const String& child : children) {
            Node* moved = find(child);
            String newPath(target);
            newPath.append(child.view().substr(source.size()));
            fileSystem().nodes.remove(child);
            fileSystem().nodes.insert(newPath, moved);
        }
    }
    fileSystem().nodes.remove(source);
    fileSystem().nodes.insert(target, node);
    notify(FileChangeType::Renamed, target, &source);
    return FileError::None;
}

FileError copyFile(const char* from, const char* to, bool replaceExisting) {
    String source;
    if (!resolve(from, source)) {
        return FileError::InvalidPath;
    }
    const Node* node = find(source);
    if (!node) {
        return FileError::NotFound;
    }
    if (node->directory) {
        return FileError::IsDirectory;
    }
    File target;
    const FileError error = target.open(to, FileAccess::Write, replaceExisting ? FileOpen::CreateOrTruncate : FileOpen::CreateNew);
    if (error != FileError::None) {
        return error;
    }
    target.write(node->data.data(), node->data.size());
    return FileError::None;
}

FileError currentDirectory(String& out) {
    out = fileSystem().currentDirectory;
    return FileError::None;
}

FileError setCurrentDirectory(const char* path) {
    String absolute;
    if (!resolve(path, absolute)) {
        return FileError::InvalidPath;
    }
    const Node* node = find(absolute);
    if (!node) return FileError::NotFound;
    if (!node->directory) return FileError::NotDirectory;
    fileSystem().currentDirectory = absolute;
    return FileError::None;
}

// --- Directory enumeration -------------------------------------------------------------------

namespace {
struct IteratorState {
    Array<String> names;
    Array<const Node*> nodes;
    u32 next = 0;
};
} // namespace

FileError DirectoryIterator::open(const char* path) {
    close();
    String absolute;
    if (!resolve(path, absolute)) {
        return FileError::InvalidPath;
    }
    const Node* directory = find(absolute);
    if (!directory) return FileError::NotFound;
    if (!directory->directory) return FileError::NotDirectory;
    IteratorState* state = newObject<IteratorState>(heapAllocator());
    for (const auto& entry : fileSystem().nodes) {
        const StringView entryPath = entry.key;
        if (entryPath.size() > absolute.size() && pathParent(entryPath) == absolute.view()) {
            state->names.push(String(pathFileName(entryPath)));
            state->nodes.push(entry.value);
        }
    }
    m_state = state;
    return FileError::None;
}

bool DirectoryIterator::next(DirectoryEntry& entry) {
    auto* state = static_cast<IteratorState*>(m_state);
    if (!state || state->next >= state->names.size()) {
        return false;
    }
    const u32 i = state->next++;
    entry.name = state->names[i].cStr();
    entry.isDirectory = state->nodes[i]->directory;
    entry.size = entry.isDirectory ? 0 : state->nodes[i]->data.size();
    entry.modifiedTime = state->nodes[i]->modifiedTime;
    return true;
}

void DirectoryIterator::close() {
    if (auto* state = static_cast<IteratorState*>(m_state)) {
        deleteObject(heapAllocator(), state);
        m_state = nullptr;
    }
}

// --- Memory mapping: the file's bytes are already in memory -----------------------------------

FileError MappedFile::open(const char* path, MapAccess access) {
    close();
    String absolute;
    if (!resolve(path, absolute)) {
        return FileError::InvalidPath;
    }
    Node* node = find(absolute);
    if (!node) return FileError::NotFound;
    if (node->directory) return FileError::IsDirectory;
    retain(node);
    m_file = node;
    m_writable = access == MapAccess::ReadWrite;
    m_size = node->data.size();
    m_data = m_size ? node->data.data() : nullptr;
    if (m_writable) {
        node->modifiedTime = nowNanoseconds();
    }
    return FileError::None;
}

void MappedFile::close() {
    if (m_file) {
        release(static_cast<Node*>(m_file));
    }
    m_file = nullptr;
    m_data = nullptr;
    m_size = 0;
    m_writable = false;
}

// --- Known folders ---------------------------------------------------------------------------

void setApplicationName(const char*) {} // one application per page: no per-application folders

FileError knownFolderPath(KnownFolder folder, String& out) {
    switch (folder) {
    case KnownFolder::UserData: out = String("/persistent"); return FileError::None;
    case KnownFolder::Cache: out = String("/cache"); return FileError::None;
    case KnownFolder::Temp: out = String("/tmp"); return FileError::None;
    case KnownFolder::Executable: out = String("/"); return FileError::None;
    case KnownFolder::Documents:
        out = String("/persistent/Documents");
        return createDirectory(out.cStr(), true);
    }
    return FileError::InvalidPath;
}

// --- File watching ---------------------------------------------------------------------------

FileError FileWatcher::start(const char* directory, bool recursive) {
    stop();
    String absolute;
    if (!resolve(directory, absolute)) return FileError::InvalidPath;
    const Node* node = find(absolute);
    if (!node) return FileError::NotFound;
    if (!node->directory) return FileError::NotDirectory;
    Watcher* watcher = newObject<Watcher>(heapAllocator());
    watcher->directory = nt::move(absolute);
    watcher->recursive = recursive;
    watcher->next = fileSystem().watchers;
    fileSystem().watchers = watcher;
    m_state = watcher;
    return FileError::None;
}

void FileWatcher::stop() {
    Watcher* watcher = static_cast<Watcher*>(m_state);
    if (!watcher) {
        return;
    }
    for (Watcher** link = &fileSystem().watchers; *link; link = &(*link)->next) {
        if (*link == watcher) {
            *link = watcher->next;
            break;
        }
    }
    deleteObject(heapAllocator(), watcher);
    m_state = nullptr;
}

u32 FileWatcher::poll(Array<FileChange>& out) {
    Watcher* watcher = static_cast<Watcher*>(m_state);
    if (!watcher) {
        return 0;
    }
    const u32 count = watcher->changes.size();
    for (FileChange& change : watcher->changes) {
        out.push(nt::move(change));
    }
    watcher->changes.clear();
    return count;
}

} // namespace nt::platform
