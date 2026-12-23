#include "Win32Common.h"

#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/Http.h>

#include <winhttp.h>

namespace nt::platform {

namespace {

class Handle { // of WinHTTP
public:
    explicit Handle(HINTERNET handle) : m_handle(handle) {}
    ~Handle() {
        if (m_handle) WinHttpCloseHandle(m_handle);
    }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    operator HINTERNET() const { return m_handle; }

private:
    HINTERNET m_handle;
};

Array<wchar_t> wide(StringView text) {
    Array<wchar_t> out;
    const int size = text.empty() ? 0 : MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    out.resize(static_cast<u32>(size) + 1);
    if (size > 0) MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size);
    out.back() = L'\0';
    return out;
}

} // namespace

// Belongs to the request and to the thread that carries it out: whoever is done last deletes it.
struct HttpRequest::Shared {
    Atomic<u32> owners{2};
    Atomic<u32> done{0}; // 1: there is an answer, 2: failed
    Atomic<u32> cancelled{0};
    Array<wchar_t> host, path, method, headers;
    Array<u8> body;
    INTERNET_PORT port = 0;
    bool secure = false;
    int timeout = 30000;
    u32 maxSize = 0;
    // The answer
    i32 status = 0;
    String received;
    Array<u8> data;

    void release() {
        if (owners.fetchAdd(static_cast<u32>(-1)) == 1) deleteObject(heapAllocator(), this);
    }
    bool run() {
        const Handle session(WinHttpOpen(L"Nothonics", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
        if (!session) return false;
        WinHttpSetTimeouts(session, timeout, timeout, timeout, timeout);
        const Handle connection(WinHttpConnect(session, host.data(), port, 0));
        if (!connection) return false;
        const Handle request(WinHttpOpenRequest(connection, method.data(), path.data(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, secure ? WINHTTP_FLAG_SECURE : 0));
        if (!request) return false;
        DWORD unpack = WINHTTP_DECOMPRESSION_FLAG_ALL; // (older systems do not know it: then servers send it as it is)
        WinHttpSetOption(request, WINHTTP_OPTION_DECOMPRESSION, &unpack, sizeof(unpack));
        const DWORD size = static_cast<DWORD>(body.size());
        if (!WinHttpSendRequest(request, headers.size() > 1 ? headers.data() : WINHTTP_NO_ADDITIONAL_HEADERS, headers.size() > 1 ? static_cast<DWORD>(-1) : 0,
                                size ? body.data() : WINHTTP_NO_REQUEST_DATA, size, size, 0) ||
            !WinHttpReceiveResponse(request, nullptr)) {
            return false;
        }
        DWORD code = 0, codeSize = sizeof(code);
        if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &codeSize, WINHTTP_NO_HEADER_INDEX)) return false;
        status = static_cast<i32>(code);
        DWORD bytes = 0;
        WinHttpQueryHeaders(request, WINHTTP_QUERY_RAW_HEADERS_CRLF, WINHTTP_HEADER_NAME_BY_INDEX, nullptr, &bytes, WINHTTP_NO_HEADER_INDEX);
        if (bytes > 0 && bytes < 1u << 20) {
            Array<wchar_t> all;
            all.resize(bytes / 2 + 1);
            if (WinHttpQueryHeaders(request, WINHTTP_QUERY_RAW_HEADERS_CRLF, WINHTTP_HEADER_NAME_BY_INDEX, all.data(), &bytes, WINHTTP_NO_HEADER_INDEX)) win32::appendWide(received, all.data(), static_cast<int>(bytes / 2));
        }
        for (;;) {
            if (cancelled.load()) return false;
            const u32 at = data.size();
            data.resize(at + 64 * 1024);
            DWORD count = 0;
            if (!WinHttpReadData(request, data.data() + at, 64 * 1024, &count)) return false;
            data.resize(at + count);
            if (count == 0) return true;
            if (data.size() > maxSize) return false;
        }
    }
    static void CALLBACK work(PTP_CALLBACK_INSTANCE instance, void* user) {
        CallbackMayRunLong(instance);
        Shared& s = *static_cast<Shared*>(user);
        s.done.store(s.run() ? 1 : 2);
        s.release();
    }
};

bool HttpRequest::begin(const HttpRequestDesc& desc) {
    cancel();
    m_status = AsyncStatus::Failed;
    m_httpStatus = 0;
    m_headers = {};
    m_data.clear();
    const Array<wchar_t> url = wide(desc.url);
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(url.data(), 0, 0, &parts) || (parts.nScheme != INTERNET_SCHEME_HTTP && parts.nScheme != INTERNET_SCHEME_HTTPS) || parts.dwHostNameLength == 0) return false;
    // Nobody may add headers, or a second request, with a line break in a value.
    for (const HttpHeader& h : desc.headers) {
        if (h.name.empty() || h.name.contains("\n") || h.name.contains("\r") || h.name.contains(":") || h.value.contains("\n") || h.value.contains("\r")) return false;
    }
    m_shared = newObject<Shared>(heapAllocator());
    Shared& s = *m_shared;
    const auto copy = [](Array<wchar_t>& out, const wchar_t* text, DWORD size) {
        for (DWORD i = 0; i < size; ++i) out.push(text[i]);
    };
    copy(s.host, parts.lpszHostName, parts.dwHostNameLength);
    s.host.push(L'\0');
    copy(s.path, parts.lpszUrlPath, parts.dwUrlPathLength);
    for (DWORD i = 0; i < parts.dwExtraInfoLength && parts.lpszExtraInfo[i] != L'#'; ++i) s.path.push(parts.lpszExtraInfo[i]);
    s.path.push(L'\0');
    s.port = parts.nPort;
    s.secure = parts.nScheme == INTERNET_SCHEME_HTTPS;
    s.method = wide(desc.method);
    String headers;
    for (const HttpHeader& h : desc.headers) headers += h.name, headers += ": ", headers += h.value, headers += "\r\n";
    s.headers = wide(headers.view());
    s.body.resize(static_cast<u32>(desc.body.size()));
    copyMemory(s.body.data(), desc.body.data(), desc.body.size());
    s.timeout = static_cast<int>(clamp(desc.timeout, 0.001, 86400.0) * 1000.0);
    s.maxSize = desc.maxSize;
    if (!TrySubmitThreadpoolCallback(&Shared::work, m_shared, nullptr)) {
        deleteObject(heapAllocator(), m_shared);
        m_shared = nullptr;
        return false;
    }
    m_status = AsyncStatus::Pending;
    return true;
}

void HttpRequest::cancel() {
    if (m_shared) {
        m_shared->cancelled.store(1);
        m_shared->release();
    }
    m_shared = nullptr;
    if (m_status == AsyncStatus::Pending) m_status = AsyncStatus::Cancelled;
}

AsyncStatus HttpRequest::status() {
    const u32 done = m_shared ? m_shared->done.load() : 0;
    if (done == 0) return m_status;
    if (done == 1) {
        m_httpStatus = m_shared->status;
        m_headers = move(m_shared->received);
        m_data = move(m_shared->data);
    }
    m_shared->release();
    m_shared = nullptr;
    return m_status = done == 1 ? AsyncStatus::Completed : AsyncStatus::Failed;
}

} // namespace nt::platform
