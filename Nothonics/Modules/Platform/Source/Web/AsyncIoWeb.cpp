// Asynchronous IO on the Web: in-memory files finish at once but publish at the next poll (the same
// contract as desktop); fetch() and persistent storage finish when the browser's promises resolve,
// which call back into the exported functions below.

#include "MemoryFileSystem.h"
#include "WebImports.h"

#include <Nothonics/Platform/AsyncIo.h>
#include <Nothonics/Platform/Path.h>

extern "C" {
NT_WEB_IMPORT(fetch) void ntJsFetch(const char* url, nt::usize length, nt::platform::AsyncLoad* load, nt::u32 cache);
NT_WEB_IMPORT(cancelFetch) void ntJsCancelFetch(nt::platform::AsyncLoad* load);
NT_WEB_IMPORT(persistentLoad) void ntJsPersistentLoad(void* token);
// entries: count records of {path pointer, path length, data pointer, data size} (usize each).
NT_WEB_IMPORT(persistentSave) void ntJsPersistentSave(void* token, const nt::usize* entries,
                                                     nt::usize count);
}

namespace nt::platform {
namespace {

u32 g_pending = 0;
AsyncOperation* g_head = nullptr;
AsyncOperation* g_tail = nullptr;
const char* g_backend = "none";

AsyncStatus& finalStatusOf(AsyncOperation& operation) { return *reinterpret_cast<AsyncStatus*>(operation.internal); }

void begin(AsyncOperation& operation) {
    operation.status = AsyncStatus::Pending;
    operation.error = FileError::None;
    operation.bytesTransferred = 0;
    ++g_pending;
}

// Marks a started operation finished; it is published at the next poll.
void finish(AsyncOperation& operation, AsyncStatus status, FileError error = FileError::None, u64 bytes = 0) {
    finalStatusOf(operation) = status;
    operation.error = error;
    operation.bytesTransferred = bytes;
    operation.nextCompleted = nullptr;
    if (g_tail) {
        g_tail->nextCompleted = &operation;
    } else {
        g_head = &operation;
    }
    g_tail = &operation;
}

// Takes a pending operation back. False: it has not finished, so somebody will still report it.
bool withdraw(AsyncOperation& operation) {
    AsyncOperation** link = &g_head;
    AsyncOperation* previous = nullptr;
    for (; *link && *link != &operation; link = &(*link)->nextCompleted) previous = *link;
    --g_pending;
    if (!*link) return false;
    *link = operation.nextCompleted;
    if (g_tail == &operation) g_tail = previous;
    return true;
}

// The loader has the address of one of these, not of the operation, which can go before the browser is done.
struct Storing {
    AsyncOperation* operation;
    Storing* next;
};
Storing* g_storing = nullptr;

Storing* storing(AsyncOperation& operation) {
    begin(operation);
    return g_storing = newObject<Storing>(heapAllocator(), Storing{&operation, g_storing});
}

bool fail(AsyncOperation& operation, FileError error) {
    operation.status = AsyncStatus::Failed;
    operation.error = error;
    return false;
}

} // namespace

// --- AsyncFile over the in-memory file system ----------------------------------------------

FileError AsyncFile::open(const char* path, FileAccess access, FileOpen mode) {
    close();
    File* file = newObject<File>(heapAllocator());
    const FileError error = file->open(path, access, mode);
    if (error != FileError::None) {
        deleteObject(heapAllocator(), file);
        return error;
    }
    m_handle = file;
    return FileError::None;
}

void AsyncFile::close() {
    if (m_handle) {
        deleteObject(heapAllocator(), static_cast<File*>(m_handle));
        m_handle = nullptr;
    }
}

u64 AsyncFile::size() const { return m_handle ? static_cast<File*>(m_handle)->size() : 0; }

bool asyncRead(AsyncFile& file, void* buffer, u64 size, u64 offset, AsyncOperation& operation) {
    if (!file.m_handle) return fail(operation, FileError::InvalidPath);
    if (operation.pending()) return fail(operation, FileError::InUse);
    begin(operation);
    finish(operation, AsyncStatus::Completed, FileError::None, static_cast<File*>(file.m_handle)->readAt(buffer, size, offset));
    return true;
}

bool asyncWrite(AsyncFile& file, const void* data, u64 size, u64 offset, AsyncOperation& operation) {
    if (!file.m_handle) return fail(operation, FileError::InvalidPath);
    if (operation.pending()) return fail(operation, FileError::InUse);
    begin(operation);
    const u64 written = static_cast<File*>(file.m_handle)->writeAt(data, size, offset);
    finish(operation, written == size ? AsyncStatus::Completed : AsyncStatus::Failed,
           written == size ? FileError::None : FileError::AccessDenied, written);
    return true;
}

void cancelAsync(AsyncOperation&) {} // in-memory operations are already done; fetches run to completion

u32 pendingAsyncIo() { return g_pending; }

u32 pollAsyncIo(f64) {
    // Nothing can finish while this runs (the browser delivers results between calls), so there is
    // no point waiting: publish what has finished.
    u32 published = 0;
    while (AsyncOperation* operation = g_head) {
        g_head = operation->nextCompleted;
        if (!g_head) {
            g_tail = nullptr;
        }
        operation->status = finalStatusOf(*operation);
        --g_pending;
        ++published;
        if (operation->onComplete) {
            operation->onComplete(*operation, operation->user);
        }
    }
    return published;
}

// --- AsyncLoad -------------------------------------------------------------------------------

AsyncLoad::~AsyncLoad() {
    if (!m_operation.pending()) {
        return;
    }
    if (!withdraw(m_operation)) ntJsCancelFetch(this); // still fetching: the loader drops the result
}

bool AsyncLoad::begin(const char* pathOrUrl, FetchCache cache) {
    if (m_operation.pending()) {
        return fail(m_operation, FileError::InUse);
    }
    m_data.clear();
    m_httpStatus = 0;
    const StringView view(pathOrUrl);
    const bool isUrl = view.size() > 5 && (view.substr(0, 5) == "http:" || view.substr(0, 6) == "https:" ||
                                           view.substr(0, 5) == "blob:" || view.substr(0, 5) == "data:");
    if (!isUrl) {
        String absolute;
        if (memfs::resolve(pathOrUrl, absolute)) {
            if (const memfs::Node* node = memfs::find(absolute)) {
                platform::begin(m_operation);
                if (node->directory) {
                    finish(m_operation, AsyncStatus::Failed, FileError::IsDirectory);
                } else {
                    m_data = node->data;
                    finish(m_operation, AsyncStatus::Completed, FileError::None, m_data.size());
                }
                return true;
            }
        }
    }
    platform::begin(m_operation);
    ntJsFetch(pathOrUrl, view.size(), this, static_cast<u32>(cache));
    return true;
}

// --- Persistent storage ----------------------------------------------------------------------

const char* persistentStorageBackend() { return g_backend; }

bool beginPersistentLoad(AsyncOperation& operation) {
    if (operation.pending()) return fail(operation, FileError::InUse);
    ntJsPersistentLoad(storing(operation));
    return true;
}

bool beginPersistentSave(AsyncOperation& operation) {
    if (operation.pending()) return fail(operation, FileError::InUse);
    // The loader copies every file synchronously during this call, so the manifest can be freed
    // right after; the writes then proceed in the background.
    Array<usize> entries;
    for (const auto& entry : memfs::fileSystem().nodes) {
        const StringView path = entry.key;
        if (path.size() > 12 && path.substr(0, 12) == "/persistent/" && !entry.value->directory) {
            entries.push(reinterpret_cast<usize>(path.data() + 12));
            entries.push(path.size() - 12);
            entries.push(reinterpret_cast<usize>(entry.value->data.data()));
            entries.push(entry.value->data.size());
        }
    }
    ntJsPersistentSave(storing(operation), entries.data(), entries.size() / 4);
    return true;
}

void releasePersistent(AsyncOperation& operation) {
    if (!operation.pending()) return;
    withdraw(operation);
    operation.status = AsyncStatus::Cancelled;
    for (Storing* s = g_storing; s; s = s->next) {
        if (s->operation == &operation) s->operation = nullptr;
    }
}

} // namespace nt::platform

// --- Completions from the loader -------------------------------------------------------------

using namespace nt;
using namespace nt::platform;

extern "C" {

// A fetch's body has `size` bytes: returns where to copy them.
__attribute__((export_name("nt_fetch_buffer"))) u8* nt_fetch_buffer(AsyncLoad* load, usize size) {
    load->data().resize(static_cast<u32>(size));
    return load->data().data();
}

// httpStatus 0: the request failed (network error, CORS, bad URL).
__attribute__((export_name("nt_fetch_complete"))) void nt_fetch_complete(AsyncLoad* load, i32 httpStatus) {
    load->setHttpStatus(httpStatus);
    const bool ok = httpStatus >= 200 && httpStatus < 300;
    if (!ok) {
        load->data().clear();
    }
    finish(load->operation(), ok ? AsyncStatus::Completed : AsyncStatus::Failed,
           ok ? FileError::None : httpStatus == 404 ? FileError::NotFound : httpStatus == 403 ? FileError::AccessDenied : FileError::Other,
           load->data().size());
}

// One saved file during a persistent load: creates /persistent/<path> with `size` bytes and returns
// where to copy them.
__attribute__((export_name("nt_persistent_file"))) u8* nt_persistent_file(const char* path, usize length, usize size) {
    String absolute("/persistent/");
    absolute.append(StringView(path, length));
    absolute = pathNormalize(absolute);
    createDirectory(String(pathParent(absolute)).cStr(), true);
    File file;
    if (file.open(absolute.cStr(), FileAccess::Write, FileOpen::CreateOrTruncate) != FileError::None) {
        return nullptr;
    }
    file.resize(size);
    memfs::Node* node = memfs::find(absolute);
    return node ? node->data.data() : nullptr;
}

// backend: 0 none, 1 OPFS, 2 IndexedDB.
__attribute__((export_name("nt_persistent_done"))) void nt_persistent_done(void* token, i32 ok, i32 backend) {
    g_backend = backend == 1 ? "OPFS" : backend == 2 ? "IndexedDB" : "none";
    Storing** link = &g_storing;
    while (*link != token) link = &(*link)->next;
    Storing* const done = *link;
    *link = done->next;
    if (done->operation) finish(*done->operation, ok ? AsyncStatus::Completed : AsyncStatus::Failed, ok ? FileError::None : FileError::Other);
    deleteObject(heapAllocator(), done);
}

} // extern "C"
