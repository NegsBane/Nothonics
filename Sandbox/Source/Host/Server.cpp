// The arena of the Networking demo as a dedicated server: no window, no GPU, no sound.

#include <Game/Arena.h>

#include <Nothonics/Core/CommandLine.h>
#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Network/Rtc.h>
#include <Nothonics/Network/WebTransport.h>
#include <Nothonics/Platform/Application.h>
#include <Nothonics/Platform/Crash.h>
#include <Nothonics/Platform/Time.h>

using namespace nt;
using namespace nt::network;
using platform::NetAddress;

int main(int argc, char** argv) {
    platform::setApplicationName("Nothonics SandboxServer");
    platform::installCrashHandler();
    platform::initializePlatform();
    const CommandLine commandLine(argc, argv);
    u32 port = sandbox::arena::kUdpPort, webPort = sandbox::arena::kWebPort, rtcPort = sandbox::arena::kRtcPort, quicPort = sandbox::arena::kQuicPort, bots = 3, seconds = 0;
    bool good = true;
    for (const CommandLine::Option& option : commandLine.options()) {
        u32* const value = option.name == "port" ? &port : option.name == "web-port" ? &webPort : option.name == "rtc-port" ? &rtcPort : option.name == "quic-port" ? &quicPort : option.name == "bots" ? &bots : option.name == "seconds" ? &seconds : nullptr;
        good &= option.name == "local" || (value && commandLine.getU32(option.name, *value));
    }
    if (!good || port > 65535 || webPort > 65535 || rtcPort > 65535 || quicPort > 65535 || bots > 12) {
        consolePrint(ConsoleStream::Error, "Usage: SandboxServer [--port=<udp, 27750>] [--web-port=<tcp, 27751>] [--rtc-port=<tcp and udp, 27752>] [--quic-port=<udp, 27753>] [--bots=<0-12>] [--local] [--seconds=<n>]\n"
                                           "  --local        only for programs on this computer\n"
                                           "  --seconds=<n>  ends after that time; otherwise with Ctrl+C\n");
        return 2;
    }
    const auto at = [&](u32 number) { return commandLine.has("local") ? NetAddress::loopback(static_cast<u16>(number)) : NetAddress::any(static_cast<u16>(number)); };
    UdpTransport udp;
    WebSocketTransport web;
    RtcTransport rtc;
    WebTransport quic;
    if (!udp.open(at(port)) || !web.listen(at(webPort)) || !rtc.listen({.address = at(rtcPort)}) || !quic.listen(at(quicPort))) {
        consolePrint(ConsoleStream::Error, "The ports are not free.\n");
        return 1;
    }
    TransportGroup all;
    all.add(udp);
    all.add(web);
    all.add(rtc);
    all.add(quic);
    sandbox::arena::Server server(all, bots);
    consolePrint(ConsoleStream::Output, "Players: %s. Browsers, by the fastest way that they have:\n  WebTransport: %s\n  WebRTC: rtc://%s\n  WebSockets: ws://%s\nCtrl+C ends it.\n",
                 udp.socket().address().text().cStr(), quic.invite("127.0.0.1").cStr(), rtc.address().text().cStr(), web.address().text().cStr());
    const f64 start = platform::secondsNow();
    f64 due = start;
    u32 players = 0;
    while (!platform::stopRequested() && (seconds == 0 || due < start + seconds)) {
        server.step(platform::secondsNow());
        if (server.host.peerCount() != players) consolePrint(ConsoleStream::Output, "%u players\n", players = server.host.peerCount());
        due += 1.0 / 60.0;
        const f64 now = platform::secondsNow();
        if (due > now) platform::sleepSeconds(due - now);
        else if (now - due > 0.5) due = now; // too slow: do not try to catch up
    }
    consolePrint(ConsoleStream::Output, "The server ends.\n");
    return 0;
}
