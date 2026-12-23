# Networking

How to make a game for several players: from the first connection to a server for the whole world. The engine does this with sockets and code of its own; on the Web it uses what browsers have: WebTransport, WebRTC and WebSockets.

- [Which kind of game](#which-kind-of-game)
- [Connections](#connections)
- [Messages](#messages)
- [A world for everybody](#a-world-for-everybody)
- [What the player steers](#what-the-player-steers)
- [Hitting what one sees](#hitting-what-one-sees)
- [Large worlds and many players](#large-worlds-and-many-players)
- [Games without a server](#games-without-a-server)
- [Finding other players](#finding-other-players)
- [Talking](#talking)
- [Replays](#replays)
- [Dedicated servers](#dedicated-servers)
- [Trying it with a bad network](#trying-it-with-a-bad-network)
- [Security](#security)
- [What is missing](#what-is-missing)

The **Networking** demo in Sandbox has most of this in one small game: [Arena.h](../Sandbox/Source/Game/Arena.h) and [Arena.cpp](../Sandbox/Source/Game/Arena.cpp).

## Which kind of game

| Game | Use |
|---|---|
| Action, with a server or one player as the server | [`ReplicationServer` and `ReplicationClient`](#a-world-for-everybody) |
| Fighting games and others for 2 to 4 players, where every step counts | [`Rollback`](#games-without-a-server) |
| Turns, cards, chat | [messages](#messages) alone |

## Connections

A `Host` is one end of connections, on servers and clients. It sends its packets through a `Transport`:

| Transport | For |
|---|---|
| `UdpTransport` | programs |
| `RtcTransport` | every browser, with packets that can be lost: see [Browsers](#browsers) |
| `WebTransport` | newer browsers, with packets that can be lost |
| `WebSocketTransport` | every browser, also where only the Web gets through; a late packet holds up those behind it |
| `TransportGroup` | several of them for one host |
| `LocalNetwork` | a player in the same program as the server, and tests |
| `RelayTransport` | players that cannot reach each other: see [Finding other players](#finding-other-players) |

A server for programs and browsers:

```cpp
UdpTransport udp;    udp.open(platform::NetAddress::any(27750));
RtcTransport web;    web.listen({.address = platform::NetAddress::any(27752)});
TransportGroup both; both.add(udp);  both.add(web);

HostDesc desc;
desc.protocol = 1;           // another number for each version that does not fit the others
Host server(both, desc);
server.listen();
```

A client:

```cpp
UdpTransport udp;  udp.open();
Host client(udp, desc);
PeerId server = client.connect(UdpTransport::to(address));
```

Both, in every frame:

```cpp
host.update(platform::secondsNow());
for (NetEvent e; host.next(e);) { ... }   // Connected, Disconnected (with a reason), Message
...                                       // host.send(...)
host.flush();
```

`onJoin` of a server decides who may come in. A client gives `connect()` up to 900 bytes for it, such as a name or a [token](#security).


### Browsers

Browsers have no UDP. There are three ways for them, and a server can offer all of them in one `TransportGroup`:

| | `WebTransport` | `RtcTransport` | `WebSocketTransport` |
|---|---|---|---|
| Late packets hold up others | no | no | yes |
| Ports | one for UDP | one for UDP, and the same number for TCP | one for TCP |
| From a page with `https:` | as it is | with a proxy for the TCP port | with a proxy |
| What the page has to know | an invitation that changes | the address | the address |
| Tried with | Chrome, Edge | Chrome, Edge | Chrome, Edge |

`RtcTransport` is the best one to begin with. The two sides find out about each other by one question and one answer over a WebSocket, then the packets go by UDP:

```cpp
RtcTransport web;  web.listen({.address = platform::NetAddress::any(27752)});    // the server
client.connect(web.connect("ws://203.0.113.5:27752"));                           // a page, or a program
```

A server behind a router, or in a data center where it has an inner address, tells the outer one with `RtcDesc::outside`.

`WebTransport` connects with fewer steps and needs no proxy. The server makes its own certificate, and the page has to know its hash, which is a part of the invitation:

```cpp
WebTransport web;  web.listen(platform::NetAddress::any(27753));
String invitation = web.invite("203.0.113.5");      // "https://203.0.113.5:27753/#5f3c..."
client.connect(web.connect(invitation));            // a page, or a program
```

Browsers accept such a certificate for less than two weeks, so there is a new one in time, and with it a new invitation. Do not write it into a page: ask for it when somebody wants to play, for example through a lobby. Whoever gets it has to get it in a safe way, since it says who the server is.

Browsers without WebTransport say so with `platform::BrowserLink::supported`. For a connection that fails, try the next way: in some company networks only WebSockets get through.

## Messages

Every message goes over a channel. Both sides list the same ones in `HostDesc::channels`:

| Delivery | Arrives | For |
|---|---|---|
| `Reliable` | always, in order | chat, events, files |
| `Unordered` | always, as soon as it can | files beside other things |
| `Unreliable` | at once or never | effects, and the state of the world |
| `Latest` | like `Unreliable`, but never after a newer one | values that change all the time |

Large messages are cut into parts, and small ones share a packet. A large one does not hold up those on other channels.

`BitWriter` and `BitReader` put values into as few bits as they need. One function describes both ways:

```cpp
template <typename Stream> void describe(Stream& s, Shot& shot) {
    s.position(shot.from, 1000.0f, 0.01f);    // up to 1000 m, to 1 cm
    s.whole(shot.weapon, 0, 12);
}
```

What a reader gives is always within these limits, whatever was sent. Look at `ok()` before using it.

## A world for everybody

The server's world is the true one. Its entities with `Replicated` appear in the world of each client and follow every change. Both sides list the components that are sent:

```cpp
ReplicatedTypes types;
types.add<Position>([](auto& s, Position& p) { s.position(p.value, 1000.0f, 0.01f); },
                    [](Position& out, const Position& a, const Position& b, f32 t) { out.value = lerp(a.value, b.value, t); },
                    {.predicted = true});
types.add<Health>([](auto& s, Health& h) { s.whole(h.points, 0, 100); });
types.add<Ammo>([](auto& s, Ammo& a) { s.whole(a.left, 0, 999); }, {.audience = Audience::Owner});
types.add<Burning>();
```

- The first function says how a component is sent.
- The second one is for what moves: the client shows it between two states, a little in the past, so it is smooth although only 20 states arrive in a second.
- `Audience::Owner` keeps something from the others, and from cheats.

```cpp
ReplicationServer replication(world, &host, types);
world.create(Replicated{.kind = kTank, .owner = peer}, Position{}, Health{});
```

On the client, `replicas.onSpawn` adds what the server does not send, such as a model for that `kind`. Do not store entities of one world in components for another: send `Replicated::id`, and look it up with `entityOf`.

Only changes are sent, and what gets lost comes again if it is still true. The order of the calls in a frame is at the top of [Replication.h](../Nothonics/Modules/Network/Include/Nothonics/Network/Replication.h).

## What the player steers

A server answers after the time that the network needs, and nobody wants to feel that. So the client does at once what the server will do later:

```cpp
types.input<Steering>([](auto& s, Steering& i) { s.whole(i.x, -1, 1); s.flag(i.jump); });

client.simulate([&](const Steering& i) { move(whatIsMine, i); });   // the same move() as on the server
client.step(readKeys());                                            // each fixed step
```

The server takes each player's inputs with `nextInput` and does the same. If it comes to another result, for example because someone was in the way, the client starts again from there and repeats its newer inputs. `prediction().corrections` counts that: when nothing disturbs the player it should stay at 0. If it does not, `simulate` uses something that the server has differently, such as the time, a random number, or a component that is not `predicted`.

`simulate` is called again for the past. Play sounds only if `repeating()` is false.

## Hitting what one sees

Players see the others in the past, and shoot at what they see. The server can turn the others back to that:

```cpp
Steering input;
f64 view;
while (server.nextInput(peer, input, &view)) {
    if (input.fire) server.rewind(peer, view, [&] { hit = shootAtWorld(...); });
}
```

It changes the components with a mix function, for the time of that call. Bodies in the physics world stay where they are, so test against shapes at these positions.

## Showing what the others do

A message about a shot arrives before its shooter is seen where they fired, because the others are shown in the past. Shown at once, it would come out of the empty place that the shooter has yet to reach. So send `server.nextTick()` with it, and wait for that:

```cpp
client.whenShown(shot.tick, [this, shot] { show(shot); });
```

The player's own shots need no message: show them at once from where the player is, and leave it to the server whether they count.

## Large worlds and many players

`ReplicationServer::importance` tells how much an entity matters to a player. More important ones are sent more often when not everything fits into `maxBytes`. With 0 it does not exist for that player, who then cannot find it with a changed program either.

`ReplicationDesc` has the sizes: how often states are sent, how many bytes they may have, and how far the server can turn back.

## Games without a server

`Rollback` runs the whole game at each player and sends only inputs. It guesses those of the others, and goes back when a guess was wrong. The game must give the same result everywhere for the same inputs. If it does not, `diverged()` says so and since which step. See [Rollback.h](../Nothonics/Modules/Network/Include/Nothonics/Network/Rollback.h).

## Finding other players

- **In the same house:** `LanBeacon` shows a game, `LanSearch` finds it.
- **Over the internet:** a program with a `LobbyServer`, at an address that all players know. `LobbyClient` makes lobbies, lists them, joins them by name or code, talks in them, and finds opponents of the same skill.

When the owner starts the game, the lobby server tells the players how to reach each other. `Host::meet` opens the way through most routers. Where that fails, and for browsers, the lobby server passes the packets on through `RelayTransport`.

Games use `LobbyService`, so the service of a shop can take the place of ours.

## Talking

`VoiceChat` sends the microphone to the server in packets of 20 ms, and `VoiceServer` passes it on to those who may hear it: a team, or players nearby. See [VoiceChat.h](../Nothonics/Modules/Runtime/Include/Nothonics/Runtime/VoiceChat.h).

## Replays

`ReplicationServer::startRecording` keeps what happens in the world, and `Replay` shows it again in any world with the same types, from any moment. A server without a host records games for one player too.

## Dedicated servers

`runtime::runHeadless` runs a game without window, GPU and sound until somebody ends it with Ctrl+C or closes its console. In the game's `CMakeLists.txt`:

```cmake
nt_add_game(MyGame
    SOURCES ${sources}
    SERVER Source/ServerMain.cpp    # with a main() that calls runHeadless
    ...)
```

`MyGameServer` is then the program, and the target `MyGameServer_package` makes a folder to copy to the computer that serves. Windows asks once whether a program may be reached from outside. At home, the router must pass the ports on.

## Trying it with a bad network

Put a `SimulatedTransport` around the transport of each side: delay, jitter, loss, duplicates and a slow line, and the same each time for the same seed. `runtime::NetworkPanel` shows the connections of a host and has sliders for these faults.

Try every game with 100 ms and 5 % loss. On one computer everything seems to work.

## Security

- Everything between two hosts is encrypted, and changed or repeated packets are dropped.
- Clients know a server for sure only if they have its public key: keep `HostDesc::secret` on the server, and give `KeyPair::of(secret).open` to the clients. Without it, somebody on the way can pretend to be the server, and read what is given to `connect()`: do not send tokens then.
- To know who a player is, let the server where they log in make a `Token` with `sealToken`. The client passes it to `connect()`, and the game server reads it with `openToken` and the same secret key.
- Never believe a client. Take its inputs and decide on the server. The engine checks the form of everything that arrives; what it means only the game can check.
- A page with `https:` can only use `wss:` addresses. `WebSocketTransport` and the TCP port of `RtcTransport` have no certificates of their own: put a Web server such as nginx or Caddy in front of them. `WebTransport` needs none.

The ciphers are those that others use too (X25519, ChaCha20-Poly1305, BLAKE2s), tested with the published examples. But no expert has examined our code for them, so do not use it for payments.

## What is missing

- Bodies and characters of the physics module are not replicated by themselves. Send their positions with a component of the game.
