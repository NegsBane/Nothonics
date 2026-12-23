#include "Server.h"

#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Number.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>

namespace nt::serve {

namespace {

constexpr usize kMaxHead = 16384;
constexpr u32 kMaxClients = 256;

char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }
bool same(StringView a, StringView b) {
    if (a.size() != b.size()) return false;
    for (usize i = 0; i < a.size(); ++i) {
        if (lower(a[i]) != lower(b[i])) return false;
    }
    return true;
}
bool contains(StringView text, StringView word) {
    for (usize i = 0; i + word.size() <= text.size(); ++i) {
        if (same(text.substr(i, word.size()), word)) return true;
    }
    return false;
}
StringView trimmed(StringView s) {
    while (!s.empty() && (s[0] == ' ' || s[0] == '\t' || s[0] == '\r')) s = s.substr(1);
    while (!s.empty() && (s[s.size() - 1] == ' ' || s[s.size() - 1] == '\t' || s[s.size() - 1] == '\r')) s = s.substr(0, s.size() - 1);
    return s;
}
i32 hexDigit(char c) { return c >= '0' && c <= '9' ? c - '0' : lower(c) >= 'a' && lower(c) <= 'f' ? lower(c) - 'a' + 10 : -1; }

const char* statusName(i32 status) {
    switch (status) {
        case 200: return "OK";
        case 206: return "Partial Content";
        case 301: return "Moved Permanently";
        case 304: return "Not Modified";
        case 400: return "Bad Request";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 416: return "Range Not Satisfiable";
        default: return "Internal Server Error";
    }
}

void escape(String& out, StringView text) {
    for (const char c : text) {
        if (c == '<') out.append("&lt;");
        else if (c == '>') out.append("&gt;");
        else if (c == '&') out.append("&amp;");
        else if (c == '"') out.append("&quot;");
        else out.append(c);
    }
}
void encode(String& out, StringView text) {
    for (const char c : text) {
        const bool plain = (c >= '0' && c <= '9') || (lower(c) >= 'a' && lower(c) <= 'z') || c == '-' || c == '_' || c == '.' || c == '~' || c == '/';
        if (plain) out.append(c);
        else out.append(String::format("%%%02X", static_cast<u32>(static_cast<u8>(c))));
    }
}

// The name in "localhost:8080" is one that only this computer has. Other names that lead here are tricks of pages on the
// internet, which want to read what is served.
bool isLocalName(StringView host) {
    if (!host.empty() && host[0] != '[') {
        const usize colon = host.find(":");
        if (colon != StringView::kNotFound) host = host.substr(0, colon);
        if (same(host, "localhost")) return true;
    }
    platform::NetAddress address;
    return platform::NetAddress::parse(host, address) && address.isLoopback();
}

} // namespace

bool parseRequest(StringView head, Request& out) {
    out = {};
    usize end = head.find("\n");
    if (end == StringView::kNotFound) end = head.size();
    const StringView first = trimmed(head.substr(0, end));
    const usize a = first.find(" ");
    if (a == StringView::kNotFound || a == 0) return false;
    const StringView rest = first.substr(a + 1);
    const usize b = rest.find(" ");
    if (b == StringView::kNotFound || !rest.substr(b + 1).startsWith("HTTP/1.")) return false;
    out.method = first.substr(0, a);
    out.path = rest.substr(0, b);
    out.keep = rest.substr(b + 1) != "HTTP/1.0";
    if (!out.path.startsWith("/")) return false;
    while (end < head.size()) {
        head = head.substr(end + 1);
        end = head.find("\n");
        if (end == StringView::kNotFound) end = head.size();
        const StringView line = head.substr(0, end);
        const usize colon = line.find(":");
        if (colon == StringView::kNotFound) continue;
        const StringView name = trimmed(line.substr(0, colon)), value = trimmed(line.substr(colon + 1));
        if (same(name, "host")) out.host = value;
        else if (same(name, "range")) out.range = value;
        else if (same(name, "if-none-match")) out.unless = value;
        else if (same(name, "connection")) out.keep = contains(value, "keep-alive") || (out.keep && !contains(value, "close"));
        else if (same(name, "content-length") || same(name, "transfer-encoding")) out.keep = false; // nobody reads what follows
    }
    return true;
}

bool filePath(StringView path, String& out) {
    out.clear();
    for (usize i = 0; i < path.size() && path[i] != '?' && path[i] != '#'; ++i) {
        char c = path[i];
        if (c == '%') {
            const i32 high = i + 2 < path.size() ? hexDigit(path[i + 1]) : -1, low = high >= 0 ? hexDigit(path[i + 2]) : -1;
            if (low < 0) return false;
            c = static_cast<char>(high * 16 + low);
            i += 2;
        }
        // Drives, streams of files and what Windows takes for a slash
        if (static_cast<u8>(c) < 32 || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') return false;
        if (c == '/' && (out.empty() || out[out.size() - 1] == '/')) continue;
        out.append(c);
    }
    // Names that begin with a dot are nobody's business (.git), and Windows ignores dots and spaces at the end
    for (usize begin = 0; begin < out.size();) {
        usize end = begin;
        while (end < out.size() && out[end] != '/') ++end;
        if (out[begin] == '.' || out[end - 1] == '.' || out[end - 1] == ' ') return false;
        begin = end + 1;
    }
    return true;
}

bool byteRange(StringView range, u64 size, u64& first, u64& count) {
    first = 0;
    count = size;
    if (!range.startsWith("bytes=")) return true;
    range = range.substr(6);
    const usize dash = range.find("-");
    if (dash == StringView::kNotFound || range.find(",") != StringView::kNotFound) return true;
    u64 from = 0, to = 0;
    const StringView a = trimmed(range.substr(0, dash)), b = trimmed(range.substr(dash + 1));
    if (a.empty()) { // the last ones
        if (!parseU64(b, to)) return true;
        if (to == 0 || size == 0) return false;
        count = min(to, size);
        first = size - count;
        return true;
    }
    if (!parseU64(a, from) || (!b.empty() && !parseU64(b, to)) || (!b.empty() && to < from)) return true;
    if (from >= size) return false;
    first = from;
    count = (b.empty() ? size - 1 : min(to, size - 1)) - from + 1;
    return true;
}

const char* contentType(StringView path) {
    static constexpr struct {
        StringView ending;
        const char* type;
    } kTypes[] = {{"html", "text/html; charset=utf-8"}, {"js", "text/javascript; charset=utf-8"}, {"mjs", "text/javascript; charset=utf-8"}, {"wasm", "application/wasm"},
                  {"css", "text/css; charset=utf-8"}, {"json", "application/json"}, {"map", "application/json"}, {"txt", "text/plain; charset=utf-8"}, {"ts", "text/plain; charset=utf-8"},
                  {"md", "text/plain; charset=utf-8"}, {"xml", "text/xml"}, {"svg", "image/svg+xml"}, {"png", "image/png"}, {"jpg", "image/jpeg"}, {"jpeg", "image/jpeg"},
                  {"webp", "image/webp"}, {"ico", "image/x-icon"}, {"wav", "audio/wav"}, {"ogg", "audio/ogg"}, {"mp3", "audio/mpeg"}, {"webmanifest", "application/manifest+json"}};
    StringView ending = platform::pathExtension(path);
    if (ending.startsWith(".")) ending = ending.substr(1);
    for (const auto& known : kTypes) {
        if (same(known.ending, ending)) return known.type;
    }
    return "application/octet-stream";
}

bool Server::start(const ServerDesc& desc) {
    m_folder = platform::pathNormalize(desc.folder);
    m_isolated = desc.isolated;
    m_lan = desc.lan;
    m_log = desc.log;
    m_clients.clear();
    return platform::directoryExists(m_folder.cStr()) && m_listener.open(desc.address);
}

bool Server::update(f64 now) {
    bool busy = false;
    platform::TcpSocket fresh;
    while (m_clients.size() < kMaxClients && m_listener.accept(fresh)) {
        UniquePtr<Client> client = makeUnique<Client>();
        client->socket = move(fresh);
        client->last = now;
        m_clients.push(move(client));
        busy = true;
    }
    for (u32 i = 0; i < m_clients.size();) {
        Client& client = *m_clients[i];
        bool open = true;
        // The next request only when the last one is answered
        if (client.out.empty()) {
            u8 bytes[4096];
            while (client.in.size() < kMaxHead) {
                const u32 size = client.socket.receive(bytes);
                if (size == 0) break;
                client.in.append(StringView(reinterpret_cast<const char*>(bytes), size));
                client.last = now;
                busy = true;
            }
            const usize end = client.in.view().find("\r\n\r\n");
            if (end != StringView::kNotFound) {
                const String head(client.in.view().substr(0, end));
                client.in = String(client.in.view().substr(end + 4));
                answer(client, head);
            } else if (client.in.size() >= kMaxHead) {
                client.closing = true;
                message(client, {}, 400, "This request is too long.");
            } else if (client.socket.state() != platform::TcpState::Connected || now - client.last > 60.0) {
                open = false;
            }
        }
        if (!client.out.empty()) {
            const u32 sent = client.socket.send(Span<const u8>(client.out.data() + client.sent, client.out.size() - client.sent));
            client.sent += sent;
            if (sent > 0) client.last = now, busy = true;
            if (client.sent == client.out.size()) {
                client.out = {};
                client.sent = 0;
                open = !client.closing;
            } else if (client.socket.state() == platform::TcpState::Failed || now - client.last > 60.0) {
                open = false;
            }
        }
        if (open) {
            ++i;
        } else {
            m_clients.removeAt(i);
            busy = true;
        }
    }
    return busy;
}

void Server::reply(Client& client, const Request& request, i32 status, StringView type, StringView more, Span<const u8> body) {
    client.closing |= !request.keep;
    String head = String::format("HTTP/1.1 %d %s\r\nContent-Length: %llu\r\nCache-Control: no-cache\r\nX-Content-Type-Options: nosniff\r\nConnection: %s\r\n", status, statusName(status),
                                 static_cast<unsigned long long>(body.size()), client.closing ? "close" : "keep-alive");
    if (m_isolated) head.append("Cross-Origin-Opener-Policy: same-origin\r\nCross-Origin-Embedder-Policy: require-corp\r\nCross-Origin-Resource-Policy: same-origin\r\n");
    if (!type.empty()) {
        head.append("Content-Type: ");
        head.append(type);
        head.append("\r\n");
    }
    head.append(more);
    head.append("\r\n");
    const usize bodySize = request.method == "HEAD" ? 0 : body.size();
    client.out.resize(static_cast<u32>(head.size() + bodySize));
    __builtin_memcpy(client.out.data(), head.data(), head.size());
    if (bodySize > 0) __builtin_memcpy(client.out.data() + head.size(), body.data(), bodySize);
    if (m_log && status != 304) {
        consolePrint(ConsoleStream::Output, "%d  %.*s\n", status, static_cast<int>(min<usize>(request.path.size(), 200)), request.path.data());
    }
}

void Server::message(Client& client, const Request& request, i32 status, StringView text, StringView more) {
    reply(client, request, status, "text/plain; charset=utf-8", more, Span<const u8>(reinterpret_cast<const u8*>(text.data()), text.size()));
}

void Server::answer(Client& client, StringView head) {
    Request request;
    if (!parseRequest(head, request)) {
        client.closing = true;
        return message(client, request, 400, "This is no request that the server understands.");
    }
    if (!m_lan && !isLocalName(request.host)) return message(client, request, 403, "This server is only for this computer: use the address localhost, or start it with --lan.");
    if (request.method != "GET" && request.method != "HEAD") return message(client, request, 405, "Only GET and HEAD.", "Allow: GET, HEAD\r\n");
    String path;
    if (!filePath(request.path, path)) return message(client, request, 404, "There is no such file.");
    String full = path.empty() ? m_folder : platform::pathJoin(m_folder, path);
    if (platform::directoryExists(full.cStr())) {
        // Links in a page of a folder need the slash at the end
        if (!path.empty() && path[path.size() - 1] != '/') {
            String to("Location: /");
            encode(to, path);
            to.append("/\r\n");
            return message(client, request, 301, "It is a folder.", to);
        }
        const String index = platform::pathJoin(full, "index.html");
        if (!platform::fileExists(index.cStr())) {
            String page;
            if (!list(path, full, page)) return message(client, request, 404, "The folder cannot be read.");
            return reply(client, request, 200, "text/html; charset=utf-8", {}, Span<const u8>(reinterpret_cast<const u8*>(page.data()), page.size()));
        }
        full = index;
    }
    platform::FileInfo info;
    platform::File file;
    if (platform::fileInfo(full.cStr(), info) != platform::FileError::None || info.isDirectory || file.open(full.cStr(), platform::FileAccess::Read) != platform::FileError::None) {
        return message(client, request, 404, "There is no such file.");
    }
    const String tag = String::format("\"%llx-%llx\"", static_cast<unsigned long long>(info.modifiedTime), static_cast<unsigned long long>(info.size));
    String more = String::format("ETag: %s\r\nAccept-Ranges: bytes\r\n", tag.cStr());
    if (contains(request.unless, tag)) return reply(client, request, 304, {}, more, {});
    u64 first = 0, count = 0;
    const u64 size = file.size();
    if (!byteRange(request.range, size, first, count)) return message(client, request, 416, "The file is shorter.", String::format("Content-Range: bytes */%llu\r\n", static_cast<unsigned long long>(size)));
    const bool part = count != size;
    if (part) more.append(String::format("Content-Range: bytes %llu-%llu/%llu\r\n", static_cast<unsigned long long>(first), static_cast<unsigned long long>(first + count - 1), static_cast<unsigned long long>(size)));
    Array<u8> data;
    if (count > (1u << 30)) return message(client, request, 500, "The file is too large for this server.");
    data.resize(static_cast<u32>(count));
    if (file.readAt(data.data(), count, first) != count) return message(client, request, 500, "The file cannot be read.");
    reply(client, request, part ? 206 : 200, contentType(full), more, data);
}

bool Server::list(StringView path, const String& folder, String& page) const {
    platform::DirectoryIterator files;
    if (files.open(folder.cStr()) != platform::FileError::None) return false;
    Array<String> folders, names;
    platform::DirectoryEntry entry;
    while (files.next(entry)) {
        if (entry.name[0] == '.') continue;
        (entry.isDirectory ? folders : names).push(String(entry.name));
    }
    const auto byName = [](const String& a, const String& b) { return a.view() < b.view(); };
    sort(folders.span(), byName);
    sort(names.span(), byName);
    page = "<!doctype html><meta charset=utf-8><meta name=viewport content=\"width=device-width\"><title>";
    const StringView title = path.empty() ? StringView("Files") : path;
    escape(page, title);
    page.append("</title><style>:root{color-scheme:light dark}body{font:16px/1.7 system-ui,sans-serif;margin:40px auto;max-width:800px;padding:0 20px}h1{font-size:22px}a{display:block;overflow-wrap:anywhere}"
                "a.page{font-weight:600}</style><h1>");
    escape(page, title);
    page.append("</h1>");
    if (!path.empty()) page.append("<a href=\"../\">Up</a>");
    const auto link = [&](const String& name, bool isFolder) {
        page.append(name.view().endsWith(".html") ? "<a class=page href=\"./" : "<a href=\"./");
        encode(page, name);
        page.append(isFolder ? "/\">" : "\">");
        escape(page, name);
        page.append(isFolder ? "/</a>" : "</a>");
    };
    // Pages first: they are what one looks for
    for (const String& name : names) {
        if (name.view().endsWith(".html")) link(name, false);
    }
    for (const String& name : folders) link(name, true);
    for (const String& name : names) {
        if (!name.view().endsWith(".html")) link(name, false);
    }
    return true;
}

} // namespace nt::serve
