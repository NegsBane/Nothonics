#pragma once

// The little of HTTP/3 (RFC 9114, 9204) that opens a WebTransport session. Not in browsers

#include <Nothonics/Core/String.h>

#include "Quic.h"

namespace nt::network {

struct Header {
    String name, value;
};
// QPACK without a table that changes. False: damaged, or it needs one
bool readHeaders(Span<const u8> data, Array<Header>& headers);
void writeHeader(ByteWriter& w, StringView name, StringView value);
bool readHuffman(Span<const u8> data, String& out);

// One session on one connection
class WebSession {
public:
    void startServer(const Identity& identity, StringView origin, const QuicId& first, const QuicId& theirs, f64 now);
    void startClient(const u8 (&hash)[32], StringView host, StringView authority, StringView path, f64 now);

    void receive(Span<u8> packet, f64 now);
    bool transmit(Array<u8>& packet, f64 now) { return m_quic.transmit(packet, now); }
    bool open() const { return m_open && !m_quic.over(); }
    bool over() const { return m_over || m_quic.over(); }
    void close() { m_quic.close(0x100); }
    bool send(Span<const u8> data);
    bool take(Array<u8>& data);
    QuicConnection& quic() { return m_quic; }
    // What a browser has said that it can do, for tests
    Array<u64> theirSettings;

private:
    friend struct Inside; // of the tests
    struct Channel {
        u64 id = 0;
        u64 kind = ~0ull; // of those that go one way
        Array<u8> data;
    };
    void step();
    void begin();
    void read(Channel& channel, bool ended);
    void request(Channel& channel, Span<const u8> block);

    QuicConnection m_quic;
    Array<Channel> m_channels;
    bool m_server = false, m_begun = false, m_open = false, m_over = false;
    u64 m_session = ~0ull;
    String m_origin, m_authority, m_path;
};

} // namespace nt::network
