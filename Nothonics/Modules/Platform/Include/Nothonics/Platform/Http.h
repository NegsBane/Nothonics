#pragma once

// Requests to Web servers, in the background: for accounts, scores, lists of games. With TLS for https. In browsers, the
// server has to allow requests from the page's address (CORS).
//
//   HttpRequest request;
//   request.begin({.url = "https://example.com/scores", .method = "POST", .body = json});
//   ...each frame: if (request.status() == AsyncStatus::Completed && request.httpStatus() == 200) use(request.text());

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Platform/AsyncIo.h>

namespace nt::platform {

struct HttpHeader {
    StringView name, value;
};

struct HttpRequestDesc {
    StringView url = {};
    StringView method = "GET";
    Span<const HttpHeader> headers = {};
    StringView body = {};
    f64 timeout = 30.0;       // seconds without an answer
    u32 maxSize = 64u << 20;  // of the answer; larger ones fail
};

class HttpRequest {
public:
    HttpRequest() = default;
    ~HttpRequest() { cancel(); }
    HttpRequest(const HttpRequest&) = delete;
    HttpRequest& operator=(const HttpRequest&) = delete;

    // Copies everything. False: the address is wrong.
    bool begin(const HttpRequestDesc& desc);
    void cancel();
    // Completed: there is an answer, which can also be an error of the server, such as 404. Failed: there is none.
    AsyncStatus status();
    i32 httpStatus() const { return m_httpStatus; }
    // Names in any case; empty if there is none. Browsers hide some from other servers than the page's.
    StringView header(StringView name) const;
    const Array<u8>& data() const { return m_data; }
    StringView text() const { return {reinterpret_cast<const char*>(m_data.data()), m_data.size()}; }

    struct Shared;

private:
    Shared* m_shared = nullptr;
    AsyncStatus m_status = AsyncStatus::Idle;
    i32 m_httpStatus = 0;
    String m_headers; // "name: value" lines
    Array<u8> m_data;
};

} // namespace nt::platform
