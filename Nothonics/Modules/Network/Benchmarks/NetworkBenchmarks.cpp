#include <Nothonics/Network/Host.h>
#include <Nothonics/Test/Benchmark.h>

using namespace nt;
using namespace nt::network;

NT_BENCHMARK(Crypto, SealPacket1200) {
    const Key key = Key::random();
    u8 data[1200] = {}, tag[kSealSize];
    u64 nonce = 0;
    while (state.keepRunning()) {
        seal(key, nonce++, {}, data, tag);
        bench::doNotOptimize(tag[0]);
    }
}
NT_BENCHMARK(Crypto, KeyAgreement) {
    const KeyPair a = KeyPair::random(), b = KeyPair::random();
    Key shared;
    while (state.keepRunning()) bench::doNotOptimize(agree(a.secret, b.open, shared));
}
// A frame of a server with 64 players, who get 600 bytes each and send 60, and of all the players
NT_BENCHMARK(Host, Frame64Players) {
    LocalNetwork network;
    LocalNetwork::Port& port = network.add();
    HostDesc desc;
    desc.maxPeers = 64;
    Host server(port, desc);
    server.listen();
    Array<UniquePtr<Host>> clients;
    Array<PeerId> ids;
    for (u32 i = 0; i < 64; ++i) {
        clients.push(makeUnique<Host>(network.add(), desc));
        ids.push(clients.back()->connect(port.endpoint()));
    }
    f64 time = 0.0;
    const auto frame = [&] {
        time += 1.0 / 60.0;
        const u8 down[600] = {}, up[60] = {};
        for (u32 i = 0; i < 64; ++i) {
            clients[i]->update(time);
            for (NetEvent e; clients[i]->next(e);) {}
            clients[i]->send(ids[i], 1, up);
            clients[i]->flush();
        }
        server.update(time);
        for (NetEvent e; server.next(e);) {}
        server.sendToAll(1, down);
        server.flush();
    };
    for (u32 i = 0; i < 30; ++i) frame();
    NT_VERIFY(server.peerCount() == 64, "not all players are there");
    while (state.keepRunning()) frame();
}
