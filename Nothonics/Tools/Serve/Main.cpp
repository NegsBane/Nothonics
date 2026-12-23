#include "Server.h"

#include <Nothonics/Core/CommandLine.h>
#include <Nothonics/Core/Console.h>
#include <Nothonics/Platform/Application.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Http.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Platform/Process.h>
#include <Nothonics/Platform/Time.h>

using namespace nt;
using namespace nt::serve;
using platform::NetAddress;

namespace {

u32 failures = 0;
void check(bool good, const char* what) {
    if (good) return;
    ++failures;
    consolePrint(ConsoleStream::Error, "failed: %s\n", what);
}
#define CHECK(condition) check(condition, #condition)

// The answer to a request as it is written, up to the end of the connection
String raw(Server& server, StringView request) {
    String answer;
    platform::TcpSocket socket;
    if (!socket.connect(server.address())) return answer;
    const f64 end = platform::secondsNow() + 10.0;
    usize sent = 0;
    while (platform::secondsNow() < end) {
        server.update(platform::secondsNow());
        const platform::TcpState state = socket.state();
        if (state == platform::TcpState::Failed) break;
        if (state == platform::TcpState::Connecting) continue;
        if (sent < request.size()) sent += socket.send(Span<const u8>(reinterpret_cast<const u8*>(request.data()) + sent, request.size() - sent));
        u8 bytes[4096];
        for (u32 size; (size = socket.receive(bytes)) > 0;) answer.append(StringView(reinterpret_cast<const char*>(bytes), size));
        if (state == platform::TcpState::Closed) break;
    }
    return answer;
}

bool get(Server& server, StringView path, platform::HttpRequest& request, Span<const platform::HttpHeader> headers = {}) {
    const String url = String::format("http://%s/%.*s", server.address().text().cStr(), static_cast<int>(path.size()), path.data());
    if (!request.begin({.url = url, .headers = headers})) return false;
    while (request.status() == platform::AsyncStatus::Pending) {
        if (!server.update(platform::secondsNow())) platform::sleepSeconds(0.0005);
    }
    return request.status() == platform::AsyncStatus::Completed;
}

int selfTest() {
    String path;
    CHECK(filePath("/a%20b/c.js?x=../1", path) && path == "a b/c.js");
    CHECK(filePath("/", path) && path.empty());
    CHECK(filePath("//a//b/", path) && path == "a/b/");
    constexpr StringView kTricks[] = {"/../x", "/a/../../x", "/%2e%2e/x", "/..%2fx", "/a\\b", "/%5c", "/c:/x", "/x.txt::$DATA", "/.git/config", "/%", "/%0", "/%zz", "/a%00b", "/a./b", "/a /b"};
    for (const StringView trick : kTricks) check(!filePath(trick, path), trick.data());
    u64 first = 0, count = 0;
    CHECK(byteRange("bytes=10-19", 100, first, count) && first == 10 && count == 10);
    CHECK(byteRange("bytes=90-", 100, first, count) && first == 90 && count == 10);
    CHECK(byteRange("bytes=-5", 100, first, count) && first == 95 && count == 5);
    CHECK(byteRange("bytes=0-500", 100, first, count) && first == 0 && count == 100);
    CHECK(!byteRange("bytes=100-", 100, first, count) && !byteRange("bytes=-0", 100, first, count));
    CHECK(byteRange("bytes=5-2", 100, first, count) && count == 100);

    String folder;
    platform::knownFolderPath(platform::KnownFolder::Temp, folder);
    folder = platform::pathJoin(folder, "NothonicsServeTest");
    platform::deleteDirectory(folder.cStr(), true);
    platform::createDirectory(platform::pathJoin(folder, "game").cStr());
    platform::createDirectory(platform::pathJoin(folder, "list").cStr());
    const auto write = [&](const char* name, StringView text) { platform::writeFile(platform::pathJoin(folder, name).cStr(), text.data(), text.size()); };
    write("game/index.html", "<p>Game");
    write("game/code.wasm", "0123456789");
    write("list/a & b.html", "x");
    Array<u8> large;
    large.resize(3000001);
    for (u32 i = 0; i < large.size(); ++i) large[i] = static_cast<u8>(i * 7 + i / 256);
    platform::writeFile(platform::pathJoin(folder, "large.bin").cStr(), large.data(), large.size());

    Server server;
    CHECK(server.start({.folder = folder, .address = NetAddress::loopback(0), .log = false}));
    platform::HttpRequest request;
    CHECK(get(server, "game/", request) && request.httpStatus() == 200 && request.text() == "<p>Game" && request.header("content-type") == "text/html; charset=utf-8");
    CHECK(request.header("cross-origin-opener-policy") == "same-origin" && request.header("cross-origin-embedder-policy") == "require-corp");
    CHECK(get(server, "game", request) && request.httpStatus() == 200 && request.text() == "<p>Game"); // by way of the slash
    CHECK(get(server, "game/code.wasm", request) && request.text() == "0123456789" && request.header("content-type") == "application/wasm");
    const String tag(request.header("etag"));
    const platform::HttpHeader part[] = {{"Range", "bytes=2-4"}}, known[] = {{"If-None-Match", tag}};
    CHECK(get(server, "game/code.wasm", request, part) && request.httpStatus() == 206 && request.text() == "234" && request.header("content-range") == "bytes 2-4/10");
    CHECK(get(server, "game/code.wasm", request, known) && request.httpStatus() == 304 && request.data().empty());
    CHECK(get(server, "large.bin", request) && request.data().size() == large.size() && __builtin_memcmp(request.data().data(), large.data(), large.size()) == 0);
    CHECK(get(server, "list/", request) && request.text().find("href=\"./a%20%26%20b.html\">a &amp; b.html<") != StringView::kNotFound);
    CHECK(get(server, "nothing.txt", request) && request.httpStatus() == 404);

    // Two requests at once, on one connection
    const String two = raw(server, "GET /game/code.wasm HTTP/1.1\r\nHost: localhost\r\n\r\nHEAD /game/code.wasm HTTP/1.1\r\nHost: localhost:1\r\nConnection: close\r\n\r\n");
    CHECK(two.view().startsWith("HTTP/1.1 200 OK\r\n") && two.view().find("\r\n\r\n0123456789HTTP/1.1 200 OK\r\n") != StringView::kNotFound && two.view().endsWith("\r\n\r\n"));
    CHECK(raw(server, "GET / HTTP/1.1\r\nHost: evil.example\r\nConnection: close\r\n\r\n").view().startsWith("HTTP/1.1 403"));
    CHECK(raw(server, "GET /../secret HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n").view().startsWith("HTTP/1.1 404"));
    CHECK(raw(server, "POST / HTTP/1.1\r\nHost: localhost\r\nContent-Length: 3\r\n\r\nabc").view().startsWith("HTTP/1.1 405"));
    CHECK(raw(server, "hello\r\n\r\n").view().startsWith("HTTP/1.1 400"));
    String endless("GET /");
    for (u32 i = 0; i < 20000; ++i) endless.append('a');
    CHECK(raw(server, endless).view().startsWith("HTTP/1.1 400"));
    platform::deleteDirectory(folder.cStr(), true);
    if (failures == 0) consolePrint(ConsoleStream::Output, "The server works.\n");
    return failures == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
    platform::initializePlatform();
    const CommandLine arguments(argc, argv);
    if (arguments.has("self-test")) return selfTest();
    u32 port = 8080;
    bool good = arguments.positional().size() <= 1;
    for (const CommandLine::Option& option : arguments.options()) {
        good &= option.name == "port" ? arguments.getU32("port", port) : option.name == "lan" || option.name == "open" || option.name == "no-isolation" || option.name == "quiet";
    }
    if (!good || port == 0 || port > 65535) {
        consolePrint(ConsoleStream::Output, "NtServe [folder] [--port=<8080>] [--open[=<page>]] [--lan] [--no-isolation] [--quiet]\n"
                      "Shows the files of a folder in a browser on this computer, such as Web builds of games. Ctrl+C ends it.\n"
                      "  --open[=<page>] opens the browser\n"
                      "  --lan           for phones and other computers in the same network too. They see the pages without encryption,\n"
                      "                  so browsers there turn WebGPU and threads off, unless a setting allows them for this address\n"
                      "  --no-isolation  without the headers that builds with threads need: for pages that use other servers\n");
        return 2;
    }
    const String folder(arguments.positional().empty() ? StringView(".") : arguments.positional()[0]);
    const bool lan = arguments.has("lan");
    Server server;
    if (!platform::directoryExists(folder.cStr())) {
        consolePrint(ConsoleStream::Error, "error: there is no folder %s\n", folder.cStr());
        return 1;
    }
    const NetAddress address = lan ? NetAddress::any(static_cast<u16>(port)) : NetAddress::loopback(static_cast<u16>(port));
    if (!server.start({.folder = folder, .address = address, .isolated = !arguments.has("no-isolation"), .lan = lan, .log = !arguments.has("quiet")})) {
        consolePrint(ConsoleStream::Error, "error: port %u is not free; --port=<number> takes another one\n", port);
        return 1;
    }
    const String url = String::format("http://localhost:%u/", port);
    consolePrint(ConsoleStream::Output, "%s shows %s. Ctrl+C ends it.\n", url.cStr(), folder.cStr());
    if (lan) {
        Array<NetAddress> own;
        platform::localAddresses(own);
        for (const NetAddress& one : own) {
            if (!one.six) consolePrint(ConsoleStream::Output, "  for others: http://%s:%u/\n", one.text(false).cStr(), port);
        }
    }
    if (arguments.has("open") && !platform::openExternally(url + arguments.valueOr("open", ""))) consolePrint(ConsoleStream::Error, "The browser did not open.\n");
    f64 last = 0.0;
    while (!platform::stopRequested()) {
        const f64 now = platform::secondsNow();
        if (server.update(now)) last = now;
        else platform::sleepSeconds(now - last < 2.0 ? 0.001 : 0.02);
    }
    return 0;
}
