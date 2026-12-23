#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Platform/Socket.h>

// Shows the files of a folder to browsers, for making games and not for the internet: it does not encrypt, and
// knows only GET and HEAD.
namespace nt::serve {

struct Request {
    StringView method, path, host, range, unless; // unless: If-None-Match
    bool keep = true; // the connection stays for more
};
// The text up to the empty line. False: this is not HTTP/1.
bool parseRequest(StringView head, Request& out);
// "/a%20b/c.js?x=1" to "a b/c.js". False for what does not stay in the folder, or looks as if it tried not to.
bool filePath(StringView path, String& out);
// "bytes=10-19", "bytes=10-" and "bytes=-10". False: outside of the file. All of it if there is no range, or one of another kind.
bool byteRange(StringView range, u64 size, u64& first, u64& count);
const char* contentType(StringView path);

struct ServerDesc {
    StringView folder = {};
    platform::NetAddress address = {};
    // Pages may share memory between threads, but show nothing of other servers that does not allow it.
    bool isolated = true;
    bool lan = false; // for other devices too
    bool log = true;
};

class Server {
public:
    bool start(const ServerDesc& desc);
    // False: nothing happened.
    bool update(f64 now);
    const platform::NetAddress& address() const { return m_listener.address(); }

private:
    struct Client {
        platform::TcpSocket socket;
        String in;
        Array<u8> out;
        usize sent = 0;
        f64 last = 0.0;
        bool closing = false;
    };
    void answer(Client& client, StringView head);
    void reply(Client& client, const Request& request, i32 status, StringView type, StringView more, Span<const u8> body);
    void message(Client& client, const Request& request, i32 status, StringView text, StringView more = {});
    bool list(StringView path, const String& folder, String& page) const;

    String m_folder;
    bool m_isolated = true, m_lan = false, m_log = true;
    platform::TcpListener m_listener;
    Array<UniquePtr<Client>> m_clients;
};

} // namespace nt::serve
