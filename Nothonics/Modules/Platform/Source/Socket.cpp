#include <Nothonics/Core/Number.h>
#include <Nothonics/Platform/Http.h>
#include <Nothonics/Platform/Socket.h>

namespace nt::platform {

NetAddress NetAddress::v4(u8 a, u8 b, u8 c, u8 d, u16 port) {
    NetAddress address;
    address.ip[0] = a, address.ip[1] = b, address.ip[2] = c, address.ip[3] = d;
    address.port = port;
    return address;
}

NetAddress NetAddress::any(u16 port, bool six) {
    NetAddress address;
    address.port = port;
    address.six = six;
    return address;
}

NetAddress NetAddress::loopback(u16 port, bool six) {
    if (!six) return v4(127, 0, 0, 1, port);
    NetAddress address = any(port, true);
    address.ip[15] = 1;
    return address;
}

bool NetAddress::isLoopback() const {
    if (!six) return ip[0] == 127;
    for (u32 i = 0; i < 15; ++i) {
        if (ip[i]) return false;
    }
    return ip[15] == 1;
}

bool NetAddress::isAny() const {
    for (u32 i = 0; i < (six ? 16u : 4u); ++i) {
        if (ip[i]) return false;
    }
    return true;
}

bool NetAddress::isPrivate() const {
    if (isLoopback()) return true;
    if (six) return (ip[0] & 0xFE) == 0xFC || (ip[0] == 0xFE && (ip[1] & 0xC0) == 0x80);
    return ip[0] == 10 || (ip[0] == 172 && (ip[1] & 0xF0) == 16) || (ip[0] == 192 && ip[1] == 168) || (ip[0] == 169 && ip[1] == 254);
}

namespace {
bool equal(const u8* a, const u8* b, u32 size) {
    for (u32 i = 0; i < size; ++i) {
        if (a[i] != b[i]) return false;
    }
    return true;
}
} // namespace

bool NetAddress::sameHost(const NetAddress& other) const {
    return six == other.six && scope == other.scope && equal(ip, other.ip, six ? 16 : 4);
}

namespace {

bool parseV4(StringView text, u8* ip) {
    for (u32 part = 0; part < 4; ++part) {
        u32 value = 0, digits = 0;
        while (digits < text.size() && digits < 3 && text[digits] >= '0' && text[digits] <= '9') value = value * 10 + static_cast<u32>(text[digits++] - '0');
        if (digits == 0 || value > 255 || (digits > 1 && text[0] == '0')) return false; // (some read 010 as 8)
        ip[part] = static_cast<u8>(value);
        text = text.removePrefix(digits);
        if (part == 3) return text.empty();
        if (text.empty() || text[0] != '.') return false;
        text = text.removePrefix(1);
    }
    return false;
}

bool parseV6(StringView text, u8* ip) {
    u16 groups[8] = {};
    u32 count = 0, gap = 9; // where the "::" is
    if (text.startsWith("::")) gap = 0, text = text.removePrefix(2);
    while (!text.empty()) {
        if (count == 8) return false;
        if (text.contains(".") && !text.contains(":")) { // the end as IPv4
            u8 last[4];
            if (count > 6 || !parseV4(text, last)) return false;
            groups[count++] = static_cast<u16>(last[0] << 8 | last[1]);
            groups[count++] = static_cast<u16>(last[2] << 8 | last[3]);
            break;
        }
        u32 value = 0, digits = 0;
        for (; digits < text.size() && digits < 4; ++digits) {
            const char c = text[digits];
            const i32 digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (digit < 0) break;
            value = value << 4 | static_cast<u32>(digit);
        }
        if (digits == 0) return false;
        groups[count++] = static_cast<u16>(value);
        text = text.removePrefix(digits);
        if (text.empty()) break;
        if (text[0] != ':') return false;
        text = text.removePrefix(1);
        if (text.empty()) return false; // ends with one ":"
        if (text[0] == ':') {
            if (gap != 9) return false;
            gap = count;
            text = text.removePrefix(1);
        }
    }
    if (gap == 9 ? count != 8 : count > 7) return false;
    for (u32 i = 0; i < 16; ++i) ip[i] = 0;
    for (u32 i = 0; i < count; ++i) {
        const u32 at = i < gap ? i : 8 - count + i;
        ip[at * 2] = static_cast<u8>(groups[i] >> 8);
        ip[at * 2 + 1] = static_cast<u8>(groups[i]);
    }
    return true;
}

} // namespace

bool NetAddress::parse(StringView text, NetAddress& out, u16 defaultPort) {
    NetAddress address;
    address.port = defaultPort;
    text = text.trimmed();
    StringView host = text, port;
    bool hasPort = false;
    if (text.startsWith("[")) {
        const usize end = text.find("]");
        if (end == StringView::kNotFound) return false;
        host = text.substr(1, end - 1);
        port = text.substr(end + 1);
        address.six = true;
        if (!port.empty()) {
            if (port[0] != ':') return false;
            port = port.removePrefix(1);
            hasPort = true;
        }
    } else if (const usize colon = text.find(":"); colon != StringView::kNotFound) {
        if (text.substr(colon + 1).contains(":")) {
            address.six = true;
        } else {
            host = text.substr(0, colon);
            port = text.substr(colon + 1);
            hasPort = true;
        }
    }
    if (hasPort) {
        u32 value = 0;
        if (!parseU32(port, value) || value > 65535) return false;
        address.port = static_cast<u16>(value);
    }
    if (address.six) {
        if (const usize percent = host.find("%"); percent != StringView::kNotFound) {
            if (!parseU32(host.substr(percent + 1), address.scope)) return false;
            host = host.substr(0, percent);
        }
    }
    if (!(address.six ? parseV6(host, address.ip) : parseV4(host, address.ip))) return false;
    out = address;
    return true;
}

String NetAddress::text(bool withPort) const {
    String out;
    if (!six) {
        out.appendFormat("%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
        if (withPort) out.appendFormat(":%u", port);
        return out;
    }
    u32 groups[8];
    for (u32 i = 0; i < 8; ++i) groups[i] = static_cast<u32>(ip[i * 2] << 8 | ip[i * 2 + 1]);
    u32 from = 8, longest = 1; // the longest run of zeros becomes "::"
    for (u32 i = 0; i < 8; ++i) {
        u32 run = 0;
        while (i + run < 8 && groups[i + run] == 0) ++run;
        if (run > longest) from = i, longest = run;
    }
    if (withPort) out += '[';
    for (u32 i = 0; i < 8; ++i) {
        if (i == from) {
            out += "::";
            i += longest - 1;
            continue;
        }
        if (i > 0 && i != from + longest) out += ':';
        out.appendFormat("%x", groups[i]);
    }
    if (scope) out.appendFormat("%%%u", scope);
    if (withPort) out.appendFormat("]:%u", port);
    return out;
}

// --- Moving ------------------------------------------------------------------------------------------------------------------

UdpSocket::UdpSocket(UdpSocket&& other) noexcept : m_handle(other.m_handle), m_address(other.m_address) { other.m_handle = kNone; }
UdpSocket& UdpSocket::operator=(UdpSocket&& other) noexcept {
    if (this != &other) {
        close();
        m_handle = other.m_handle, m_address = other.m_address;
        other.m_handle = kNone;
    }
    return *this;
}

TcpSocket::TcpSocket(TcpSocket&& other) noexcept : m_handle(other.m_handle), m_state(other.m_state), m_peer(other.m_peer) {
    other.m_handle = kNone;
    other.m_state = TcpState::Closed;
}
TcpSocket& TcpSocket::operator=(TcpSocket&& other) noexcept {
    if (this != &other) {
        close();
        m_handle = other.m_handle, m_state = other.m_state, m_peer = other.m_peer;
        other.m_handle = kNone;
        other.m_state = TcpState::Closed;
    }
    return *this;
}

// --- HTTP ---------------------------------------------------------------------------------------------------------------------

StringView HttpRequest::header(StringView name) const {
    StringView rest = m_headers.view();
    while (!rest.empty()) {
        const usize end = rest.find("\n");
        const StringView line = rest.substr(0, end).trimmed();
        rest = end == StringView::kNotFound ? StringView() : rest.substr(end + 1);
        const usize colon = line.find(":");
        if (colon != StringView::kNotFound && line.substr(0, colon).trimmed().equalsIgnoreCase(name)) return line.substr(colon + 1).trimmed();
    }
    return {};
}

} // namespace nt::platform
