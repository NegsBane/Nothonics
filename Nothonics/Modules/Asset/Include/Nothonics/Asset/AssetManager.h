#pragma once

#include <Nothonics/Asset/Package.h>
#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Core/TypeId.h>
#include <Nothonics/Core/Utility.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Platform/AsyncIo.h>
#include <Nothonics/Platform/Thread.h>

// Loads assets in the background and shares them. Each is loaded once, however often it is asked for, and
// unloaded when nobody holds a handle to it any more.
//
//   AssetManager assets;
//   assets.registerLoader<Image>({.load = &loadImage});
//   assets.mountDirectory("Assets");
//   AssetHandle<Image> rock = assets.load<Image>("Textures/Rock.png");
//   ... every frame: assets.update();
//   if (const Image* image = rock.get()) use(*image);
//
// Files are read without blocking, decoded by jobs, and handed over in update(). Between two updates an
// asset does not change, so handles can be read from any thread then.

namespace nt::asset {

class AssetManager;
template <typename T>
class AssetHandle;

enum class AssetState : u8 {
    Empty,   // no asset: an empty handle, or its manager is gone
    Loading, // for the first time
    Ready,
    Failed,  // see the log
};

enum class LoadPriority : u8 { Low, Normal, High };

namespace detail {

struct AssetType;
struct Load;
struct FileRead;
struct PackagePart;

struct Entry;
struct Dependency {
    Entry* entry = nullptr;
    bool reloads = true; // what uses it is loaded again when it changes
};

// One asset, shared by its handles.
struct Entry {
    AssetManager* manager = nullptr; // null once the manager is gone
    const AssetType* type = nullptr;
    AssetId id;
    String path;
    Atomic<u32> references{0};
    Atomic<AssetState> state{AssetState::Loading};
    void* object = nullptr;
    u32 version = 0;
    u64 bytes = 0;
    Load* load = nullptr;        // in progress
    bool reloadAgain = false;    // changed while it was loading
    u64 unusedSince = 0;         // the update in which the last handle was found gone; 0: in use
    Array<Dependency> dependencies; // referenced
    Array<String> files;         // that it was made from
};

void acquire(Entry* entry);
void release(Entry* entry);

} // namespace detail

// What a loader works with.
class LoadContext {
public:
    StringView path() const;
    Span<const u8> data() const; // the asset's file

    // Another file the asset is made of; the path is relative to the asset's own folder, or with "@" in front to the
    // asset folder (Core/AssetText.h). False if it is not there *yet*: return false from the loader, which runs again, on a new object, when the file has
    // arrived. Asking for several files before returning reads them at the same time.
    bool file(StringView relativePath, Span<const u8>& data);
    bool waiting() const; // for a file: this run is not the last

    // Another asset this one uses, by its path from the asset folder (a "@" in front changes nothing). This asset becomes
    // ready after it, and, if it `reloads`, loads again when the other one changes. If that one fails this one does not:
    // check in `finish`.
    template <typename T>
    AssetHandle<T> require(StringView path, bool reloads = true);
    // From a path as in file() to one from the asset folder.
    String besides(StringView relativePath) const;

    // The mounted directory that the asset's file is in; empty if it came from a package.
    StringView folderOnDisk() const;

    void* user() const; // AssetLoader::user; what it points to is shared with the other jobs
    // For the log; returns false.
    bool fail(const char* format, ...) NT_PRINTF_FORMAT(2, 3);

private:
    friend class AssetManager;
    detail::Entry* requireEntry(StringView path, TypeId type, bool reloads); // with a reference
    AssetManager* m_manager = nullptr;
    detail::Load* m_load = nullptr;
};

template <typename T>
struct AssetLoader {
    // Fills a new T. Runs in a job, with the GPU and other shared state out of reach.
    bool (*load)(T& asset, LoadContext& context) = nullptr;
    // Optional, in update(): what has to happen on the main thread, such as creating GPU resources.
    bool (*finish)(T& asset, void* user) = nullptr;
    // Optional, in update(): before the asset is destroyed. After a failed `finish` too.
    void (*unload)(T& asset, void* user) = nullptr;
    // Optional: the memory it takes, for the budget. Otherwise the size of its file counts.
    u64 (*memoryUse)(const T& asset) = nullptr;
    void* user = nullptr;
};

namespace detail {

struct AssetType {
    using AnyFunction = void (*)();
    TypeId id;
    StringView name;
    void* user = nullptr;
    AnyFunction functions[4] = {}; // load, finish, unload, memoryUse
    void* (*create)() = nullptr;
    void (*destroy)(void*) = nullptr;
    bool (*load)(const AssetType&, void*, LoadContext&) = nullptr;
    bool (*finish)(const AssetType&, void*) = nullptr;
    void (*unload)(const AssetType&, void*) = nullptr;
    u64 (*memoryUse)(const AssetType&, const void*, u64 fileBytes) = nullptr;
};

} // namespace detail

// Keeps an asset loaded. Copying one is cheap; any thread can.
template <typename T>
class AssetHandle {
public:
    AssetHandle() = default;
    AssetHandle(const AssetHandle& other) : m_entry(other.m_entry) {
        if (m_entry) detail::acquire(m_entry);
    }
    AssetHandle(AssetHandle&& other) noexcept : m_entry(other.m_entry) { other.m_entry = nullptr; }
    ~AssetHandle() { reset(); }
    AssetHandle& operator=(const AssetHandle& other) {
        if (this != &other) {
            AssetHandle copy(other);
            swap(m_entry, copy.m_entry);
        }
        return *this;
    }
    AssetHandle& operator=(AssetHandle&& other) noexcept {
        swap(m_entry, other.m_entry);
        return *this;
    }
    void reset() {
        if (m_entry) detail::release(m_entry);
        m_entry = nullptr;
    }

    // Null until it is ready. Ask again every frame instead of keeping the pointer: reloading replaces the object.
    const T* get() const { return m_entry ? static_cast<const T*>(m_entry->object) : nullptr; }
    AssetState state() const { return m_entry ? m_entry->state.load(MemoryOrder::Acquire) : AssetState::Empty; }
    bool ready() const { return state() == AssetState::Ready; }
    u32 version() const { return m_entry ? m_entry->version : 0; } // goes up each time it is loaded
    AssetId id() const { return m_entry ? m_entry->id : AssetId{}; }
    StringView path() const { return m_entry ? m_entry->path.view() : StringView(); }

    explicit operator bool() const { return m_entry != nullptr; }
    friend bool operator==(const AssetHandle& a, const AssetHandle& b) { return a.m_entry == b.m_entry; }

private:
    friend class AssetManager;
    friend class LoadContext;
    explicit AssetHandle(detail::Entry* referenced) : m_entry(referenced) {} // takes over a reference
    detail::Entry* m_entry = nullptr;
};

struct AssetManagerDesc {
    // Watches the mounted directories, and loads assets again when their files change.
    bool hotReload = false;
    u32 maxReads = 32;          // files being read at the same time
    f64 finishSeconds = 0.002;  // time per update for `finish` functions; one runs in any case
    // Assets without handles stay loaded, in case they are wanted again, until all assets together take
    // more than this. 0: they are unloaded at the next update.
    u64 memoryBudget = 0;
    // Parts of packages (see Package.h) are kept for the next assets from them, until they take more than this.
    u64 partMemory = 32ull << 20;
};

// Of parts of packages, since the last time nothing was missing: for a loading screen.
struct DownloadProgress {
    u64 received = 0, wanted = 0; // bytes
    bool finished() const { return received >= wanted; }
};

class AssetManager {
public:
    explicit AssetManager(const AssetManagerDesc& desc = {}) : m_desc(desc) {}
    ~AssetManager() { shutdown(); }
    AssetManager(const AssetManager&) = delete;
    AssetManager& operator=(const AssetManager&) = delete;
    // Unloads everything. Handles that are left become empty.
    void shutdown();

    // Where files come from. The latest mount is asked first, so patches and mods can replace files. On the
    // Web, directories and packages that are not in the in-memory file system are fetched relative to the page.
    bool mountDirectory(StringView directory);
    bool mountPackage(StringView path); // on the Web true while it is still loading
    bool mountPackage(Array<u8>&& data);

    // Before the first load of a T.
    template <typename T>
    void registerLoader(const AssetLoader<T>& loader);
    template <typename T>
    bool hasLoader() const { return knowsType(typeIdOf<T>()); } // for parts of a game that share a kind of asset

    // Never waits; the handle can be used at once. Empty if the path leads out of the asset folder. Any thread.
    template <typename T>
    AssetHandle<T> load(StringView path, LoadPriority priority = LoadPriority::Normal) {
        return AssetHandle<T>(request(path, typeIdOf<T>(), priority));
    }
    // By an id from saved data. Works for paths that are known: from packages, scan() and earlier loads.
    template <typename T>
    AssetHandle<T> load(AssetId id, LoadPriority priority = LoadPriority::Normal) {
        return load<T>(findPath(id).view(), priority);
    }
    // Learns the paths of all files in the mounted directories. Not for the Web, where they cannot be listed.
    void scan();
    String findPath(AssetId id) const; // empty if it is not known

    // Once per frame on the main thread.
    void update();
    // Packages in parts: downloads all that is in a folder of theirs, for later: the next level. Browsers keep it, and
    // loading it then does not wait for the network. Everything else goes first.
    void prefetch(StringView folder);
    DownloadProgress downloads() const { return m_progress; }
    // Updates until everything is loaded: for tools and loading screens without animation. False if it takes
    // longer than `timeoutSeconds`. On the Web fetches cannot finish while this waits.
    bool finishLoading(f64 timeoutSeconds = 60.0);
    // Loads an asset again, as if its file had changed.
    void reload(StringView path);

    u32 loadingCount() const { return m_loads.size() + m_queuedCount.load(MemoryOrder::Acquire); }
    u32 assetCount() const;
    u64 memoryUsed() const { return m_memoryUsed; }

private:
    friend class LoadContext;
    friend void detail::release(detail::Entry* entry);

    struct Mount {
        String directory; // or a package:
        Package package;
        platform::AsyncLoad* download = nullptr;
        bool isPackage = false;
        bool remote = false; // the Web: a directory on the server
        u32 tries = 0;       // of the download
        Instant retryAt;
        Array<detail::PackagePart*> parts;
        platform::FileWatcher watcher;
    };
    struct Change {
        String path;
        Instant at;
    };

    void addType(const detail::AssetType& type);
    bool knowsType(TypeId type) const;
    detail::Entry* request(StringView path, TypeId type, LoadPriority priority); // with a reference
    void startLoad(detail::Entry* entry, LoadPriority priority);
    void remember(StringView path);
    void learnPackage(const Package& package);
    bool advance(detail::Load& load);
    bool advanceFiles(detail::Load& load);
    bool advanceFile(detail::FileRead& read);
    void complete(detail::Load& load);
    void fail(detail::Load& load);
    void endLoad(detail::Load& load);
    void reloadUsers(detail::Entry* entry);
    void updateMounts();
    void updateParts();
    detail::PackagePart* usePart(Mount& mount, u32 part); // adds a user
    void downloadPart(Mount& mount, u32 part);
    void releasePart(detail::FileRead& read);
    void updateChanges();
    void collect();
    void destroyObject(const detail::AssetType& type, void* object);
    static void runLoader(void* load);

    AssetManagerDesc m_desc;
    Array<Mount*> m_mounts;
    Array<detail::Load*> m_loads;
    Array<Change> m_changes;
    jobs::Counter m_jobs;
    u32 m_reads = 0;
    u64 m_partBytes = 0;
    DownloadProgress m_progress;
    Array<String> m_prefetches; // of packages whose index has not arrived yet
    u64 m_updates = 0;
    u64 m_memoryUsed = 0;
    Atomic<bool> m_released{false};
    Atomic<u32> m_queuedCount{0};

    mutable platform::Mutex m_lock; // for the members below
    Array<detail::AssetType*> m_types;
    HashMap<u64, detail::Entry*> m_entries; // by path and type
    HashMap<u64, String> m_paths;           // by id
    Array<detail::Load*> m_queued;          // for m_loads
};

// --- Implementation --------------------------------------------------------------------------------

template <typename T>
AssetHandle<T> LoadContext::require(StringView path, bool reloads) {
    return AssetHandle<T>(requireEntry(path, typeIdOf<T>(), reloads));
}

template <typename T>
void AssetManager::registerLoader(const AssetLoader<T>& loader) {
    using detail::AssetType;
    using AnyFunction = AssetType::AnyFunction;
    AssetType type;
    type.id = typeIdOf<T>();
    type.name = typeName<T>();
    type.user = loader.user;
    type.functions[0] = reinterpret_cast<AnyFunction>(loader.load);
    type.functions[1] = reinterpret_cast<AnyFunction>(loader.finish);
    type.functions[2] = reinterpret_cast<AnyFunction>(loader.unload);
    type.functions[3] = reinterpret_cast<AnyFunction>(loader.memoryUse);
    type.create = []() -> void* { return newObject<T>(heapAllocator()); };
    type.destroy = [](void* object) { deleteObject(heapAllocator(), static_cast<T*>(object)); };
    type.load = [](const AssetType& t, void* object, LoadContext& context) {
        return reinterpret_cast<bool (*)(T&, LoadContext&)>(t.functions[0])(*static_cast<T*>(object), context);
    };
    type.finish = [](const AssetType& t, void* object) {
        return !t.functions[1] || reinterpret_cast<bool (*)(T&, void*)>(t.functions[1])(*static_cast<T*>(object), t.user);
    };
    type.unload = [](const AssetType& t, void* object) {
        if (t.functions[2]) reinterpret_cast<void (*)(T&, void*)>(t.functions[2])(*static_cast<T*>(object), t.user);
    };
    type.memoryUse = [](const AssetType& t, const void* object, u64 fileBytes) {
        return t.functions[3] ? reinterpret_cast<u64 (*)(const T&)>(t.functions[3])(*static_cast<const T*>(object)) : sizeof(T) + fileBytes;
    };
    addType(type);
}

} // namespace nt::asset
