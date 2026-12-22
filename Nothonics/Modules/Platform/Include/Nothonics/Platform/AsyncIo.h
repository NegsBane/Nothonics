#pragma once

#include <Nothonics/Platform/FileSystem.h>

// Asynchronous IO. Operations are queued to the OS (an IO completion port on Windows) and finish
// in the background; pollAsyncIo() publishes their results and runs completion callbacks on the
// calling thread. runApplication calls it once per frame; elsewhere call it yourself.
//
//   AsyncFile file;  file.open("level.pak", FileAccess::Read);
//   AsyncOperation op;
//   asyncRead(file, buffer, size, offset, op);
//   ... later: if (op.status == AsyncStatus::Completed) use(buffer, op.bytesTransferred);
//
// Operations never complete inside the call that starts them, only in pollAsyncIo().
namespace nt::platform {

enum class AsyncStatus : u8 { Idle, Pending, Completed, Failed, Cancelled };

// One operation. It must stay at the same address (and alive) while Pending.
struct AsyncOperation {
    AsyncStatus status = AsyncStatus::Idle;
    FileError error = FileError::None;
    u64 bytesTransferred = 0;
    // Optional: called by pollAsyncIo when the operation finishes (in any final state).
    void (*onComplete)(AsyncOperation& operation, void* user) = nullptr;
    void* user = nullptr;

    bool pending() const { return status == AsyncStatus::Pending; }
    bool finished() const { return status == AsyncStatus::Completed || status == AsyncStatus::Failed ||
                                   status == AsyncStatus::Cancelled; }

    // Internal: OS state (an OVERLAPPED on Windows) and queue links.
    alignas(8) u8 internal[48] = {};
    AsyncOperation* nextCompleted = nullptr;
};

// A file opened for asynchronous IO.
class AsyncFile {
public:
    AsyncFile() = default;
    ~AsyncFile() { close(); }
    AsyncFile(const AsyncFile&) = delete;
    AsyncFile& operator=(const AsyncFile&) = delete;

    FileError open(const char* path, FileAccess access, FileOpen mode = FileOpen::Existing);
    // Cancels pending operations first (they finish as Cancelled at the next poll).
    void close();
    bool isOpen() const { return m_handle != nullptr; }
    u64 size() const;

private:
    friend bool asyncRead(AsyncFile&, void*, u64, u64, AsyncOperation&);
    friend bool asyncWrite(AsyncFile&, const void*, u64, u64, AsyncOperation&);
    void* m_handle = nullptr;
};

// Start an operation; return false (with operation.status = Failed and .error set) if it could not
// be started. The buffer must stay valid until the operation finishes.
bool asyncRead(AsyncFile& file, void* buffer, u64 size, u64 offset, AsyncOperation& operation);
bool asyncWrite(AsyncFile& file, const void* data, u64 size, u64 offset, AsyncOperation& operation);
// Requests cancellation; the operation still finishes (as Cancelled, or Completed if it was too
// late) at a later poll.
void cancelAsync(AsyncOperation& operation);

// Publishes finished operations and runs their callbacks. Waits up to `timeoutSeconds` for one to
// finish if none has. Returns the number published.
u32 pollAsyncIo(f64 timeoutSeconds = 0.0);
// Operations started and not yet published.
u32 pendingAsyncIo();

// --- Whole-file loading ----------------------------------------------------------------------

// What a browser may do with copies of earlier downloads. Files on the disk do not care.
enum class FetchCache : u8 {
    Default,   // what the server's headers say
    Check,     // asks the server whether the copy is still good: for files that change under the same name
    Immutable, // uses a copy of any age: for files whose name changes with their contents
    Reload,    // downloads it again
};

// Loads a whole file in the background: from disk on desktop; on the Web from the in-memory file
// system when the path exists there, otherwise with fetch() relative to the page URL (also
// absolute http(s) URLs).
class AsyncLoad {
public:
    AsyncLoad() = default;
    ~AsyncLoad();
    AsyncLoad(const AsyncLoad&) = delete;
    AsyncLoad& operator=(const AsyncLoad&) = delete;

    bool begin(const char* pathOrUrl, FetchCache cache = FetchCache::Default);
    AsyncStatus status() const { return m_operation.status; }
    FileError error() const { return m_operation.error; }
    // HTTP status of a fetch (200, 404, ...); 0 for file loads.
    i32 httpStatus() const { return m_httpStatus; }
    // The contents once Completed.
    const Array<u8>& data() const { return m_data; }
    Array<u8>& data() { return m_data; }

    // Internal (completion from the platform layer).
    AsyncOperation& operation() { return m_operation; }
    void setHttpStatus(i32 status) { m_httpStatus = status; }

private:
    AsyncOperation m_operation;
    AsyncFile m_file;
    Array<u8> m_data;
    i32 m_httpStatus = 0;
};

// --- Persistent storage (the Web) ------------------------------------------------------------

// Which store backs /persistent on the Web: "OPFS", "IndexedDB" or "none" (memory only). Desktop
// files are persistent already: "native". Known after beginPersistentLoad completes.
const char* persistentStorageBackend();
// The Web: copies the saved /persistent files into the in-memory file system (call at startup)
// and saves its current state (call after writing, for example at a checkpoint). Desktop: both
// complete at the next poll without doing anything.
bool beginPersistentLoad(AsyncOperation& operation);
bool beginPersistentSave(AsyncOperation& operation);
// Before the operation of a load or save goes: what is still under way goes on without it. Does nothing if it is over.
void releasePersistent(AsyncOperation& operation);

} // namespace nt::platform
