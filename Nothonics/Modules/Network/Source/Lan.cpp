#include <Nothonics/Core/BinaryStream.h>
#include <Nothonics/Network/Lan.h>

namespace nt::network {

using platform::NetAddress;

namespace {
constexpr u32 kQuestion = 0x514C544E, kAnswer = 0x414C544E; // "NTLQ", "NTLA"
constexpr u32 kPadding = 640; // the question is as long as the longest answer: nobody can make others send more than they do
} // namespace

bool LanBeacon::open(const NetAddress& address, u64 protocol) {
    m_protocol = protocol;
    platform::UdpSocket::Desc desc;
    desc.reuse = !address.isLoopback(); // several games on one computer
    return m_socket.open(address, desc);
}

void LanBeacon::show(u16 gamePort, StringView name, StringView data) {
    NT_VERIFY(name.size() <= 64 && data.size() <= 512, "too much text about a game in the local network");
    m_gamePort = gamePort;
    m_name = String(name);
    m_data = String(data);
}

void LanBeacon::update() {
    if (!m_socket.isOpen()) return;
    u8 buffer[1024];
    NetAddress from;
    for (i32 size; (size = m_socket.receive(buffer, from)) >= 0;) {
        BinaryReader r(Span<const u8>(buffer, static_cast<usize>(size)));
        const u32 kind = r.read<u32>();
        const u64 protocol = r.read<u64>();
        const u32 number = r.read<u32>();
        if (r.failed() || size < static_cast<i32>(kPadding) || kind != kQuestion || protocol != m_protocol || m_gamePort == 0) continue;
        BinaryWriter w;
        w.write(kAnswer);
        w.write(m_protocol);
        w.write(number);
        w.write(m_gamePort);
        w.writeString(m_name.view());
        w.writeString(m_data.view());
        m_socket.send(from, w.bytes());
    }
}

bool LanSearch::start(const NetAddress& own, const NetAddress& to, u64 protocol) {
    m_protocol = protocol;
    m_to = to;
    m_asked = -1.0;
    m_games.clear();
    platform::UdpSocket::Desc desc;
    desc.broadcast = !own.isLoopback();
    return m_socket.open(own, desc);
}

void LanSearch::update(f64 now) {
    if (!m_socket.isOpen()) return;
    if (m_asked < 0.0 || now - m_asked >= 1.0) {
        BinaryWriter w;
        w.write(kQuestion);
        w.write(m_protocol);
        w.write(++m_question);
        while (w.size() < kPadding) w.write(u8{0});
        m_socket.send(m_to, w.bytes());
        m_asked = now;
    }
    u8 buffer[1024];
    NetAddress from;
    for (i32 size; (size = m_socket.receive(buffer, from)) >= 0;) {
        BinaryReader r(Span<const u8>(buffer, static_cast<usize>(size)));
        const u32 kind = r.read<u32>();
        const u64 protocol = r.read<u64>();
        const u32 number = r.read<u32>();
        LanGame game;
        game.address = from;
        game.address.port = r.read<u16>();
        game.name = r.readString();
        game.data = r.readString();
        if (r.failed() || kind != kAnswer || protocol != m_protocol || number > m_question || m_question - number > 3) continue;
        game.heard = now;
        LanGame* known = nullptr;
        for (LanGame& g : m_games) {
            if (g.address == game.address) known = &g;
        }
        if (number == m_question) game.ping = now - m_asked;
        else if (known) game.ping = known->ping;
        if (known) *known = move(game);
        else if (m_games.size() < 256) m_games.push(move(game));
    }
    for (u32 i = 0; i < m_games.size();) {
        if (now - m_games[i].heard > 4.0) m_games.removeAt(i);
        else ++i;
    }
}

} // namespace nt::network
