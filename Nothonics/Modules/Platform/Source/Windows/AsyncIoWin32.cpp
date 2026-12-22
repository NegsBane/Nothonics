// Asynchronous IO on an IO completion port. Every operation's completion is queued to the port,
// even when the OS finishes it immediately, so results only appear in pollAsyncIo().

#include "Win32Common.h"

#include <Nothonics/Platform/AsyncIo.h>

namespace nt::platform {
namespace {

static_assert(sizeof(OVERLAPPED) + sizeof(HANDLE) <= sizeof(AsyncOperation::internal));

HANDLE g_port = nullptr;
u32 g_pending = 0;
// Operations finished without a completion packet (end of file at submission, persistent-storage
// no-ops), published at the next poll.
AsyncOperation* g_localHead = nullptr;
AsyncOperation* g_localTail = nullptr;

HANDLE port() {
    if (!g_port) {
        g_port = CreateIoCompletionPort(INVALID_HANDLE_VALUE, nullptr, 0, 1);
    }
    return g_port;
}

OVERLAPPED* overlappedOf(AsyncOperation& operation) { return reinterpret_cast<OVERLAPPED*>(operation.internal); }
HANDLE& fileHandleOf(AsyncOperation& operation) {
    return *reinterpret_cast<HANDLE*>(operation.internal + sizeof(OVERLAPPED));
}
AsyncOperation* operationOf(OVERLAPPED* overlapped) {
    return reinterpret_cast<AsyncOperation*>(reinterpret_cast<u8*>(overlapped) - __builtin_offsetof(AsyncOperation, internal));
}

void queueLocal(AsyncOperation& operation, AsyncStatus status, FileError error) {
    operation.status = AsyncStatus::Pending;
    operation.error = error;
    operation.nextCompleted = nullptr;
    // The final status is applied when published.
    *reinterpret_cast<AsyncStatus*>(&operation.internal[sizeof(OVERLAPPED) + sizeof(HANDLE)]) = status;
    if (g_localTail) {
        g_localTail->nextCompleted = &operation;
    } else {
        g_localHead = &operation;
    }
    g_localTail = &operation;
    ++g_pending;
}

void publish(AsyncOperation& operation, AsyncStatus status) {
    operation.status = status;
    --g_pending;
    if (operation.onComplete) {
        operation.onComplete(operation, operation.user);
    }
}

bool fail(AsyncOperation& operation, FileError error) {
    operation.status = AsyncStatus::Failed;
    operation.error = error;
    return false;
}

bool start(AsyncFile& file, HANDLE handle, void* buffer, const void* data, u64 size, u64 offset, AsyncOperation& operation) {
    NT_UNUSED(file);
    if (operation.pending()) {
        return fail(operation, FileError::InUse);
    }
    if (size > 0xFFFFFFFFull) {
        return fail(operation, FileError::InvalidPath); // one operation transfers at most 4 GiB - 1
    }
    operation.error = FileError::None;
    operation.bytesTransferred = 0;
    OVERLAPPED* overlapped = overlappedOf(operation);
    *overlapped = OVERLAPPED{};
    overlapped->Offset = static_cast<DWORD>(offset);
    overlapped->OffsetHigh = static_cast<DWORD>(offset >> 32);
    fileHandleOf(operation) = handle;

    const BOOL started = buffer ? ReadFile(handle, buffer, static_cast<DWORD>(size), nullptr, overlapped)
                                : WriteFile(handle, data, static_cast<DWORD>(size), nullptr, overlapped);
    const DWORD error = started ? ERROR_SUCCESS : GetLastError();
    if (started || error == ERROR_IO_PENDING) {
        operation.status = AsyncStatus::Pending; // a completion packet is on its way
        ++g_pending;
        return true;
    }
    if (error == ERROR_HANDLE_EOF) {
        queueLocal(operation, AsyncStatus::Completed, FileError::None); // reading at or past the end
        return true;
    }
    return fail(operation, win32::fileErrorFromWin32(error));
}

} // namespace

// --- AsyncFile -------------------------------------------------------------------------------

FileError AsyncFile::open(const char* path, FileAccess access, FileOpen mode) {
    close();
    DWORD desired = access == FileAccess::Read ? GENERIC_READ
                    : access == FileAccess::Write ? GENERIC_WRITE
                                                  : GENERIC_READ | GENERIC_WRITE;
    DWORD disposition = OPEN_EXISTING;
    switch (mode) {
    case FileOpen::Existing: disposition = OPEN_EXISTING; break;
    case FileOpen::CreateNew: disposition = CREATE_NEW; break;
    case FileOpen::CreateOrOpen: disposition = OPEN_ALWAYS; break;
    case FileOpen::CreateOrTruncate: disposition = CREATE_ALWAYS; break;
    }
    const DWORD share = FILE_SHARE_READ | FILE_SHARE_DELETE | (access == FileAccess::Read ? FILE_SHARE_WRITE : 0);
    HANDLE handle = CreateFileW(win32::WidePath(path).get(), desired, share, nullptr, disposition,
                                FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        return win32::lastFileError();
    }
    if (!CreateIoCompletionPort(handle, port(), 0, 0)) {
        const FileError error = win32::lastFileError();
        CloseHandle(handle);
        return error;
    }
    m_handle = handle;
    return FileError::None;
}

void AsyncFile::close() {
    if (m_handle) {
        CancelIoEx(static_cast<HANDLE>(m_handle), nullptr); // pending operations finish as Cancelled
        CloseHandle(static_cast<HANDLE>(m_handle));
        m_handle = nullptr;
    }
}

u64 AsyncFile::size() const {
    LARGE_INTEGER size{};
    return m_handle && GetFileSizeEx(static_cast<HANDLE>(m_handle), &size) ? static_cast<u64>(size.QuadPart) : 0;
}

bool asyncRead(AsyncFile& file, void* buffer, u64 size, u64 offset, AsyncOperation& operation) {
    if (!file.m_handle) {
        return fail(operation, FileError::InvalidPath);
    }
    return start(file, static_cast<HANDLE>(file.m_handle), buffer, nullptr, size, offset, operation);
}

bool asyncWrite(AsyncFile& file, const void* data, u64 size, u64 offset, AsyncOperation& operation) {
    if (!file.m_handle) {
        return fail(operation, FileError::InvalidPath);
    }
    return start(file, static_cast<HANDLE>(file.m_handle), nullptr, data, size, offset, operation);
}

void cancelAsync(AsyncOperation& operation) {
    if (operation.pending() && fileHandleOf(operation)) {
        CancelIoEx(fileHandleOf(operation), overlappedOf(operation));
    }
}

u32 pendingAsyncIo() { return g_pending; }

u32 pollAsyncIo(f64 timeoutSeconds) {
    u32 published = 0;
    while (AsyncOperation* operation = g_localHead) {
        g_localHead = operation->nextCompleted;
        if (!g_localHead) {
            g_localTail = nullptr;
        }
        const AsyncStatus status =
            *reinterpret_cast<AsyncStatus*>(&operation->internal[sizeof(OVERLAPPED) + sizeof(HANDLE)]);
        publish(*operation, status);
        ++published;
    }
    if (!g_port) {
        return published;
    }

    DWORD timeout = 0;
    if (published == 0 && timeoutSeconds > 0.0) {
        timeout = static_cast<DWORD>(timeoutSeconds * 1000.0 + 0.5);
    }
    OVERLAPPED_ENTRY entries[64];
    ULONG count = 0;
    if (!GetQueuedCompletionStatusEx(g_port, entries, 64, &count, timeout, FALSE)) {
        return published; // timed out with nothing finished
    }
    for (ULONG i = 0; i < count; ++i) {
        OVERLAPPED* overlapped = entries[i].lpOverlapped;
        if (!overlapped) {
            continue;
        }
        AsyncOperation& operation = *operationOf(overlapped);
        DWORD bytes = 0;
        AsyncStatus status = AsyncStatus::Completed;
        if (GetOverlappedResult(fileHandleOf(operation), overlapped, &bytes, FALSE)) {
            operation.error = FileError::None;
        } else {
            const DWORD error = GetLastError();
            if (error == ERROR_HANDLE_EOF) {
                operation.error = FileError::None;
            } else if (error == ERROR_OPERATION_ABORTED) {
                status = AsyncStatus::Cancelled;
            } else {
                status = AsyncStatus::Failed;
                operation.error = win32::fileErrorFromWin32(error);
            }
        }
        operation.bytesTransferred = bytes;
        publish(operation, status);
        ++published;
    }
    return published;
}

// --- AsyncLoad -------------------------------------------------------------------------------

AsyncLoad::~AsyncLoad() {
    if (m_operation.pending()) {
        cancelAsync(m_operation);
        // The operation must not complete into freed memory: wait for the cancellation.
        while (m_operation.pending()) {
            pollAsyncIo(0.01);
        }
    }
}

namespace {
void closeLoadFile(AsyncOperation&, void* user) { static_cast<AsyncFile*>(user)->close(); }
} // namespace

bool AsyncLoad::begin(const char* path, FetchCache) {
    if (m_operation.pending()) {
        m_operation.status = AsyncStatus::Failed;
        m_operation.error = FileError::InUse;
        return false;
    }
    m_data.clear();
    m_httpStatus = 0;
    if (const FileError error = m_file.open(path, FileAccess::Read); error != FileError::None) {
        return fail(m_operation, error);
    }
    const u64 size = m_file.size();
    m_data.resize(static_cast<u32>(size));
    m_operation.onComplete = &closeLoadFile;
    m_operation.user = &m_file;
    if (size == 0) {
        queueLocal(m_operation, AsyncStatus::Completed, FileError::None);
        return true;
    }
    return asyncRead(m_file, m_data.data(), size, 0, m_operation);
}

// --- Persistent storage: desktop files are already persistent ------------------------------

const char* persistentStorageBackend() { return "native"; }

bool beginPersistentLoad(AsyncOperation& operation) {
    queueLocal(operation, AsyncStatus::Completed, FileError::None);
    return true;
}

bool beginPersistentSave(AsyncOperation& operation) {
    queueLocal(operation, AsyncStatus::Completed, FileError::None);
    return true;
}

void releasePersistent(AsyncOperation& operation) {
    while (operation.pending()) pollAsyncIo(); // it is over with the next one
}

} // namespace nt::platform
