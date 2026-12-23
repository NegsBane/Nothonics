#include <Nothonics/Core/Memory.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Network/Transport.h>

namespace nt::network {

using platform::WebSocketState;

namespace {
constexpr u32 kMaxQueued = 256 * 1024;   // bytes that a WebSocket may hold back, before packets are dropped as UDP would do
constexpr f64 kSilentLink = 60.0;        // seconds until sockets that say nothing are closed (connected ones always say something)

i32 give(Span<const u8> data, Span<u8> buffer) {
    const usize size = min(data.size(), buffer.size());
    copyMemory(buffer.data(), data.data(), size);
    return static_cast<i32>(size);
}
} // namespace

// --- WebSockets ---------------------------------------------------------------------------------------------------------------

bool WebSocketTransport::listen(const platform::NetAddress& address, StringView origin) {
    return m_server.open(address, {.origin = origin, .maxMessage = 2 * kMaxPacket, .maxWaiting = 256});
}

Endpoint WebSocketTransport::add(platform::WebSocket&& socket) {
    UniquePtr<Link> link = makeUnique<Link>();
    link->id = m_nextId++;
    link->peer = socket.peer();
    link->socket = move(socket);
    m_links.push(move(link));
    return {m_links.back()->peer, m_links.back()->id, 0};
}

Endpoint WebSocketTransport::connect(StringView url) {
    platform::WebSocket socket;
    socket.connect(url); // if it fails, the endpoint is gone
    return add(move(socket));
}

WebSocketTransport::Link* WebSocketTransport::find(u32 id) {
    for (const UniquePtr<Link>& link : m_links) {
        if (link->id == id) return link.get();
    }
    return nullptr;
}

bool WebSocketTransport::send(const Endpoint& to, Span<const u8> packet) {
    Link* const link = find(to.link);
    return link && link->socket.queued() <= kMaxQueued && link->socket.send(packet);
}

i32 WebSocketTransport::receive(Span<u8> buffer, Endpoint& from) {
    Array<u8> message;
    for (u32 i = 0; i < m_links.size(); ++i) { // each one in turn
        Link& link = *m_links[m_turn++ % m_links.size()];
        if (!link.socket.receive(message)) continue;
        link.heard = m_now;
        from = {link.peer, link.id, 0};
        return give(message, buffer);
    }
    return -1;
}

void WebSocketTransport::update(f64 now) {
    m_now = now;
    platform::WebSocket socket;
    while (m_server.accept(socket)) add(move(socket));
    for (u32 i = 0; i < m_links.size();) {
        Link& link = *m_links[i];
        const WebSocketState state = link.socket.state();
        if (link.heard < 0.0) link.heard = now;
        if (link.over || now - link.heard > kSilentLink) {
            m_links.removeAt(i);
            continue;
        }
        link.over = state == WebSocketState::Closed || state == WebSocketState::Failed;
        ++i;
    }
}

bool WebSocketTransport::isGone(const Endpoint& endpoint) {
    Link* const link = find(endpoint.link);
    if (!link) return true;
    const WebSocketState state = link->socket.state();
    return state == WebSocketState::Closed || state == WebSocketState::Failed;
}

void WebSocketTransport::forget(const Endpoint& endpoint) {
    for (u32 i = 0; i < m_links.size(); ++i) {
        if (m_links[i]->id != endpoint.link) continue;
        m_links.removeAt(i);
        return;
    }
}

// --- Several ------------------------------------------------------------------------------------------------------------------

namespace {
Endpoint inside(Endpoint e) { return e.way = 0, e; }
} // namespace

bool TransportGroup::send(const Endpoint& to, Span<const u8> packet) { return to.way < m_all.size() && m_all[to.way]->send(inside(to), packet); }

i32 TransportGroup::receive(Span<u8> buffer, Endpoint& from) {
    for (u32 i = 0; i < m_all.size(); ++i) {
        const u32 way = m_turn++ % m_all.size();
        const i32 size = m_all[way]->receive(buffer, from);
        if (size < 0) continue;
        from.way = way;
        return size;
    }
    return -1;
}

void TransportGroup::update(f64 now) {
    for (Transport* t : m_all) t->update(now);
}
bool TransportGroup::isGone(const Endpoint& e) { return e.way >= m_all.size() || m_all[e.way]->isGone(inside(e)); }
void TransportGroup::forget(const Endpoint& e) {
    if (e.way < m_all.size()) m_all[e.way]->forget(inside(e));
}

// --- In one program -----------------------------------------------------------------------------------------------------------

LocalNetwork::Port& LocalNetwork::add() {
    m_ports.push(makeUnique<Port>());
    Port& port = *m_ports.back();
    port.m_network = this;
    port.m_index = m_ports.size() - 1;
    return port;
}

bool LocalNetwork::Port::send(const Endpoint& to, Span<const u8> packet) {
    const u32 number = static_cast<u32>(to.address.ip[2]) << 8 | to.address.ip[3];
    if (number == 0 || number > m_network->m_ports.size() || !(to == m_network->m_ports[number - 1]->endpoint())) return false;
    Port& port = *m_network->m_ports[number - 1];
    if (port.m_packets.size() - port.m_next > 4096) return false; // nobody takes them
    Packet p;
    p.from = endpoint();
    p.data.resize(static_cast<u32>(packet.size()));
    copyMemory(p.data.data(), packet.data(), packet.size());
    port.m_packets.push(move(p));
    return true;
}

i32 LocalNetwork::Port::receive(Span<u8> buffer, Endpoint& from) {
    if (m_next == m_packets.size()) {
        m_packets.clear();
        m_next = 0;
        return -1;
    }
    const Packet& p = m_packets[m_next++];
    from = p.from;
    return give(p.data, buffer);
}

// --- A bad one ----------------------------------------------------------------------------------------------------------------

bool SimulatedTransport::send(const Endpoint& to, Span<const u8> packet) {
    // Two states, one of which loses everything: so that losses come in bursts, and are the right part of all.
    if (m_desc.loss > 0.0f) {
        const f32 leave = 1.0f / max(m_desc.burst, 1.0f), enter = m_desc.loss >= 1.0f ? 1.0f : leave * m_desc.loss / (1.0f - m_desc.loss);
        if (chance() < (m_losing ? (m_desc.loss >= 1.0f ? 0.0f : leave) : enter)) m_losing = !m_losing;
        if (m_losing) return true; // nobody gets to know it
    }
    f64 time = m_now;
    if (m_desc.bandwidth > 0) {
        m_free = max(m_free, m_now);
        if (m_free - m_now > 0.25) return true;
        m_free += static_cast<f64>(packet.size() + m_inner.overhead()) / m_desc.bandwidth;
        time = m_free;
    }
    const u32 copies = chance() < m_desc.twice ? 2 : 1;
    for (u32 i = 0; i < copies; ++i) {
        Packet p;
        p.time = time + static_cast<f64>(m_desc.latency) + static_cast<f64>(m_desc.jitter * chance());
        p.order = m_order++;
        p.to = to;
        p.data.resize(static_cast<u32>(packet.size()));
        copyMemory(p.data.data(), packet.data(), packet.size());
        m_waiting.push(move(p));
    }
    return true;
}

void SimulatedTransport::update(f64 now) {
    m_now = now;
    for (;;) { // the earliest first
        u32 next = kMaxU32;
        for (u32 i = 0; i < m_waiting.size(); ++i) {
            if (m_waiting[i].time > now) continue;
            if (next == kMaxU32 || m_waiting[i].time < m_waiting[next].time || (m_waiting[i].time == m_waiting[next].time && m_waiting[i].order < m_waiting[next].order)) next = i;
        }
        if (next == kMaxU32) break;
        m_inner.send(m_waiting[next].to, m_waiting[next].data);
        m_waiting.removeAtSwap(next);
    }
    m_inner.update(now);
}

} // namespace nt::network
