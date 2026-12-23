#pragma once

// What browsers have for packets that may be lost: WebTransport, and the data channels of WebRTC. Used as a WebSocket is, but
// messages can be missing, and come in another order. Only in browsers; Network/WebTransport.h and Network/Rtc.h have both
// sides, and work everywhere.

#include <Nothonics/Platform/WebSocket.h>

namespace nt::platform {

class BrowserLink {
public:
    enum class Kind : u8 {
        WebTransport, // "https://example.com:7779/#<hash of the certificate>", or without the hash
        Rtc,          // "ws://example.com:7780": where the two sides find out about each other
    };
    BrowserLink();
    ~BrowserLink();
    BrowserLink(BrowserLink&& other) noexcept;
    BrowserLink& operator=(BrowserLink&& other) noexcept;

    static bool supported(Kind kind); // by this browser
    bool connect(Kind kind, StringView url);
    WebSocketState state() const;
    bool send(Span<const u8> message);
    bool receive(Array<u8>& message);
    void close();

private:
    UniquePtr<WebSocket::Impl> m;
};

} // namespace nt::platform
