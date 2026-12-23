#pragma once

// What a transport for browsers is inside of one: links that the browser has opened

#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Network/Transport.h>
#include <Nothonics/Platform/BrowserLink.h>

namespace nt::network {

inline i32 giveTo(Span<const u8> data, Span<u8> buffer) {
    const usize size = min(data.size(), buffer.size());
    if (size) copyMemory(buffer.data(), data.data(), size);
    return static_cast<i32>(size);
}

class BrowserLinks {
public:
    Endpoint connect(platform::BrowserLink::Kind kind, StringView url) {
        Link& link = m_links.emplace();
        link.id = m_next++;
        link.link.connect(kind, url);
        return {{}, link.id, 0};
    }
    bool send(const Endpoint& to, Span<const u8> packet) {
        Link* const link = find(to.link);
        return link && link->link.send(packet);
    }
    i32 receive(Span<u8> buffer, Endpoint& from) {
        Array<u8> message;
        for (u32 i = 0; i < m_links.size(); ++i) {
            Link& link = m_links[m_turn++ % m_links.size()];
            if (!link.link.receive(message)) continue;
            from = {{}, link.id, 0};
            return giveTo(message, buffer);
        }
        return -1;
    }
    bool isGone(const Endpoint& endpoint) {
        const Link* const link = find(endpoint.link);
        return !link || link->link.state() == platform::WebSocketState::Closed || link->link.state() == platform::WebSocketState::Failed;
    }
    void forget(const Endpoint& endpoint) {
        m_links.removeIf([&](const Link& l) { return l.id == endpoint.link; });
    }
    u32 count() const { return m_links.size(); }

private:
    struct Link {
        u32 id = 0;
        platform::BrowserLink link;
    };
    Link* find(u32 id) {
        for (Link& link : m_links) {
            if (link.id == id) return &link;
        }
        return nullptr;
    }
    Array<Link> m_links;
    u32 m_next = 1, m_turn = 0;
};

} // namespace nt::network
