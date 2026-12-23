#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/Socket.h>

#include <winsock2.h>
#include <ws2tcpip.h>
// (after those two)
#include "Win32Common.h"
#include <iphlpapi.h>
#include <mstcpip.h>

namespace nt::platform {
namespace {

bool startSockets() {
    static const bool started = [] {
        WSADATA data;
        return WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    return started;
}

// IPv6 sockets also carry IPv4, as ::ffff:a.b.c.d.
i32 toSystem(const NetAddress& a, bool sixSocket, sockaddr_storage& out) {
    zeroMemory(&out, sizeof(out));
    if (!sixSocket) {
        auto& v4 = reinterpret_cast<sockaddr_in&>(out);
        if (a.six) return 0;
        v4.sin_family = AF_INET;
        v4.sin_port = htons(a.port);
        copyMemory(&v4.sin_addr, a.ip, 4);
        return sizeof(sockaddr_in);
    }
    auto& v6 = reinterpret_cast<sockaddr_in6&>(out);
    v6.sin6_family = AF_INET6;
    v6.sin6_port = htons(a.port);
    u8* const ip = reinterpret_cast<u8*>(&v6.sin6_addr);
    if (a.six) {
        copyMemory(ip, a.ip, 16);
        v6.sin6_scope_id = a.scope;
    } else {
        ip[10] = ip[11] = 0xFF;
        copyMemory(ip + 12, a.ip, 4);
    }
    return sizeof(sockaddr_in6);
}

NetAddress fromSystem(const sockaddr_storage& in) {
    NetAddress a;
    if (in.ss_family == AF_INET) {
        const auto& v4 = reinterpret_cast<const sockaddr_in&>(in);
        copyMemory(a.ip, &v4.sin_addr, 4);
        a.port = ntohs(v4.sin_port);
        return a;
    }
    const auto& v6 = reinterpret_cast<const sockaddr_in6&>(in);
    const u8* const ip = reinterpret_cast<const u8*>(&v6.sin6_addr);
    a.port = ntohs(v6.sin6_port);
    bool mapped = ip[10] == 0xFF && ip[11] == 0xFF;
    for (u32 i = 0; i < 10; ++i) mapped = mapped && ip[i] == 0;
    if (mapped) {
        copyMemory(a.ip, ip + 12, 4);
        return a;
    }
    a.six = true;
    copyMemory(a.ip, ip, 16);
    a.scope = v6.sin6_scope_id;
    return a;
}

SOCKET makeSocket(bool six, int type, int protocol) {
    if (!startSockets()) return INVALID_SOCKET;
    const SOCKET s = WSASocketW(six ? AF_INET6 : AF_INET, type, protocol, nullptr, 0, WSA_FLAG_OVERLAPPED | WSA_FLAG_NO_HANDLE_INHERIT);
    if (s == INVALID_SOCKET) return s;
    u_long on = 1;
    ioctlsocket(s, FIONBIO, &on);
    DWORD off = 0;
    if (six) setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<const char*>(&off), sizeof(off));
    return s;
}

bool bindTo(SOCKET s, const NetAddress& address, NetAddress& bound) {
    sockaddr_storage to;
    const i32 size = toSystem(address, address.six, to);
    if (bind(s, reinterpret_cast<const sockaddr*>(&to), size) != 0) {
        NT_LOG_WARNING("Platform", "%s cannot be used: error %d", address.text().cStr(), WSAGetLastError());
        return false;
    }
    sockaddr_storage actual;
    int actualSize = sizeof(actual);
    getsockname(s, reinterpret_cast<sockaddr*>(&actual), &actualSize);
    bound = fromSystem(actual);
    bound.six = address.six;
    return true;
}

bool waitFor(u64 handle, f64 seconds, short events) {
    if (handle == ~0ull) return false;
    WSAPOLLFD poll{static_cast<SOCKET>(handle), events, 0};
    return WSAPoll(&poll, 1, seconds <= 0.0 ? 0 : static_cast<INT>(seconds * 1000.0 + 0.999)) > 0;
}

} // namespace

bool socketsSupported() { return true; }

// --- UDP ----------------------------------------------------------------------------------------------------------------------

bool UdpSocket::open(const NetAddress& address, const Desc& desc) {
    close();
    const SOCKET s = makeSocket(address.six, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) return false;
    const auto set = [&](int level, int option, int value) { setsockopt(s, level, option, reinterpret_cast<const char*>(&value), sizeof(value)); };
    set(SOL_SOCKET, SO_RCVBUF, static_cast<int>(desc.receiveBuffer));
    set(SOL_SOCKET, SO_SNDBUF, static_cast<int>(desc.sendBuffer));
    if (desc.broadcast) set(SOL_SOCKET, SO_BROADCAST, 1);
    if (desc.reuse) set(SOL_SOCKET, SO_REUSEADDR, 1);
    else set(SOL_SOCKET, SO_EXCLUSIVEADDRUSE, 1);
    // Without this, an answer that nobody listens at some address makes the next receive fail, whoever it is from.
    BOOL report = FALSE;
    DWORD bytes = 0;
    WSAIoctl(s, _WSAIOW(IOC_VENDOR, 12), &report, sizeof(report), nullptr, 0, &bytes, nullptr, nullptr); // SIO_UDP_CONNRESET
    if (!bindTo(s, address, m_address)) {
        closesocket(s);
        return false;
    }
    m_handle = s;
    return true;
}

void UdpSocket::close() {
    if (m_handle != kNone) closesocket(static_cast<SOCKET>(m_handle));
    m_handle = kNone;
}

bool UdpSocket::send(const NetAddress& to, Span<const u8> data) {
    if (m_handle == kNone) return false;
    sockaddr_storage address;
    const i32 size = toSystem(to, m_address.six, address);
    if (size == 0) return false;
    return sendto(static_cast<SOCKET>(m_handle), reinterpret_cast<const char*>(data.data()), static_cast<int>(data.size()), 0, reinterpret_cast<const sockaddr*>(&address), size) ==
           static_cast<int>(data.size());
}

i32 UdpSocket::receive(Span<u8> buffer, NetAddress& from) {
    if (m_handle == kNone) return -1;
    for (u32 tries = 0; tries < 64; ++tries) {
        sockaddr_storage address;
        int size = sizeof(address);
        const int received = recvfrom(static_cast<SOCKET>(m_handle), reinterpret_cast<char*>(buffer.data()), static_cast<int>(buffer.size()), 0, reinterpret_cast<sockaddr*>(&address), &size);
        if (received >= 0) return from = fromSystem(address), received;
        const int error = WSAGetLastError();
        if (error == WSAEMSGSIZE) return from = fromSystem(address), static_cast<i32>(buffer.size());
        if (error == WSAEWOULDBLOCK) return -1;
        // Anything else is about one packet, not about the socket.
    }
    return -1;
}

bool UdpSocket::wait(f64 seconds) const { return waitFor(m_handle, seconds, POLLRDNORM); }

// --- TCP ----------------------------------------------------------------------------------------------------------------------

namespace {
void answerAtOnce(SOCKET s) { // without waiting for more to send
    int on = 1;
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&on), sizeof(on));
}
} // namespace

bool TcpSocket::connect(const NetAddress& to) {
    close();
    const SOCKET s = makeSocket(to.six, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return false;
    answerAtOnce(s);
    m_handle = s;
    m_peer = to;
    sockaddr_storage address;
    const i32 size = toSystem(to, to.six, address);
    m_state = TcpState::Connecting;
    if (::connect(s, reinterpret_cast<const sockaddr*>(&address), size) != 0 && WSAGetLastError() != WSAEWOULDBLOCK) fail();
    return m_state != TcpState::Failed;
}

void TcpSocket::fail() {
    close();
    m_state = TcpState::Failed;
}

TcpState TcpSocket::state() {
    if (m_state == TcpState::Connecting) {
        fd_set writable, failed;
        FD_ZERO(&writable);
        FD_ZERO(&failed);
        FD_SET(static_cast<SOCKET>(m_handle), &writable);
        FD_SET(static_cast<SOCKET>(m_handle), &failed);
        const timeval now{0, 0};
        if (select(0, nullptr, &writable, &failed, &now) > 0) {
            if (FD_ISSET(static_cast<SOCKET>(m_handle), &failed)) fail();
            else m_state = TcpState::Connected;
        }
    }
    return m_state;
}

u32 TcpSocket::send(Span<const u8> data) {
    if (state() != TcpState::Connected || data.empty()) return 0;
    const int sent = ::send(static_cast<SOCKET>(m_handle), reinterpret_cast<const char*>(data.data()), static_cast<int>(min(data.size(), usize{1} << 30)), 0);
    if (sent >= 0) return static_cast<u32>(sent);
    if (WSAGetLastError() != WSAEWOULDBLOCK) fail();
    return 0;
}

NetAddress TcpSocket::local() const {
    sockaddr_storage actual{};
    int size = sizeof(actual);
    if (m_handle == kNone || getsockname(static_cast<SOCKET>(m_handle), reinterpret_cast<sockaddr*>(&actual), &size) != 0) return {};
    return fromSystem(actual);
}

u32 TcpSocket::receive(Span<u8> buffer) {
    if (state() != TcpState::Connected || buffer.empty()) return 0;
    const int received = recv(static_cast<SOCKET>(m_handle), reinterpret_cast<char*>(buffer.data()), static_cast<int>(min(buffer.size(), usize{1} << 30)), 0);
    if (received > 0) return static_cast<u32>(received);
    if (received == 0) close(); // the other side is done
    else if (WSAGetLastError() != WSAEWOULDBLOCK) fail();
    return 0;
}

void TcpSocket::close() {
    if (m_handle != kNone) {
        shutdown(static_cast<SOCKET>(m_handle), SD_SEND);
        closesocket(static_cast<SOCKET>(m_handle));
    }
    m_handle = kNone;
    m_state = TcpState::Closed;
}

bool TcpSocket::wait(f64 seconds) const { return waitFor(m_handle, seconds, m_state == TcpState::Connecting ? POLLWRNORM : POLLRDNORM); }

bool TcpListener::open(const NetAddress& address) {
    close();
    const SOCKET s = makeSocket(address.six, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return false;
    int on = 1;
    setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&on), sizeof(on));
    if (!bindTo(s, address, m_address) || listen(s, SOMAXCONN) != 0) {
        closesocket(s);
        return false;
    }
    m_handle = s;
    return true;
}

void TcpListener::close() {
    if (m_handle != kNone) closesocket(static_cast<SOCKET>(m_handle));
    m_handle = kNone;
}

bool TcpListener::accept(TcpSocket& socket) {
    if (m_handle == kNone) return false;
    sockaddr_storage address;
    int size = sizeof(address);
    const SOCKET s = ::accept(static_cast<SOCKET>(m_handle), reinterpret_cast<sockaddr*>(&address), &size);
    if (s == INVALID_SOCKET) return false;
    u_long nonBlocking = 1;
    ioctlsocket(s, FIONBIO, &nonBlocking);
    answerAtOnce(s);
    socket.close();
    socket.m_handle = s;
    socket.m_state = TcpState::Connected;
    socket.m_peer = fromSystem(address);
    return true;
}

bool TcpListener::wait(f64 seconds) const { return waitFor(m_handle, seconds, POLLRDNORM); }

// --- Names --------------------------------------------------------------------------------------------------------------------

// Belongs to the lookup and to the thread that asks: whoever is done last deletes it.
struct NameLookup::Shared {
    Atomic<u32> owners{2};
    Atomic<u32> done{0}; // 1: found, 2: failed
    String host;
    Array<NetAddress> addresses;

    void release() {
        if (owners.fetchAdd(static_cast<u32>(-1)) == 1) deleteObject(heapAllocator(), this);
    }
    static void CALLBACK ask(PTP_CALLBACK_INSTANCE, void* user) {
        Shared& s = *static_cast<Shared*>(user);
        wchar_t name[256];
        win32::utf8ToWide(s.host.cStr(), name, 256);
        ADDRINFOW hints{}, *found = nullptr;
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_DGRAM;
        const bool ok = startSockets() && GetAddrInfoW(name, nullptr, &hints, &found) == 0;
        for (const ADDRINFOW* a = found; ok && a; a = a->ai_next) {
            if (a->ai_family != AF_INET && a->ai_family != AF_INET6) continue;
            sockaddr_storage address{};
            copyMemory(&address, a->ai_addr, min(static_cast<usize>(a->ai_addrlen), sizeof(address)));
            s.addresses.push(fromSystem(address));
        }
        if (found) FreeAddrInfoW(found);
        s.done.store(s.addresses.empty() ? 2 : 1);
        s.release();
    }
};

bool NameLookup::begin(StringView host, u16 defaultPort) {
    cancel();
    m_addresses.clear();
    m_status = AsyncStatus::Failed;
    NetAddress address;
    if (NetAddress::parse(host, address, defaultPort)) {
        m_addresses.push(address);
        m_status = AsyncStatus::Completed;
        return true;
    }
    host = host.trimmed();
    m_port = defaultPort;
    if (const usize colon = host.find(":"); colon != StringView::kNotFound) {
        if (!NetAddress::parse((String("0.0.0.0") + host.substr(colon)).view(), address)) return false;
        m_port = address.port;
        host = host.substr(0, colon);
    }
    if (host.empty() || host.size() > 253) return false;
    m_shared = newObject<Shared>(heapAllocator());
    m_shared->host = host;
    if (!TrySubmitThreadpoolCallback(&Shared::ask, m_shared, nullptr)) {
        deleteObject(heapAllocator(), m_shared);
        m_shared = nullptr;
        return false;
    }
    m_status = AsyncStatus::Pending;
    return true;
}

void NameLookup::cancel() {
    if (m_shared) m_shared->release();
    m_shared = nullptr;
    if (m_status == AsyncStatus::Pending) m_status = AsyncStatus::Cancelled;
}

AsyncStatus NameLookup::status() {
    const u32 done = m_shared ? m_shared->done.load() : 0;
    if (done == 0) return m_status;
    m_addresses = move(m_shared->addresses);
    for (NetAddress& a : m_addresses) a.port = m_port;
    m_shared->release();
    m_shared = nullptr;
    return m_status = done == 1 ? AsyncStatus::Completed : AsyncStatus::Failed;
}

void localAddresses(Array<NetAddress>& out) {
    out.clear();
    if (!startSockets()) return;
    const ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER | GAA_FLAG_SKIP_FRIENDLY_NAME;
    Array<u8> buffer;
    ULONG size = 16 * 1024;
    for (u32 tries = 0; tries < 3; ++tries) {
        buffer.resize(size + 16);
        u8* const aligned = buffer.data() + (16 - reinterpret_cast<usize>(buffer.data()) % 16) % 16;
        auto* const adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(aligned);
        const ULONG result = GetAdaptersAddresses(AF_UNSPEC, flags, nullptr, adapters, &size);
        if (result == ERROR_BUFFER_OVERFLOW) continue;
        if (result != NO_ERROR) return;
        for (const IP_ADAPTER_ADDRESSES* a = adapters; a; a = a->Next) {
            if (a->OperStatus != IfOperStatusUp || a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
            for (const IP_ADAPTER_UNICAST_ADDRESS* u = a->FirstUnicastAddress; u; u = u->Next) {
                sockaddr_storage address{};
                copyMemory(&address, u->Address.lpSockaddr, min(static_cast<usize>(u->Address.iSockaddrLength), sizeof(address)));
                out.push(fromSystem(address));
            }
        }
        return;
    }
}

} // namespace nt::platform
