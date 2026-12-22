#pragma once

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Platform/FileSystem.h>

// The Web's in-memory file system (shared by the file, async and storage code).
namespace nt::platform::memfs {

struct Node {
    bool directory = false;
    bool removed = false; // deleted while open: freed when the last handle closes
    u32 references = 0;
    i64 modifiedTime = 0;
    Array<u8> data;
};

struct Watcher {
    String directory;
    bool recursive = false;
    Array<FileChange> changes;
    Watcher* next = nullptr;
};

struct FileSystem {
    HashMap<String, Node*> nodes; // normalized absolute path -> node
    String currentDirectory{"/"};
    Watcher* watchers = nullptr;
};

FileSystem& fileSystem();
i64 nowNanoseconds();
// Resolves a path against the current directory; false for paths that cannot exist here.
bool resolve(const char* path, String& out);
Node* find(const String& absolutePath);
void retain(Node* node);
void release(Node* node);
void notify(FileChangeType type, const String& absolutePath, const String* oldAbsolutePath);

} // namespace nt::platform::memfs
