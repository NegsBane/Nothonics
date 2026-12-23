#pragma once

// Messages of bytes over a WebSocket: what browsers can connect to. They all arrive, in order.
//
//   WebSocket socket;
//   socket.connect("ws://localhost:7777");
//   ...each frame: Array<u8> message; while (socket.receive(message)) ...; socket.send(data);
//
// Browsers use their own, with ws:// and wss://. Pages from https can only use wss:// (except to localhost). On the desktop
// this is our own one over TCP, for ws://. A server for players on the Web therefore needs a proxy that does TLS before it.

#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Platform/Socket.h>

namespace nt::platform {

enum class WebSocketState : u8 { Closed, Connecting, Open, Failed };

class WebSocket {
public:
    WebSocket();
    ~WebSocket();
    WebSocket(WebSocket&& other) noexcept;
    WebSocket& operator=(WebSocket&& other) noexcept;

    bool connect(StringView url, StringView protocol = {});
    // Also moves it on, as receive() does.
    WebSocketState state();
    bool send(Span<const u8> message);
    bool receive(Array<u8>& message);
    // Bytes that have not left yet: when they become more and more, the connection is too slow for them.
    u32 queued() const;
    void close();
    // Where it comes from, on the server, and which of the server's addresses it uses
    NetAddress peer() const;
    NetAddress local() const;

    struct Impl;

private:
    friend class WebSocketServer;
    UniquePtr<Impl> m;
};

// Not in browsers
class WebSocketServer {
public:
    struct Desc {
        StringView origin;             // only pages from there, such as "https://example.com". Empty: all
        u32 maxMessage = 1 << 20;      // larger ones close the connection
        u32 maxWaiting = 64;           // that have connected but not said what they want
    };
    WebSocketServer();
    ~WebSocketServer();
    WebSocketServer(const WebSocketServer&) = delete;
    WebSocketServer& operator=(const WebSocketServer&) = delete;

    bool open(const NetAddress& address, const Desc& desc);
    bool open(const NetAddress& address) { return open(address, Desc{}); }
    void close();
    bool isOpen() const;
    NetAddress address() const;
    // The next one that is Open
    bool accept(WebSocket& socket);

    struct Impl;

private:
    UniquePtr<Impl> m;
};

} // namespace nt::platform
