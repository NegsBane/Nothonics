#include "WebImports.h"

#include <Nothonics/Core/Memory.h>
#include <Nothonics/Platform/Http.h>
#include <Nothonics/Platform/BrowserLink.h>

using namespace nt;

extern "C" {
NT_WEB_IMPORT(httpBegin) void ntJsHttpBegin(void* token, const char* url, usize urlLength, const char* method, usize methodLength, const char* headers, usize headersLength, const void* body, usize bodyLength, f64 seconds, u32 maxSize);
NT_WEB_IMPORT(httpCancel) void ntJsHttpCancel(void* token);
NT_WEB_IMPORT(socketOpen) i32 ntJsSocketOpen(void* token, const char* url, usize urlLength, const char* protocol, usize protocolLength);
NT_WEB_IMPORT(linkOpen) i32 ntJsLinkOpen(void* token, u32 kind, const char* url, usize urlLength);
NT_WEB_IMPORT(linkSupported) i32 ntJsLinkSupported(u32 kind);
NT_WEB_IMPORT(socketSend) i32 ntJsSocketSend(void* token, const void* data, usize size);
NT_WEB_IMPORT(socketQueued) i32 ntJsSocketQueued(const void* token);
NT_WEB_IMPORT(socketClose) void ntJsSocketClose(void* token);
}

namespace nt::platform {

// --- Sockets: browsers have none ----------------------------------------------------------------------------------------------

bool socketsSupported() { return false; }

bool UdpSocket::open(const NetAddress&, const Desc&) { return false; }
void UdpSocket::close() {}
bool UdpSocket::send(const NetAddress&, Span<const u8>) { return false; }
i32 UdpSocket::receive(Span<u8>, NetAddress&) { return -1; }
bool UdpSocket::wait(f64) const { return false; }

bool TcpSocket::connect(const NetAddress&) {
    m_state = TcpState::Failed;
    return false;
}
void TcpSocket::fail() { m_state = TcpState::Failed; }
TcpState TcpSocket::state() { return m_state; }
u32 TcpSocket::send(Span<const u8>) { return 0; }
u32 TcpSocket::receive(Span<u8>) { return 0; }
void TcpSocket::close() { m_state = TcpState::Closed; }
bool TcpSocket::wait(f64) const { return false; }

bool TcpListener::open(const NetAddress&) { return false; }
void TcpListener::close() {}
bool TcpListener::accept(TcpSocket&) { return false; }
bool TcpListener::wait(f64) const { return false; }

struct NameLookup::Shared {};
bool NameLookup::begin(StringView host, u16 defaultPort) {
    m_addresses.clear();
    NetAddress address;
    if (NetAddress::parse(host, address, defaultPort)) m_addresses.push(address);
    m_status = m_addresses.empty() ? AsyncStatus::Failed : AsyncStatus::Completed;
    return !m_addresses.empty();
}
void NameLookup::cancel() {}
AsyncStatus NameLookup::status() { return m_status; }

void localAddresses(Array<NetAddress>& out) { out.clear(); }

// --- HTTP ---------------------------------------------------------------------------------------------------------------------

// The loader knows it by its address, until it is done or cancelled.
struct HttpRequest::Shared {
    bool done = false;
    i32 status = 0;
    String headers;
    Array<u8> data;
};

bool HttpRequest::begin(const HttpRequestDesc& desc) {
    cancel();
    m_status = AsyncStatus::Failed;
    m_httpStatus = 0;
    m_headers = {};
    m_data.clear();
    String headers;
    for (const HttpHeader& h : desc.headers) {
        if (h.name.empty() || h.name.contains("\n") || h.name.contains("\r") || h.name.contains(":") || h.value.contains("\n") || h.value.contains("\r")) return false;
        headers += h.name, headers += ": ", headers += h.value, headers += "\r\n";
    }
    if (desc.url.empty()) return false;
    m_shared = newObject<Shared>(heapAllocator());
    m_status = AsyncStatus::Pending;
    ntJsHttpBegin(m_shared, desc.url.data(), desc.url.size(), desc.method.data(), desc.method.size(), headers.cStr(), headers.size(), desc.body.data(), desc.body.size(), desc.timeout, desc.maxSize);
    return true;
}

void HttpRequest::cancel() {
    if (m_shared) {
        ntJsHttpCancel(m_shared);
        deleteObject(heapAllocator(), m_shared);
    }
    m_shared = nullptr;
    if (m_status == AsyncStatus::Pending) m_status = AsyncStatus::Cancelled;
}

AsyncStatus HttpRequest::status() {
    if (!m_shared || !m_shared->done) return m_status;
    m_httpStatus = m_shared->status;
    m_headers = move(m_shared->headers);
    m_data = move(m_shared->data);
    deleteObject(heapAllocator(), m_shared);
    m_shared = nullptr;
    return m_status = m_httpStatus ? AsyncStatus::Completed : AsyncStatus::Failed;
}

// --- WebSocket ----------------------------------------------------------------------------------------------------------------

struct WebSocket::Impl {
    WebSocketState state = WebSocketState::Closed;
    Array<Array<u8>> received;
    u32 next = 0;
    ~Impl() { ntJsSocketClose(this); }
};

WebSocket::WebSocket() = default;
WebSocket::~WebSocket() = default;
WebSocket::WebSocket(WebSocket&&) noexcept = default;
WebSocket& WebSocket::operator=(WebSocket&&) noexcept = default;

bool WebSocket::connect(StringView url, StringView protocol) {
    m = makeUnique<Impl>();
    m->state = static_cast<WebSocketState>(ntJsSocketOpen(m.get(), url.data(), url.size(), protocol.data(), protocol.size()));
    return m->state != WebSocketState::Failed;
}
WebSocketState WebSocket::state() {
    if (!m) return WebSocketState::Closed;
    // What came before the end can still be read.
    return m->state != WebSocketState::Open && m->next < m->received.size() ? WebSocketState::Open : m->state;
}
bool WebSocket::send(Span<const u8> message) { return m && m->state == WebSocketState::Open && ntJsSocketSend(m.get(), message.data(), message.size()); }
bool WebSocket::receive(Array<u8>& message) {
    if (!m || m->next >= m->received.size()) return false;
    message = move(m->received[m->next++]);
    if (m->next == m->received.size()) {
        m->received.clear();
        m->next = 0;
    }
    return true;
}
u32 WebSocket::queued() const { return m ? static_cast<u32>(ntJsSocketQueued(m.get())) : 0; }
void WebSocket::close() { m.reset(); }
NetAddress WebSocket::peer() const { return {}; }
NetAddress WebSocket::local() const { return {}; }

BrowserLink::BrowserLink() = default;
BrowserLink::~BrowserLink() = default;
BrowserLink::BrowserLink(BrowserLink&&) noexcept = default;
BrowserLink& BrowserLink::operator=(BrowserLink&&) noexcept = default;
bool BrowserLink::supported(Kind kind) { return ntJsLinkSupported(static_cast<u32>(kind)) != 0; }
bool BrowserLink::connect(Kind kind, StringView url) {
    m = makeUnique<WebSocket::Impl>();
    m->state = static_cast<WebSocketState>(ntJsLinkOpen(m.get(), static_cast<u32>(kind), url.data(), url.size()));
    return m->state != WebSocketState::Failed;
}
WebSocketState BrowserLink::state() const { return m ? m->state : WebSocketState::Closed; }
bool BrowserLink::send(Span<const u8> message) { return m && m->state == WebSocketState::Open && ntJsSocketSend(m.get(), message.data(), message.size()); }
bool BrowserLink::receive(Array<u8>& message) {
    if (!m || m->next >= m->received.size()) return false;
    message = move(m->received[m->next++]);
    if (m->next == m->received.size()) {
        m->received.clear();
        m->next = 0;
    }
    return true;
}
void BrowserLink::close() { m.reset(); }

struct WebSocketServer::Impl {};
WebSocketServer::WebSocketServer() = default;
WebSocketServer::~WebSocketServer() = default;
bool WebSocketServer::open(const NetAddress&, const Desc&) { return false; }
void WebSocketServer::close() {}
bool WebSocketServer::isOpen() const { return false; }
NetAddress WebSocketServer::address() const { return {}; }
bool WebSocketServer::accept(WebSocket&) { return false; }

} // namespace nt::platform

using namespace nt::platform;

extern "C" {

__attribute__((export_name("nt_http_buffer"))) u8* nt_http_buffer(HttpRequest::Shared* request, usize size) {
    request->data.resize(static_cast<u32>(size));
    return request->data.data();
}
// status 0: there was no answer.
__attribute__((export_name("nt_http_complete"))) void nt_http_complete(HttpRequest::Shared* request, i32 status, const char* headers, usize length) {
    request->status = status;
    request->headers = StringView(headers, length);
    request->done = true;
}
__attribute__((export_name("nt_socket_state"))) void nt_socket_state(WebSocket::Impl* socket, i32 state) { socket->state = static_cast<WebSocketState>(state); }
// Where to copy a message to
__attribute__((export_name("nt_socket_message"))) u8* nt_socket_message(WebSocket::Impl* socket, usize size) {
    socket->received.push(Array<u8>());
    socket->received.back().resize(static_cast<u32>(size));
    return socket->received.back().data();
}

} // extern "C"
