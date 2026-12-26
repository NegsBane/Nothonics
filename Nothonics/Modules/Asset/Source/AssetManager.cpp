#include <Nothonics/Asset/AssetManager.h>
#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Platform/Path.h>

namespace nt::asset {

using platform::AsyncStatus;
using platform::FileError;
using platform::MutexGuard;

namespace {

constexpr const char* kLog = "Asset";
// Programs save a file in several steps: a change counts once it has been quiet for this long.
constexpr f64 kQuietSeconds = 0.1;
// Downloads can fail for a moment: they are tried again after 0.5, 1 and 2 seconds.
constexpr u32 kTries = 4;
f64 waitAfter(u32 tries) { return 0.25 * static_cast<f64>(1u << tries); }

u64 entryKey(AssetId id, TypeId type) { return hashCombine(id.value, type.value); }

} // namespace

namespace detail {

struct FileRead {
    enum class State : u8 { Queued, Reading, Done, Failed };
    static constexpr u32 kNotAsked = 0xFFFFFFFFu;
    String path;
    State state = State::Queued;
    u32 mount = kNotAsked; // the mounts below this number have not been asked yet
    platform::AsyncLoad* io = nullptr;
    const Package* package = nullptr; // unpacked by the job
    u32 packageIndex = 0;
    PackagePart* part = nullptr; // where it is in there; used
    String folder;               // the mounted directory that has it
    Array<u8> data;
};

struct PackagePart {
    enum class State : u8 { Missing, Loading, Ready, Failed };
    State state = State::Missing;
    platform::AsyncLoad* io = nullptr;
    Array<u8> data;
    u32 users = 0;
    u32 tries = 0;
    u64 lastUse = 0;
    Instant retryAt;
    bool prefetch = false; // wanted for later
    bool counted = false;  // in the progress
};

struct Load {
    enum class Stage : u8 { Files, Loader, Dependencies };
    Entry* entry = nullptr;
    LoadPriority priority = LoadPriority::Normal;
    Stage stage = Stage::Files;
    Array<FileRead*> files; // the asset's own first
    LoadContext context;
    Array<detail::Dependency> dependencies; // referenced
    // Written by the job, until `done`:
    Atomic<bool> done{false};
    bool ok = false;
    void* object = nullptr;
    Array<String> wanted; // files to read before the loader can run again
    String error;
};

void acquire(Entry* entry) { entry->references.fetchAdd(1u); }

void release(Entry* entry) {
    AssetManager* const manager = entry->manager; // the entry can be gone after the last reference
    if (entry->references.fetchSub(1u) != 1) return;
    if (manager) manager->m_released.store(true);
    else deleteObject(heapAllocator(), entry);
}

} // namespace detail

using detail::AssetType;
using detail::Entry;
using detail::FileRead;
using detail::Load;

// --- LoadContext -----------------------------------------------------------------------------------

StringView LoadContext::path() const { return m_load->entry->path.view(); }
Span<const u8> LoadContext::data() const { return m_load->files[0]->data.span(); }

StringView LoadContext::folderOnDisk() const { return m_load->files[0]->folder.view(); }

void* LoadContext::user() const { return m_load->entry->type->user; }
bool LoadContext::waiting() const { return !m_load->wanted.empty(); }

String LoadContext::besides(StringView relativePath) const {
    if (relativePath.startsWith("@")) return String(relativePath.substr(1));
    return platform::pathJoin(platform::pathParent(path()), relativePath);
}

bool LoadContext::file(StringView relativePath, Span<const u8>& data) {
    const String wanted = assetPath(besides(relativePath).view());
    if (wanted.empty()) return fail("'%.*s' leads out of the asset folder", static_cast<int>(relativePath.size()), relativePath.data());
    for (const FileRead* read : m_load->files) {
        if (read->path != wanted) continue;
        if (read->state != FileRead::State::Done) return fail("'%s' cannot be read", wanted.cStr());
        data = read->data.span();
        return true;
    }
    for (const String& w : m_load->wanted) {
        if (w == wanted) return false;
    }
    m_load->wanted.push(wanted);
    return false;
}

Entry* LoadContext::requireEntry(StringView path, TypeId type, bool reloads) {
    if (path.startsWith("@")) path = path.substr(1);
    Entry* entry = m_manager->request(path, type, m_load->priority);
    if (!entry) {
        NT_LOG_WARNING(kLog, "'%s' uses '%.*s', which cannot be an asset", m_load->entry->path.cStr(), static_cast<int>(path.size()), path.data());
        return nullptr;
    }
    for (detail::Dependency& d : m_load->dependencies) {
        if (d.entry != entry) continue;
        d.reloads = d.reloads || reloads;
        return entry;
    }
    detail::acquire(entry); // one more, for the list
    m_load->dependencies.push({entry, reloads});
    return entry;
}

bool LoadContext::fail(const char* format, ...) {
    __builtin_va_list arguments;
    __builtin_va_start(arguments, format);
    m_load->error.clear();
    m_load->error.appendFormatV(format, arguments);
    __builtin_va_end(arguments);
    return false;
}

// --- Setup -----------------------------------------------------------------------------------------

void AssetManager::addType(const AssetType& type) {
    NT_ASSERT(type.functions[0], "An asset loader needs a load function");
    MutexGuard guard(m_lock);
    for (AssetType* known : m_types) {
        NT_ASSERT(known->id != type.id, "This asset type has a loader already");
        if (known->id == type.id) return;
    }
    m_types.push(newObject<AssetType>(heapAllocator(), type));
}

bool AssetManager::knowsType(TypeId type) const {
    MutexGuard guard(m_lock);
    for (const AssetType* known : m_types) {
        if (known->id == type) return true;
    }
    return false;
}

bool AssetManager::mountDirectory(StringView directory) {
    const String normal = platform::pathNormalize(directory);
    for (const Mount* const there : m_mounts) { // several may ask for the same one
        if (!there->isPackage && there->directory == normal) return true;
    }
    Mount* mount = newObject<Mount>(heapAllocator());
    mount->directory = platform::pathNormalize(directory);
#if !NT_PLATFORM_WEB
    if (!platform::directoryExists(mount->directory.empty() ? "." : mount->directory.cStr())) {
        NT_LOG_ERROR(kLog, "There is no asset folder '%s'", mount->directory.cStr());
        deleteObject(heapAllocator(), mount);
        return false;
    }
#endif
    mount->remote = mount->directory.empty() || !platform::directoryExists(mount->directory.cStr()); // the page's own folder, or one below it
    if (m_desc.hotReload && platform::directoryExists(mount->directory.cStr()) && mount->watcher.start(mount->directory.cStr()) != FileError::None) {
        NT_LOG_WARNING(kLog, "Changes in '%s' will not be noticed", mount->directory.cStr());
    }
    m_mounts.push(mount);
    return true;
}

bool AssetManager::mountPackage(StringView path) {
    for (const Mount* const there : m_mounts) {
        if (there->isPackage && !there->directory.empty() && there->directory.view() == path) return true;
    }
    Mount* mount = newObject<Mount>(heapAllocator());
    mount->isPackage = true;
    mount->directory = String(path);
#if NT_PLATFORM_WEB
    if (!platform::fileExists(mount->directory.cStr())) {
        mount->download = newObject<platform::AsyncLoad>(heapAllocator());
        mount->download->begin(mount->directory.cStr(), platform::FetchCache::Check);
        m_mounts.push(mount);
        return true;
    }
#endif
    String error;
    if (!mount->package.open(mount->directory.cStr(), &error)) {
        NT_LOG_ERROR(kLog, "Package '%s': %s", mount->directory.cStr(), error.cStr());
        deleteObject(heapAllocator(), mount);
        return false;
    }
    learnPackage(mount->package);
    m_mounts.push(mount);
    return true;
}

bool AssetManager::mountPackage(Array<u8>&& data) {
    Mount* mount = newObject<Mount>(heapAllocator());
    mount->isPackage = true;
    String error;
    if (!mount->package.open(move(data), &error)) {
        NT_LOG_ERROR(kLog, "Package in memory: %s", error.cStr());
        deleteObject(heapAllocator(), mount);
        return false;
    }
    learnPackage(mount->package);
    m_mounts.push(mount);
    return true;
}

void AssetManager::learnPackage(const Package& package) {
    MutexGuard guard(m_lock);
    for (u32 i = 0; i < package.count(); ++i) m_paths.emplace(package.id(i).value, String(package.name(i)));
}

void AssetManager::remember(StringView path) {
    const String normal = assetPath(path);
    const AssetId id = assetId(path);
    if (!id.valid()) return;
    const auto known = m_paths.emplace(id.value, normal);
    if (!known.inserted && *known.value != normal) NT_LOG_ERROR(kLog, "'%s' and '%s' have the same asset id: rename one", normal.cStr(), known.value->cStr());
}

void AssetManager::scan() {
    for (const Mount* mount : m_mounts) {
        if (mount->isPackage) continue;
        platform::walkDirectory(
            mount->directory.empty() ? "." : mount->directory.cStr(), true,
            [](const char* relativePath, const platform::DirectoryEntry& entry, void* user) {
                AssetManager& self = *static_cast<AssetManager*>(user);
                MutexGuard guard(self.m_lock);
                if (!entry.isDirectory) self.remember(relativePath);
                return true;
            },
            this);
    }
}

String AssetManager::findPath(AssetId id) const {
    MutexGuard guard(m_lock);
    const String* path = m_paths.find(id.value);
    return path ? *path : String();
}

u32 AssetManager::assetCount() const {
    MutexGuard guard(m_lock);
    return m_entries.size();
}

void AssetManager::shutdown() {
    jobs::waitForCounter(m_jobs);
    // Loaders that ran just now can have asked for more; none run after this.
    for (Load* load : m_queued) m_loads.push(load);
    m_queued.clear();
    m_queuedCount.store(0u);
    while (!m_loads.empty()) {
        m_loads.back()->entry->reloadAgain = false;
        endLoad(*m_loads.back());
    }

    // Destroying one asset releases others, which must not be deleted while the map still holds them.
    Array<Entry*> entries;
    for (auto& e : m_entries) entries.push(e.value);
    m_entries.clear();
    for (Entry* entry : entries) {
        if (entry->object) destroyObject(*entry->type, entry->object);
        entry->object = nullptr;
        entry->state.store(AssetState::Empty);
        for (const detail::Dependency& d : entry->dependencies) detail::release(d.entry);
        entry->dependencies.clear();
    }
    for (Entry* entry : entries) {
        detail::acquire(entry);
        entry->manager = nullptr;
        entry->type = nullptr;
        detail::release(entry); // handles that are left delete it later
    }
    for (AssetType* type : m_types) deleteObject(heapAllocator(), type);
    for (Mount* mount : m_mounts) {
        if (mount->download) deleteObject(heapAllocator(), mount->download);
        for (detail::PackagePart* part : mount->parts) {
            if (part && part->io) deleteObject(heapAllocator(), part->io);
            if (part) deleteObject(heapAllocator(), part);
        }
        deleteObject(heapAllocator(), mount);
    }
    m_types.clear();
    m_mounts.clear();
    m_paths.clear();
    m_changes.clear();
    m_memoryUsed = 0;
    m_partBytes = 0;
    m_progress = {};
    m_prefetches.clear();
}

// --- Loading ---------------------------------------------------------------------------------------

Entry* AssetManager::request(StringView path, TypeId type, LoadPriority priority) {
    const String normal = assetPath(path);
    const AssetId id = assetId(path);
    if (!id.valid()) {
        if (!path.empty()) NT_LOG_ERROR(kLog, "'%.*s' is not a path in the asset folder", static_cast<int>(path.size()), path.data());
        return nullptr;
    }
    MutexGuard guard(m_lock);
    const u64 key = entryKey(id, type);
    // The reference is taken under the lock, so that collect() cannot remove the asset in between.
    if (Entry** known = m_entries.find(key)) {
        detail::acquire(*known);
        return *known;
    }
    const AssetType* loader = nullptr;
    for (const AssetType* t : m_types) {
        if (t->id == type) loader = t;
    }
    if (!loader) {
        NT_LOG_ERROR(kLog, "'%s': there is no loader for this type of asset", normal.cStr());
        return nullptr;
    }
    remember(normal.view());
    Entry* entry = newObject<Entry>(heapAllocator());
    entry->manager = this;
    entry->type = loader;
    entry->id = id;
    entry->path = normal;
    detail::acquire(entry);
    m_entries.set(key, entry);
    startLoad(entry, priority);
    return entry;
}

// With m_lock held.
void AssetManager::startLoad(Entry* entry, LoadPriority priority) {
    Load* load = newObject<Load>(heapAllocator());
    load->entry = entry;
    load->priority = priority;
    load->context.m_manager = this;
    load->context.m_load = load;
    FileRead* own = newObject<FileRead>(heapAllocator());
    own->path = entry->path;
    load->files.push(own);
    entry->load = load;
    m_queued.push(load);
    m_queuedCount.fetchAdd(1u);
}

void AssetManager::reload(StringView path) {
    const String normal = assetPath(path);
    MutexGuard guard(m_lock);
    for (auto& e : m_entries) {
        Entry* entry = e.value;
        bool uses = entry->path == normal;
        for (const String& file : entry->files) uses |= file == normal;
        if (entry->load) {
            // What it has read may be the old contents.
            for (const FileRead* read : entry->load->files) uses |= read->path == normal;
            entry->reloadAgain |= uses;
        } else if (uses) {
            startLoad(entry, LoadPriority::High);
        }
    }
}

void AssetManager::reloadUsers(Entry* changed) {
    MutexGuard guard(m_lock);
    for (auto& e : m_entries) {
        Entry* entry = e.value;
        if (entry->load) continue; // it will find the new object
        bool uses = false;
        for (const detail::Dependency& dependency : entry->dependencies) uses |= dependency.entry == changed && dependency.reloads;
        if (uses) startLoad(entry, LoadPriority::High);
    }
}

// True when the file is there, or in none of the mounts.
bool AssetManager::advanceFile(FileRead& read) {
    if (read.part && read.state == FileRead::State::Reading) {
        using PartState = detail::PackagePart::State;
        if (read.part->state == PartState::Ready) read.state = FileRead::State::Done;
        else if (read.part->state == PartState::Failed) read.state = FileRead::State::Failed;
        else return false;
        return true;
    }
    if (read.state == FileRead::State::Reading) {
        if (!read.io->operation().finished()) return false;
        --m_reads;
        read.state = FileRead::State::Queued; // for the next mount
        if (read.io->status() == AsyncStatus::Completed) {
            read.data = move(read.io->data());
            read.state = FileRead::State::Done;
        }
        deleteObject(heapAllocator(), read.io);
        read.io = nullptr;
    }
    if (read.state != FileRead::State::Queued) return true;
    if (read.mount == FileRead::kNotAsked) read.mount = m_mounts.size();
    while (read.mount > 0) {
        Mount& mount = *m_mounts[read.mount - 1];
        if (mount.download || (!mount.isPackage && m_reads >= m_desc.maxReads)) return false;
        --read.mount;
        if (mount.isPackage) {
            const u32 index = mount.package.find(assetId(read.path.view()));
            if (index == Package::kNotFound) continue;
            read.package = &mount.package;
            read.packageIndex = index;
            if (mount.package.partCount() > 0) {
                read.part = usePart(mount, mount.package.partOf(index));
                read.state = FileRead::State::Reading;
                return advanceFile(read);
            }
            read.state = FileRead::State::Done;
            return true;
        }
        const String path = platform::pathJoin(mount.directory.view(), read.path.view());
#if NT_PLATFORM_WEB
        if (!mount.remote && !platform::fileExists(path.cStr())) continue; // AsyncLoad would fetch it
#endif
        read.io = newObject<platform::AsyncLoad>(heapAllocator());
        if (read.io->begin(path.cStr())) {
            read.state = FileRead::State::Reading;
            read.folder = mount.directory;
            ++m_reads;
            return false;
        }
        deleteObject(heapAllocator(), read.io);
        read.io = nullptr;
    }
    read.state = FileRead::State::Failed;
    return true;
}

bool AssetManager::advanceFiles(Load& load) {
    bool finished = true;
    for (FileRead* read : load.files) finished &= advanceFile(*read);
    return finished;
}

void AssetManager::runLoader(void* data) {
    Load& load = *static_cast<Load*>(data);
    const AssetType& type = *load.entry->type;
    load.ok = true;
    for (FileRead* read : load.files) {
        if (!read->package) continue;
        const bool ok = read->part ? read->package->read(read->packageIndex, read->part->data.span(), read->data) : read->package->read(read->packageIndex, read->data);
        if (!ok) {
            load.ok = false;
            load.error = "the package is damaged";
        }
        read->package = nullptr;
    }
    if (load.ok) {
        load.object = type.create();
        load.ok = type.load(type, load.object, load.context) && load.wanted.empty();
    }
    load.done.store(true, MemoryOrder::Release);
}

namespace {

// Is `target` among the things that `entry` waits for?
bool waitsFor(const Entry* entry, const Entry* target, Array<const Entry*>& seen) {
    if (!entry->load || entry->load->stage != Load::Stage::Dependencies) return false;
    for (const detail::Dependency& d : entry->load->dependencies) {
        const Entry* const dependency = d.entry;
        if (dependency == target) return true;
        bool known = false;
        for (const Entry* s : seen) known |= s == dependency;
        if (known) continue;
        seen.push(dependency);
        if (waitsFor(dependency, target, seen)) return true;
    }
    return false;
}

} // namespace

// True when the load can be completed (or has failed).
bool AssetManager::advance(Load& load) {
    if (load.stage == Load::Stage::Files) {
        if (!advanceFiles(load)) return false;
        if (load.files[0]->state == FileRead::State::Failed) {
            load.error = "the file cannot be read";
            load.ok = false;
            return true;
        }
        load.stage = Load::Stage::Loader;
        load.done.store(false);
        if (jobs::isInitialized()) jobs::submit({&runLoader, &load, "load asset", jobs::Priority::Low}, &m_jobs);
        else runLoader(&load);
    }
    if (load.stage == Load::Stage::Loader) {
        if (!load.done.load(MemoryOrder::Acquire)) return false;
        for (FileRead* read : load.files) releasePart(*read);
        if (!load.wanted.empty()) {
            if (load.object) load.entry->type->destroy(load.object); // `finish` has not seen it: no unload
            load.object = nullptr;
            load.error.clear();
            for (String& path : load.wanted) {
                FileRead* read = newObject<FileRead>(heapAllocator());
                read->path = move(path);
                load.files.push(read);
            }
            load.wanted.clear();
            load.stage = Load::Stage::Files;
            return false;
        }
        if (!load.ok) return true;
        load.stage = Load::Stage::Dependencies;
    }
    for (const detail::Dependency& d : load.dependencies) {
        const Entry* const dependency = d.entry;
        if (dependency->state.load(MemoryOrder::Acquire) != AssetState::Loading) continue;
        Array<const Entry*> seen;
        if (dependency == load.entry || waitsFor(dependency, load.entry, seen)) {
            load.error = String::format("it and '%s' need each other", dependency->path.cStr());
            load.ok = false;
            return true;
        }
        return false;
    }
    return true;
}

void AssetManager::destroyObject(const AssetType& type, void* object) {
    type.unload(type, object);
    type.destroy(object);
}

void AssetManager::complete(Load& load) {
    Entry* const entry = load.entry;
    const AssetType& type = *entry->type;
    if (load.ok && !type.finish(type, load.object)) {
        type.unload(type, load.object);
        load.ok = false;
        if (load.error.empty()) load.error = "its last step failed";
    }
    if (!load.ok) {
        fail(load);
        return;
    }
    void* const old = entry->object;
    const bool replaces = entry->state.load() != AssetState::Loading; // an older object, or a failure
    entry->object = load.object;
    load.object = nullptr;
    ++entry->version;
    u64 fileBytes = 0;
    entry->files.clear();
    for (const FileRead* read : load.files) {
        fileBytes += read->data.size();
        entry->files.push(read->path);
    }
    m_memoryUsed -= entry->bytes;
    entry->bytes = type.memoryUse(type, entry->object, fileBytes);
    m_memoryUsed += entry->bytes;
    swap(entry->dependencies, load.dependencies); // endLoad releases the old ones
    entry->state.store(AssetState::Ready, MemoryOrder::Release);
    if (old) destroyObject(type, old);
    endLoad(load);
    if (replaces) reloadUsers(entry);
}

void AssetManager::fail(Load& load) {
    Entry* const entry = load.entry;
    NT_LOG_ERROR(kLog, "'%s' not loaded%s: %s", entry->path.cStr(), entry->object ? " again" : "", load.error.empty() ? "the file is not valid" : load.error.cStr());
    // Any of the files can be what gets corrected.
    for (const FileRead* read : load.files) {
        bool known = false;
        for (const String& file : entry->files) known |= file == read->path;
        if (!known) entry->files.push(read->path);
    }
    if (!entry->object) entry->state.store(AssetState::Failed, MemoryOrder::Release);
    endLoad(load);
}

// Removes a load whose job is not running.
void AssetManager::endLoad(Load& load) {
    Entry* const entry = load.entry;
    if (load.object) entry->type->destroy(load.object);
    for (FileRead* read : load.files) {
        releasePart(*read);
        if (read->io) {
            deleteObject(heapAllocator(), read->io);
            --m_reads;
        }
        deleteObject(heapAllocator(), read);
    }
    for (const detail::Dependency& d : load.dependencies) detail::release(d.entry);
    for (u32 i = 0; i < m_loads.size(); ++i) {
        if (m_loads[i] == &load) {
            m_loads.removeAt(i);
            break;
        }
    }
    const LoadPriority priority = load.priority;
    MutexGuard guard(m_lock);
    entry->load = nullptr;
    deleteObject(heapAllocator(), &load);
    if (entry->reloadAgain) {
        entry->reloadAgain = false;
        if (entry->references.load() > 0) startLoad(entry, priority);
    }
}

// --- Every frame -----------------------------------------------------------------------------------

detail::PackagePart* AssetManager::usePart(Mount& mount, u32 index) {
    if (mount.parts.empty()) mount.parts.resize(mount.package.partCount());
    detail::PackagePart*& part = mount.parts[index];
    if (!part) part = newObject<detail::PackagePart>(heapAllocator());
    if (part->state == detail::PackagePart::State::Failed && part->users == 0) { // somebody tries it later
        part->state = detail::PackagePart::State::Missing;
        part->tries = 0;
        part->counted = false;
    }
    ++part->users;
    part->lastUse = m_updates;
    if (part->state == detail::PackagePart::State::Missing) {
        if (!part->counted) m_progress.wanted += mount.package.partSize(index);
        part->counted = true;
        downloadPart(mount, index);
    }
    return part;
}

void AssetManager::downloadPart(Mount& mount, u32 index) {
    detail::PackagePart& part = *mount.parts[index];
    if (m_reads >= m_desc.maxReads || Instant::now() < part.retryAt) return; // updateParts asks again
    const String path = platform::pathJoin(platform::pathParent(mount.directory), mount.package.partPath(index));
    part.io = newObject<platform::AsyncLoad>(heapAllocator());
    part.state = detail::PackagePart::State::Loading;
    ++part.tries;
    ++m_reads;
    // After a damaged one, not the copy that the browser has kept.
    part.io->begin(path.cStr(), part.tries == 1 ? platform::FetchCache::Immutable : platform::FetchCache::Reload);
}

void AssetManager::releasePart(FileRead& read) {
    if (!read.part) return;
    --read.part->users;
    read.part = nullptr;
}

void AssetManager::prefetch(StringView folder) {
    const String path = folder.empty() || folder == "." ? String() : assetPath(folder);
    bool waiting = false;
    for (Mount* mount : m_mounts) {
        waiting |= mount->download != nullptr;
        if (!mount->isPackage || mount->package.partCount() == 0) continue;
        if (mount->parts.empty()) mount->parts.resize(mount->package.partCount());
        for (u32 i = 0; i < mount->package.count(); ++i) {
            const StringView name = mount->package.name(i);
            if (!path.empty() && !(name.startsWith(path.view()) && (name.size() == path.size() || name[path.size()] == '/'))) continue;
            const u32 index = mount->package.partOf(i);
            detail::PackagePart*& part = mount->parts[index];
            if (!part) part = newObject<detail::PackagePart>(heapAllocator());
            if (part->state != detail::PackagePart::State::Missing || part->prefetch) continue;
            part->prefetch = true;
            if (!part->counted) m_progress.wanted += mount->package.partSize(index);
            part->counted = true;
        }
    }
    if (waiting) m_prefetches.push(path);
}

void AssetManager::updateParts() {
    using PartState = detail::PackagePart::State;
    bool busy = false;
    for (Mount* mount : m_mounts) {
        for (u32 i = 0; i < mount->parts.size(); ++i) {
            detail::PackagePart* const part = mount->parts[i];
            if (!part) continue;
            if (part->state == PartState::Loading && part->io->operation().finished()) {
                --m_reads;
                const bool arrived = part->io->status() == AsyncStatus::Completed;
                if (arrived && mount->package.partValid(i, part->io->data().span())) {
                    part->data = move(part->io->data());
                    part->state = PartState::Ready;
                    part->prefetch = false;
                    part->lastUse = m_updates;
                    m_partBytes += part->data.size();
                    m_progress.received += part->data.size();
                } else if (part->tries >= kTries) {
                    NT_LOG_ERROR(kLog, "Package '%s': its part '%s' %s", mount->directory.cStr(), mount->package.partPath(i).cStr(), arrived ? "is damaged" : "cannot be read");
                    part->state = PartState::Failed;
                    part->prefetch = false;
                    m_progress.received += mount->package.partSize(i); // nothing to wait for
                } else {
                    part->state = PartState::Missing;
                    part->retryAt = Instant::now() + Duration::fromSeconds(waitAfter(part->tries));
                }
                deleteObject(heapAllocator(), part->io);
                part->io = nullptr;
            }
            if (part->state == PartState::Missing && part->users > 0) downloadPart(*mount, i);
            busy |= part->state == PartState::Loading || (part->state == PartState::Missing && (part->users > 0 || part->prefetch));
        }
    }
    if (!busy) m_progress = {};
    // For later: two at a time, while nothing is needed now
    if (m_loads.empty() && m_reads < 2) {
        for (Mount* mount : m_mounts) {
            for (u32 i = 0; i < mount->parts.size() && m_reads < 2; ++i) {
                detail::PackagePart* const part = mount->parts[i];
                if (part && part->prefetch && part->state == PartState::Missing) downloadPart(*mount, i);
            }
        }
    }
    while (m_partBytes > m_desc.partMemory) {
        detail::PackagePart* oldest = nullptr;
        for (Mount* mount : m_mounts) {
            for (detail::PackagePart* part : mount->parts) {
                if (part && part->state == PartState::Ready && part->users == 0 && (!oldest || part->lastUse < oldest->lastUse)) oldest = part;
            }
        }
        if (!oldest) break;
        m_partBytes -= oldest->data.size();
        oldest->data = Array<u8>();
        oldest->state = PartState::Missing; // the browser still has it
        oldest->tries = 0;
        oldest->counted = false;
    }
}

void AssetManager::updateMounts() {
    for (Mount* mount : m_mounts) {
        if (!mount->download) continue;
        if (mount->tries > 0 && mount->download->status() == AsyncStatus::Idle) {
            if (Instant::now() >= mount->retryAt) mount->download->begin(mount->directory.cStr(), platform::FetchCache::Check);
            continue;
        }
        if (!mount->download->operation().finished()) continue;
        String error = "the file cannot be read";
        if (mount->download->status() != AsyncStatus::Completed && mount->download->httpStatus() != 404 && ++mount->tries < kTries) {
            deleteObject(heapAllocator(), mount->download);
            mount->download = newObject<platform::AsyncLoad>(heapAllocator());
            mount->retryAt = Instant::now() + Duration::fromSeconds(waitAfter(mount->tries));
            continue;
        }
        if (mount->download->status() == AsyncStatus::Completed && mount->package.open(move(mount->download->data()), &error, mount->directory.view())) {
            learnPackage(mount->package);
        } else {
            NT_LOG_ERROR(kLog, "Package '%s': %s", mount->directory.cStr(), error.cStr());
        }
        deleteObject(heapAllocator(), mount->download);
        mount->download = nullptr;
        const Array<String> folders = move(m_prefetches);
        m_prefetches = Array<String>();
        for (const String& folder : folders) prefetch(folder.view());
    }
}

void AssetManager::updateChanges() {
    const Instant now = Instant::now();
    Array<platform::FileChange> changes;
    for (Mount* mount : m_mounts) {
        if (mount->watcher.isWatching()) mount->watcher.poll(changes);
    }
    const auto note = [&](const String& path) {
        if (path.empty()) return;
        const String normal = assetPath(path.view());
        for (Change& change : m_changes) {
            if (change.path != normal) continue;
            change.at = now;
            return;
        }
        m_changes.push(Change{normal, now});
    };
    for (const platform::FileChange& change : changes) {
        note(change.path);
        note(change.oldPath);
    }
    for (u32 i = 0; i < m_changes.size();) {
        if ((now - m_changes[i].at).seconds() < kQuietSeconds) {
            ++i;
            continue;
        }
        const String path = move(m_changes[i].path);
        m_changes.removeAtSwap(i);
        reload(path.view());
    }
}

void AssetManager::collect() {
    // Unloading an asset can release others.
    while (m_released.exchange(false)) {
        Array<Entry*> unused, removed;
        bool wait = false;
        {
            MutexGuard guard(m_lock);
            for (auto& e : m_entries) {
                Entry* entry = e.value;
                if (entry->references.load() > 0) {
                    entry->unusedSince = 0;
                    continue;
                }
                if (entry->unusedSince == 0) entry->unusedSince = m_updates;
                unused.push(entry);
            }
            sort(unused.span(), [](const Entry* a, const Entry* b) { return a->unusedSince < b->unusedSince; });
            u64 total = m_memoryUsed;
            for (Entry* entry : unused) {
                if (entry->object && total <= m_desc.memoryBudget) continue;
                if (entry->load) {
                    bool queued = false;
                    for (const Load* load : m_queued) queued |= load == entry->load;
                    if (queued || entry->load->stage == Load::Stage::Loader) {
                        wait = true; // its job is running, or about to be
                        continue;
                    }
                }
                total -= entry->bytes;
                m_entries.remove(entryKey(entry->id, entry->type->id));
                entry->reloadAgain = false;
                removed.push(entry);
            }
        }
        for (Entry* entry : removed) {
            if (entry->load) endLoad(*entry->load);
            m_memoryUsed -= entry->bytes;
            if (entry->object) destroyObject(*entry->type, entry->object);
            for (const detail::Dependency& d : entry->dependencies) detail::release(d.entry);
            deleteObject(heapAllocator(), entry);
        }
        if (wait) m_released.store(true); // look again: in the next update, once this one removes nothing more
        if (removed.empty()) break;
    }
}

void AssetManager::update() {
    NT_ASSERT(!jobs::isInitialized() || jobs::onMainThread(), "AssetManager::update belongs on the main thread");
    ++m_updates;
    platform::pollAsyncIo();
    updateMounts();
    updateParts();
    if (m_desc.hotReload) updateChanges();
    {
        MutexGuard guard(m_lock);
        if (!m_queued.empty()) {
            for (Load* load : m_queued) m_loads.push(load);
            m_queued.clear();
            m_queuedCount.store(0u);
            insertionSort(m_loads.span(), [](const Load* a, const Load* b) { return a->priority > b->priority; }); // stable
        }
    }
    const Instant start = Instant::now();
    Array<Load*> loads = m_loads; // complete() changes the list
    bool finishedOne = false;
    for (Load* load : loads) {
        if (finishedOne && start.elapsed().seconds() > m_desc.finishSeconds) {
            // Out of time for finishing, but reads and jobs still start.
            if (load->stage != Load::Stage::Dependencies) advance(*load);
            continue;
        }
        if (!advance(*load)) continue;
        complete(*load);
        finishedOne = true;
    }
    collect();
}

bool AssetManager::finishLoading(f64 timeoutSeconds) {
    const Instant start = Instant::now();
    for (;;) {
        update();
        if (loadingCount() == 0) return true;
        if (start.elapsed().seconds() > timeoutSeconds) return false;
        if (jobs::isInitialized()) jobs::runMainThreadJobs();
        if (m_reads > 0) platform::pollAsyncIo(0.001);
        else jobs::yield();
    }
}

} // namespace nt::asset
