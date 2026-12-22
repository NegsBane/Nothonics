#pragma once

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Core/Types.h>
#include <Nothonics/Platform/FileSystem.h>

#include <windows.h>

namespace nt::platform::win32 {

// Converts UTF-8 to UTF-16 into `buffer` (always null-terminated, truncated if too long).
inline void utf8ToWide(const char* utf8, wchar_t* buffer, int capacity) {
    if (MultiByteToWideChar(CP_UTF8, 0, utf8, -1, buffer, capacity) == 0) {
        buffer[0] = L'\0';
    }
    buffer[capacity - 1] = L'\0';
}

// Appends UTF-16 text to `out` as UTF-8 (`length` -1: null-terminated), optionally turning '\'
// into '/'.
inline void appendWide(String& out, const wchar_t* text, int length = -1, bool forwardSlashes = false) {
    char inlineBuffer[512];
    const int needed = WideCharToMultiByte(CP_UTF8, 0, text, length, nullptr, 0, nullptr, nullptr);
    if (needed <= 0) {
        return;
    }
    char* buffer = needed <= static_cast<int>(sizeof(inlineBuffer))
                       ? inlineBuffer
                       : static_cast<char*>(heapAllocator().allocate(static_cast<usize>(needed), 1));
    WideCharToMultiByte(CP_UTF8, 0, text, length, buffer, needed, nullptr, nullptr);
    const usize size = length < 0 ? static_cast<usize>(needed - 1) : static_cast<usize>(needed);
    if (forwardSlashes) {
        for (usize i = 0; i < size; ++i) {
            if (buffer[i] == '\\') buffer[i] = '/';
        }
    }
    out.append(StringView(buffer, size));
    if (buffer != inlineBuffer) {
        heapAllocator().deallocate(buffer, static_cast<usize>(needed), 1);
    }
}

// A UTF-8 engine path as a UTF-16 Windows path ('/' becomes '\'). Long absolute paths get the
// "\\?\" prefix, which lifts the 260-character limit.
class WidePath {
public:
    explicit WidePath(const char* utf8) {
        const int needed = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nullptr, 0);
        if (needed <= 0) {
            m_inline[0] = L'\0';
            return;
        }
        const bool longAbsolute = needed > MAX_PATH - 12 && utf8[0] != '\0' && utf8[1] == ':';
        const int prefix = longAbsolute ? 4 : 0;
        m_capacity = needed + prefix;
        wchar_t* buffer = m_capacity <= kInline ? m_inline
                                                : static_cast<wchar_t*>(heapAllocator().allocate(sizeof(wchar_t) * m_capacity, 2));
        if (longAbsolute) {
            buffer[0] = L'\\';
            buffer[1] = L'\\';
            buffer[2] = L'?';
            buffer[3] = L'\\';
        }
        MultiByteToWideChar(CP_UTF8, 0, utf8, -1, buffer + prefix, needed);
        for (int i = prefix; buffer[i] != L'\0'; ++i) {
            if (buffer[i] == L'/') buffer[i] = L'\\';
        }
        m_heap = buffer == m_inline ? nullptr : buffer;
    }
    ~WidePath() {
        if (m_heap) {
            heapAllocator().deallocate(m_heap, sizeof(wchar_t) * m_capacity, 2);
        }
    }
    WidePath(const WidePath&) = delete;
    WidePath& operator=(const WidePath&) = delete;

    const wchar_t* get() const { return m_heap ? m_heap : m_inline; }

private:
    static constexpr int kInline = MAX_PATH + 8;
    wchar_t m_inline[kInline];
    wchar_t* m_heap = nullptr;
    int m_capacity = 0;
};

inline FileError fileErrorFromWin32(DWORD error) {
    switch (error) {
    case ERROR_SUCCESS: return FileError::None;
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:
    case ERROR_INVALID_DRIVE:
    case ERROR_BAD_NETPATH: return FileError::NotFound;
    case ERROR_ACCESS_DENIED:
    case ERROR_WRITE_PROTECT: return FileError::AccessDenied;
    case ERROR_FILE_EXISTS:
    case ERROR_ALREADY_EXISTS: return FileError::AlreadyExists;
    case ERROR_DIR_NOT_EMPTY: return FileError::NotEmpty;
    case ERROR_DIRECTORY: return FileError::NotDirectory;
    case ERROR_DISK_FULL:
    case ERROR_HANDLE_DISK_FULL: return FileError::NoSpace;
    case ERROR_SHARING_VIOLATION:
    case ERROR_LOCK_VIOLATION: return FileError::InUse;
    case ERROR_INVALID_NAME:
    case ERROR_BAD_PATHNAME:
    case ERROR_FILENAME_EXCED_RANGE: return FileError::InvalidPath;
    default: return FileError::Other;
    }
}

inline FileError lastFileError() { return fileErrorFromWin32(GetLastError()); }

// FILETIME (100 ns ticks since 1601) to nanoseconds since 1970.
inline i64 fileTimeToUnixNanoseconds(FILETIME time) {
    const i64 ticks = static_cast<i64>((static_cast<u64>(time.dwHighDateTime) << 32) | time.dwLowDateTime);
    return (ticks - 116444736000000000ll) * 100;
}

} // namespace nt::platform::win32
